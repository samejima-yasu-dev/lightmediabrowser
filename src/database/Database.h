#pragma once

#include "domain/Video.h"

#include <QList>
#include <QJsonDocument>
#include <QString>
#include <QSqlDatabase>
#include <functional>

struct MetadataResult;

/** @brief 非同期FTS5 trigram索引ビルドの結果 */
struct TrigramSearchIndexBuildResult
{
    bool success = false;
    qint64 completed = 0;
    qint64 total = 0;
    QString error;
};

/**
 * @brief タグ名とそのカテゴリを保持する構造体
 */
struct TagInfo
{
    qint64 id = 0;         ///< タグID（カテゴリ行では0）
    QString name;       ///< タグの表示名
    QString category;   ///< 大項目（カテゴリ）名
};

/** @brief タグデータのインポートで一致・不一致となった動画件数 */
struct TagDataImportSummary
{
    int matchedVideos = 0;   ///< ファイルパスが一致した動画数
    int unmatchedVideos = 0; ///< 対応する動画がなくスキップされた動画数
};

/**
 * @brief 動画一覧表示用に必要な最小限のフィールドを持つ軽量構造体（メモリ消費削減・描画高速化用）
 */
struct VideoLightItem
{
    qint64 id = 0;              ///< 主キーID
    QString filePath;           ///< ファイルパス
    QString fileName;           ///< ファイル名
    qint64 fileSize = 0;        ///< ファイルサイズ
    qint64 fileMtime = 0;       ///< 最終更新日時
    bool favorite = false;      ///< お気に入り状態
    int playCount = 0;          ///< 再生回数
};

/** @brief 一覧ページと絞り込み後の動画総件数を一度に保持する */
struct VideoLightPage
{
    int totalCount = 0;
    QList<VideoLightItem> items;
};

/**
 * @brief SQLiteデータベースとの接続、クエリ実行、マイグレーションを管理するクラス
 */
class Database
{
public:
    /** @brief 検索索引作成時の処理済み件数と総件数を通知するコールバック */
    using SearchIndexProgressCallback = std::function<void(qint64 completed, qint64 total)>;

    Database();
    ~Database();

    /**
     * @brief データベース接続を開き、必要に応じて自動マイグレーションを実行する
     * @param error エラーメッセージ格納用ポインタ
     * @param created 成功時に新規データベースを作成したかを格納するポインタ
     * @param indexProgress 後方互換用。通常の起動では同期バックフィルを実行しない
     * @return 成功した場合はtrue、失敗した場合はfalse
     */
    bool open(QString *error = nullptr, bool *created = nullptr,
              const SearchIndexProgressCallback &indexProgress = {});

    /**
     * @brief SQLite接続とは別のワーカー接続を使い、FTS5 trigram索引をバックグラウンドで作成する
     */
    static TrigramSearchIndexBuildResult buildTrigramSearchIndex(
        const SearchIndexProgressCallback &progress = {});

    /**
     * @brief ワーカービルド完了後、現在の接続でFTS5索引を検索に使用可能にする
     */
    bool activateTrigramSearchIndex();

    /**
     * @brief キーワードやタグに一致する動画の詳細情報リストを検索する
     * @param query 検索キーワード（ファイル名、メモ等）
     * @param tagId 絞り込み対象のタグID（0はタグ指定なし）
     * @return 条件に一致するVideoオブジェクトのリスト
     */
    QList<Video> searchVideos(const QString &query = {}, qint64 tagId = 0) const;

