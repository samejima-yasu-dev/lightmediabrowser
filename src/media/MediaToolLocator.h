#pragma once

#include <QString>

/** @brief ffmpegとffprobeの検出状態および解決済みパス */
struct MediaToolAvailability
{
    bool ffmpegAvailable = false;
    bool ffprobeAvailable = false;
    QString ffmpegPath;
    QString ffprobePath;
};

/**
 * @brief PATHからffmpegとffprobeを検索し、実行ファイルのパスと利用可否を返す。
 * @return 検出したツールのパスと利用可否。
 */
MediaToolAvailability locateMediaTools();

/**
 * @brief 不足しているメディアツールに応じたOS別の案内を生成する。
 * @param availability ツールの検出結果。
 * @return 不足ツールとインストール方法。両方利用可能な場合は空文字列。
 */
QString missingMediaToolsMessage(const MediaToolAvailability &availability);
