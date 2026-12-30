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

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void addFolder();
    void removeFolder();
    void scanFolder();
    void generateAllThumbnails();
    void exportTagData();
    void importTagData();
    void refreshVideos();
    void registerScannedVideos(const QList<Video> &videos);
    void showDetails(QListWidgetItem *item);
    void playVideo(QListWidgetItem *item);
    void toggleFavorite();
    void showVideoContextMenu(const QPoint &position);
    void showTagContextMenu(const QPoint &position);
    void assignTagsToVideo();
    void editVideoNote();
    void selectTag(QTreeWidgetItem *item, int column);
    void showScanResult(int count, bool complete, const QStringList &errors);

private:
    void buildUi();
    void refreshTags();
    bool refreshVideoList(QString *error);
    void loadFolders();
    void saveFolders() const;
    bool loadMoreVideos(QString *error);
    void generateVisibleThumbnails();
    bool removeVideosFromFolder(const QString &folder, const QStringList &remainingFolders,
                                const QStringList &expectedVideoPaths, QString *error);
    bool removeMissingVideosFromAvailableFolders(QString *error);
    LibraryFilterState currentLibraryFilterState() const;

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
    QTimer *m_thumbnailDispatchTimer = nullptr;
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
    quint64 m_listingGeneration = 0;
    const int m_pageSize = 100;
    bool m_databaseReady = false;
    LibraryFilterState m_filterState;
};
