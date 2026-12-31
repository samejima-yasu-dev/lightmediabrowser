#include "ui/MainWindow.h"

#include <QApplication>
#include <QAbstractButton>
#include <QAction>
#include <QComboBox>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QDir>
#include <QFile>
#include <QInputDialog>
#include <QLabel>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTimer>
#include <QPushButton>
#include <QToolButton>
#include <QTreeWidget>
#include <QUuid>
#include <QtTest>

namespace
{
void scheduleMessageBoxResponse(QObject *context, QMessageBox::StandardButton response,
                                QString *text = nullptr, bool *shown = nullptr)
{
    QTimer::singleShot(0, context, [response, text, shown] {
        auto *messageBox = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!messageBox) return;
        if (text) *text = messageBox->text();
        if (shown) *shown = true;
        messageBox->button(response)->click();
    });
}
}

class MainWindowSmokeTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void startupAndFilterControlsAreWired();
    void themeSelectionAppliesAndPersists();
    void legacyThemeSettingIsPreserved();
    void tagDataImportAndExportActionsAreAvailable();
    void tagDataMenuIsAvailableFromSingleToolbarButton();
    void standardShortcutsAreRegistered();
    void videoNavigationShortcutsOnlyApplyToVideoList();
    void folderActionsAreDisabledDuringScan();
    void databaseQueryErrorsAreShownInsteadOfZeroResults();
    void videoNotesCanBeViewedAndEdited();
    void removingFolderCanBeCanceled();
    void removingFolderKeepsRegistrationWhenRemovalQueryFails();
    void removingFolderPreservesVideoCoveredBySymlinkAlias();
    void removingFolderRemovesVideosNotCoveredByAnotherFolder();
};

void MainWindowSmokeTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setApplicationName(QStringLiteral("LightMediaBrowserSmokeTest"));
    QCoreApplication::setOrganizationName(QStringLiteral("LightMediaBrowserTests"));
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    for (const QString &name : {QStringLiteral("database.sqlite"),
                                QStringLiteral("database.sqlite-wal"),
                                QStringLiteral("database.sqlite-shm")}) {
        QFile::remove(QDir(dataDir).filePath(name));
    }
}

void MainWindowSmokeTest::startupAndFilterControlsAreWired()
{
    MainWindow window;
    window.show();
    QCoreApplication::processEvents();

    auto *search = window.findChild<QLineEdit *>(QStringLiteral("searchLineEdit"));
    auto *folder = window.findChild<QComboBox *>(QStringLiteral("folderCombo"));
    auto *libraryFilter = window.findChild<QComboBox *>(QStringLiteral("libraryFilterCombo"));
    auto *duplicateFilter = window.findChild<QComboBox *>(QStringLiteral("duplicateFilterCombo"));
    auto *sort = window.findChild<QComboBox *>(QStringLiteral("sortSelectorCombo"));
    auto *plays = window.findChild<QSpinBox *>(QStringLiteral("minPlayCountSpin"));
    auto *refreshTimer = window.findChild<QTimer *>(QStringLiteral("libraryRefreshTimer"));
    auto *tags = window.findChild<QTreeWidget *>(QStringLiteral("tagTree"));
    auto *videos = window.findChild<QListWidget *>(QStringLiteral("videoList"));

    QVERIFY(search);
    QVERIFY(folder);
    QVERIFY(libraryFilter);
    QVERIFY(duplicateFilter);
    QVERIFY(sort);
    QVERIFY(plays);
    QVERIFY(refreshTimer);
    QVERIFY(refreshTimer->isSingleShot());
    QCOMPARE(refreshTimer->interval(), 250);
    QVERIFY(tags);
    QVERIFY(videos);

    search->setText(QStringLiteral("offscreen-smoke-no-match"));
    QTest::qWait(300);
    libraryFilter->setCurrentIndex(1);
    duplicateFilter->setCurrentIndex(1);
    sort->setCurrentIndex(2);
    plays->setValue(1);
    QCoreApplication::processEvents();

    QCOMPARE(search->text(), QStringLiteral("offscreen-smoke-no-match"));
    QCOMPARE(libraryFilter->currentIndex(), 1);
    QCOMPARE(duplicateFilter->currentIndex(), 1);
    QCOMPARE(sort->currentIndex(), 2);
    QCOMPARE(plays->value(), 1);
}

