#include "testwidget.h"
#include "sftpclient.h"

#include <QApplication>
#include <QDebug>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // --- SFTP Test: Local server ---
    // Host: 127.0.0.1:2022
    // User: demo / password
    SftpClient *sftp = new SftpClient();

    QObject::connect(sftp, &SftpClient::connected, sftp, [sftp]() {
        qDebug() << "[SFTP] Connected!";
        // List root directory
        sftp->listDirectory("/");
    });

    QObject::connect(sftp, &SftpClient::directoryListed, sftp,
        [sftp](const QList<SftpFileInfo> &files) {
            qDebug() << "[SFTP] Directory listing:";
            for (const auto &f : files) {
                qDebug() << "  " << (f.isDir ? "[DIR ]" : "[FILE]")
                         << f.name << "-" << f.size << "bytes";
            }
            // Download test.txt
            sftp->downloadFile("/test.txt", "test_downloaded.txt");
        });

    QObject::connect(sftp, &SftpClient::downloadProgress, sftp,
        [](qint64 received, qint64 total) {
            qDebug() << "[SFTP] Download progress:" << received << "/" << total;
        });

    QObject::connect(sftp, &SftpClient::downloadFinished, sftp, [sftp]() {
        qDebug() << "[SFTP] Download finished!";
        sftp->disconnectFromHost();
    });

    QObject::connect(sftp, &SftpClient::disconnected, sftp, [sftp]() {
        qDebug() << "[SFTP] Disconnected.";
        sftp->deleteLater();
    });

    QObject::connect(sftp, &SftpClient::errorOccurred, sftp,
        [](const QString &error) {
            qWarning() << "[SFTP] Error:" << error;
        });

    // Connect with password authentication
    sftp->connectToHost("127.0.0.1", 2022, "test", "test");

    TestWidget w;
    w.show();
    return a.exec();
}
