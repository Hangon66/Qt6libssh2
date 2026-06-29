#ifndef SFTPWORKER_H
#define SFTPWORKER_H

#include <QObject>
#include <QString>

#include "sftptypes.h"

#ifdef Q_OS_WIN
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
typedef SOCKET socket_t;
#define INVALID_SOCK INVALID_SOCKET
#define CLOSE_SOCKET closesocket
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
typedef int socket_t;
#define INVALID_SOCK -1
#define CLOSE_SOCKET ::close
#endif

// Forward declarations for libssh2 types
struct _LIBSSH2_SESSION;
struct _LIBSSH2_SFTP;

/**
 * @brief SFTP 工作对象，在独立线程中执行所有 libssh2 操作。
 *
 * 封装了 libssh2 的 SSH 连接、SFTP 会话管理以及文件上传、下载、目录列表等操作。
 * 该类不应在主线程中直接使用，而应通过 SftpClient 进行调度。
 * 所有槽函数均在工作线程中执行，信号通过跨线程队列传递到主线程。
 */
class SftpWorker : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造 SftpWorker 实例。
     *
     * 初始化 Winsock（Windows 平台）和 libssh2 库。
     *
     * @param parent 父对象指针。默认为 nullptr。
     */
    explicit SftpWorker(QObject *parent = nullptr);

    /**
     * @brief 析构 SftpWorker 实例。
     *
     * 清理所有 libssh2 资源、关闭连接，并反初始化 Winsock（Windows 平台）。
     */
    ~SftpWorker() override;

public slots:
    /**
     * @brief 使用密码认证连接到 SFTP 服务器。
     *
     * @param host 服务器主机名或 IP 地址。
     * @param port SSH 服务端口号。
     * @param user 登录用户名。
     * @param password 登录密码。
     */
    void connectToHost(const QString &host, quint16 port,
                       const QString &user, const QString &password);

    /**
     * @brief 使用私钥认证连接到 SFTP 服务器。
     *
     * @param host 服务器主机名或 IP 地址。
     * @param port SSH 服务端口号。
     * @param user 登录用户名。
     * @param privateKeyPath 私钥文件的本地绝对路径。
     * @param passphrase 私钥的密码短语，若无密码则传空字符串。
     */
    void connectToHostKey(const QString &host, quint16 port,
                          const QString &user,
                          const QString &privateKeyPath,
                          const QString &passphrase);

    /** @brief 断开与 SFTP 服务器的连接并释放资源。 */
    void disconnect();

    /**
     * @brief 上传本地文件到远程服务器。
     *
     * @param localPath 本地文件的绝对路径。
     * @param remotePath 远程目标文件的完整路径。
     */
    void uploadFile(const QString &localPath, const QString &remotePath);

    /**
     * @brief 从远程服务器下载文件到本地。
     *
     * @param remotePath 远程源文件的完整路径。
     * @param localPath 本地目标文件的绝对路径。
     */
    void downloadFile(const QString &remotePath, const QString &localPath);

    /**
     * @brief 列出远程目录下的文件和子目录。
     *
     * @param remotePath 远程目录的完整路径。
     */
    void listDirectory(const QString &remotePath);

signals:
    /** @brief SSH 连接及 SFTP 会话建立成功时发射。 */
    void connected();

    /** @brief 与服务器的连接已断开时发射。 */
    void disconnected();

    /**
     * @brief 操作过程中发生错误时发射。
     * @param error 错误描述信息。
     */
    void errorOccurred(const QString &error);

    /**
     * @brief 文件上传进度更新。
     * @param sent 已发送的字节数。
     * @param total 文件总字节数。
     */
    void uploadProgress(qint64 sent, qint64 total);

    /** @brief 文件上传完成时发射。 */
    void uploadFinished();

    /**
     * @brief 文件下载进度更新。
     * @param received 已接收的字节数。
     * @param total 文件总字节数，若服务器未提供则为 -1。
     */
    void downloadProgress(qint64 received, qint64 total);

    /** @brief 文件下载完成时发射。 */
    void downloadFinished();

    /**
     * @brief 目录列表读取完成时发射。
     * @param files 目录中所有文件和子目录的信息列表。
     */
    void directoryListed(const QList<SftpFileInfo> &files);

private:
    /**
     * @brief 建立 TCP 连接并完成 SSH 握手。
     *
     * @param host 服务器主机名或 IP 地址。
     * @param port SSH 服务端口号。
     * @param user 登录用户名（当前未使用，保留扩展）。
     * @return true 表示连接和握手成功；false 表示失败并已发射错误信号。
     */
    bool doConnect(const QString &host, quint16 port, const QString &user);

    /**
     * @brief 初始化 SFTP 子系统。
     *
     * @return true 表示 SFTP 会话初始化成功；false 表示失败并已发射错误信号。
     */
    bool initSftp();

    /** @brief 清理所有 libssh2 资源：SFTP 会话、SSH 会话和 socket。 */
    void cleanup();

    /** @brief libssh2 SSH 会话指针。 */
    _LIBSSH2_SESSION *m_session;

    /** @brief libssh2 SFTP 会话指针。 */
    _LIBSSH2_SFTP *m_sftp;

    /** @brief TCP 套接字句柄。 */
    socket_t m_sock;
};

#endif // SFTPWORKER_H