void MainWindowSmokeTest::themeSelectionAppliesAndPersists()
{
    QSettings settings;
    const QString themeKey = QStringLiteral("ui/theme");
    const QString legacyThemeKey = QStringLiteral("ui/darkTheme");
    const bool hadTheme = settings.contains(themeKey);
    const QVariant previousTheme = settings.value(themeKey);
    const bool hadLegacyTheme = settings.contains(legacyThemeKey);
    const QVariant previousLegacyTheme = settings.value(legacyThemeKey);
    settings.remove(themeKey);
    settings.remove(legacyThemeKey);

    {
        MainWindow window;
        auto *theme = window.findChild<QComboBox *>(QStringLiteral("themeCombo"));
        QVERIFY(theme);
        QCOMPARE(theme->count(), 4);
        QCOMPARE(theme->currentData().toString(), QStringLiteral("dark"));
        QVERIFY(window.styleSheet().contains(QStringLiteral("#171a1d")));

        for (const QString &themeId : {QStringLiteral("light"),
                                        QStringLiteral("warm"),
                                        QStringLiteral("ocean")}) {
            const int themeIndex = theme->findData(themeId);
            QVERIFY(themeIndex >= 0);
            theme->setCurrentIndex(themeIndex);
            QCOMPARE(theme->currentData().toString(), themeId);
            QCOMPARE(settings.value(themeKey).toString(), themeId);
            QVERIFY(!window.styleSheet().contains(QStringLiteral("{{")));
        }

        QCOMPARE(settings.value(themeKey).toString(), QStringLiteral("ocean"));
        QVERIFY(window.styleSheet().contains(QStringLiteral("#101a28")));
    }

    {
        MainWindow window;
        auto *theme = window.findChild<QComboBox *>(QStringLiteral("themeCombo"));
        QVERIFY(theme);
        QCOMPARE(theme->currentData().toString(), QStringLiteral("ocean"));
    }

    if (hadTheme) settings.setValue(themeKey, previousTheme);
    else settings.remove(themeKey);
    if (hadLegacyTheme) settings.setValue(legacyThemeKey, previousLegacyTheme);
    else settings.remove(legacyThemeKey);
}

void MainWindowSmokeTest::legacyThemeSettingIsPreserved()
{
    QSettings settings;
    const QString themeKey = QStringLiteral("ui/theme");
    const QString legacyThemeKey = QStringLiteral("ui/darkTheme");
    const bool hadTheme = settings.contains(themeKey);
    const QVariant previousTheme = settings.value(themeKey);
    const bool hadLegacyTheme = settings.contains(legacyThemeKey);
    const QVariant previousLegacyTheme = settings.value(legacyThemeKey);
    settings.remove(themeKey);
    settings.setValue(legacyThemeKey, false);

    MainWindow window;
    auto *theme = window.findChild<QComboBox *>(QStringLiteral("themeCombo"));
    QVERIFY(theme);
    QCOMPARE(theme->currentData().toString(), QStringLiteral("light"));

    if (hadTheme) settings.setValue(themeKey, previousTheme);
    else settings.remove(themeKey);
    if (hadLegacyTheme) settings.setValue(legacyThemeKey, previousLegacyTheme);
    else settings.remove(legacyThemeKey);
}

void MainWindowSmokeTest::tagDataImportAndExportActionsAreAvailable()
{
    MainWindow window;

    QAction *exportAction = window.findChild<QAction *>(QStringLiteral("exportTagDataAction"));
    QAction *importAction = window.findChild<QAction *>(QStringLiteral("importTagDataAction"));
    QVERIFY(exportAction);
    QVERIFY(importAction);
}

void MainWindowSmokeTest::tagDataMenuIsAvailableFromSingleToolbarButton()
{
    MainWindow window;
    auto *tagDataButton = window.findChild<QToolButton *>(QStringLiteral("tagDataButton"));

    QVERIFY(tagDataButton);
    QCOMPARE(tagDataButton->popupMode(), QToolButton::InstantPopup);
    QVERIFY(tagDataButton->menu());
    QCOMPARE(tagDataButton->menu()->actions().size(), 2);
    QVERIFY(window.menuBar()->actions().isEmpty());
}

