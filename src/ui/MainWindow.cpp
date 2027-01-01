#include "ui/MainWindow.h"
#include "ui/VisibleThumbnailRows.h"
#include "ui/VideoListLayout.h"
#include "ui/TagManager.h"
#include "media/VideoMetadataProbe.h"
#include "media/MediaToolLocator.h"

#include <QAction>
#include <QComboBox>
#include <QDir>
#include <QDebug>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QFormLayout>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QIcon>
#include <QInputDialog>
#include <QMap>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QDesktopServices>
#include <QScrollBar>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QScrollArea>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QPixmap>
#include <QProgressBar>
#include <QProgressDialog>
#include <QPushButton>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <limits>

namespace
{
/** Documentsフォルダーを優先し、利用できない場合はホーム直下の既定JSONパスを返す。 */
QString defaultTagDataFilePath()
{
    QString directory = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (directory.isEmpty()) directory = QDir::homePath();
    return QDir(directory).filePath(QStringLiteral("LightMediaBrowser-tag-data.json"));
}

/**
 * @brief シンボリックリンクを考慮して、ファイルがフォルダー配下にあるか判定する。
 * canonical pathが得られない場合は絶対パスを使う。
 */
bool isPathWithinFolder(const QString &filePath, const QString &folderPath)
{
    const QFileInfo fileInfo(filePath);
    const QFileInfo folderInfo(folderPath);
    const QString canonicalFilePath = fileInfo.canonicalFilePath();
    const QString canonicalFolderPath = folderInfo.canonicalFilePath();
    const QString absoluteFilePath = QDir::cleanPath(
        canonicalFilePath.isEmpty() ? fileInfo.absoluteFilePath() : canonicalFilePath);
    const QString absoluteFolderPath = QDir::cleanPath(
        canonicalFolderPath.isEmpty() ? folderInfo.absoluteFilePath() : canonicalFolderPath);
    const QString relativePath = QDir::fromNativeSeparators(
        QDir(absoluteFolderPath).relativeFilePath(absoluteFilePath));
    return relativePath != QStringLiteral("..")
        && !relativePath.startsWith(QStringLiteral("../"))
        && !QDir::isAbsolutePath(relativePath);
}

/**
 * @brief 動画が指定フォルダー内にあり、ほかの登録フォルダーには含まれないか判定する。
 */
bool isVideoOnlyInFolder(const VideoLightItem &video, const QString &folder,
                         const QStringList &registeredFolders)
{
    if (!isPathWithinFolder(video.filePath, folder)) return false;
    for (const QString &registeredFolder : registeredFolders) {
        if (isPathWithinFolder(video.filePath, registeredFolder)) return false;
    }
    return true;
}

/**
 * @brief 登録解除後に参照元がなくなる動画レコードを検索する。
 * @param database 動画一覧を取得するDB
 * @param folder 登録解除するフォルダー
 * @param remainingFolders 登録解除後も有効なフォルダー
 * @param videosToRemove 削除対象の格納先
 * @param error DB検索のエラーメッセージ格納先
 * @return 動画一覧を取得できた場合はtrue
 */
bool listVideosToRemoveFromFolder(Database &database, const QString &folder,
                                  const QStringList &remainingFolders,
                                  QList<VideoLightItem> *videosToRemove, QString *error)
{
    QList<VideoLightItem> videos;
    if (!database.searchVideosLight(&videos, {}, 0, false, 0, false, {}, -1, 0, error)) {
        return false;
    }

    videosToRemove->clear();
    for (const VideoLightItem &video : videos) {
        if (isVideoOnlyInFolder(video, folder, remainingFolders)) {
            videosToRemove->append(video);
        }
    }
    return true;
}

/** テーマIDに対応するスタイルシート用色トークンを返す。未知のIDは既定テーマ扱い。 */
QMap<QString, QString> themeColors(const QString &themeId)
{
    if (themeId == QStringLiteral("light")) {
        return {
            {QStringLiteral("{{window}}"), QStringLiteral("#f5f7f8")},
            {QStringLiteral("{{text}}"), QStringLiteral("#1d2930")},
            {QStringLiteral("{{toolbar}}"), QStringLiteral("#ffffff")},
            {QStringLiteral("{{border}}"), QStringLiteral("#d7e0e3")},
            {QStringLiteral("{{button}}"), QStringLiteral("#ffffff")},
            {QStringLiteral("{{buttonText}}"), QStringLiteral("#1d2930")},
            {QStringLiteral("{{buttonBorder}}"), QStringLiteral("#b9c8cd")},
            {QStringLiteral("{{buttonHover}}"), QStringLiteral("#eaf4f2")},
            {QStringLiteral("{{pressed}}"), QStringLiteral("#2a9d8f")},
            {QStringLiteral("{{input}}"), QStringLiteral("#ffffff")},
            {QStringLiteral("{{inputBorder}}"), QStringLiteral("#b9c8cd")},
            {QStringLiteral("{{inputSelection}}"), QStringLiteral("#b8e0d8")},
            {QStringLiteral("{{panel}}"), QStringLiteral("#ffffff")},
            {QStringLiteral("{{hover}}"), QStringLiteral("#edf5f4")},
            {QStringLiteral("{{accent}}"), QStringLiteral("#2a9d8f")},
            {QStringLiteral("{{accentText}}"), QStringLiteral("#ffffff")},
            {QStringLiteral("{{treeSelection}}"), QStringLiteral("#2a9d8f")},
            {QStringLiteral("{{muted}}"), QStringLiteral("#52636a")},
            {QStringLiteral("{{listBackground}}"), QStringLiteral("#f5f7f8")},
            {QStringLiteral("{{surface}}"), QStringLiteral("#ffffff")},
            {QStringLiteral("{{surfaceText}}"), QStringLiteral("#1d2930")},
            {QStringLiteral("{{surfaceBorder}}"), QStringLiteral("#d7e0e3")},
            {QStringLiteral("{{surfaceHover}}"), QStringLiteral("#edf5f4")},
            {QStringLiteral("{{listSelection}}"), QStringLiteral("#d8eee9")},
            {QStringLiteral("{{listSelectionText}}"), QStringLiteral("#1d2930")},
            {QStringLiteral("{{details}}"), QStringLiteral("#ffffff")},
            {QStringLiteral("{{detailsText}}"), QStringLiteral("#33454d")},
            {QStringLiteral("{{thumbnail}}"), QStringLiteral("#edf1f2")},
        };
    }
    if (themeId == QStringLiteral("ocean")) {
        return {
            {QStringLiteral("{{window}}"), QStringLiteral("#101a28")},
            {QStringLiteral("{{text}}"), QStringLiteral("#e4edf6")},
            {QStringLiteral("{{toolbar}}"), QStringLiteral("#172538")},
            {QStringLiteral("{{border}}"), QStringLiteral("#30445a")},
            {QStringLiteral("{{button}}"), QStringLiteral("#22354a")},
            {QStringLiteral("{{buttonText}}"), QStringLiteral("#e4edf6")},
            {QStringLiteral("{{buttonBorder}}"), QStringLiteral("#30445a")},
            {QStringLiteral("{{buttonHover}}"), QStringLiteral("#2c435a")},
            {QStringLiteral("{{pressed}}"), QStringLiteral("#176b83")},
            {QStringLiteral("{{input}}"), QStringLiteral("#0b1420")},
            {QStringLiteral("{{inputBorder}}"), QStringLiteral("#30445a")},
            {QStringLiteral("{{inputSelection}}"), QStringLiteral("#24546a")},
            {QStringLiteral("{{panel}}"), QStringLiteral("#172538")},
            {QStringLiteral("{{hover}}"), QStringLiteral("#25394e")},
            {QStringLiteral("{{accent}}"), QStringLiteral("#55c9e8")},
            {QStringLiteral("{{accentText}}"), QStringLiteral("#ffffff")},
            {QStringLiteral("{{treeSelection}}"), QStringLiteral("#176b83")},
            {QStringLiteral("{{muted}}"), QStringLiteral("#a2b5c8")},
            {QStringLiteral("{{listBackground}}"), QStringLiteral("#0b1420")},
            {QStringLiteral("{{surface}}"), QStringLiteral("#1c2c40")},
            {QStringLiteral("{{surfaceText}}"), QStringLiteral("#e4edf6")},
            {QStringLiteral("{{surfaceBorder}}"), QStringLiteral("#30445a")},
            {QStringLiteral("{{surfaceHover}}"), QStringLiteral("#263b50")},
            {QStringLiteral("{{listSelection}}"), QStringLiteral("#21485a")},
            {QStringLiteral("{{listSelectionText}}"), QStringLiteral("#ffffff")},
            {QStringLiteral("{{details}}"), QStringLiteral("#172538")},
            {QStringLiteral("{{detailsText}}"), QStringLiteral("#d4e0eb")},
            {QStringLiteral("{{thumbnail}}"), QStringLiteral("#22354a")},
        };
    }
    if (themeId == QStringLiteral("warm")) {
        return {
            {QStringLiteral("{{window}}"), QStringLiteral("#f5f0e7")},
            {QStringLiteral("{{text}}"), QStringLiteral("#332d27")},
            {QStringLiteral("{{toolbar}}"), QStringLiteral("#eee6d9")},
            {QStringLiteral("{{border}}"), QStringLiteral("#ddd1c1")},
            {QStringLiteral("{{button}}"), QStringLiteral("#fffaf2")},
            {QStringLiteral("{{buttonText}}"), QStringLiteral("#332d27")},
            {QStringLiteral("{{buttonBorder}}"), QStringLiteral("#ddd1c1")},
            {QStringLiteral("{{buttonHover}}"), QStringLiteral("#f4eadb")},
            {QStringLiteral("{{pressed}}"), QStringLiteral("#9d5c3b")},
            {QStringLiteral("{{input}}"), QStringLiteral("#fffdf8")},
            {QStringLiteral("{{inputBorder}}"), QStringLiteral("#ddd1c1")},
            {QStringLiteral("{{inputSelection}}"), QStringLiteral("#ead3b8")},
            {QStringLiteral("{{panel}}"), QStringLiteral("#fffaf2")},
            {QStringLiteral("{{hover}}"), QStringLiteral("#f3e8d7")},
            {QStringLiteral("{{accent}}"), QStringLiteral("#a96642")},
            {QStringLiteral("{{accentText}}"), QStringLiteral("#ffffff")},
            {QStringLiteral("{{treeSelection}}"), QStringLiteral("#9d5c3b")},
            {QStringLiteral("{{muted}}"), QStringLiteral("#746658")},
            {QStringLiteral("{{listBackground}}"), QStringLiteral("#f1eadd")},
            {QStringLiteral("{{surface}}"), QStringLiteral("#fffdf8")},
            {QStringLiteral("{{surfaceText}}"), QStringLiteral("#332d27")},
            {QStringLiteral("{{surfaceBorder}}"), QStringLiteral("#e2d7c8")},
            {QStringLiteral("{{surfaceHover}}"), QStringLiteral("#f3e8d7")},
            {QStringLiteral("{{listSelection}}"), QStringLiteral("#ead3b8")},
            {QStringLiteral("{{listSelectionText}}"), QStringLiteral("#332d27")},
            {QStringLiteral("{{details}}"), QStringLiteral("#fffaf2")},
            {QStringLiteral("{{detailsText}}"), QStringLiteral("#493d32")},
            {QStringLiteral("{{thumbnail}}"), QStringLiteral("#f0e7d9")},
        };
    }
    return {
        {QStringLiteral("{{window}}"), QStringLiteral("#171a1d")},
        {QStringLiteral("{{text}}"), QStringLiteral("#e7eceb")},
        {QStringLiteral("{{toolbar}}"), QStringLiteral("#202529")},
        {QStringLiteral("{{border}}"), QStringLiteral("#343b3f")},
        {QStringLiteral("{{button}}"), QStringLiteral("#2b3335")},
        {QStringLiteral("{{buttonText}}"), QStringLiteral("#f2f6f5")},
        {QStringLiteral("{{buttonBorder}}"), QStringLiteral("#465354")},
        {QStringLiteral("{{buttonHover}}"), QStringLiteral("#30393b")},
        {QStringLiteral("{{pressed}}"), QStringLiteral("#1f8a78")},
        {QStringLiteral("{{input}}"), QStringLiteral("#121517")},
        {QStringLiteral("{{inputBorder}}"), QStringLiteral("#3a4546")},
        {QStringLiteral("{{inputSelection}}"), QStringLiteral("#1f8a78")},
        {QStringLiteral("{{panel}}"), QStringLiteral("#1d2225")},
        {QStringLiteral("{{hover}}"), QStringLiteral("#2b3435")},
        {QStringLiteral("{{accent}}"), QStringLiteral("#43c6a8")},
        {QStringLiteral("{{accentText}}"), QStringLiteral("#ffffff")},
        {QStringLiteral("{{treeSelection}}"), QStringLiteral("#1f8a78")},
        {QStringLiteral("{{muted}}"), QStringLiteral("#9caead")},
        {QStringLiteral("{{listBackground}}"), QStringLiteral("#121517")},
        {QStringLiteral("{{surface}}"), QStringLiteral("#242a2d")},
        {QStringLiteral("{{surfaceText}}"), QStringLiteral("#e7eceb")},
        {QStringLiteral("{{surfaceBorder}}"), QStringLiteral("#343d3f")},
        {QStringLiteral("{{surfaceHover}}"), QStringLiteral("#2c3536")},
        {QStringLiteral("{{listSelection}}"), QStringLiteral("#23443e")},
        {QStringLiteral("{{listSelectionText}}"), QStringLiteral("#ffffff")},
        {QStringLiteral("{{details}}"), QStringLiteral("#1d2225")},
        {QStringLiteral("{{detailsText}}"), QStringLiteral("#dce5e3")},
        {QStringLiteral("{{thumbnail}}"), QStringLiteral("#242a2d")},
    };
}

/** 共通スタイルシートの色トークンをテーマ固有の値へ置換する。 */
QString themeStyleSheet(const QString &themeId)
{
    QString style = QStringLiteral(R"(
        QMainWindow, QWidget { background: {{window}}; color: {{text}}; }
        QToolBar { background: {{toolbar}}; border: 0; border-bottom: 1px solid {{border}}; spacing: 5px; padding: 9px 8px; }
        QToolButton, QPushButton { color: {{buttonText}}; background: {{button}}; border: 1px solid {{buttonBorder}}; border-radius: 6px; padding: 7px 8px; }
        QToolButton:hover { background: {{buttonHover}}; border-color: {{accent}}; }
        QToolButton:pressed { background: {{pressed}}; border-color: {{accent}}; color: {{accentText}}; }
        QPushButton:hover { background: {{buttonHover}}; border-color: {{accent}}; }
        QPushButton:pressed { background: {{pressed}}; border-color: {{accent}}; color: {{accentText}}; }
        QComboBox, QLineEdit { background: {{input}}; border: 1px solid {{inputBorder}}; border-radius: 6px; padding: 8px; color: {{text}}; selection-background-color: {{inputSelection}}; }
        QSpinBox { background: {{input}}; border: 1px solid {{inputBorder}}; border-radius: 6px; padding: 4px 6px; color: {{text}}; selection-background-color: {{inputSelection}}; }
        QComboBox:hover, QLineEdit:focus { border-color: {{accent}}; }
        QComboBox QAbstractItemView { background: {{panel}}; color: {{text}}; selection-background-color: {{treeSelection}}; }
        QProgressBar { background: {{input}}; border: 1px solid {{border}}; border-radius: 4px; color: {{text}}; text-align: center; }
        QProgressBar::chunk { background: {{accent}}; }
        QSplitter::handle { background: {{border}}; }
        QTreeWidget { background: {{panel}}; border: 0; padding: 10px 7px; outline: 0; }
        QTreeWidget::item { height: 32px; padding: 4px 8px; border-radius: 5px; }
        QTreeWidget::item:hover { background: {{hover}}; }
        QTreeWidget::item:selected { background: {{treeSelection}}; color: {{accentText}}; }
        QHeaderView::section { background: {{panel}}; color: {{muted}}; border: 0; padding: 8px; font-weight: 600; }
        QListWidget { background: {{listBackground}}; border: 0; padding: %1px; outline: 0; }
        QListWidget::item { background: {{surface}}; border: 1px solid {{surfaceBorder}}; border-radius: 8px; color: {{surfaceText}}; padding: 8px; }
        QListWidget::item:hover { background: {{surfaceHover}}; border-color: {{accent}}; }
        QListWidget::item:selected { background: {{listSelection}}; border: 2px solid {{accent}}; color: {{listSelectionText}}; }
        QWidget#detailsPanel { background: {{details}}; border-left: 1px solid {{border}}; color: {{detailsText}}; }
        QLabel#sceneThumbnail { background: {{thumbnail}}; border: 1px solid {{border}}; color: {{muted}}; }
        QScrollArea#detailsScroll { border: 0; }
        QStatusBar { background: {{toolbar}}; color: {{muted}}; border-top: 1px solid {{border}}; }
    )").arg(VideoListVerticalPadding);
    const QMap<QString, QString> colors = themeColors(themeId);
    for (auto it = colors.cbegin(); it != colors.cend(); ++it) {
        style.replace(it.key(), it.value());
    }
    return style;
}
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    QString error;
    bool databaseCreated = false;
    const bool databaseOpened = m_database.open(&error, &databaseCreated);
    if (!databaseOpened) {
        qWarning() << "Database initialization failed:" << error;
        QMessageBox::critical(this, QStringLiteral("Database Error"), error);
    } else {
        m_databaseReady = true;
        if (databaseCreated) {
            QSettings settings;
            const QString foldersKey = QStringLiteral("media/folders");
            if (settings.contains(foldersKey)) {
                settings.setValue(foldersKey, QStringList{});
            }
        }
    }
    buildUi();
    const QString mediaToolsMessage = missingMediaToolsMessage(locateMediaTools());
    if (!mediaToolsMessage.isEmpty()) {
        statusBar()->showMessage(mediaToolsMessage, 10000);
    }
    m_tagManager = new TagManager(&m_database, m_tagTree, this);
    connect(m_tagManager, &TagManager::tagSelectionChanged, this,
            [this](qint64 tagId) { m_selectedTagId = tagId; refreshVideos(); });
    connect(m_tagManager, &TagManager::libraryChanged, this,
            [this] { refreshTags(); refreshVideos(); });
    loadFolders();
    refreshVideos();
    refreshTags();
    QTimer::singleShot(0, this, &MainWindow::startAsyncTrigramSearchIndex);
    connect(&m_scanner, &MediaScanner::videosDiscovered, this,
            &MainWindow::registerScannedVideos);
    connect(&m_scanner, &MediaScanner::finished, this, &MainWindow::showScanResult);
    connect(&m_scanner, &MediaScanner::scanStateChanged, this, [this](bool scanning) {
        if (m_addFolderAction) m_addFolderAction->setEnabled(!scanning);
        if (m_removeFolderAction) m_removeFolderAction->setEnabled(!scanning);
        if (m_scanAction) m_scanAction->setEnabled(!scanning);
        if (m_folderSelector) m_folderSelector->setEnabled(!scanning);
    });
    connect(&m_scanner, &MediaScanner::progress, this, [this](int count) {
        statusBar()->showMessage(QStringLiteral("Scanning... %1 videos found").arg(count));
    });
    connect(&m_thumbnailService, &ThumbnailService::generated, this, [this](const QString &videoPath, const QString &thumbnailPath) {
        m_thumbnailPaths.insert(videoPath, thumbnailPath);
        QListWidgetItem *item = m_videoItemsByPath.value(videoPath, nullptr);
        if (item) {
            item->setIcon(QIcon(thumbnailPath));
            m_thumbnailDispatchTimer->start();
        }
    });
    connect(&m_thumbnailService, &ThumbnailService::failed, this, [this](const QString &videoPath, const QString &message) {
        QListWidgetItem *item = m_videoItemsByPath.value(videoPath, nullptr);
        if (item) item->setIcon(QIcon());
        if (item && !m_bulkThumbnailRunning) {
            statusBar()->showMessage(message.isEmpty()
                ? QStringLiteral("Thumbnail generation failed")
                : QStringLiteral("Thumbnail failed: %1").arg(message));
        }
    });
    connect(&m_thumbnailService, &ThumbnailService::sampleGenerated, this,
            [this](const QString &videoPath, int sampleIndex, const QString &thumbnailPath) {
        if (videoPath != m_selectedVideoPath || sampleIndex < 0
            || sampleIndex >= m_detailSampleLabels.size()) {
            return;
        }
        const QPixmap thumbnail(thumbnailPath);
        if (thumbnail.isNull()) return;
        m_detailSampleLabels.at(sampleIndex)->setPixmap(thumbnail);
        m_detailSampleLabels.at(sampleIndex)->setToolTip(thumbnailPath);
    });
    connect(&m_thumbnailService, &ThumbnailService::sampleFailed, this,
            [this](const QString &videoPath, int sampleIndex, const QString &message) {
        if (videoPath != m_selectedVideoPath || sampleIndex < 0
            || sampleIndex >= m_detailSampleLabels.size()) {
            return;
        }
        m_detailSampleLabels.at(sampleIndex)->setText(QStringLiteral("Preview unavailable"));
        statusBar()->showMessage(QStringLiteral("Scene preview failed: %1").arg(message));
    });
    if (!m_currentFolder.isEmpty()) QTimer::singleShot(0, this, &MainWindow::scanFolder);
}

