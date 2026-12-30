#pragma once

#include <QString>

/**
 * @brief Qtの診断メッセージをファイルへ記録するハンドラーを登録する。
 * @param logPath 作成したログファイルパスの格納先
 * @param error 失敗時のエラーメッセージ格納先
 * @return ログファイルを準備し、ハンドラーを登録できた場合はtrue
 */
bool installDiagnosticLogger(QString *logPath = nullptr, QString *error = nullptr);

/** @brief 現在の診断ログファイルのパスを返す（未初期化時は空文字列） */
QString diagnosticLogPath();
