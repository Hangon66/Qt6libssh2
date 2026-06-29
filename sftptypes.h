#ifndef SFTPTYPES_H
#define SFTPTYPES_H

#include <QDateTime>
#include <QList>
#include <QString>

/**
 * @brief SFTP 文件信息结构体。
 *
 * 用于描述远程 SFTP 服务器上的文件或目录的元数据信息，
 * 包含名称、大小、类型及修改时间等属性。
 */
struct SftpFileInfo {
    /** @brief 文件或目录名称。 */
    QString name;

    /** @brief 文件大小，单位：字节。对于目录该值可能为 0。 */
    qint64 size = 0;

    /** @brief 是否为目录。true 表示目录，false 表示普通文件。 */
    bool isDir = false;

    /** @brief 最后修改时间。若服务器未提供则无效。 */
    QDateTime modifiedTime;
};

Q_DECLARE_METATYPE(SftpFileInfo)
Q_DECLARE_METATYPE(QList<SftpFileInfo>)

#endif // SFTPTYPES_H