void MainWindowSmokeTest::standardShortcutsAreRegistered()
{
    MainWindow window;

    const QList<QPair<QString, QKeySequence>> expected = {
        {QStringLiteral("focusSearchAction"), QKeySequence(QKeySequence::Find)},
        {QStringLiteral("addFolderAction"), QKeySequence(QKeySequence::Open)},
        {QStringLiteral("scanLibraryAction"), QKeySequence(Qt::Key_F5)},
        {QStringLiteral("playSelectedAction"), QKeySequence(Qt::Key_Space)},
        {QStringLiteral("previousVideoAction"), QKeySequence(Qt::Key_Left)},
        {QStringLiteral("nextVideoAction"), QKeySequence(Qt::Key_Right)},
        {QStringLiteral("exitFullscreenAction"), QKeySequence(Qt::Key_Escape)},
    };

    for (const auto &[objectName, shortcut] : expected) {
        QAction *action = window.findChild<QAction *>(objectName);
        QVERIFY2(action, qPrintable(QStringLiteral("Missing shortcut action: %1").arg(objectName)));
        QCOMPARE(action->shortcut(), shortcut);
    }
}

void MainWindowSmokeTest::videoNavigationShortcutsOnlyApplyToVideoList()
{
    MainWindow window;
    auto *tags = window.findChild<QTreeWidget *>(QStringLiteral("tagTree"));
    auto *videos = window.findChild<QListWidget *>(QStringLiteral("videoList"));
    auto *previousAction = window.findChild<QAction *>(QStringLiteral("previousVideoAction"));
    auto *nextAction = window.findChild<QAction *>(QStringLiteral("nextVideoAction"));
    QVERIFY(tags);
    QVERIFY(videos);
    QVERIFY(previousAction);
    QVERIFY(nextAction);

    QSignalSpy previousTriggered(previousAction, &QAction::triggered);
    QSignalSpy nextTriggered(nextAction, &QAction::triggered);
    window.show();
    QCoreApplication::processEvents();

    tags->setFocus();
    QTest::keyClick(tags, Qt::Key_Left);
    QTest::keyClick(tags, Qt::Key_Right);
    QCOMPARE(previousTriggered.count(), 0);
    QCOMPARE(nextTriggered.count(), 0);

    videos->setFocus();
    QTest::keyClick(videos, Qt::Key_Left);
    QTest::keyClick(videos, Qt::Key_Right);
    QCOMPARE(previousTriggered.count(), 1);
    QCOMPARE(nextTriggered.count(), 1);
}

void MainWindowSmokeTest::folderActionsAreDisabledDuringScan()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    for (int index = 0; index < 5000; ++index) {
        QVERIFY(QDir().mkpath(temporaryDirectory.filePath(QString::number(index))));
    }

    QSettings settings;
    const QString foldersKey = QStringLiteral("media/folders");
    const bool hadFolders = settings.contains(foldersKey);
    const QVariant previousFolders = settings.value(foldersKey);
    settings.setValue(foldersKey, QStringList{temporaryDirectory.path()});

    {
        MainWindow window;
        auto *addFolder = window.findChild<QAction *>(QStringLiteral("addFolderAction"));
        auto *scan = window.findChild<QAction *>(QStringLiteral("scanLibraryAction"));
        auto *removeFolder = window.findChild<QAction *>(QStringLiteral("removeFolderAction"));
        auto *folderSelector = window.findChild<QComboBox *>(QStringLiteral("folderCombo"));
        QVERIFY(addFolder);
        QVERIFY(scan);
        QVERIFY(removeFolder);
        QVERIFY(folderSelector);

        QTRY_VERIFY_WITH_TIMEOUT(!scan->isEnabled(), 5000);
        QVERIFY(!addFolder->isEnabled());
        QVERIFY(!removeFolder->isEnabled());
        QVERIFY(!folderSelector->isEnabled());
        QTRY_VERIFY_WITH_TIMEOUT(scan->isEnabled(), 10000);
        QVERIFY(addFolder->isEnabled());
        QVERIFY(removeFolder->isEnabled());
        QVERIFY(folderSelector->isEnabled());
    }

    if (hadFolders) settings.setValue(foldersKey, previousFolders);
    else settings.remove(foldersKey);
}

