#pragma once

#include "database/Database.h"
#include "media/ThumbnailService.h"
#include "scanner/MediaScanner.h"

#include <QMainWindow>
#include <QHash>
#include <QList>
#include <QSet>
#include <QStringList>
#include "ui/LibraryFilterState.h"

class QLineEdit;
class QAction;
class QListWidget;
class QTreeWidget;
class QLabel;
class QListWidgetItem;
class QTreeWidgetItem;
class QComboBox;
class QPoint;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTimer;
class TagManager;
template<class T> class QFutureWatcher;

/** @brief ライブラリ操作、動画一覧、詳細表示を統合するメインウィンドウ */
class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    /** @brief DBと各UI要素を初期化してメインウィンドウを構築する */
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    /** フォルダーを選択・登録し、スキャンを開始する。 */
    void addFolder();
    /** 確認後、他の登録フォルダーに含まれない動画レコードを削除する。 */
    void removeFolder();
    /** 登録済みの全フォルダーをスキャンする。 */
    void scanFolder();
    /** ライブラリ内の動画すべてについてサムネイル生成を開始する。 */
    void generateAllThumbnails();
    /** タグ定義、割り当て、メモをJSONへエクスポートする。 */
    void exportTagData();
    /** JSONを検証・確認した後、タグデータをインポートする。 */
    void importTagData();
    /** 現在の検索・絞り込み条件で動画一覧を再読み込みする。 */
    void refreshVideos();
    /** スキャン結果から登録フォルダー配下の動画だけをDBへ登録する。 */
    void registerScannedVideos(const QList<Video> &videos);
    /** 選択中の動画情報とプレビューを詳細欄へ表示する。 */
    void showDetails(QListWidgetItem *item);
    /** 選択中の動画を外部プレーヤーで再生する。 */
    void playVideo(QListWidgetItem *item);
    /** 選択中動画のお気に入り状態を切り替える。 */
    void toggleFavorite();
    /** 動画一覧のコンテキストメニューを表示する。 */
    void showVideoContextMenu(const QPoint &position);
    /** タグ一覧のコンテキストメニューを表示する。 */
    void showTagContextMenu(const QPoint &position);
    /** 選択中動画のタグ割り当てダイアログを開く。 */
    void assignTagsToVideo();
    /** 選択中動画のメモを編集してDBへ保存する。 */
    void editVideoNote();
    /** タグ選択を一覧の絞り込み条件へ反映する。 */
    void selectTag(QTreeWidgetItem *item, int column);
    /** 完全なスキャン結果に限って欠落動画を整理し、一覧を更新する。 */
    void showScanResult(int count, bool complete, const QStringList &errors);

private:
    /** ウィジェットを生成し、操作や状態変更のシグナルを接続する。 */
    void buildUi();
    /** DBのカテゴリ・タグをタグツリーへ反映する。 */
    void refreshTags();
    /**
     * @brief 現在の条件を使って件数と先頭ページを取得する。
     * @param error 失敗時のエラーメッセージ格納先
     * @return 現在の一覧を問題なく再構築できた場合はtrue
     */
    bool refreshVideoList(QString *error);
    /** 保存済みフォルダーを読み込み、未設定時は既定の動画フォルダーを登録する。 */
    void loadFolders();
    /** 現在のフォルダー一覧を設定へ保存する。 */
    void saveFolders() const;
    /**
     * @brief 次ページを取得し、既存ファイルを一覧へ追加する。
     * @param error DB検索が失敗した場合のエラーメッセージ格納先
     * @return ページ取得に成功した場合はtrue
     */
    bool loadMoreVideos(QString *error);
    /** 取得済みの一覧ページをウィジェットへ追加する。 */
    void appendVideoPage(const QList<VideoLightItem> &page);
    /** 表示領域に入っている一覧項目のサムネイル生成を依頼する。 */
    void generateVisibleThumbnails();
    /**
     * @brief 確認時の対象一覧を再検証してから、不要な動画レコードとサムネイルを削除する。
     * @param folder 登録解除するフォルダー
     * @param remainingFolders 登録解除後も有効なフォルダー
     * @param expectedVideoPaths 確認ダイアログ表示時の削除対象パス
     * @param error 失敗時のエラーメッセージ格納先
     * @return 対象動画のDBレコードをすべて削除できた場合はtrue
     */
    bool removeVideosFromFolder(const QString &folder, const QStringList &remainingFolders,
                                const QStringList &expectedVideoPaths, QString *error);

    /**
     * @brief 利用可能な登録フォルダー内で見つからない動画レコードを整理する。
     * @param error 失敗時のエラーメッセージ格納先
     * @return DBが利用可能で動画一覧を取得できた場合はtrue
     */
    bool removeMissingVideosFromAvailableFolders(QString *error);
    /** UIコントロールの値から現在のライブラリ絞り込み条件を作る。 */
    LibraryFilterState currentLibraryFilterState() const;
    /** FTS5 trigram索引を起動後にバックグラウンドで作成する。 */
    void startAsyncTrigramSearchIndex();

    Database m_database;
    ThumbnailService m_thumbnailService;
    MediaScanner m_scanner;
    QLineEdit *m_search = nullptr;
    QAction *m_addFolderAction = nullptr;
    QAction *m_removeFolderAction = nullptr;
    QAction *m_scanAction = nullptr;
    QAction *m_generateAllThumbnailsAction = nullptr;
    QLabel *m_bulkThumbnailStatus = nullptr;
    QComboBox *m_folderSelector = nullptr;
    QComboBox *m_libraryFilter = nullptr;
    QComboBox *m_duplicateFilter = nullptr;
    QComboBox *m_sortSelector = nullptr;
    QSpinBox *m_minPlayCount = nullptr;
    QTimer *m_refreshTimer = nullptr;
    QTimer *m_thumbnailDispatchTimer = nullptr;
    QFutureWatcher<TrigramSearchIndexBuildResult> *m_trigramIndexBuildWatcher = nullptr;
    QProgressBar *m_bulkThumbnailProgress = nullptr;
    QPushButton *m_cancelBulkThumbnailButton = nullptr;
    bool m_bulkThumbnailRunning = false;
    QTreeWidget *m_tagTree = nullptr;
    TagManager *m_tagManager = nullptr;
    QListWidget *m_videoList = nullptr;
    QLabel *m_details = nullptr;
    QPushButton *m_editVideoNoteButton = nullptr;
    QList<QLabel *> m_detailSampleLabels;
    QString m_currentFolder;
    QString m_selectedVideoPath;
    qint64 m_selectedTagId = 0;
    QStringList m_folders;
    QHash<QString, QString> m_thumbnailPaths;
    QHash<QString, QListWidgetItem *> m_videoItemsByPath;
    int m_loadedVideoCount = 0;
    int m_nextVideoOffset = 0;
    int m_totalVideoCount = 0;
    QSet<qint64> m_metadataProbeIds;
    bool m_pageLoadScheduled = false;
    quint64 m_listingGeneration = 0; ///< 古い遅延ページ取得を無効化する世代番号
    const int m_pageSize = 100;
    bool m_databaseReady = false;
    LibraryFilterState m_filterState;
};
