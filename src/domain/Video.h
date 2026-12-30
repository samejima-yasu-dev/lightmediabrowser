#pragma once

#include <QString>
#include <QDateTime>

/** @brief メディアファイルの識別情報、技術メタデータ、ユーザー情報 */
struct Video
{
    qint64 id = 0;
    QString filePath;
    QString fileName;
    qint64 fileSize = 0;       ///< ファイルサイズ（バイト）
    qint64 fileMtime = 0;       ///< ファイル更新時刻（Unix秒）
    qint64 durationMs = 0;      ///< 再生時間（ミリ秒）
    int width = 0;
    int height = 0;
    QString videoCodec;
    QString audioCodec;
    QString containerFormat;
    int rating = 0;
    QString note;
    bool favorite = false;
    int playCount = 0;
    QDateTime createdAt;
    QDateTime updatedAt;
};
