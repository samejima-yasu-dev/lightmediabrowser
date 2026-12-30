#pragma once

#include "domain/Video.h"

#include <QString>

/** @brief ffprobeの結果または実行・解析時のエラーを保持する */
struct VideoMetadataProbeResult
{
    Video video;
    QString error;
};

/**
 * @brief ffprobeで動画の時間・形式・ストリーム情報を読み取る（起動1秒、実行5秒でタイムアウト）。
 * @param video ファイルパスを含む動画情報
 * @return 取得したメタデータを反映した動画と、失敗時のエラー
 */
VideoMetadataProbeResult probeVideoMetadata(const Video &video);