void MainWindow::startAsyncTrigramSearchIndex()
{
    if (!m_databaseReady || m_trigramIndexBuildWatcher) return;

    m_trigramIndexBuildWatcher = new QFutureWatcher<TrigramSearchIndexBuildResult>(this);
    connect(m_trigramIndexBuildWatcher, &QFutureWatcher<TrigramSearchIndexBuildResult>::finished,
            this, [this] {
        const TrigramSearchIndexBuildResult result = m_trigramIndexBuildWatcher->result();
        m_trigramIndexBuildWatcher->deleteLater();
        m_trigramIndexBuildWatcher = nullptr;
        if (!result.success) {
            qWarning() << "FTS5 trigram search index build failed; falling back to LIKE:"
                       << result.error;
            statusBar()->showMessage(
                QStringLiteral("Search index unavailable; using compatible search"), 10000);
            return;
        }
        if (m_database.activateTrigramSearchIndex()) {
            statusBar()->showMessage(QStringLiteral("Search index ready"), 5000);
        }
    });

    m_trigramIndexBuildWatcher->setFuture(QtConcurrent::run([] {
        return Database::buildTrigramSearchIndex();
    }));
    statusBar()->showMessage(QStringLiteral("Building search index in the background..."), 5000);
}

void MainWindow::buildUi()
{
    setWindowTitle(QStringLiteral("LightMediaBrowser v0.0.29"));
    showMaximized(); // アプリ起動時にウィンドウを最大化（フルスクリーン表示）してボタンが隠れないようにする
    auto *toolbar = addToolBar(QStringLiteral("Library"));
    auto *tagDataMenu = new QMenu(this);
    tagDataMenu->setObjectName(QStringLiteral("tagDataMenu"));
    QAction *exportTagDataAction = tagDataMenu->addAction(QStringLiteral("Export JSON..."));
    exportTagDataAction->setObjectName(QStringLiteral("exportTagDataAction"));
    QAction *importTagDataAction = tagDataMenu->addAction(QStringLiteral("Import JSON..."));
    importTagDataAction->setObjectName(QStringLiteral("importTagDataAction"));
    auto *tagDataButton = new QToolButton(this);
    tagDataButton->setObjectName(QStringLiteral("tagDataButton"));
    tagDataButton->setText(QStringLiteral("Tag Data"));
    tagDataButton->setToolTip(QStringLiteral("Import or export tag data"));
    tagDataButton->setPopupMode(QToolButton::InstantPopup);
    tagDataButton->setMenu(tagDataMenu);
    toolbar->addWidget(tagDataButton);

    m_addFolderAction = toolbar->addAction(QStringLiteral("＋ Add Folder"));
    m_addFolderAction->setObjectName(QStringLiteral("addFolderAction"));
    m_addFolderAction->setShortcut(QKeySequence(QKeySequence::Open));
    m_addFolderAction->setToolTip(QStringLiteral("Add media folder"));
    m_removeFolderAction = toolbar->addAction(QStringLiteral("－ Remove"));
    m_removeFolderAction->setObjectName(QStringLiteral("removeFolderAction"));
    m_removeFolderAction->setToolTip(QStringLiteral("Remove current folder"));
    m_scanAction = toolbar->addAction(QStringLiteral("🔄 Scan"));
    m_scanAction->setObjectName(QStringLiteral("scanLibraryAction"));
    m_scanAction->setShortcut(QKeySequence(Qt::Key_F5));
    m_scanAction->setToolTip(QStringLiteral("Scan all registered folders for videos"));

    m_folderSelector = new QComboBox(this);
    m_folderSelector->setObjectName(QStringLiteral("folderCombo"));
    m_folderSelector->setMinimumWidth(180);
    toolbar->addWidget(m_folderSelector);

    toolbar->addSeparator();

    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("searchLineEdit"));
    m_search->setPlaceholderText(QStringLiteral("🔍 Search videos..."));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(180);
    toolbar->addWidget(m_search);

    auto *focusSearchAction = new QAction(this);
    focusSearchAction->setObjectName(QStringLiteral("focusSearchAction"));
    focusSearchAction->setShortcut(QKeySequence(QKeySequence::Find));
    connect(focusSearchAction, &QAction::triggered, this, [this] {
        m_search->setFocus();
        m_search->selectAll();
    });
    this->addAction(focusSearchAction);

    m_libraryFilter = new QComboBox(this);
    m_libraryFilter->setObjectName(QStringLiteral("libraryFilterCombo"));
    m_libraryFilter->addItem(QStringLiteral("All Videos"), false);
    m_libraryFilter->addItem(QStringLiteral("★ Favorites"), true);
    toolbar->addWidget(m_libraryFilter);

    m_duplicateFilter = new QComboBox(this);
    m_duplicateFilter->setObjectName(QStringLiteral("duplicateFilterCombo"));
    m_duplicateFilter->addItem(QStringLiteral("All"), false);
    m_duplicateFilter->addItem(QStringLiteral("Same size or filename"), true);
    m_duplicateFilter->setToolTip(QStringLiteral(
        "Show files whose size or filename matches another library file. "
        "Matching either value does not confirm identical contents."));
    toolbar->addWidget(m_duplicateFilter);

    toolbar->addSeparator();

    m_sortSelector = new QComboBox(this);
    m_sortSelector->setObjectName(QStringLiteral("sortSelectorCombo"));
    m_sortSelector->addItem(QStringLiteral("Newest"), QStringLiteral("newest"));
    m_sortSelector->addItem(QStringLiteral("Name"), QStringLiteral("name"));
    m_sortSelector->addItem(QStringLiteral("Size"), QStringLiteral("size"));
    m_sortSelector->addItem(QStringLiteral("Most Played"), QStringLiteral("plays"));
    toolbar->addWidget(m_sortSelector);

    m_minPlayCount = new QSpinBox(this);
    m_minPlayCount->setObjectName(QStringLiteral("minPlayCountSpin"));
    m_minPlayCount->setRange(0, 1000000);
    m_minPlayCount->setPrefix(QStringLiteral("Plays ≥ "));
    m_minPlayCount->setToolTip(QStringLiteral("Minimum play count"));
    toolbar->addWidget(m_minPlayCount);

    toolbar->addSeparator();

    auto *favoriteAction = toolbar->addAction(QStringLiteral("★ Favorite"));
    m_generateAllThumbnailsAction = toolbar->addAction(
        QStringLiteral("Generate All Thumbnails"));
    m_generateAllThumbnailsAction->setToolTip(QStringLiteral(
        "Generate missing thumbnails for every registered video using two workers."));
    const bool limitThumbnailThreads = QSettings()
        .value(QStringLiteral("media/limitThumbnailThreads"), true).toBool();
    m_thumbnailService.setThreadLimitEnabled(limitThumbnailThreads);
    auto *thumbnailLimitAction = toolbar->addAction(
        limitThumbnailThreads
            ? QStringLiteral("Thumbnail Threads: Limited")
            : QStringLiteral("Thumbnail Threads: Unlimited"));
    thumbnailLimitAction->setCheckable(true);
    thumbnailLimitAction->setChecked(limitThumbnailThreads);
    thumbnailLimitAction->setToolTip(QStringLiteral(
        "Toggle the parallel thumbnail generation thread limit."));
    auto *themeSelector = new QComboBox(this);
    themeSelector->setObjectName(QStringLiteral("themeCombo"));
    themeSelector->setToolTip(QStringLiteral("Select the application theme"));
    themeSelector->setMinimumWidth(100);
    themeSelector->addItem(QStringLiteral("Dark"), QStringLiteral("dark"));
    themeSelector->addItem(QStringLiteral("Light"), QStringLiteral("light"));
    themeSelector->addItem(QStringLiteral("Ocean"), QStringLiteral("ocean"));
    themeSelector->addItem(QStringLiteral("Warm"), QStringLiteral("warm"));
    const QSettings settings;
    const QString savedTheme = settings.value(QStringLiteral("ui/theme")).toString();
    const QString requestedTheme = savedTheme.isEmpty()
        ? (settings.value(QStringLiteral("ui/darkTheme"), true).toBool()
            ? QStringLiteral("dark")
            : QStringLiteral("light"))
        : savedTheme;
    int themeIndex = themeSelector->findData(requestedTheme);
    if (themeIndex < 0) themeIndex = themeSelector->findData(QStringLiteral("dark"));
    themeSelector->setCurrentIndex(themeIndex);
    toolbar->addWidget(themeSelector);
    setStyleSheet(themeStyleSheet(themeSelector->currentData().toString()));

    connect(m_addFolderAction, &QAction::triggered, this, &MainWindow::addFolder);
    connect(m_removeFolderAction, &QAction::triggered, this, &MainWindow::removeFolder);
    connect(m_scanAction, &QAction::triggered, this, &MainWindow::scanFolder);
    connect(favoriteAction, &QAction::triggered, this, &MainWindow::toggleFavorite);
    connect(m_generateAllThumbnailsAction, &QAction::triggered,
            this, &MainWindow::generateAllThumbnails);
    connect(thumbnailLimitAction, &QAction::toggled, this, [this, thumbnailLimitAction](bool enabled) {
        QSettings().setValue(QStringLiteral("media/limitThumbnailThreads"), enabled);
        m_thumbnailService.setThreadLimitEnabled(enabled);
        thumbnailLimitAction->setText(enabled
            ? QStringLiteral("Thumbnail Threads: Limited")
            : QStringLiteral("Thumbnail Threads: Unlimited"));
    });
    connect(themeSelector, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this, themeSelector](int index) {
        const QString themeId = themeSelector->itemData(index).toString();
        setStyleSheet(themeStyleSheet(themeId));
        QSettings().setValue(QStringLiteral("ui/theme"), themeId);
    });
    connect(exportTagDataAction, &QAction::triggered, this, &MainWindow::exportTagData);
    connect(importTagDataAction, &QAction::triggered, this, &MainWindow::importTagData);
    connect(m_folderSelector, &QComboBox::currentTextChanged, this, [this](const QString &folder) {
        m_currentFolder = folder;
    });

    // 連続するフィルター操作を一回の一覧更新にまとめる。
    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setObjectName(QStringLiteral("libraryRefreshTimer"));
    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setInterval(250);
    connect(m_search, &QLineEdit::textChanged, m_refreshTimer, qOverload<>(&QTimer::start));
    connect(m_refreshTimer, &QTimer::timeout, this, &MainWindow::refreshVideos);
    connect(m_libraryFilter, &QComboBox::currentIndexChanged,
            m_refreshTimer, qOverload<>(&QTimer::start));
    connect(m_duplicateFilter, &QComboBox::currentIndexChanged,
            m_refreshTimer, qOverload<>(&QTimer::start));
    connect(m_sortSelector, &QComboBox::currentIndexChanged,
            m_refreshTimer, qOverload<>(&QTimer::start));
    connect(m_minPlayCount, &QSpinBox::valueChanged,
            m_refreshTimer, qOverload<>(&QTimer::start));

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    m_tagTree = new QTreeWidget(splitter);
    m_tagTree->setObjectName(QStringLiteral("tagTree"));
    m_tagTree->setHeaderLabels({QStringLiteral("Tags")});
    m_tagTree->setMinimumWidth(190);
    m_tagTree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_videoList = new QListWidget(splitter);
    m_videoList->setObjectName(QStringLiteral("videoList"));
    m_videoList->setViewMode(QListView::IconMode);
    m_videoList->setResizeMode(QListView::Adjust);
    m_videoList->setMovement(QListView::Static);
    m_videoList->setUniformItemSizes(true);
    m_videoList->setIconSize(QSize(200, 112));
    const QSize videoGridSize = videoListGridSize(m_videoList->iconSize(),
                                                  m_videoList->fontMetrics().height());
    m_videoList->setGridSize(videoGridSize);
    m_videoList->setMinimumHeight(videoListMinimumHeight(videoGridSize));
    m_videoList->setSpacing(12);
    configureVideoListScrolling(*m_videoList);
    m_videoList->setContextMenuPolicy(Qt::CustomContextMenu);
    auto *previousVideoAction = new QAction(m_videoList);
    previousVideoAction->setObjectName(QStringLiteral("previousVideoAction"));
    previousVideoAction->setShortcut(QKeySequence(Qt::Key_Left));
    previousVideoAction->setShortcutContext(Qt::WidgetShortcut);
    connect(previousVideoAction, &QAction::triggered, this, [this] {
        if (!m_videoList->count()) return;
        const int nextRow = qMax(0, m_videoList->currentRow() - 1);
        m_videoList->setCurrentRow(nextRow);
        m_videoList->scrollToItem(m_videoList->currentItem());
    });
    m_videoList->addAction(previousVideoAction);

    auto *nextVideoAction = new QAction(m_videoList);
    nextVideoAction->setObjectName(QStringLiteral("nextVideoAction"));
    nextVideoAction->setShortcut(QKeySequence(Qt::Key_Right));
    nextVideoAction->setShortcutContext(Qt::WidgetShortcut);
    connect(nextVideoAction, &QAction::triggered, this, [this] {
        if (!m_videoList->count()) return;
        const int nextRow = qMin(m_videoList->count() - 1,
                                 m_videoList->currentRow() + 1);
        m_videoList->setCurrentRow(nextRow);
        m_videoList->scrollToItem(m_videoList->currentItem());
    });
    m_videoList->addAction(nextVideoAction);

    auto *playSelectedAction = new QAction(this);
    playSelectedAction->setObjectName(QStringLiteral("playSelectedAction"));
    playSelectedAction->setShortcut(QKeySequence(Qt::Key_Space));
    connect(playSelectedAction, &QAction::triggered, this, [this] {
        playVideo(m_videoList->currentItem());
    });
    this->addAction(playSelectedAction);

    auto *exitFullscreenAction = new QAction(this);
    exitFullscreenAction->setObjectName(QStringLiteral("exitFullscreenAction"));
    exitFullscreenAction->setShortcut(QKeySequence(Qt::Key_Escape));
    connect(exitFullscreenAction, &QAction::triggered, this, [this] {
        if (isFullScreen() || isMaximized()) showNormal();
    });
    this->addAction(exitFullscreenAction);

    auto *detailsScroll = new QScrollArea(splitter);
    detailsScroll->setObjectName(QStringLiteral("detailsScroll"));
    detailsScroll->setWidgetResizable(true);
    detailsScroll->setMinimumWidth(270);
    auto *detailsPanel = new QWidget(detailsScroll);
    detailsPanel->setObjectName(QStringLiteral("detailsPanel"));
    auto *detailsLayout = new QVBoxLayout(detailsPanel);
    m_details = new QLabel(detailsPanel);
    m_details->setObjectName(QStringLiteral("videoDetailsLabel"));
    m_details->setText(QStringLiteral("Select a video to view file info and tags."));
    m_details->setWordWrap(true);
    m_details->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    detailsLayout->addWidget(m_details);
    m_editVideoNoteButton = new QPushButton(QStringLiteral("Edit Note..."), detailsPanel);
    m_editVideoNoteButton->setObjectName(QStringLiteral("editVideoNoteButton"));
    m_editVideoNoteButton->setEnabled(false);
    detailsLayout->addWidget(m_editVideoNoteButton);
    connect(m_editVideoNoteButton, &QPushButton::clicked,
            this, &MainWindow::editVideoNote);
    auto *previewHeading = new QLabel(QStringLiteral("Scene previews"), detailsPanel);
    previewHeading->setStyleSheet(QStringLiteral("font-weight: 600;"));
    detailsLayout->addWidget(previewHeading);
    auto *previewGrid = new QGridLayout();
    previewGrid->setContentsMargins(0, 0, 0, 0);
    previewGrid->setVerticalSpacing(10);
    for (int index = 0; index < 3; ++index) {
        auto *thumbnail = new QLabel(QStringLiteral("Select a video"), detailsPanel);
        thumbnail->setObjectName(QStringLiteral("sceneThumbnail"));
        thumbnail->setAlignment(Qt::AlignCenter);
        thumbnail->setFixedSize(220, 124);
        thumbnail->setScaledContents(true);
        m_detailSampleLabels.append(thumbnail);
        previewGrid->addWidget(thumbnail, index, 0);
    }
    detailsLayout->addLayout(previewGrid);
    detailsLayout->addStretch();
    detailsScroll->setWidget(detailsPanel);
    splitter->setStretchFactor(1, 1);
    splitter->setStretchFactor(2, 0);
    setCentralWidget(splitter);

    auto *detailsTimer = new QTimer(this);
    detailsTimer->setSingleShot(true);
    detailsTimer->setInterval(200);
    connect(detailsTimer, &QTimer::timeout, this, [this] {
        showDetails(m_videoList->currentItem());
    });
    connect(m_videoList, &QListWidget::currentItemChanged, this, [this, detailsTimer](QListWidgetItem *current, QListWidgetItem *) {
        detailsTimer->start();
        const int itemsPerRow = qMax(1, m_videoList->viewport()->width() / m_videoList->gridSize().width());
        if (current && m_loadedVideoCount > 0
            && m_videoList->row(current) >= m_loadedVideoCount - itemsPerRow) {
            QString error;
            if (!loadMoreVideos(&error)) statusBar()->showMessage(error);
        }
    });
    connect(m_videoList, &QListWidget::itemActivated, this, &MainWindow::playVideo);
    connect(m_videoList, &QListWidget::customContextMenuRequested, this, &MainWindow::showVideoContextMenu);
    connect(m_tagTree, &QTreeWidget::itemClicked, this, &MainWindow::selectTag);
    connect(m_tagTree, &QTreeWidget::customContextMenuRequested, this, &MainWindow::showTagContextMenu);

    m_thumbnailDispatchTimer = new QTimer(this);
    m_thumbnailDispatchTimer->setSingleShot(true);
    m_thumbnailDispatchTimer->setInterval(100);
    connect(m_thumbnailDispatchTimer, &QTimer::timeout,
            this, &MainWindow::generateVisibleThumbnails);

    // 無限スクロール・遅延ロード対応：スクロールバーが一番下付近に達したら追加ロードする
    connect(m_videoList->verticalScrollBar(), &QAbstractSlider::valueChanged, this, [this](int value) {
        auto *bar = m_videoList->verticalScrollBar();
        m_thumbnailDispatchTimer->start();
        // スクロール位置が最大値の100px手前以内に達した場合に次のページをロード
        if (bar && value >= bar->maximum() - 100) {
            QString error;
            if (!loadMoreVideos(&error)) statusBar()->showMessage(error);
        }
    });

    m_bulkThumbnailStatus = new QLabel(this);
    m_bulkThumbnailProgress = new QProgressBar(this);
    m_bulkThumbnailProgress->setTextVisible(false);
    m_bulkThumbnailProgress->setFixedWidth(150);
    m_cancelBulkThumbnailButton = new QPushButton(QStringLiteral("Cancel"), this);
    m_cancelBulkThumbnailButton->setFlat(true);
    statusBar()->addPermanentWidget(m_bulkThumbnailStatus, 1);
    statusBar()->addPermanentWidget(m_bulkThumbnailProgress);
    statusBar()->addPermanentWidget(m_cancelBulkThumbnailButton);
    m_bulkThumbnailStatus->hide();
    m_bulkThumbnailProgress->hide();
    m_cancelBulkThumbnailButton->hide();
    connect(m_cancelBulkThumbnailButton, &QPushButton::clicked, this, [this] {
        if (!m_bulkThumbnailRunning) return;
        m_thumbnailService.cancelGenerateAll();
        m_cancelBulkThumbnailButton->setText(QStringLiteral("Canceling..."));
        m_cancelBulkThumbnailButton->setEnabled(false);
    });

    statusBar()->showMessage(QStringLiteral("Ready"));
}