    /**
     * @brief 一覧表示用の軽量な動画データリストを検索する（高速・低メモリ）
     * @param result 検索結果の格納先（成功時に空の場合は一致する動画なし）
     * @param query 検索キーワード
     * @param tagId 絞り込み対象のタグID（0はタグ指定なし）
     * @param favoritesOnly お気に入り動画だけに絞るか
     * @param minPlayCount 最小再生回数（0は絞り込みなし）
     * @param duplicatesOnly 重複候補だけに絞るか
     * @param sortKey 一覧の並び順（newest/name/size/plays）
     * @param limit 取得件数（負数は上限なし）
     * @param offset 取得開始位置（負数は0として扱う）
     * @param error 失敗時のエラーメッセージ格納先
     * @return クエリが成功した場合はtrue
     */
    bool searchVideosLight(QList<VideoLightItem> *result, const QString &query = {},
                           qint64 tagId = 0, bool favoritesOnly = false, int minPlayCount = 0,
                           bool duplicatesOnly = false, const QString &sortKey = {},
                           int limit = -1, int offset = 0, QString *error = nullptr) const;
    /**
     * @brief 件数と先頭または指定位置の一覧ページを同じSQLクエリで取得する。
     */
    bool queryVideoLightPage(VideoLightPage *page, const QString &query = {},
                             qint64 tagId = 0, bool favoritesOnly = false, int minPlayCount = 0,
                             bool duplicatesOnly = false, const QString &sortKey = {},
                             int limit = -1, int offset = 0, QString *error = nullptr) const;
    /**
     * @brief 一覧表示用の動画件数を取得する
     * @param count 件数の格納先（成功時に0の場合は一致する動画なし）
     * @param query 検索キーワード
     * @param tagId 絞り込み対象のタグID（0はタグ指定なし）
     * @param favoritesOnly お気に入り動画だけに絞るか
     * @param minPlayCount 最小再生回数（0は絞り込みなし）
     * @param duplicatesOnly 重複候補だけに絞るか
     * @param error 失敗時のエラーメッセージ格納先
     * @return クエリが成功した場合はtrue
     */
    bool countVideosLight(int *count, const QString &query = {}, qint64 tagId = 0,
                          bool favoritesOnly = false, int minPlayCount = 0,
                          bool duplicatesOnly = false, QString *error = nullptr) const;

    /**
     * @brief 指定したIDの動画詳細情報を取得する
     * @param id 動画の主キーID
     * @return Videoオブジェクト（見つからない場合は空）
     */
    Video findById(qint64 id) const;

    /**
     * @brief 指定した動画に関連付けられたすべてのタグ名を取得する
     * @param videoId 動画の主キーID
     * @return タグ名のリスト
     */
    QList<QString> tagsForVideo(qint64 videoId) const;

    /**
     * @brief 動画に割り当てられたタグIDを取得する
     * @param videoId 動画の主キーID
     * @return タグIDのリスト
     */
    QList<qint64> tagIdsForVideo(qint64 videoId) const;

    /**
     * @brief 登録されているすべてのタグ名を取得する
     * @return タグ名のリスト
     */
    QList<QString> tags() const;

    /**
     * @brief カテゴリ情報付きのタグ一覧を取得する
     * @return TagInfoオブジェクトのリスト
     */
    QList<TagInfo> tagsWithCategories() const;

    /**
     * @brief カテゴリ、タグ割り当て、メモをエクスポート用JSONに変換する
     * @param document JSONドキュメントの格納先
     * @param error 失敗時のエラーメッセージ格納先
     * @return 成否
     */
    bool exportTagData(QJsonDocument *document, QString *error = nullptr) const;

    /**
     * @brief インポート内容を検証し、完全一致する動画パスの件数を調べる
     * @param document インポートするJSON
     * @param summary 一致・不一致件数の格納先
     * @param error 失敗時のエラーメッセージ格納先
     * @return 成否
     */
    bool inspectTagDataImport(const QJsonDocument &document, TagDataImportSummary *summary,
                              QString *error = nullptr) const;

    /**
     * @brief タグ定義を追加し、一致する動画のメモとタグ割り当てを置き換える
     * @param document インポートするJSON
     * @param summary 更新・スキップ件数の格納先
     * @param error 失敗時のエラーメッセージ格納先
     * @return 成否
     */
    bool importTagData(const QJsonDocument &document, TagDataImportSummary *summary,
                       QString *error = nullptr);

    /**
     * @brief 新しい大項目（カテゴリ）を追加する
     * @param categoryName カテゴリ名
     * @param error エラーメッセージ格納用ポインタ
     * @return 成否
     */
    bool addCategory(const QString &categoryName, QString *error = nullptr);

    /**
     * @brief 大項目（カテゴリ）を削除する（紐づく小項目もカスケード削除）
     * @param categoryName カテゴリ名
     * @param error エラーメッセージ格納用ポインタ
     * @return 成否
     */
    bool deleteCategory(const QString &categoryName, QString *error = nullptr);

