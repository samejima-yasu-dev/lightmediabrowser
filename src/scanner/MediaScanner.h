#pragma once

#include "domain/Video.h"

#include <QObject>
#include <QFutureWatcher>
#include <QList>
#include <QString>
#include <QStringList>

/** @brief 登録フォルダーから対応動画を非同期に探索する */
class MediaScanner : public QObject
{
    Q_OBJECT
public:
    explicit MediaScanner(QObject *parent = nullptr);
    ~MediaScanner() override;

    /**
     * @brief 1つのフォルダーを非同期スキャンする。
     * @param folder スキャンするフォルダー
     * @return スキャンを開始できた場合はtrue。実行中のスキャンがあればfalse。
     */
    bool scan(const QString &folder);

    /**
     * @brief 複数フォルダーを非同期スキャンする。
     * @param folders スキャンするフォルダー
     * @return スキャンを開始できた場合はtrue。実行中のスキャンがあればfalse。
     */
    bool scanFolders(const QStringList &folders);

    /** @brief スキャンが実行中かを返す */
    bool isScanning() const { return m_scanning; }

signals:
    /** @brief 検出した動画をまとめて通知する */
    void videosDiscovered(const QList<Video> &videos);
    /** @brief 検出数が100件増えるごとに進捗を通知する */
    void progress(int count);
    /** @brief スキャン終了時に件数、完全性、エラーを通知する */
    void finished(int count, bool complete, const QStringList &errors);
    /** @brief スキャン開始・終了時に実行状態を通知する（trueは実行中） */
    void scanStateChanged(bool scanning);

private:
    /** @brief ワーカーからUIスレッドへ返すスキャン結果 */
    struct ScanResult
    {
        QList<Video> videos;
        QStringList errors;
        bool complete = true; ///< 読み取れないフォルダーがあればfalse
    };

    QFutureWatcher<ScanResult> m_watcher;
    bool m_scanning = false;
};