void MainWindow::exportTagData()
{
    if (!m_databaseReady) return;
    QString filePath = QFileDialog::getSaveFileName(
        this, QStringLiteral("Export Tag Data"), defaultTagDataFilePath(),
        QStringLiteral("JSON files (*.json)"));
    if (filePath.isEmpty()) return;
    if (QFileInfo(filePath).suffix().compare(QStringLiteral("json"), Qt::CaseInsensitive) != 0) {
        filePath += QStringLiteral(".json");
    }

    QJsonDocument document;
    QString error;
    if (!m_database.exportTagData(&document, &error)) {
        QMessageBox::critical(this, QStringLiteral("Export Failed"), error);
        return;
    }

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::critical(this, QStringLiteral("Export Failed"), file.errorString());
        return;
    }
    const QByteArray json = document.toJson(QJsonDocument::Indented);
    if (file.write(json) != json.size()) {
        const QString writeError = file.errorString();
        file.cancelWriting();
        QMessageBox::critical(this, QStringLiteral("Export Failed"), writeError);
        return;
    }
    if (!file.commit()) {
        QMessageBox::critical(this, QStringLiteral("Export Failed"), file.errorString());
        return;
    }
    statusBar()->showMessage(QStringLiteral("Tag data exported to %1").arg(filePath), 10000);
}