    /**
     * @brief 指定した大項目に新しい小項目（タグ）を追加する
     * @param categoryName カテゴリ名
     * @param tagName タグ名
     * @param error エラーメッセージ格納用ポインタ
     * @return 成否
     */
    bool addTag(const QString &categoryName, const QString &tagName, QString *error = nullptr);

    /**
     * @brief 小項目（タグ）を削除する
     * @param tagId タグID
     * @param error エラーメッセージ格納用ポインタ
     * @return 成否
     */
    bool deleteTag(qint64 tagId, QString *error = nullptr);

    /**
     * @brief 動画にタグを割り当てる（既存の割り当てを上書きまたは再設定）
     * @param videoId 動画ID
     * @param tagIds 割り当てるタグIDのリスト
     * @param error エラーメッセージ格納用ポインタ
     * @return 成否
     */
    bool setVideoTags(qint64 videoId, const QList<qint64> &tagIds, QString *error = nullptr);

    /**
     * @brief 動画情報をデータベースに挿入または更新（Upsert）する
     * @param video 登録する動画データ
     * @param error エラーメッセージ格納用ポインタ
     * @return 成否
     */
    bool upsertVideo(const Video &video, QString *error = nullptr);

    /**
     * @brief 複数動画を1トランザクションで登録または更新する
     * @param videos 登録する動画情報
     * @param error 失敗時のエラーメッセージ格納先
     * @return 成否
     */
    bool upsertVideos(const QList<Video> &videos, QString *error = nullptr);

    /**
     * @brief スキャンで既存情報を上書きせず、動画メタデータのみを保存する
     * @param video 保存するメタデータ
     * @param error 失敗時のエラーメッセージ格納先
     * @return 成否
     */
    bool updateVideoMetadata(const Video &video, QString *error = nullptr);

    /**
     * @brief 動画のメモを保存し、利用可能な検索索引もトリガーで更新する
     * @param videoId 動画の主キーID
     * @param note 保存するメモ
     * @param error 失敗時のエラーメッセージ格納先
     * @return 成否
     */
    bool updateVideoNote(qint64 videoId, const QString &note, QString *error = nullptr);

    /**
     * @brief 指定したファイルパスの動画情報を削除する
     * @param filePath 動画のファイルパス
     * @param error エラーメッセージ格納用ポインタ
     * @return 成否
     */
    bool deleteVideo(const QString &filePath, QString *error = nullptr);

    /**
     * @brief 動画のお気に入り状態を更新する
     * @param videoId 動画ID
     * @param favorite お気に入りフラグ
     * @param error エラーメッセージ格納用ポインタ
     * @return 成否
     */
    bool setFavorite(qint64 videoId, bool favorite, QString *error = nullptr);

    /**
     * @brief 動画の再生回数を1インクリメントする
     * @param videoId 動画ID
     * @param error エラーメッセージ格納用ポインタ
     * @return 成否
     */
    bool incrementPlayCount(qint64 videoId, QString *error = nullptr);

private:
    /**
     * @brief データベースのスキーママイグレーションスクリプトを実行する
     * @param error エラーメッセージ格納用ポインタ
     * @return 成否
     */
    bool migrate(QString *error);

    /**
     * @brief trigram索引と更新・削除用トリガーを用意し、既存動画を索引化する
     * @param progress バックフィルの進捗通知先
     * @param error 失敗時のエラーメッセージ格納先
     * @return FTS5索引を利用可能にできた場合はtrue
     */
    bool ensureTrigramSearchIndex(const SearchIndexProgressCallback &progress, QString *error);

    /**
     * @brief 指定時刻に更新された動画のうち、検索索引と不一致の行を再索引化する
     * @param updateTimestamp 対象動画の更新時刻
     * @param error 失敗時のエラーメッセージ格納先
     * @return 成否
     */
    bool refreshTrigramSearchIndex(qint64 updateTimestamp, QString *error);

    QSqlDatabase m_database; ///< QtのSQLデータベース接続インスタンス
    bool m_trigramSearchIndexAvailable = false;
};
