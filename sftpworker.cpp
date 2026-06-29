#include "sftpworker.h"

#include <QFile>
#include <QFileInfo>
#include <QDebug>

#include <libssh2.h>
#include <libssh2_sftp.h>

static const int BUFFER_SIZE = 32768; // 32KB chunks

// ---------------------------------------------------------------------------
// SftpWorker implementation
// ---------------------------------------------------------------------------

SftpWorker::SftpWorker(QObject *parent)
    : QObject(parent)
    , m_session(nullptr)
    , m_sftp(nullptr)
    , m_sock(INVALID_SOCK)
{
#ifdef Q_OS_WIN
    WSADATA wsadata;
    WSAStartup(MAKEWORD(2, 2), &wsadata);
#endif
    libssh2_init(0);
}

SftpWorker::~SftpWorker()
{
    cleanup();
    libssh2_exit();
#ifdef Q_OS_WIN
    WSACleanup();
#endif
}

void SftpWorker::connectToHost(const QString &host, quint16 port,
                               const QString &user, const QString &password)
{
    if (!doConnect(host, port, user)) {
        return;
    }

    int rc = libssh2_userauth_password(m_session,
                                       user.toUtf8().constData(),
                                       password.toUtf8().constData());
    if (rc) {
        emit errorOccurred(QStringLiteral("Password authentication failed: %1").arg(rc));
        cleanup();
        return;
    }

    if (!initSftp()) {
        return;
    }

    emit connected();
}

void SftpWorker::connectToHostKey(const QString &host, quint16 port,
                                  const QString &user,
                                  const QString &privateKeyPath,
                                  const QString &passphrase)
{
    if (!doConnect(host, port, user)) {
        return;
    }

    int rc = libssh2_userauth_publickey_fromfile(
        m_session,
        user.toUtf8().constData(),
        nullptr, // public key (let libssh2 derive from private key)
        privateKeyPath.toUtf8().constData(),
        passphrase.toUtf8().constData());

    if (rc) {
        emit errorOccurred(QStringLiteral("Key authentication failed: %1").arg(rc));
        cleanup();
        return;
    }

    if (!initSftp()) {
        return;
    }

    emit connected();
}

void SftpWorker::disconnect()
{
    cleanup();
    emit disconnected();
}

void SftpWorker::uploadFile(const QString &localPath, const QString &remotePath)
{
    if (!m_sftp) {
        emit errorOccurred("Not connected");
        return;
    }

    QFile localFile(localPath);
    if (!localFile.open(QIODevice::ReadOnly)) {
        emit errorOccurred(QStringLiteral("Cannot open local file: %1").arg(localPath));
        return;
    }

    qint64 totalSize = localFile.size();

    LIBSSH2_SFTP_HANDLE *handle = libssh2_sftp_open(
        m_sftp,
        remotePath.toUtf8().constData(),
        LIBSSH2_FXF_WRITE | LIBSSH2_FXF_CREAT | LIBSSH2_FXF_TRUNC,
        LIBSSH2_SFTP_S_IRUSR | LIBSSH2_SFTP_S_IWUSR |
        LIBSSH2_SFTP_S_IRGRP | LIBSSH2_SFTP_S_IROTH);

    if (!handle) {
        int err = libssh2_sftp_last_error(m_sftp);
        emit errorOccurred(QStringLiteral("Cannot open remote file: SFTP error %1").arg(err));
        localFile.close();
        return;
    }

    char buffer[BUFFER_SIZE];
    qint64 sent = 0;

    while (!localFile.atEnd()) {
        qint64 bytesRead = localFile.read(buffer, BUFFER_SIZE);
        if (bytesRead <= 0) {
            break;
        }

        ssize_t nwritten = libssh2_sftp_write(handle, buffer, bytesRead);
        if (nwritten < 0) {
            emit errorOccurred(QStringLiteral("Write failed: %1").arg(nwritten));
            break;
        }

        sent += nwritten;
        emit uploadProgress(sent, totalSize);
    }

    libssh2_sftp_close(handle);
    localFile.close();
    emit uploadFinished();
}

void SftpWorker::downloadFile(const QString &remotePath, const QString &localPath)
{
    if (!m_sftp) {
        emit errorOccurred("Not connected");
        return;
    }

    LIBSSH2_SFTP_HANDLE *handle = libssh2_sftp_open(
        m_sftp,
        remotePath.toUtf8().constData(),
        LIBSSH2_FXF_READ,
        0);

    if (!handle) {
        int err = libssh2_sftp_last_error(m_sftp);
        emit errorOccurred(QStringLiteral("Cannot open remote file: SFTP error %1").arg(err));
        return;
    }

    LIBSSH2_SFTP_ATTRIBUTES attrs;
    libssh2_sftp_fstat(handle, &attrs);
    qint64 totalSize = (attrs.flags & LIBSSH2_SFTP_ATTR_SIZE)
                       ? static_cast<qint64>(attrs.filesize) : -1;

    QFile localFile(localPath);
    if (!localFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        emit errorOccurred(QStringLiteral("Cannot create local file: %1").arg(localPath));
        libssh2_sftp_close(handle);
        return;
    }

    char buffer[BUFFER_SIZE];
    qint64 received = 0;

    while (true) {
        ssize_t nread = libssh2_sftp_read(handle, buffer, BUFFER_SIZE);
        if (nread < 0) {
            emit errorOccurred(QStringLiteral("Read failed: %1").arg(nread));
            break;
        }
        if (nread == 0) {
            break; // EOF
        }

        if (localFile.write(buffer, nread) != nread) {
            emit errorOccurred("Local write failed");
            break;
        }

        received += nread;
        emit downloadProgress(received, totalSize);
    }

    libssh2_sftp_close(handle);
    localFile.close();
    emit downloadFinished();
}