void MainWindow::importTagData()
{
    if (!m_databaseReady) return;
    const QString filePath = QFileDialog::getOpenFileName(
        this, QStringLiteral("Import Tag Data"), defaultTagDataFilePath(),
        QStringLiteral("JSON files (*.json)"));
    if (filePath.isEmpty()) return;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::critical(this, QStringLiteral("Import Failed"), file.errorString());
        return;
    }
    const QByteArray json = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        QMessageBox::critical(this, QStringLiteral("Import Failed"), file.errorString());
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        QMessageBox::critical(
            this, QStringLiteral("Import Failed"),
            QStringLiteral("Invalid JSON: %1").arg(parseError.errorString()));
        return;
    }

    TagDataImportSummary preview;
    QString error;
    if (!m_database.inspectTagDataImport(document, &preview, &error)) {
        QMessageBox::critical(this, QStringLiteral("Import Failed"), error);
        return;
    }
    const QString confirmation = QStringLiteral(
        "Import %1 matching video(s) and skip %2 unmatched video(s)?\n"
        "Matching videos' notes and tag assignments will be replaced. "
        "Missing categories and tags will be added; existing ones will be kept.")
        .arg(preview.matchedVideos)
        .arg(preview.unmatchedVideos);
    if (QMessageBox::question(this, QStringLiteral("Import Tag Data"), confirmation,
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
        return;
    }

    TagDataImportSummary imported;
    if (!m_database.importTagData(document, &imported, &error)) {
        QMessageBox::critical(this, QStringLiteral("Import Failed"), error);
        return;
    }
    refreshTags();
    refreshVideos();
    statusBar()->showMessage(
        QStringLiteral("Tag data imported: %1 video(s) updated, %2 unmatched.")
            .arg(imported.matchedVideos)
            .arg(imported.unmatchedVideos),
        10000);
}