void MainWindowSmokeTest::databaseQueryErrorsAreShownInsteadOfZeroResults()
{
    const QString previousApplicationName = QCoreApplication::applicationName();
    const QString applicationName = QStringLiteral("LightMediaBrowserQueryErrorTest-%1")
        .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    QCoreApplication::setApplicationName(applicationName);

    bool databaseOpened = false;
    bool videosTableDropped = false;
    bool refreshInvoked = false;
    bool foundStatusBar = false;
    QString statusMessage;
    const QString dataDirectory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    {
        MainWindow window;
        auto *statusBar = window.findChild<QStatusBar *>();
        foundStatusBar = statusBar;

        const QString connectionName = QStringLiteral("query-error-test");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(
                QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(dataDirectory + QStringLiteral("/database.sqlite"));
            databaseOpened = database.open();
            if (databaseOpened) {
                QSqlQuery query(database);
                videosTableDropped = query.exec(QStringLiteral("DROP TABLE videos"));
                database.close();
            }
        }
        QSqlDatabase::removeDatabase(connectionName);

        if (videosTableDropped) {
            refreshInvoked = QMetaObject::invokeMethod(
                &window, "refreshVideos", Qt::DirectConnection);
        }
        if (statusBar) statusMessage = statusBar->currentMessage();
    }

    QCoreApplication::setApplicationName(previousApplicationName);
    if (!dataDirectory.isEmpty()) QDir(dataDirectory).removeRecursively();

    QVERIFY(databaseOpened);
    QVERIFY(videosTableDropped);
    QVERIFY(refreshInvoked);
    QVERIFY(foundStatusBar);
    QVERIFY2(statusMessage.contains(QStringLiteral("no such table: videos")),
             qPrintable(statusMessage));
}

void MainWindowSmokeTest::videoNotesCanBeViewedAndEdited()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString fileName = QStringLiteral("editable-note-%1.mp4").arg(
        QUuid::createUuid().toString(QUuid::WithoutBraces));
    const QString filePath = temporaryDirectory.filePath(fileName);
    QFile file(filePath);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();

    const QString initialNote = QStringLiteral("note imported with %1 placeholder");
    const QString editedNote = QStringLiteral("note edited with %1 placeholder");
    {
        Database database;
        QString error;
        QVERIFY2(database.open(&error), qPrintable(error));
        Video video;
        video.filePath = filePath;
        video.fileName = fileName;
        QVERIFY2(database.upsertVideo(video, &error), qPrintable(error));
        const QList<Video> insertedVideos = database.searchVideos(fileName);
        QCOMPARE(insertedVideos.size(), 1);
        QVERIFY2(database.updateVideoNote(insertedVideos.first().id, initialNote, &error),
                 qPrintable(error));
    }

    QSettings settings;
    const QString foldersKey = QStringLiteral("media/folders");
    const bool hadFolders = settings.contains(foldersKey);
    const QVariant previousFolders = settings.value(foldersKey);
    settings.setValue(foldersKey, QStringList{});

    {
        MainWindow window;
        auto *search = window.findChild<QLineEdit *>(QStringLiteral("searchLineEdit"));
        auto *videos = window.findChild<QListWidget *>(QStringLiteral("videoList"));
        auto *details = window.findChild<QLabel *>(QStringLiteral("videoDetailsLabel"));
        auto *editNoteButton = window.findChild<QPushButton *>(
            QStringLiteral("editVideoNoteButton"));
        QVERIFY(search);
        QVERIFY(videos);
        QVERIFY(details);
        QVERIFY(editNoteButton);

        search->setText(fileName);
        QVERIFY(QMetaObject::invokeMethod(&window, "refreshVideos", Qt::DirectConnection));
        QCOMPARE(videos->count(), 1);
        videos->setCurrentRow(0);
        QTRY_VERIFY_WITH_TIMEOUT(details->text().contains(initialNote), 2000);
        QTRY_VERIFY_WITH_TIMEOUT(editNoteButton->isEnabled(), 2000);
        videos->setCurrentRow(0);
        QVERIFY(videos->currentItem());

        bool editDialogHandled = false;
        QString editDialogTitle;
        QTimer::singleShot(0, &window, [editedNote, &editDialogHandled, &editDialogTitle] {
            auto *dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            editDialogHandled = true;
            editDialogTitle = dialog->windowTitle();
            dialog->setTextValue(editedNote);
            dialog->accept();
        });
        editNoteButton->click();

        QVERIFY(editDialogHandled);
        QCOMPARE(editDialogTitle, QStringLiteral("Edit Note"));
        QSqlQuery noteQuery(QSqlDatabase::database(QStringLiteral("lightmediabrowser")));
        QVERIFY(noteQuery.prepare(QStringLiteral("SELECT note FROM videos WHERE file_path=?")));
        noteQuery.addBindValue(filePath);
        QVERIFY(noteQuery.exec());
        QVERIFY(noteQuery.next());
        QCOMPARE(noteQuery.value(0).toString(), editedNote);
        QTRY_VERIFY_WITH_TIMEOUT(details->text().contains(editedNote), 2000);
        search->setText(editedNote);
        QVERIFY(QMetaObject::invokeMethod(&window, "refreshVideos", Qt::DirectConnection));
        QCOMPARE(videos->count(), 1);
    }

    if (hadFolders) settings.setValue(foldersKey, previousFolders);
    else settings.remove(foldersKey);
}