void SftpWorker::listDirectory(const QString &remotePath)
{
    if (!m_sftp) {
        emit errorOccurred("Not connected");
        return;
    }

    LIBSSH2_SFTP_HANDLE *handle = libssh2_sftp_opendir(
        m_sftp, remotePath.toUtf8().constData());

    if (!handle) {
        int err = libssh2_sftp_last_error(m_sftp);
        emit errorOccurred(QStringLiteral("Cannot open directory: SFTP error %1").arg(err));
        return;
    }

    QList<SftpFileInfo> files;
    char namebuf[512];
    char longbuf[512];
    LIBSSH2_SFTP_ATTRIBUTES attrs;

    while (true) {
        int rc = libssh2_sftp_readdir_ex(handle,
                                          namebuf, sizeof(namebuf),
                                          longbuf, sizeof(longbuf),
                                          &attrs);
        if (rc <= 0) {
            break;
        }

        SftpFileInfo info;
        info.name = QString::fromUtf8(namebuf, rc);

        if (attrs.flags & LIBSSH2_SFTP_ATTR_SIZE) {
            info.size = static_cast<qint64>(attrs.filesize);
        }

        if (attrs.flags & LIBSSH2_SFTP_ATTR_PERMISSIONS) {
            info.isDir = LIBSSH2_SFTP_S_ISDIR(attrs.permissions);
        }

        if (attrs.flags & LIBSSH2_SFTP_ATTR_ACMODTIME) {
            info.modifiedTime = QDateTime::fromSecsSinceEpoch(
                static_cast<qint64>(attrs.mtime));
        }

        files.append(info);
    }

    libssh2_sftp_closedir(handle);
    emit directoryListed(files);
}

// ---------------------------------------------------------------------------
// Private methods
// ---------------------------------------------------------------------------

bool SftpWorker::doConnect(const QString &host, quint16 port, const QString &user)
{
    Q_UNUSED(user)

    // Resolve host
    struct addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    QString portStr = QString::number(port);
    int rc = getaddrinfo(host.toUtf8().constData(),
                         portStr.toUtf8().constData(),
                         &hints, &res);
    if (rc != 0 || !res) {
        emit errorOccurred(QStringLiteral("Cannot resolve host: %1").arg(host));
        return false;
    }

    m_sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (m_sock == INVALID_SOCK) {
        freeaddrinfo(res);
        emit errorOccurred("Failed to create socket");
        return false;
    }

    if (::connect(m_sock, res->ai_addr, static_cast<int>(res->ai_addrlen)) != 0) {
        freeaddrinfo(res);
        CLOSE_SOCKET(m_sock);
        m_sock = INVALID_SOCK;
        emit errorOccurred(QStringLiteral("Cannot connect to %1:%2").arg(host).arg(port));
        return false;
    }

    freeaddrinfo(res);

    // Create SSH session
    m_session = libssh2_session_init();
    if (!m_session) {
        CLOSE_SOCKET(m_sock);
        m_sock = INVALID_SOCK;
        emit errorOccurred("Failed to create SSH session");
        return false;
    }

    // Perform SSH handshake
    rc = libssh2_session_handshake(m_session, static_cast<int>(m_sock));
    if (rc) {
        emit errorOccurred(QStringLiteral("SSH handshake failed: %1").arg(rc));
        cleanup();
        return false;
    }

    return true;
}

bool SftpWorker::initSftp()
{
    m_sftp = libssh2_sftp_init(m_session);
    if (!m_sftp) {
        emit errorOccurred("Failed to initialize SFTP session");
        cleanup();
        return false;
    }
    return true;
}

void SftpWorker::cleanup()
{
    if (m_sftp) {
        libssh2_sftp_shutdown(m_sftp);
        m_sftp = nullptr;
    }
    if (m_session) {
        libssh2_session_disconnect(m_session, "Client disconnecting");
        libssh2_session_free(m_session);
        m_session = nullptr;
    }
    if (m_sock != INVALID_SOCK) {
        CLOSE_SOCKET(m_sock);
        m_sock = INVALID_SOCK;
    }
}