void MainWindow::generateAllThumbnails()
{
    if (!m_databaseReady) {
        statusBar()->showMessage(QStringLiteral("Database is not available"));
        return;
    }

    QList<VideoLightItem> videos;
    QString error;
    if (!m_database.searchVideosLight(&videos, {}, 0, false, 0, false,
                                      QStringLiteral("name"), -1, 0, &error)) {
        statusBar()->showMessage(QStringLiteral("Could not load videos for thumbnail generation: %1")
                                     .arg(error));
        return;
    }
    QStringList videoPaths;
    videoPaths.reserve(videos.size());
    for (const VideoLightItem &video : videos) {
        videoPaths.append(video.filePath);
    }
    if (videoPaths.isEmpty()) {
        statusBar()->showMessage(QStringLiteral("No videos to generate thumbnails for"));
        return;
    }

    m_bulkThumbnailProgress->setRange(0, videoPaths.size());
    m_bulkThumbnailProgress->setValue(0);
    m_bulkThumbnailStatus->setText(QStringLiteral("Preparing %1 thumbnails...")
                                       .arg(videoPaths.size()));
    m_cancelBulkThumbnailButton->setText(QStringLiteral("Cancel"));
    m_cancelBulkThumbnailButton->setEnabled(true);
    m_bulkThumbnailStatus->show();
    m_bulkThumbnailProgress->show();
    m_cancelBulkThumbnailButton->show();

    auto *bulkUiContext = new QObject(this);
    connect(
        &m_thumbnailService, &ThumbnailService::bulkProgress, bulkUiContext,
        [this](int completed, int total, int generated, int skipped, int failed) {
            m_bulkThumbnailProgress->setRange(0, qMax(1, total));
            m_bulkThumbnailProgress->setValue(completed);
            m_bulkThumbnailStatus->setText(QStringLiteral(
                "Thumbnails %1/%2 — %3 generated, %4 existing, %5 failed")
                                               .arg(completed).arg(total)
                                               .arg(generated).arg(skipped).arg(failed));
        });
    connect(
        &m_thumbnailService, &ThumbnailService::bulkFinished, bulkUiContext,
        [this, bulkUiContext](int, int generated, int skipped, int failed, bool canceled) {
            m_bulkThumbnailRunning = false;
            m_bulkThumbnailStatus->hide();
            m_bulkThumbnailProgress->hide();
            m_cancelBulkThumbnailButton->hide();
            m_cancelBulkThumbnailButton->setText(QStringLiteral("Cancel"));
            m_cancelBulkThumbnailButton->setEnabled(true);
            m_generateAllThumbnailsAction->setEnabled(true);
            statusBar()->showMessage(
                QStringLiteral("%1 Thumbnail generation: %2 generated, %3 existing, %4 failed")
                    .arg(canceled ? QStringLiteral("Canceled.") : QStringLiteral("Finished."))
                    .arg(generated).arg(skipped).arg(failed));
            QObject::disconnect(&m_thumbnailService, nullptr, bulkUiContext, nullptr);
            bulkUiContext->deleteLater();
        });

    m_generateAllThumbnailsAction->setEnabled(false);
    m_bulkThumbnailRunning = true;
    if (!m_thumbnailService.generateAll(videoPaths)) {
        m_bulkThumbnailRunning = false;
        QObject::disconnect(&m_thumbnailService, nullptr, bulkUiContext, nullptr);
        bulkUiContext->deleteLater();
        m_generateAllThumbnailsAction->setEnabled(true);
        m_bulkThumbnailStatus->hide();
        m_bulkThumbnailProgress->hide();
        m_cancelBulkThumbnailButton->hide();
        statusBar()->showMessage(QStringLiteral("Thumbnail generation is already running"));
        return;
    }
}