void MainWindowSmokeTest::removingFolderCanBeCanceled()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString folder = temporaryDirectory.filePath(QStringLiteral("cancel-folder"));
    QVERIFY(QDir().mkpath(folder));

    QSettings settings;
    const QString foldersKey = QStringLiteral("media/folders");
    const bool hadFolders = settings.contains(foldersKey);
    const QVariant previousFolders = settings.value(foldersKey);
    settings.setValue(foldersKey, QStringList{folder});

    MainWindow window;
    auto *folders = window.findChild<QComboBox *>(QStringLiteral("folderCombo"));
    QObject timerContext;
    bool confirmationShown = false;
    QString confirmationText;
    scheduleMessageBoxResponse(&timerContext, QMessageBox::Cancel, &confirmationText,
                               &confirmationShown);
    const bool removeInvoked = QMetaObject::invokeMethod(
        &window, "removeFolder", Qt::DirectConnection);
    const bool folderStillRegistered = folders && folders->findText(folder) >= 0;
    const bool folderStillSaved = settings.value(foldersKey).toStringList().contains(folder);

    if (hadFolders) settings.setValue(foldersKey, previousFolders);
    else settings.remove(foldersKey);

    QVERIFY(removeInvoked);
    QVERIFY(confirmationShown);
    QVERIFY(confirmationText.contains(QStringLiteral("No video records will be removed")));
    QVERIFY(confirmationText.contains(QStringLiteral("Original video files will not be deleted")));
    QVERIFY(folderStillRegistered);
    QVERIFY(folderStillSaved);
}

