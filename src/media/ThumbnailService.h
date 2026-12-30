#pragma once

#include <QObject>
#include <atomic>
#include <QMutex>
#include <QQueue>
#include <QSet>
#include <QThreadPool>
#include <QWaitCondition>
#include <QList>
#include <QString>
#include <QStringList>

/** @brief 動画サムネイルとシーンプレビューを非同期生成・キャッシュする */
class ThumbnailService : public QObject
{
    Q_OBJECT
public:
    explicit ThumbnailService(QObject *parent = nullptr);
    ~ThumbnailService() override;

    /**
     * @brief 動画パスに対応する標準サムネイルのキャッシュ先を返す。
     * @param videoPath 動画ファイルのパス
     * @return キャッシュファイルのパス
     */
    static QString cachedPath(const QString &videoPath);

    /**
     * @brief 動画の5%から95%の範囲に分散したシーンプレビュー時刻を返す。
     * @param durationMs 動画の再生時間（ミリ秒）
     * @return サンプル位置（ミリ秒）。再生時間が無効なら空
     */
    static QList<qint64> sampleTimestamps(qint64 durationMs);

    /**
     * @brief 指定インデックスのプレビューキャッシュ先を返す。
     * @param videoPath 動画ファイルのパス
     * @param sampleIndex サンプル時刻のインデックス
     * @return キャッシュファイルのパス。インデックス範囲外なら空文字列
     */
    static QString sampledCachedPath(const QString &videoPath, int sampleIndex);

    /**
     * @brief 通常サムネイル生成の同時実行数制限を切り替える。
     * @param enabled trueならCPU負荷を抑える上限を設定する
     */
    void setThreadLimitEnabled(bool enabled);

    /**
     * @brief 複数動画のサムネイルをバックグラウンドで生成する。
     * @param videoPaths 生成対象の動画パス
     * @return 新しい一括生成を開始できた場合はtrue。実行中ならfalse
     */
    bool generateAll(const QStringList &videoPaths);

    /** @brief 実行中の一括生成を取り消し、待機中の対象を破棄する */
    void cancelGenerateAll();

    /**
     * @brief 通常一覧用のサムネイルを非同期で生成する。
     * @param videoPath 動画ファイルのパス
     */
    void generate(const QString &videoPath);

    /**
     * @brief 動画から複数のシーンプレビューを非同期で生成する。
     * @param videoPath 動画ファイルのパス
     * @param durationMs 動画の再生時間（ミリ秒）
     */
    void generateSamples(const QString &videoPath, qint64 durationMs);

signals:
    /** @brief 通常サムネイルの生成完了を通知する */
    void generated(const QString &videoPath, const QString &thumbnailPath);
    /** @brief 通常サムネイルの生成失敗を通知する */
    void failed(const QString &videoPath, const QString &message);
    /** @brief 一括生成の進捗と各結果件数を通知する */
    void bulkProgress(int completed, int total, int generated, int skipped, int failed);
    /** @brief 一括生成の終了とキャンセル状態を通知する */
    void bulkFinished(int total, int generated, int skipped, int failed, bool canceled);
    /** @brief シーンプレビューの生成完了を通知する */
    void sampleGenerated(const QString &videoPath, int sampleIndex, const QString &thumbnailPath);
    /** @brief シーンプレビューの生成失敗を通知する */
    void sampleFailed(const QString &videoPath, int sampleIndex, const QString &message);

private:
    void runBulkWorker();

    QThreadPool m_pool;
    QThreadPool m_bulkPool;
    QMutex m_mutex;
    QWaitCondition m_generationChanged;
    QSet<QString> m_generating;
    QQueue<QString> m_bulkQueue;
    bool m_bulkRunning = false;
    std::atomic_bool m_bulkCancelRequested = false;
    int m_bulkWorkersRemaining = 0;
    int m_bulkTotal = 0;
    int m_bulkCompleted = 0;
    int m_bulkGenerated = 0;
    int m_bulkSkipped = 0;
    int m_bulkFailed = 0;
};
