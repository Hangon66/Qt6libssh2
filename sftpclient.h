#ifndef SFTPCLIENT_H
#define SFTPCLIENT_H

#include <QObject>
#include <QThread>

#include "sftptypes.h"
#include "sftpworker.h"

/**
 * @brief 非阻塞 SFTP 客户端封装类。
 *
 * 基于 libssh2 实现的 SFTP 客户端，内部使用独立线程执行所有网络操作，
 * 通过信号槽机制与主线程通信，确保不阻塞 GUI。
 * 支持密码认证和密钥认证两种方式，提供文件上传、下载及目录列表功能。
 *
 * 使用示例：
 * @code
 * SftpClient *client = new SftpClient(this);
 * connect(client, &SftpClient::connected, this, [client]() {
 *     client->listDirectory("/");
 * });
 * client->connectToHost("192.168.1.100", 22, "user", "password");
 * @endcode
 */
class SftpClient : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造 SftpClient 实例。
     *
     * 创建内部工作线程并初始化 libssh2 库。工作线程在构造时立即启动。
     *
     * @param parent 父对象指针，用于 Qt 对象树管理。默认为 nullptr。
     */
    explicit SftpClient(QObject *parent = nullptr);

    /**
     * @brief 析构 SftpClient 实例。
     *
     * 断开 SFTP 连接并等待工作线程安全退出，释放所有内部资源。
     * 此操作为阻塞调用，直到线程完全终止。
     */
    ~SftpClient() override;

    /**
     * @brief 查询当前连接状态。
     *
     * @return true 表示已成功连接到 SFTP 服务器；false 表示未连接。
     */
    bool isConnected() const;

    /**
     * @brief 使用密码认证连接到 SFTP 服务器。
     *
     * 异步操作，连接成功后发射 connected() 信号，失败则发射 errorOccurred() 信号。
     *
     * @param host 服务器主机名或 IP 地址。
     * @param port SSH 服务端口号，通常为 22。
     * @param user 登录用户名。
     * @param password 登录密码。
     */
    void connectToHost(const QString &host, quint16 port,
                       const QString &user, const QString &password);

    /**
     * @brief 使用私钥认证连接到 SFTP 服务器。
     *
     * 异步操作，连接成功后发射 connected() 信号，失败则发射 errorOccurred() 信号。
     * 私钥文件格式支持 OpenSSH、PEM 等常见格式。
     *
     * @param host 服务器主机名或 IP 地址。
     * @param port SSH 服务端口号，通常为 22。
     * @param user 登录用户名。
     * @param privateKeyPath 私钥文件的本地绝对路径。
     * @param passphrase 私钥的密码短语。若私钥无密码保护则传空字符串。
     */
    void connectToHost(const QString &host, quint16 port,
                       const QString &user,
                       const QString &privateKeyPath,
                       const QString &passphrase);

    /**
     * @brief 断开与 SFTP 服务器的连接。
     *
     * 异步操作，断开完成后发射 disconnected() 信号。
     * 会依次关闭 SFTP 会话和 SSH 连接。
     */
    void disconnectFromHost();

    /**
     * @brief 上传本地文件到远程服务器。
     *
     * 异步操作，上传过程中发射 uploadProgress() 信号汇报进度，
     * 完成后发射 uploadFinished() 信号。若远程文件已存在则会被覆盖。
     *
     * @param localPath 本地文件的绝对路径。
     * @param remotePath 远程目标文件的完整路径。
     */
    void uploadFile(const QString &localPath, const QString &remotePath);

    /**
     * @brief 从远程服务器下载文件到本地。
     *
     * 异步操作，下载过程中发射 downloadProgress() 信号汇报进度，
     * 完成后发射 downloadFinished() 信号。若本地文件已存在则会被覆盖。
     *
     * @param remotePath 远程源文件的完整路径。
     * @param localPath 本地目标文件的绝对路径。
     */
    void downloadFile(const QString &remotePath, const QString &localPath);

    /**
     * @brief 列出远程目录下的文件和子目录。
     *
     * 异步操作，读取完成后发射 directoryListed() 信号，
     * 携带该目录下所有条目的信息列表（包含 "." 和 ".."）。
     *
     * @param remotePath 远程目录的完整路径，如 "/" 或 "/home/user"。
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

private slots:
    /** @brief 内部槽：工作线程连接成功时的处理。 */
    void onWorkerConnected();

    /** @brief 内部槽：工作线程断开连接时的处理。 */
    void onWorkerDisconnected();

    /** @brief 内部槽：工作线程报告错误时的处理。 */
    void onWorkerError(const QString &error);

private:
    /** @brief 工作线程，用于执行所有 libssh2 网络操作。 */
    QThread m_thread;

    /** @brief SFTP 工作对象，运行在工作线程中，封装了 libssh2 操作。 */
    SftpWorker *m_worker = nullptr;

    /** @brief 当前是否已连接到 SFTP 服务器。 */
    bool m_connected = false;
};

#endif // SFTPCLIENT_H