void MainWindow::addFolder()
{
    if (m_scanner.isScanning()) {
        statusBar()->showMessage(QStringLiteral("Wait for the current scan to finish before changing folders."));
        return;
    }
    const QString folder = QFileDialog::getExistingDirectory(this, QStringLiteral("Add media folder"));
    if (folder.isEmpty()) return;
    m_currentFolder = folder;
    if (!m_folders.contains(folder)) {
        m_folders.append(folder);
        m_folderSelector->addItem(folder);
        saveFolders();
    }
    m_folderSelector->setCurrentText(folder);
    statusBar()->showMessage(QStringLiteral("Folder added: %1").arg(folder));
    scanFolder();
}

void MainWindow::removeFolder()
{
    if (m_scanner.isScanning()) {
        statusBar()->showMessage(QStringLiteral("Wait for the current scan to finish before changing folders."));
        return;
    }
    const QString folder = m_folderSelector ? m_folderSelector->currentText() : QString();
    if (folder.isEmpty()) return;
    if (!m_databaseReady) {
        statusBar()->showMessage(QStringLiteral(
            "The database is unavailable; cannot safely remove this folder."));
        return;
    }

    QStringList remainingFolders = m_folders;
    remainingFolders.removeAll(folder);
    QList<VideoLightItem> videosToRemove;
    QString error;
    if (!listVideosToRemoveFromFolder(m_database, folder, remainingFolders,
                                      &videosToRemove, &error)) {
        statusBar()->showMessage(
            QStringLiteral("Could not check videos before removing folder: %1").arg(error));
        return;
    }

    QString impact;
    if (videosToRemove.isEmpty()) {
        impact = QStringLiteral("No video records will be removed from the library.");
    } else {
        const QString recordCount = videosToRemove.size() == 1
            ? QStringLiteral("1 video record")
            : QStringLiteral("%1 video records").arg(videosToRemove.size());
        const QString associatedData = videosToRemove.size() == 1
            ? QStringLiteral("its tags, notes, favorites, and play count")
            : QStringLiteral("their tags, notes, favorites, and play counts");
        impact = QStringLiteral("%1 will be removed from the library, along with %2.")
                     .arg(recordCount, associatedData);
    }
    const QString confirmation = QStringLiteral(
        "Remove this folder from the library?\n\n%1\nOriginal video files will not be deleted.")
                                     .arg(impact);
    if (QMessageBox::question(this, QStringLiteral("Remove Folder"), confirmation,
                              QMessageBox::Yes | QMessageBox::Cancel,
                              QMessageBox::Cancel) != QMessageBox::Yes) {
        return;
    }

    QStringList expectedVideoPaths;
    expectedVideoPaths.reserve(videosToRemove.size());
    for (const VideoLightItem &video : videosToRemove) {
        expectedVideoPaths.append(video.filePath);
    }
    expectedVideoPaths.sort();

    if (!removeVideosFromFolder(folder, remainingFolders, expectedVideoPaths, &error)) {
        refreshVideos();
        refreshTags();
        statusBar()->showMessage(QStringLiteral(
            "Could not remove video records; folder remains registered: %1").arg(error));
        return;
    }

    m_folders.removeAll(folder);
    m_folderSelector->removeItem(m_folderSelector->currentIndex());
    m_currentFolder = m_folderSelector->currentText();
    saveFolders();

    refreshVideos();
    refreshTags();
    statusBar()->showMessage(QStringLiteral("Folder removed: %1").arg(folder));
}

void MainWindow::scanFolder()
{
    if (m_folders.isEmpty()) {
        statusBar()->showMessage(QStringLiteral("No media folders registered. Use Add Folder first."));
        return;
    }
    qInfo() << "Starting scan across" << m_folders.size() << "registered folders";
    statusBar()->showMessage(QStringLiteral("Scanning all folders..."));
    if (!m_scanner.scanFolders(m_folders)) {
        statusBar()->showMessage(QStringLiteral("A scan is already in progress."));
    }
}

LibraryFilterState MainWindow::currentLibraryFilterState() const
{
    LibraryFilterState state;
    state.query = m_search ? m_search->text() : QString();
    state.tagId = m_selectedTagId;
    state.favoritesOnly = m_libraryFilter && m_libraryFilter->currentData().toBool();
    state.duplicatesOnly = m_duplicateFilter && m_duplicateFilter->currentData().toBool();
    state.minPlayCount = m_minPlayCount ? m_minPlayCount->value() : 0;
    state.sortKey = m_sortSelector ? m_sortSelector->currentData().toString() : QStringLiteral("name");
    return state;
}

void MainWindow::refreshVideos()
{
    if (m_refreshTimer) m_refreshTimer->stop();
    QString error;
    if (!refreshVideoList(&error)) statusBar()->showMessage(error);
}

bool MainWindow::refreshVideoList(QString *error)
{
    m_videoList->clear();
    m_videoItemsByPath.clear();
    m_loadedVideoCount = 0;
    m_nextVideoOffset = 0;
    m_totalVideoCount = 0;
    m_pageLoadScheduled = false;
    // 一覧を再構築するとき、以前の検索条件で予約されたページ取得を無効化する。
    ++m_listingGeneration;
    if (!m_databaseReady) return true;

    m_filterState = currentLibraryFilterState();
    VideoLightPage page;
    if (!m_database.queryVideoLightPage(&page, m_filterState.query, m_filterState.tagId,
                                        m_filterState.favoritesOnly, m_filterState.minPlayCount,
                                        m_filterState.duplicatesOnly,
                                        m_filterState.normalizedSortKey(), m_pageSize, 0, error)) {
        return false;
    }
    m_totalVideoCount = page.totalCount;
    m_nextVideoOffset = page.items.size();
    appendVideoPage(page.items);

    const int targetCount = m_pageSize;
    if (m_loadedVideoCount < targetCount && m_nextVideoOffset < m_totalVideoCount &&
        !page.items.isEmpty() && !m_pageLoadScheduled) {
        m_pageLoadScheduled = true;
        const quint64 generation = m_listingGeneration;
        QTimer::singleShot(0, this, [this, generation] {
            if (generation != m_listingGeneration) return;
            m_pageLoadScheduled = false;
            QString error;
            if (!loadMoreVideos(&error)) statusBar()->showMessage(error);
        });
    }
    statusBar()->showMessage(QStringLiteral("%1 / %2 videos displayed")
                                 .arg(m_loadedVideoCount).arg(m_totalVideoCount));
    return true;
}

void MainWindow::registerScannedVideos(const QList<Video> &videos)
{
    if (!m_databaseReady || videos.isEmpty()) return;

    QList<Video> registeredVideos;
    registeredVideos.reserve(videos.size());
    for (const Video &video : videos) {
        for (const QString &folder : m_folders) {
            if (isPathWithinFolder(video.filePath, folder)) {
                registeredVideos.append(video);
                break;
            }
        }
    }
    if (registeredVideos.isEmpty()) return;

    QString error;
    if (!m_database.upsertVideos(registeredVideos, &error)) {
        qWarning() << "Could not register scanned videos:" << error;
        statusBar()->showMessage(error);
    }
}

bool MainWindow::loadMoreVideos(QString *error)
{
    if (!m_databaseReady || m_nextVideoOffset >= m_totalVideoCount) return true;

    const int targetCount = m_loadedVideoCount + m_pageSize;
    QList<VideoLightItem> page;
    if (!m_database.searchVideosLight(&page, m_filterState.query, m_filterState.tagId,
                                      m_filterState.favoritesOnly, m_filterState.minPlayCount,
                                      m_filterState.duplicatesOnly,
                                      m_filterState.normalizedSortKey(), m_pageSize,
                                      m_nextVideoOffset, error)) {
        return false;
    }
    m_nextVideoOffset += page.size();
    appendVideoPage(page);
    if (m_loadedVideoCount < targetCount && m_nextVideoOffset < m_totalVideoCount &&
        !page.isEmpty() && !m_pageLoadScheduled) {
        m_pageLoadScheduled = true;
        const quint64 generation = m_listingGeneration;
        QTimer::singleShot(0, this, [this, generation] {
            if (generation != m_listingGeneration) return;
            m_pageLoadScheduled = false;
            QString error;
            if (!loadMoreVideos(&error)) statusBar()->showMessage(error);
        });
    }
    statusBar()->showMessage(QStringLiteral("%1 / %2 videos displayed").arg(m_loadedVideoCount).arg(m_totalVideoCount));
    return true;
}

