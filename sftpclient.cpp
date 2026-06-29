#include "sftpclient.h"
#include "sftpworker.h"

#include <QDebug>

// ---------------------------------------------------------------------------
// SftpClient implementation
// ---------------------------------------------------------------------------

SftpClient::SftpClient(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<SftpFileInfo>();
    qRegisterMetaType<QList<SftpFileInfo>>();

    m_worker = new SftpWorker();
    m_worker->moveToThread(&m_thread);

    // Connect worker signals to this object's signals (cross-thread queued)
    connect(m_worker, &SftpWorker::connected,
            this, &SftpClient::onWorkerConnected);
    connect(m_worker, &SftpWorker::disconnected,
            this, &SftpClient::onWorkerDisconnected);
    connect(m_worker, &SftpWorker::errorOccurred,
            this, &SftpClient::onWorkerError);

    connect(m_worker, &SftpWorker::uploadProgress,
            this, &SftpClient::uploadProgress);
    connect(m_worker, &SftpWorker::uploadFinished,
            this, &SftpClient::uploadFinished);

    connect(m_worker, &SftpWorker::downloadProgress,
            this, &SftpClient::downloadProgress);
    connect(m_worker, &SftpWorker::downloadFinished,
            this, &SftpClient::downloadFinished);

    connect(m_worker, &SftpWorker::directoryListed,
            this, &SftpClient::directoryListed);

    // Clean up worker when thread finishes
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);

    m_thread.start();
}

SftpClient::~SftpClient()
{
    QMetaObject::invokeMethod(m_worker, "disconnect", Qt::BlockingQueuedConnection);
    m_thread.quit();
    m_thread.wait();
}

bool SftpClient::isConnected() const
{
    return m_connected;
}

void SftpClient::connectToHost(const QString &host, quint16 port,
                               const QString &user, const QString &password)
{
    QMetaObject::invokeMethod(m_worker, "connectToHost", Qt::QueuedConnection,
                              Q_ARG(QString, host),
                              Q_ARG(quint16, port),
                              Q_ARG(QString, user),
                              Q_ARG(QString, password));
}

void SftpClient::connectToHost(const QString &host, quint16 port,
                               const QString &user,
                               const QString &privateKeyPath,
                               const QString &passphrase)
{
    QMetaObject::invokeMethod(m_worker, "connectToHostKey", Qt::QueuedConnection,
                              Q_ARG(QString, host),
                              Q_ARG(quint16, port),
                              Q_ARG(QString, user),
                              Q_ARG(QString, privateKeyPath),
                              Q_ARG(QString, passphrase));
}

void SftpClient::disconnectFromHost()
{
    QMetaObject::invokeMethod(m_worker, "disconnect", Qt::QueuedConnection);
}

void SftpClient::uploadFile(const QString &localPath, const QString &remotePath)
{
    QMetaObject::invokeMethod(m_worker, "uploadFile", Qt::QueuedConnection,
                              Q_ARG(QString, localPath),
                              Q_ARG(QString, remotePath));
}

void SftpClient::downloadFile(const QString &remotePath, const QString &localPath)
{
    QMetaObject::invokeMethod(m_worker, "downloadFile", Qt::QueuedConnection,
                              Q_ARG(QString, remotePath),
                              Q_ARG(QString, localPath));
}

void SftpClient::listDirectory(const QString &remotePath)
{
    QMetaObject::invokeMethod(m_worker, "listDirectory", Qt::QueuedConnection,
                              Q_ARG(QString, remotePath));
}

void SftpClient::onWorkerConnected()
{
    m_connected = true;
    emit connected();
}

void SftpClient::onWorkerDisconnected()
{
    m_connected = false;
    emit disconnected();
}

void SftpClient::onWorkerError(const QString &error)
{
    qWarning() << "[SftpClient] Error:" << error;
    emit errorOccurred(error);
}
