#include "ui/MainWindow.h"

#include <QApplication>
#include <QAction>
#include <QComboBox>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>
#include <QtTest>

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
    void removingFolderRemovesVideosNotCoveredByAnotherFolder();
};

void MainWindowSmokeTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setApplicationName(QStringLiteral("LightMediaBrowserSmokeTest"));
    QCoreApplication::setOrganizationName(QStringLiteral("LightMediaBrowserTests"));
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
    auto *tags = window.findChild<QTreeWidget *>(QStringLiteral("tagTree"));
    auto *videos = window.findChild<QListWidget *>(QStringLiteral("videoList"));

    QVERIFY(search);
    QVERIFY(folder);
    QVERIFY(libraryFilter);
    QVERIFY(duplicateFilter);
    QVERIFY(sort);
    QVERIFY(plays);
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

    QVERIFY(QMetaObject::invokeMethod(&window, "removeFolder", Qt::DirectConnection));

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