void MainWindow::appendVideoPage(const QList<VideoLightItem> &page)
{
    for (const VideoLightItem &video : page) {
        const QFileInfo fileInfo(video.filePath);
        if (!fileInfo.exists() || !QDir(fileInfo.absolutePath()).exists()) continue;

        const QString marker = video.favorite ? QStringLiteral("★ ") : QString();
        auto *item = new QListWidgetItem(
            marker + video.fileName + QStringLiteral("\nPlays: ") + QString::number(video.playCount), m_videoList);
        item->setTextAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
        item->setSizeHint(m_videoList->gridSize());
        item->setData(Qt::UserRole, video.id);
        item->setToolTip(video.filePath);
        m_videoItemsByPath.insert(video.filePath, item);
        const QString thumbnailPath = m_thumbnailPaths.value(video.filePath, ThumbnailService::cachedPath(video.filePath));
        if (QFileInfo::exists(thumbnailPath)) item->setIcon(QIcon(thumbnailPath));
        ++m_loadedVideoCount;
    }
    m_thumbnailDispatchTimer->start();
}

void MainWindow::generateVisibleThumbnails()
{
    const QRect viewport = m_videoList->viewport()->rect();
    int firstRow = m_videoList->indexAt(QPoint(0, 0)).row();
    if (firstRow < 0) firstRow = 0;

    QList<QRect> itemRects;
    for (int row = firstRow; row < m_videoList->count(); ++row) {
        const QRect itemRect = m_videoList->visualItemRect(m_videoList->item(row));
        if (!itemRect.isValid() || itemRect.top() > viewport.bottom()) break;
        itemRects.append(itemRect);
    }

    for (const int visibleIndex : visibleThumbnailRows(itemRects, viewport)) {
        const QListWidgetItem *item = m_videoList->item(firstRow + visibleIndex);
        m_thumbnailService.generate(item->toolTip());
    }
}

void MainWindow::showVideoContextMenu(const QPoint &position)
{
    auto *item = m_videoList->itemAt(position);
    if (!item) return;
    m_videoList->setCurrentItem(item);
    QMenu menu(this);
    menu.addAction(QStringLiteral("▶ Play"), this, [this, item] { playVideo(item); });
    menu.addAction(QStringLiteral("★ Toggle Favorite"), this, &MainWindow::toggleFavorite);
    menu.addSeparator();
    menu.addAction(QStringLiteral("🏷️ Assign Tags..."), this, &MainWindow::assignTagsToVideo);
    menu.exec(m_videoList->viewport()->mapToGlobal(position));
}

void MainWindow::showTagContextMenu(const QPoint &position)
{
    if (m_tagManager) m_tagManager->showContextMenu(position);
}

void MainWindow::assignTagsToVideo()
{
    auto *item = m_videoList->currentItem();
    if (!item || !m_tagManager) return;
    const qint64 videoId = item->data(Qt::UserRole).toLongLong();
    const Video video = m_database.findById(videoId);
    if (video.id == 0) return;
    m_tagManager->assignToVideo(videoId, video.fileName);
    showDetails(item);
}

void MainWindow::selectTag(QTreeWidgetItem *item, int column)
{
    Q_UNUSED(column)
    if (!item) return;
    m_selectedTagId = item->data(0, Qt::UserRole).toLongLong();
    refreshVideos();
}

void MainWindow::refreshTags()
{
    if (!m_databaseReady || !m_tagManager) return;
    m_tagManager->refresh();
}

void MainWindow::showDetails(QListWidgetItem *item)
{
    if (!item) {
        m_selectedVideoPath.clear();
        m_editVideoNoteButton->setEnabled(false);
        m_details->setText(QStringLiteral("Select a video to view file info and tags."));
        for (QLabel *thumbnail : m_detailSampleLabels) {
            thumbnail->setText(QStringLiteral("Select a video"));
            thumbnail->setPixmap(QPixmap());
            thumbnail->setToolTip({});
        }
        return;
    }
    const qint64 id = item->data(Qt::UserRole).toLongLong();
    Video video = m_database.findById(id);
    if (video.id != id) return;
    m_selectedVideoPath = video.filePath;
    m_editVideoNoteButton->setEnabled(true);

    // Probe metadata off the UI thread so slow files cannot block selection.
    if (video.durationMs <= 0 && !video.filePath.isEmpty() && QFileInfo::exists(video.filePath)) {
        if (!m_metadataProbeIds.contains(id)) {
            m_metadataProbeIds.insert(id);
            auto *watcher = new QFutureWatcher<VideoMetadataProbeResult>(this);
            connect(watcher, &QFutureWatcher<VideoMetadataProbeResult>::finished, this,
                    [this, watcher, id] {
                const VideoMetadataProbeResult result = watcher->result();
                m_metadataProbeIds.remove(id);
                watcher->deleteLater();

                if (!result.error.isEmpty()) {
                    if (result.video.filePath == m_selectedVideoPath) {
                        statusBar()->showMessage(result.error);
                    }
                    return;
                }

                QString error;
                if (!m_database.updateVideoMetadata(result.video, &error)) {
                    qWarning() << "Could not cache video metadata:" << error;
                    if (result.video.filePath == m_selectedVideoPath) {
                        statusBar()->showMessage(QStringLiteral("Could not save video metadata: %1").arg(error));
                    }
                    return;
                }

                if (result.video.durationMs > 0 &&
                    result.video.filePath == m_selectedVideoPath) {
                    showDetails(m_videoItemsByPath.value(result.video.filePath, nullptr));
                }
            });
            watcher->setFuture(QtConcurrent::run([video] {
                return probeVideoMetadata(video);
            }));
        }
    }

    const QString tags = m_database.tagsForVideo(id).join(QStringLiteral(", "));
    const double sizeGb = static_cast<double>(video.fileSize) / (1024.0 * 1024.0 * 1024.0);

    // 再生時間（ミリ秒）を HH:mm:ss または mm:ss にフォーマット
    auto formatDuration = [](qint64 ms) {
        if (ms <= 0) return QStringLiteral("Unknown");
        qint64 totalSecs = ms / 1000;
        qint64 hours = totalSecs / 3600;
        qint64 mins = (totalSecs % 3600) / 60;
        qint64 secs = totalSecs % 60;
        if (hours > 0) {
            return QStringLiteral("%1:%2:%3")
                .arg(hours, 2, 10, QChar('0'))
                .arg(mins, 2, 10, QChar('0'))
                .arg(secs, 2, 10, QChar('0'));
        }
        return QStringLiteral("%1:%2")
            .arg(mins, 2, 10, QChar('0'))
            .arg(secs, 2, 10, QChar('0'));
    };

    const QString durationStr = formatDuration(video.durationMs);
    const QString resolutionStr = (video.width > 0 && video.height > 0)
        ? QStringLiteral("%1 × %2").arg(video.width).arg(video.height)
        : QStringLiteral("Unknown");
    const QString videoCodecStr = video.videoCodec.isEmpty() ? QStringLiteral("Unknown") : video.videoCodec;
    const QString audioCodecStr = video.audioCodec.isEmpty() ? QStringLiteral("Unknown") : video.audioCodec;
    const QString containerStr = video.containerFormat.isEmpty() ? QStringLiteral("Unknown") : video.containerFormat.toUpper();
    const QString favoriteStr = video.favorite ? QStringLiteral("Registered (★)") : QStringLiteral("Not Registered");
    const QString noteText = video.note.isEmpty()
        ? QStringLiteral("No note")
        : video.note.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"));

    m_details->setText(QStringLiteral(
        "<h2>%1</h2>"
        "<p><b>File Path:</b><br>%2</p>"
        "<hr>"
        "<p><b>Duration:</b> %3<br>"
        "<b>Resolution:</b> %4<br>"
        "<b>Format:</b> %5<br>"
        "<b>Video Codec:</b> %6<br>"
        "<b>Audio Codec:</b> %7<br>"
        "<b>File Size:</b> %8 GB<br>"
        "<b>Modified:</b> %9</p>"
        "<hr>"
        "<p><b>Favorite:</b> %10<br>"
        "<b>Play Count:</b> %11</p>"
        "<hr>"
        "<h3>Tags</h3><p>%12</p>")
        .arg(video.fileName.toHtmlEscaped(), video.filePath.toHtmlEscaped())
        .arg(durationStr)
        .arg(resolutionStr)
        .arg(containerStr.toHtmlEscaped())
        .arg(videoCodecStr.toHtmlEscaped())
        .arg(audioCodecStr.toHtmlEscaped())
        .arg(QString::number(sizeGb, 'f', 2))
        .arg(QDateTime::fromSecsSinceEpoch(video.fileMtime).toString(QStringLiteral("yyyy/MM/dd hh:mm")))
        .arg(favoriteStr)
        .arg(video.playCount)
        .arg(tags.isEmpty() ? QStringLiteral("Unknown") : tags.toHtmlEscaped())
        .append(QStringLiteral("<hr><h3>Note</h3><p>%1</p>").arg(noteText)));

    for (int index = 0; index < m_detailSampleLabels.size(); ++index) {
        QLabel *thumbnail = m_detailSampleLabels.at(index);
        thumbnail->setPixmap(QPixmap());
        thumbnail->setToolTip({});
        if (video.durationMs <= 0) {
            thumbnail->setText(QStringLiteral("Duration unavailable"));
            continue;
        }
        const QString cachedPath = ThumbnailService::sampledCachedPath(video.filePath, index);
        const QPixmap cachedThumbnail(cachedPath);
        if (cachedThumbnail.isNull()) {
            thumbnail->setText(QStringLiteral("Generating..."));
        } else {
            thumbnail->setText({});
            thumbnail->setPixmap(cachedThumbnail);
            thumbnail->setToolTip(cachedPath);
        }
    }
    if (video.durationMs > 0) {
        m_thumbnailService.generateSamples(video.filePath, video.durationMs);
    }
}