void MainWindowSmokeTest::removingFolderKeepsRegistrationWhenRemovalQueryFails()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString folder = temporaryDirectory.filePath(QStringLiteral("query-error-folder"));
    QVERIFY(QDir().mkpath(folder));

    const QString previousApplicationName = QCoreApplication::applicationName();
    const QString applicationName = QStringLiteral("LightMediaBrowserRemovalErrorTest-%1")
        .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    QCoreApplication::setApplicationName(applicationName);

    bool databaseInitialized = false;
    bool databaseOpened = false;
    bool videosTableDropped = false;
    bool confirmationShown = false;
    bool removeInvoked = false;
    bool folderStillRegistered = false;
    bool folderStillSaved = false;
    QString confirmationText;
    QString statusMessage;
    const QString dataDirectory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    {
        Database database;
        QString error;
        databaseInitialized = database.open(&error);
    }

    {
        QSettings settings;
        const QString foldersKey = QStringLiteral("media/folders");
        settings.setValue(foldersKey, QStringList{folder});

        MainWindow window;
        auto *folders = window.findChild<QComboBox *>(QStringLiteral("folderCombo"));
        QObject timerContext;
        QTimer::singleShot(0, &timerContext, [&] {
            auto *messageBox = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!messageBox) return;

            const QString connectionName = QStringLiteral("removal-query-error-test");
            {
                QSqlDatabase database = QSqlDatabase::addDatabase(
                    QStringLiteral("QSQLITE"), connectionName);
                database.setDatabaseName(dataDirectory + QStringLiteral("/database.sqlite"));
                databaseOpened = database.open();
                if (databaseOpened) {
                    QSqlQuery query(database);
                    videosTableDropped = query.exec(QStringLiteral("DROP TABLE videos"));
                    database.close();
                }
            }
            QSqlDatabase::removeDatabase(connectionName);

            confirmationText = messageBox->text();
            confirmationShown = true;
            if (auto *yesButton = messageBox->button(QMessageBox::Yes)) yesButton->click();
        });

        removeInvoked = QMetaObject::invokeMethod(
            &window, "removeFolder", Qt::DirectConnection);
        folderStillRegistered = folders && folders->findText(folder) >= 0;
        folderStillSaved = settings.value(foldersKey).toStringList().contains(folder);
        if (auto *statusBar = window.findChild<QStatusBar *>()) {
            statusMessage = statusBar->currentMessage();
        }
        settings.remove(foldersKey);
    }

    QCoreApplication::setApplicationName(previousApplicationName);
    if (!dataDirectory.isEmpty()) QDir(dataDirectory).removeRecursively();

    QVERIFY(databaseInitialized);
    QVERIFY(databaseOpened);
    QVERIFY(videosTableDropped);
    QVERIFY(confirmationShown);
    QVERIFY(confirmationText.contains(QStringLiteral("No video records will be removed")));
    QVERIFY(removeInvoked);
    QVERIFY(folderStillRegistered);
    QVERIFY(folderStillSaved);
    QVERIFY(statusMessage.contains(QStringLiteral("no such table: videos")));
}

void MainWindowSmokeTest::removingFolderPreservesVideoCoveredBySymlinkAlias()
{
#if !defined(Q_OS_UNIX)
    QSKIP("Symbolic-link directory coverage is tested on Unix platforms.");
#else
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    const QString realFolder = temporaryDirectory.filePath(QStringLiteral("real"));
    const QString symlinkFolder = temporaryDirectory.filePath(QStringLiteral("alias"));
    QVERIFY(QDir().mkpath(realFolder));
    const QString realVideoPath = QDir(realFolder).filePath(QStringLiteral("shared.mp4"));
    QFile videoFile(realVideoPath);
    QVERIFY(videoFile.open(QIODevice::WriteOnly));
    videoFile.close();
    QVERIFY(QFile::link(realFolder, symlinkFolder));

    const QString symlinkVideoPath = QDir(symlinkFolder).filePath(QStringLiteral("shared.mp4"));
    QVERIFY(QFile::exists(symlinkVideoPath));

    {
        Database database;
        QString error;
        QVERIFY2(database.open(&error), qPrintable(error));
        Video video;
        video.filePath = symlinkVideoPath;
        video.fileName = QStringLiteral("shared.mp4");
        video.favorite = true;
        QVERIFY2(database.upsertVideos({video}, &error), qPrintable(error));
    }

    QSettings settings;
    const QString foldersKey = QStringLiteral("media/folders");
    const bool hadFolders = settings.contains(foldersKey);
    const QVariant previousFolders = settings.value(foldersKey);
    settings.setValue(foldersKey, QStringList{symlinkFolder, realFolder});

    MainWindow window;
    auto *videos = window.findChild<QListWidget *>(QStringLiteral("videoList"));
    QObject timerContext;
    bool confirmationShown = false;
    QString confirmationText;
    const bool foundVideoList = videos;
    const int initialVideoCount = videos ? videos->count() : 0;
    scheduleMessageBoxResponse(&timerContext, QMessageBox::Yes, &confirmationText,
                               &confirmationShown);
    const bool removedFolder = videos
        && QMetaObject::invokeMethod(&window, "removeFolder", Qt::DirectConnection);
    const int remainingVideoCount = videos ? videos->count() : 0;

    if (hadFolders) settings.setValue(foldersKey, previousFolders);
    else settings.remove(foldersKey);

    QVERIFY(foundVideoList);
    QVERIFY(confirmationShown);
    QVERIFY(confirmationText.contains(QStringLiteral("No video records will be removed")));
    QCOMPARE(initialVideoCount, 1);
    QVERIFY(removedFolder);
    QCOMPARE(remainingVideoCount, 1);
#endif
}

void MainWindowSmokeTest::removingFolderRemovesVideosNotCoveredByAnotherFolder()
{
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    const QString removedFolder = temporaryDirectory.filePath(QStringLiteral("removed"));
    const QString nestedFolder = QDir(removedFolder).filePath(QStringLiteral("nested"));
    const QString keptFolder = temporaryDirectory.filePath(QStringLiteral("kept"));
    QVERIFY(QDir().mkpath(nestedFolder));
    QVERIFY(QDir().mkpath(keptFolder));

    const QString removedVideoPath = QDir(removedFolder).filePath(QStringLiteral("removed.mp4"));
    const QString nestedVideoPath = QDir(nestedFolder).filePath(QStringLiteral("nested.mp4"));
    const QString keptVideoPath = QDir(keptFolder).filePath(QStringLiteral("kept.mp4"));
    for (const QString &path : {removedVideoPath, nestedVideoPath, keptVideoPath}) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
    }

    QSettings settings;
    settings.setValue(QStringLiteral("media/folders"),
                      QStringList{removedFolder, nestedFolder, keptFolder});

    {
        Database database;
        QString error;
        QVERIFY2(database.open(&error), qPrintable(error));
        Video removedVideo;
        removedVideo.filePath = removedVideoPath;
        removedVideo.fileName = QStringLiteral("removed.mp4");
        Video nestedVideo;
        nestedVideo.filePath = nestedVideoPath;
        nestedVideo.fileName = QStringLiteral("nested.mp4");
        Video keptVideo;
        keptVideo.filePath = keptVideoPath;
        keptVideo.fileName = QStringLiteral("kept.mp4");
        QVERIFY2(database.upsertVideos({removedVideo, nestedVideo, keptVideo}, &error),
                 qPrintable(error));
    }

    MainWindow window;
    auto *videos = window.findChild<QListWidget *>(QStringLiteral("videoList"));
    QVERIFY(videos);
    QCOMPARE(videos->count(), 3);

    bool confirmationShown = false;
    QString confirmationText;
    QObject timerContext;
    scheduleMessageBoxResponse(&timerContext, QMessageBox::Yes, &confirmationText,
                               &confirmationShown);
    QVERIFY(QMetaObject::invokeMethod(&window, "removeFolder", Qt::DirectConnection));

    QVERIFY(confirmationShown);
    QVERIFY(confirmationText.contains(QStringLiteral("1 video record will be removed")));
    QVERIFY(confirmationText.contains(
        QStringLiteral("its tags, notes, favorites, and play count")));
    QVERIFY2(!settings.value(QStringLiteral("media/folders")).toStringList()
                  .contains(removedFolder),
             qPrintable(window.statusBar()->currentMessage()));
    QCOMPARE(videos->count(), 2);
    QStringList visibleVideos;
    for (int i = 0; i < videos->count(); ++i) {
        visibleVideos.append(videos->item(i)->text().section(QLatin1Char('\n'), 0, 0));
    }
    QVERIFY(!visibleVideos.contains(QStringLiteral("removed.mp4")));
    QVERIFY(visibleVideos.contains(QStringLiteral("nested.mp4")));
    QVERIFY(visibleVideos.contains(QStringLiteral("kept.mp4")));

    Video staleScanResult;
    staleScanResult.filePath = removedVideoPath;
    staleScanResult.fileName = QStringLiteral("removed.mp4");
    const QList<Video> staleScanResults{staleScanResult};
    QVERIFY(QMetaObject::invokeMethod(&window, "registerScannedVideos", Qt::DirectConnection,
                                      Q_ARG(QList<Video>, staleScanResults)));
    QVERIFY(QMetaObject::invokeMethod(&window, "refreshVideos", Qt::DirectConnection));
    QCOMPARE(videos->count(), 2);

    settings.remove(QStringLiteral("media/folders"));
}

QTEST_MAIN(MainWindowSmokeTest)
#include "MainWindowSmokeTest.moc"