void MainWindow::editVideoNote()
{
    QListWidgetItem *item = m_videoList->currentItem();
    if (!item) return;

    const qint64 videoId = item->data(Qt::UserRole).toLongLong();
    const Video video = m_database.findById(videoId);
    if (video.id != videoId) return;

    bool accepted = false;
    const QString note = QInputDialog::getMultiLineText(
        this, QStringLiteral("Edit Note"),
        QStringLiteral("Note for %1:").arg(video.fileName),
        video.note, &accepted);
    if (!accepted) return;

    QString error;
    if (!m_database.updateVideoNote(videoId, note, &error)) {
        statusBar()->showMessage(QStringLiteral("Could not update video note: %1").arg(error));
        return;
    }

    refreshVideos();
    for (int row = 0; row < m_videoList->count(); ++row) {
        QListWidgetItem *updatedItem = m_videoList->item(row);
        if (updatedItem->data(Qt::UserRole).toLongLong() != videoId) continue;
        m_videoList->setCurrentItem(updatedItem);
        showDetails(updatedItem);
        return;
    }
    showDetails(nullptr);
}

void MainWindow::toggleFavorite()
{
    if (!m_databaseReady || !m_videoList->currentItem()) return;
    auto *item = m_videoList->currentItem();
    const qint64 id = item->data(Qt::UserRole).toLongLong();
    const Video video = m_database.findById(id);
    QString error;
    const bool newFavoriteState = !video.favorite;
    if (!m_database.setFavorite(id, newFavoriteState, &error)) {
        statusBar()->showMessage(QStringLiteral("Favorite update failed: %1").arg(error));
        return;
    }
    refreshVideos();
    statusBar()->showMessage(newFavoriteState ? QStringLiteral("Added to favorites (★)") : QStringLiteral("Removed from favorites"));
}

void MainWindow::playVideo(QListWidgetItem *item)
{
    if (!item) return;
    const qint64 id = item->data(Qt::UserRole).toLongLong();
    const Video video = m_database.findById(id);
    if (video.id == 0 || !QFileInfo::exists(video.filePath)) return;
    QString error;
    if (!m_database.incrementPlayCount(id, &error)) {
        statusBar()->showMessage(QStringLiteral("Play count update failed: %1").arg(error));
    }
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(video.filePath))) {
        statusBar()->showMessage(QStringLiteral("Failed to launch external player: %1").arg(video.filePath));
    }
}

void MainWindow::showScanResult(int count, bool complete, const QStringList &errors)
{
    QString cleanupError;
    // 不完全な走査では未検出ファイルを欠落と断定できないため、削除処理を行わない。
    const bool cleanupSucceeded = !complete || removeMissingVideosFromAvailableFolders(&cleanupError);
    if (!complete) {
        qWarning() << "Media scan incomplete:" << errors.size() << "error(s)";
    }
    QString refreshError;
    const bool refreshSucceeded = refreshVideoList(&refreshError);
    refreshTags();
    if (!complete) {
        QString message = QStringLiteral("Scan incomplete; missing-file cleanup was skipped. %1")
                              .arg(errors.join(QStringLiteral("; ")));
        if (!refreshSucceeded) {
            message += QStringLiteral(" Video list refresh failed: %1").arg(refreshError);
        }
        statusBar()->showMessage(message);
        return;
    }
    if (!cleanupSucceeded || !refreshSucceeded) {
        QStringList failures;
        if (!cleanupSucceeded) {
            failures.append(QStringLiteral("Missing-file cleanup failed: %1").arg(cleanupError));
        }
        if (!refreshSucceeded) {
            failures.append(QStringLiteral("Video list refresh failed: %1").arg(refreshError));
        }
        statusBar()->showMessage(
            QStringLiteral("Scan completed with errors. %1").arg(failures.join(QStringLiteral("; "))));
        return;
    }
    if (count == 0) {
        statusBar()->showMessage(QStringLiteral("Scan complete: no supported video files found"));
    } else {
        statusBar()->showMessage(QStringLiteral("Scan complete: %1 videos discovered").arg(count));
    }
}

bool MainWindow::removeVideosFromFolder(const QString &folder,
                                        const QStringList &remainingFolders,
                                        const QStringList &expectedVideoPaths, QString *error)
{
    bool succeeded = true;
    QList<VideoLightItem> videos;
    QString queryError;
    if (!listVideosToRemoveFromFolder(m_database, folder, remainingFolders, &videos,
                                      &queryError)) {
        if (error) {
            *error = QStringLiteral("Could not list videos for folder removal: %1")
                         .arg(queryError);
        }
        return false;
    }

    QStringList currentVideoPaths;
    currentVideoPaths.reserve(videos.size());
    for (const VideoLightItem &video : videos) {
        currentVideoPaths.append(video.filePath);
    }
    currentVideoPaths.sort();
    if (currentVideoPaths != expectedVideoPaths) {
        if (error) {
            *error = QStringLiteral(
                "The affected videos changed while the confirmation was open. Please try again.");
        }
        return false;
    }

    for (const VideoLightItem &video : videos) {
        QString deletionError;
        if (!m_database.deleteVideo(video.filePath, &deletionError)) {
            qWarning() << "Could not remove video from unregistered folder:" << deletionError;
            if (succeeded && error) *error = deletionError;
            succeeded = false;
            continue;
        }

        const QString thumbnailPath = ThumbnailService::cachedPath(video.filePath);
        if (QFileInfo::exists(thumbnailPath) && !QFile::remove(thumbnailPath)) {
            qWarning() << "Could not remove thumbnail for unregistered video";
        }
        m_thumbnailPaths.remove(video.filePath);
    }
    return succeeded;
}

bool MainWindow::removeMissingVideosFromAvailableFolders(QString *error)
{
    if (!m_databaseReady) {
        if (error) *error = QStringLiteral("Database is not available");
        return false;
    }

    struct RegisteredFolder
    {
        QString path;
        bool available;
    };

    QList<RegisteredFolder> registeredFolders;
    registeredFolders.reserve(m_folders.size());
    for (const QString &folder : m_folders) {
        const QString path = QDir::cleanPath(QFileInfo(folder).absoluteFilePath());
        const QDir directory(path);
        registeredFolders.append({path, directory.exists() && directory.isReadable()});
    }

    QList<VideoLightItem> videos;
    QString queryError;
    if (!m_database.searchVideosLight(&videos, {}, 0, false, 0, false, {}, -1, 0,
                                      &queryError)) {
        if (error) {
            *error = QStringLiteral("Could not list videos for missing-file cleanup: %1")
                         .arg(queryError);
        }
        return false;
    }
    for (const VideoLightItem &video : videos) {
        const QString filePath = QDir::cleanPath(QFileInfo(video.filePath).absoluteFilePath());
        int matchingFolder = -1;
        qsizetype longestMatch = -1;
        // 入れ子の登録フォルダーでは、最も深い一致先の可用性を優先する。
        for (int i = 0; i < registeredFolders.size(); ++i) {
            const RegisteredFolder &folder = registeredFolders.at(i);
            const QString relativePath = QDir::fromNativeSeparators(QDir(folder.path).relativeFilePath(filePath));
            if (relativePath == QStringLiteral("..") || relativePath.startsWith(QStringLiteral("../"))) continue;
            if (folder.path.size() > longestMatch) {
                matchingFolder = i;
                longestMatch = folder.path.size();
            }
        }

        if (matchingFolder < 0 || !registeredFolders.at(matchingFolder).available ||
            QFileInfo(filePath).isFile()) {
            continue;
        }

        QString error;
        if (!m_database.deleteVideo(video.filePath, &error)) {
            qWarning() << "Could not remove missing video record:" << error;
            continue;
        }

        const QString thumbnailPath = ThumbnailService::cachedPath(video.filePath);
        if (QFileInfo::exists(thumbnailPath) && !QFile::remove(thumbnailPath)) {
            qWarning() << "Could not remove thumbnail for missing video";
        }
        m_thumbnailPaths.remove(video.filePath);
    }
    return true;
}

#include <QStandardPaths>

void MainWindow::loadFolders()
{
    QSettings settings;
    const QString foldersKey = QStringLiteral("media/folders");
    const bool hasSavedFolderList = settings.contains(foldersKey);
    m_folders = settings.value(foldersKey).toStringList();

    const QString videosPath =
        QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);

    if (!hasSavedFolderList && m_folders.isEmpty() && !videosPath.isEmpty() &&
        QDir(videosPath).exists()) {
        m_folders.append(videosPath);
        saveFolders();
    }
    for (const QString &folder : m_folders)
        m_folderSelector->addItem(folder);

    if (!m_folders.isEmpty()) {
        m_currentFolder = m_folders.first();
        m_folderSelector->setCurrentIndex(0);
    }
    qInfo() << "Loaded media folder count:" << m_folders.size();
}

void MainWindow::saveFolders() const
{
    QSettings().setValue(QStringLiteral("media/folders"), m_folders);
}
