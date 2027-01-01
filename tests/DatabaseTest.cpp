#include "database/Database.h"

#include <QCoreApplication>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUuid>
#include <QDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

class DatabaseTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void batchUpsertAddsAndUpdatesVideos();
    void batchUpsertRollsBackWhenAnyVideoFails();
    void lightVideoQueriesReportDatabaseErrors();
    void lightVideoPageReturnsCountAndResults();
    void literalSearchEscapesLikeMetacharacters();
    void trigramIndexBackfillIsExplicit();
    void trigramSearchIndexBackfillsAndTracksMutations();
    void noteCanBeUpdatedAndSearched();
    void duplicateFilterMatchesFileSizeOrFileName();
    void futureSchemaVersionIsRejected();
    void initialSchemaMigratesToCurrentVersion();
    void pageSortIndexMigratesExistingDatabase();
    void declaredCurrentSchemaMissingTablesIsRejected();
    void tagDataImportUpdatesMatchedVideoAndExportPreservesIt();
    void tagDataImportSkipsVideosWithDifferentPaths();
    void invalidTagDataImportDoesNotModifyDatabase();
};

void DatabaseTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QCoreApplication::setApplicationName(QStringLiteral("LightMediaBrowserDatabaseTest"));
    QCoreApplication::setOrganizationName(QStringLiteral("LightMediaBrowserTests"));
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    for (const QString &name : {QStringLiteral("database.sqlite"),
                                QStringLiteral("database.sqlite-wal"),
                                QStringLiteral("database.sqlite-shm")}) {
        QFile::remove(QDir(dataDir).filePath(name));
    }
}

void DatabaseTest::batchUpsertAddsAndUpdatesVideos()
{
    Database database;
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));

    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString marker = QStringLiteral("batch-%1").arg(
        QUuid::createUuid().toString(QUuid::WithoutBraces));
    const QString firstPath = temporaryDirectory.filePath(QStringLiteral("first.mp4"));
    const QString secondPath = temporaryDirectory.filePath(QStringLiteral("second.mp4"));
    const QString thirdPath = temporaryDirectory.filePath(QStringLiteral("third.mp4"));

    Video first;
    first.filePath = firstPath;
    first.fileName = marker + QStringLiteral("-first.mp4");
    first.fileSize = 100;

    Video second;
    second.filePath = secondPath;
    second.fileName = marker + QStringLiteral("-second.mp4");
    second.fileSize = 200;

    QVERIFY2(database.upsertVideos({first, second}, &error), qPrintable(error));

    first.fileName = marker + QStringLiteral("-renamed.mp4");
    first.fileSize = 300;
    Video third;
    third.filePath = thirdPath;
    third.fileName = marker + QStringLiteral("-third.mp4");
    third.fileSize = 400;
    QVERIFY2(database.upsertVideos({first, third}, &error), qPrintable(error));

    QList<VideoLightItem> videos;
    QVERIFY2(database.searchVideosLight(&videos, marker, 0, false, 0, false, {}, -1, 0, &error),
             qPrintable(error));
    QCOMPARE(videos.size(), 3);
    bool foundUpdatedVideo = false;
    for (const VideoLightItem &video : videos) {
        if (video.filePath == firstPath) {
            QCOMPARE(video.fileName, marker + QStringLiteral("-renamed.mp4"));
            QCOMPARE(video.fileSize, qint64(300));
            foundUpdatedVideo = true;
        }
    }
    QVERIFY(foundUpdatedVideo);
}

void DatabaseTest::batchUpsertRollsBackWhenAnyVideoFails()
{
    Database database;
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));

    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString marker = QStringLiteral("rollback-%1").arg(
        QUuid::createUuid().toString(QUuid::WithoutBraces));

    Video valid;
    valid.filePath = temporaryDirectory.filePath(QStringLiteral("valid.mp4"));
    valid.fileName = marker + QStringLiteral("-valid.mp4");

    Video invalid;
    invalid.filePath = temporaryDirectory.filePath(QStringLiteral("invalid.mp4"));

    QVERIFY(!database.upsertVideos({valid, invalid}, &error));
    QVERIFY(!error.isEmpty());
    int count = -1;
    QVERIFY2(database.countVideosLight(&count, marker, 0, false, 0, false, &error),
             qPrintable(error));
    QCOMPARE(count, 0);
    QList<VideoLightItem> noResults;
    QVERIFY2(database.searchVideosLight(&noResults, marker, 0, false, 0, false,
                                        {}, -1, 0, &error),
             qPrintable(error));
    QVERIFY(noResults.isEmpty());
}

void DatabaseTest::lightVideoQueriesReportDatabaseErrors()
{
    Database database;
    QList<VideoLightItem> videos{{}};
    QString error;

    QVERIFY(!database.searchVideosLight(&videos, {}, 0, false, 0, false, {}, -1, 0, &error));
    QVERIFY(videos.isEmpty());
    QVERIFY(!error.isEmpty());

    int count = -1;
    error.clear();
    QVERIFY(!database.countVideosLight(&count, {}, 0, false, 0, false, &error));
    QCOMPARE(count, 0);
    QVERIFY(!error.isEmpty());
}

void DatabaseTest::lightVideoPageReturnsCountAndResults()
{
    Database database;
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));

    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString marker = QStringLiteral("combined-page-%1")
                               .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));

    Video first;
    first.filePath = temporaryDirectory.filePath(QStringLiteral("first.mp4"));
    first.fileName = marker + QStringLiteral("-first.mp4");
    first.fileSize = 100;
    Video second;
    second.filePath = temporaryDirectory.filePath(QStringLiteral("second.mp4"));
    second.fileName = marker + QStringLiteral("-second.mp4");
    second.fileSize = 200;
    Video other;
    other.filePath = temporaryDirectory.filePath(QStringLiteral("other.mp4"));
    other.fileName = QStringLiteral("unrelated-other.mp4");

    QVERIFY2(database.upsertVideos({first, second, other}, &error), qPrintable(error));

    VideoLightPage page;
    QVERIFY2(database.queryVideoLightPage(&page, marker, 0, false, 0, false,
                                          QStringLiteral("name"), 1, 0, &error),
             qPrintable(error));
    QCOMPARE(page.totalCount, 2);
    QCOMPARE(page.items.size(), 1);
}

void DatabaseTest::trigramIndexBackfillIsExplicit()
{
    const QString filePath = QDir::temp().filePath(
        QStringLiteral("async-trigram-%1.mp4")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
    const QString name = QStringLiteral("async-index-%1.mp4").arg(
        QUuid::createUuid().toString(QUuid::WithoutBraces));

    {
        Database database;
        QString error;
        QVERIFY2(database.open(&error), qPrintable(error));
        Video video;
        video.filePath = filePath;
        video.fileName = name;
        QVERIFY2(database.upsertVideo(video, &error), qPrintable(error));
        QSqlDatabase connection = QSqlDatabase::database(QStringLiteral("lightmediabrowser"));
        QSqlQuery query(connection);
        QVERIFY2(query.exec(QStringLiteral("DROP TABLE IF EXISTS video_search_fts")),
                 qPrintable(query.lastError().text()));
    }

    Database database;
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));
    QSqlDatabase connection = QSqlDatabase::database(QStringLiteral("lightmediabrowser"));
    QSqlQuery indexProbe(connection);
    QVERIFY(indexProbe.exec(QStringLiteral(
        "SELECT 1 FROM sqlite_master WHERE type='table' AND name='video_search_fts'")));
    QVERIFY(!indexProbe.next());

    QList<qint64> totals;
    const TrigramSearchIndexBuildResult result = Database::buildTrigramSearchIndex(
        [&totals](qint64 completed, qint64 total) {
            totals.append(total);
        });
    QVERIFY2(result.success, qPrintable(result.error));
    QVERIFY(database.activateTrigramSearchIndex());
    QList<VideoLightItem> matches;
    QVERIFY2(database.searchVideosLight(&matches, name, 0, false, 0, false,
                                        {}, -1, 0, &error),
             qPrintable(error));
    QCOMPARE(matches.size(), 1);
    QVERIFY(!totals.isEmpty());
}

void DatabaseTest::literalSearchEscapesLikeMetacharacters()
{
    Database database;
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));

    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString suffix = QUuid::createUuid().toString(QUuid::WithoutBraces);

    Video literalPercent;
    literalPercent.filePath = temporaryDirectory.filePath(QStringLiteral("literal-percent.mp4"));
    literalPercent.fileName = QStringLiteral("literal%marker-%1.mp4").arg(suffix);
    Video percentWildcardMatch;
    percentWildcardMatch.filePath = temporaryDirectory.filePath(QStringLiteral("percent-wildcard.mp4"));
    percentWildcardMatch.fileName = QStringLiteral("literalXmarker-%1.mp4").arg(suffix);
    Video literalUnderscore;
    literalUnderscore.filePath = temporaryDirectory.filePath(QStringLiteral("literal-underscore.mp4"));
    literalUnderscore.fileName = QStringLiteral("literal_marker-%1.mp4").arg(suffix);
    Video underscoreWildcardMatch;
    underscoreWildcardMatch.filePath = temporaryDirectory.filePath(QStringLiteral("underscore-wildcard.mp4"));
    underscoreWildcardMatch.fileName = QStringLiteral("literalXmarker-%1.mp4").arg(suffix);
    Video literalBackslash;
    literalBackslash.filePath = temporaryDirectory.filePath(QStringLiteral("literal-backslash.mp4"));
    literalBackslash.fileName = QStringLiteral("literal\\marker-%1.mp4").arg(suffix);
    Video backslashEscapeMatch;
    backslashEscapeMatch.filePath = temporaryDirectory.filePath(QStringLiteral("backslash-escape-match.mp4"));
    backslashEscapeMatch.fileName = QStringLiteral("literalmarker-%1.mp4").arg(suffix);
    Video literalQuote;
    literalQuote.filePath = temporaryDirectory.filePath(QStringLiteral("literal-quote.mp4"));
    literalQuote.fileName = QStringLiteral("literal\"marker-%1.mp4").arg(suffix);

    QVERIFY2(database.upsertVideos(
                 {literalPercent, percentWildcardMatch, literalUnderscore, underscoreWildcardMatch,
                  literalBackslash, backslashEscapeMatch, literalQuote},
                 &error),
             qPrintable(error));

    const QList<QPair<QString, QString>> searches = {
        {QStringLiteral("literal%marker-%1").arg(suffix), literalPercent.fileName},
        {QStringLiteral("literal_marker-%1").arg(suffix), literalUnderscore.fileName},
        {QStringLiteral("literal\\marker-%1").arg(suffix), literalBackslash.fileName},
        {QStringLiteral("literal\"marker-%1").arg(suffix), literalQuote.fileName},
    };
    for (const auto &[query, expectedFileName] : searches) {
        QList<VideoLightItem> lightResults;
        QVERIFY2(database.searchVideosLight(&lightResults, query, 0, false, 0, false,
                                           {}, -1, 0, &error),
                 qPrintable(error));
        QCOMPARE(lightResults.size(), 1);
        QCOMPARE(lightResults.first().fileName, expectedFileName);
        int count = 0;
        QVERIFY2(database.countVideosLight(&count, query, 0, false, 0, false, &error),
                 qPrintable(error));
        QCOMPARE(count, 1);

        const QList<Video> results = database.searchVideos(query);
        QCOMPARE(results.size(), 1);
        QCOMPARE(results.first().fileName, expectedFileName);
    }
}

void DatabaseTest::trigramSearchIndexBackfillsAndTracksMutations()
{
    const QString filePath = QDir::temp().filePath(
        QStringLiteral("trigram-search-%1.mp4")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
    const QString oldName = QStringLiteral("seedlabel-%1.mp4").arg(
        QUuid::createUuid().toString(QUuid::WithoutBraces));
    const QString newName = QStringLiteral("freshlabel-%1.mp4").arg(
        QUuid::createUuid().toString(QUuid::WithoutBraces));
    const QString note = QStringLiteral("notemarker-%1").arg(
        QUuid::createUuid().toString(QUuid::WithoutBraces));

    {
        Database database;
        QString error;
        QVERIFY2(database.open(&error), qPrintable(error));

        Video video;
        video.filePath = filePath;
        video.fileName = oldName;
        QVERIFY2(database.upsertVideo(video, &error), qPrintable(error));
        QSqlDatabase connection = QSqlDatabase::database(QStringLiteral("lightmediabrowser"));
        QSqlQuery query(connection);
        QVERIFY2(query.exec(QStringLiteral("DROP TABLE IF EXISTS video_search_fts")),
                 qPrintable(query.lastError().text()));
    }

    {
        Database database;
        QString error;
        QList<QPair<qint64, qint64>> progress;
        const auto reportProgress = [&progress](qint64 completed, qint64 total) {
            progress.append({completed, total});
        };
        QVERIFY2(database.open(&error), qPrintable(error));
        const TrigramSearchIndexBuildResult buildResult =
            Database::buildTrigramSearchIndex(reportProgress);
        QVERIFY2(buildResult.success, qPrintable(buildResult.error));
        QVERIFY(database.activateTrigramSearchIndex());
        QSqlDatabase connection = QSqlDatabase::database(QStringLiteral("lightmediabrowser"));

        QSqlQuery probe(connection);
        const bool fts5Supported = probe.exec(QStringLiteral(
            "CREATE VIRTUAL TABLE temp.fts5_trigram_probe USING fts5(value, tokenize='trigram')"));
        const auto indexedMatchCount = [&connection](const QString &term) {
            QSqlQuery matchQuery(connection);
            if (!matchQuery.prepare(QStringLiteral(
                    "SELECT count(*) FROM video_search_fts WHERE video_search_fts MATCH ?"))) {
                return -1;
            }
            matchQuery.addBindValue(QStringLiteral("\"%1\"").arg(term));
            if (!matchQuery.exec() || !matchQuery.next()) return -1;
            return matchQuery.value(0).toInt();
        };
        if (fts5Supported) {
            QVERIFY2(probe.exec(QStringLiteral("DROP TABLE temp.fts5_trigram_probe")),
                     qPrintable(probe.lastError().text()));
            QSqlQuery indexQuery(connection);
            QVERIFY(indexQuery.exec(QStringLiteral(
                "SELECT 1 FROM sqlite_master WHERE type='table' AND name='video_search_fts'")));
            QVERIFY2(indexQuery.next(), "FTS5 is available but the video search index was not created.");
            QCOMPARE(indexedMatchCount(oldName), 1);
            QVERIFY(!progress.isEmpty());
            QVERIFY(progress.first().first == 0);
            QVERIFY(progress.first().second > 0);
            QCOMPARE(progress.last().first, progress.last().second);
        }

        const auto searchCount = [&database, &error](const QString &term) {
            QList<VideoLightItem> results;
            if (!database.searchVideosLight(&results, term, 0, false, 0, false, {}, -1, 0,
                                            &error)) {
                return -1;
            }
            return static_cast<int>(results.size());
        };
        QCOMPARE(searchCount(oldName), 1);

        QList<VideoLightItem> shortTermResults;
        QVERIFY2(database.searchVideosLight(&shortTermResults, oldName.left(2), 0,
                                            false, 0, false, {}, -1, 0, &error),
                 qPrintable(error));
        bool foundByShortTerm = false;
        for (const VideoLightItem &result : shortTermResults) {
            if (result.filePath == filePath) foundByShortTerm = true;
        }
        QVERIFY(foundByShortTerm);

        Video video;
        video.filePath = filePath;
        video.fileName = newName;
        QVERIFY2(database.upsertVideo(video, &error), qPrintable(error));
        if (fts5Supported) {
            QCOMPARE(indexedMatchCount(newName), 1);
            QCOMPARE(indexedMatchCount(oldName), 0);
        }
        QCOMPARE(searchCount(newName), 1);

        QSqlQuery updateNote(connection);
        QVERIFY(updateNote.prepare(QStringLiteral("UPDATE videos SET note=? WHERE file_path=?")));
        updateNote.addBindValue(note);
        updateNote.addBindValue(filePath);
        QVERIFY2(updateNote.exec(), qPrintable(updateNote.lastError().text()));
        if (fts5Supported) QCOMPARE(indexedMatchCount(note), 1);
        QCOMPARE(searchCount(note), 1);
        QCOMPARE(database.searchVideos(note).size(), 1);

        int count = 0;
        QVERIFY2(database.countVideosLight(&count, note, 0, false, 0, false, &error),
                 qPrintable(error));
        QCOMPARE(count, 1);

        QVERIFY2(database.deleteVideo(filePath, &error), qPrintable(error));
        if (fts5Supported) {
            QCOMPARE(indexedMatchCount(newName), 0);
            QCOMPARE(indexedMatchCount(note), 0);
        }
        QCOMPARE(searchCount(newName), 0);
        QVERIFY2(database.countVideosLight(&count, newName, 0, false, 0, false, &error),
                 qPrintable(error));
        QCOMPARE(count, 0);
    }
}

void DatabaseTest::noteCanBeUpdatedAndSearched()
{
    Database database;
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));

    Video video;
    video.fileName = QStringLiteral("editable-note-%1.mp4").arg(
        QUuid::createUuid().toString(QUuid::WithoutBraces));
    video.filePath = QDir::temp().filePath(video.fileName);
    QVERIFY2(database.upsertVideo(video, &error), qPrintable(error));

    const QList<Video> insertedVideos = database.searchVideos(video.fileName);
    QCOMPARE(insertedVideos.size(), 1);
    const qint64 videoId = insertedVideos.first().id;
    const QString note = QStringLiteral("remember this scene %1").arg(
        QUuid::createUuid().toString(QUuid::WithoutBraces));
    QVERIFY2(database.updateVideoNote(videoId, note, &error), qPrintable(error));
    QCOMPARE(database.findById(videoId).note, note);
    QCOMPARE(database.searchVideos(note).size(), 1);

    QVERIFY2(database.updateVideoNote(videoId, {}, &error), qPrintable(error));
    QVERIFY(database.findById(videoId).note.isEmpty());
    QVERIFY(database.searchVideos(note).isEmpty());
}

void DatabaseTest::futureSchemaVersionIsRejected()
{
    const QString previousName = QCoreApplication::applicationName();
    QCoreApplication::setApplicationName(QStringLiteral("LightMediaBrowserFutureSchemaTest"));

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QVERIFY(QDir().mkpath(dataDir));
    const QString databasePath = dataDir + QStringLiteral("/database.sqlite");

    const QString connectionName = QStringLiteral("future-schema-test");
    {
        QSqlDatabase raw = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        raw.setDatabaseName(databasePath);
        QVERIFY(raw.open());
        QSqlQuery query(raw);
        QVERIFY(query.exec(QStringLiteral("PRAGMA user_version = 7")));
        raw.close();
    }
    QSqlDatabase::removeDatabase(connectionName);

    Database database;
    QString error;
    QVERIFY(!database.open(&error));
    QVERIFY(error.contains(QStringLiteral("newer than this application supports")));
    QCoreApplication::setApplicationName(previousName);
}

void DatabaseTest::initialSchemaMigratesToCurrentVersion()
{
    const QString previousName = QCoreApplication::applicationName();
    QCoreApplication::setApplicationName(QStringLiteral("LightMediaBrowserMigrationTest"));

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QVERIFY(QDir().mkpath(dataDir));
    const QString databasePath = dataDir + QStringLiteral("/database.sqlite");

    const QString connectionName = QStringLiteral("initial-schema-test");
    {
        QSqlDatabase raw = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        raw.setDatabaseName(databasePath);
        QVERIFY(raw.open());
        QSqlQuery query(raw);
        QVERIFY(query.exec(QStringLiteral("PRAGMA user_version = 0")));
        raw.close();
    }
    QSqlDatabase::removeDatabase(connectionName);

    Database database;
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));

    const QString verifyConnectionName = QStringLiteral("verify-migration-test");
    {
        QSqlDatabase verify = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), verifyConnectionName);
        verify.setDatabaseName(databasePath);
        QVERIFY(verify.open());
        QSqlQuery version(verify);
        QVERIFY(version.exec(QStringLiteral("PRAGMA user_version")));
        QVERIFY(version.next());
        QCOMPARE(version.value(0).toInt(), 6);

        QSqlQuery tables(verify);
        QVERIFY(tables.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name IN ('videos','categories','tags','video_tags')")));
        QStringList tableNames;
        while (tables.next()) tableNames.append(tables.value(0).toString());
        QVERIFY(tableNames.contains(QStringLiteral("videos")));
        QVERIFY(tableNames.contains(QStringLiteral("categories")));
        QVERIFY(tableNames.contains(QStringLiteral("tags")));
        QVERIFY(tableNames.contains(QStringLiteral("video_tags")));

        QSqlQuery index(verify);
        QVERIFY(index.exec(QStringLiteral(
            "SELECT sql FROM sqlite_master WHERE type='index' AND name='idx_videos_library_page'")));
        QVERIFY(index.next());
        QVERIFY(index.value(0).toString().contains(
            QStringLiteral("file_name COLLATE NOCASE, file_name")));
        verify.close();
    }
    QSqlDatabase::removeDatabase(verifyConnectionName);
    QCoreApplication::setApplicationName(previousName);
}

void DatabaseTest::pageSortIndexMigratesExistingDatabase()
{
    const QString previousName = QCoreApplication::applicationName();
    QCoreApplication::setApplicationName(QStringLiteral("LightMediaBrowserPageIndexMigrationTest"));

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QVERIFY(QDir().mkpath(dataDir));
    const QString databasePath = dataDir + QStringLiteral("/database.sqlite");

    {
        Database database;
        QString error;
        QVERIFY2(database.open(&error), qPrintable(error));
    }

    const QString connectionName = QStringLiteral("page-index-migration-test");
    {
        QSqlDatabase raw = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        raw.setDatabaseName(databasePath);
        QVERIFY(raw.open());
        QSqlQuery query(raw);
        QVERIFY(query.exec(QStringLiteral("DROP INDEX IF EXISTS idx_videos_library_page")));
        QVERIFY(query.exec(QStringLiteral("PRAGMA user_version = 5")));
        raw.close();
    }
    QSqlDatabase::removeDatabase(connectionName);

    Database migrated;
    QString error;
    QVERIFY2(migrated.open(&error), qPrintable(error));
    const QString verifyConnectionName = QStringLiteral("verify-page-index-migration-test");
    {
        QSqlDatabase verify = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), verifyConnectionName);
        verify.setDatabaseName(databasePath);
        QVERIFY(verify.open());
        QSqlQuery index(verify);
        QVERIFY(index.exec(QStringLiteral(
            "SELECT sql FROM sqlite_master WHERE type='index' AND name='idx_videos_library_page'")));
        QVERIFY(index.next());
        QVERIFY(index.value(0).toString().contains(
            QStringLiteral("file_name COLLATE NOCASE, file_name")));
        verify.close();
    }
    QSqlDatabase::removeDatabase(verifyConnectionName);
    QCoreApplication::setApplicationName(previousName);
}

void DatabaseTest::declaredCurrentSchemaMissingTablesIsRejected()
{
    const QString previousName = QCoreApplication::applicationName();
    QCoreApplication::setApplicationName(QStringLiteral("LightMediaBrowserIncompleteSchemaTest"));

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QVERIFY(QDir().mkpath(dataDir));
    const QString databasePath = dataDir + QStringLiteral("/database.sqlite");

    const QString connectionName = QStringLiteral("incomplete-schema-test");
    {
        QSqlDatabase raw = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        raw.setDatabaseName(databasePath);
        QVERIFY(raw.open());
        QSqlQuery query(raw);
        QVERIFY(query.exec(QStringLiteral("PRAGMA user_version = 6")));
        raw.close();
    }
    QSqlDatabase::removeDatabase(connectionName);

    Database database;
    QString error;
    QVERIFY(!database.open(&error));
    QVERIFY(error.contains(QStringLiteral("schema")));
    QCoreApplication::setApplicationName(previousName);
}

void DatabaseTest::tagDataImportUpdatesMatchedVideoAndExportPreservesIt()
{
    Database database;
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));

    const QString suffix = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString filePath = QDir::temp().filePath(QStringLiteral("tag-data-%1.mp4").arg(suffix));
    const QString categoryName = QStringLiteral("ImportedCategory-%1").arg(suffix);
    const QString tagName = QStringLiteral("ImportedTag-%1").arg(suffix);
    const QString oldCategoryName = QStringLiteral("OldCategory-%1").arg(suffix);
    const QString oldTagName = QStringLiteral("OldTag-%1").arg(suffix);

    Video video;
    video.filePath = filePath;
    video.fileName = QStringLiteral("tag-data-%1.mp4").arg(suffix);
    video.fileSize = 1234;
    QVERIFY2(database.upsertVideo(video, &error), qPrintable(error));
    QVERIFY2(database.addTag(oldCategoryName, oldTagName, &error), qPrintable(error));

    qint64 videoId = 0;
    qint64 oldTagId = 0;
    for (const Video &stored : database.searchVideos()) {
        if (stored.filePath == filePath) videoId = stored.id;
    }
    for (const TagInfo &tag : database.tagsWithCategories()) {
        if (tag.category == oldCategoryName && tag.name == oldTagName) oldTagId = tag.id;
    }
    QVERIFY(videoId > 0);
    QVERIFY(oldTagId > 0);
    QVERIFY2(database.setVideoTags(videoId, {oldTagId}, &error), qPrintable(error));

    const QJsonObject tag{{QStringLiteral("category"), categoryName},
                          {QStringLiteral("name"), tagName}};
    const QJsonObject category{{QStringLiteral("name"), categoryName},
                               {QStringLiteral("tags"), QJsonArray{tagName}}};
    const QJsonObject importedVideo{
        {QStringLiteral("path"), filePath},
        {QStringLiteral("fileName"), video.fileName},
        {QStringLiteral("fileSize"), video.fileSize},
        {QStringLiteral("note"), QStringLiteral("written by external tool")},
        {QStringLiteral("tags"), QJsonArray{tag}}
    };
    const QJsonDocument document(QJsonObject{
        {QStringLiteral("format"), QStringLiteral("lightmediabrowser-tag-data")},
        {QStringLiteral("version"), 1},
        {QStringLiteral("categories"), QJsonArray{category}},
        {QStringLiteral("videos"), QJsonArray{importedVideo}}
    });

    TagDataImportSummary summary;
    QVERIFY2(database.inspectTagDataImport(document, &summary, &error), qPrintable(error));
    QCOMPARE(summary.matchedVideos, 1);
    QCOMPARE(summary.unmatchedVideos, 0);
    QCOMPARE(database.findById(videoId).note, QString());
    QCOMPARE(database.tagsForVideo(videoId), QList<QString>{oldTagName});

    QVERIFY2(database.importTagData(document, &summary, &error), qPrintable(error));
    QCOMPARE(summary.matchedVideos, 1);
    QCOMPARE(summary.unmatchedVideos, 0);
    QCOMPARE(database.findById(videoId).note, QStringLiteral("written by external tool"));
    QCOMPARE(database.tagsForVideo(videoId), QList<QString>{tagName});

    QJsonDocument exported;
    QVERIFY2(database.exportTagData(&exported, &error), qPrintable(error));
    QCOMPARE(exported.object().value(QStringLiteral("format")).toString(),
             QStringLiteral("lightmediabrowser-tag-data"));
    QCOMPARE(exported.object().value(QStringLiteral("version")).toInt(), 1);
    bool foundExportedVideo = false;
    for (const QJsonValue &value : exported.object().value(QStringLiteral("videos")).toArray()) {
        const QJsonObject exportedVideo = value.toObject();
        if (exportedVideo.value(QStringLiteral("path")).toString() != filePath) continue;
        QCOMPARE(exportedVideo.value(QStringLiteral("note")).toString(),
                 QStringLiteral("written by external tool"));
        QCOMPARE(exportedVideo.value(QStringLiteral("tags")).toArray(),
                 QJsonArray{tag});
        foundExportedVideo = true;
    }
    QVERIFY(foundExportedVideo);
}

void DatabaseTest::tagDataImportSkipsVideosWithDifferentPaths()
{
    Database database;
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));

    const QString suffix = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString categoryName = QStringLiteral("UnmatchedCategory-%1").arg(suffix);
    const QString tagName = QStringLiteral("UnmatchedTag-%1").arg(suffix);
    const QString fileName = QStringLiteral("missing-%1.mp4").arg(suffix);
    const QJsonObject tag{{QStringLiteral("category"), categoryName},
                          {QStringLiteral("name"), tagName}};
    const QJsonObject category{{QStringLiteral("name"), categoryName},
                               {QStringLiteral("tags"), QJsonArray{tagName}}};
    const QJsonObject importedVideo{
        {QStringLiteral("path"), QDir::temp().filePath(QStringLiteral("missing-%1.mp4").arg(suffix))},
        {QStringLiteral("fileName"), fileName},
        {QStringLiteral("fileSize"), 10},
        {QStringLiteral("note"), QStringLiteral("must not create a video")},
        {QStringLiteral("tags"), QJsonArray{tag}}
    };
    const QJsonDocument document(QJsonObject{
        {QStringLiteral("format"), QStringLiteral("lightmediabrowser-tag-data")},
        {QStringLiteral("version"), 1},
        {QStringLiteral("categories"), QJsonArray{category}},
        {QStringLiteral("videos"), QJsonArray{importedVideo}}
    });

    TagDataImportSummary summary;
    QVERIFY2(database.inspectTagDataImport(document, &summary, &error), qPrintable(error));
    QCOMPARE(summary.matchedVideos, 0);
    QCOMPARE(summary.unmatchedVideos, 1);
    QVERIFY2(database.importTagData(document, &summary, &error), qPrintable(error));
    QCOMPARE(summary.matchedVideos, 0);
    QCOMPARE(summary.unmatchedVideos, 1);

    bool foundImportedCategory = false;
    for (const TagInfo &entry : database.tagsWithCategories()) {
        if (entry.category == categoryName && entry.name == tagName) foundImportedCategory = true;
    }
    QVERIFY(foundImportedCategory);
    int count = -1;
    QVERIFY2(database.countVideosLight(&count, fileName, 0, false, 0, false, &error),
             qPrintable(error));
    QCOMPARE(count, 0);
}

void DatabaseTest::invalidTagDataImportDoesNotModifyDatabase()
{
    Database database;
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));

    const QString suffix = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString categoryName = QStringLiteral("InvalidCategory-%1").arg(suffix);
    const QString fileName = QStringLiteral("invalid-%1.mp4").arg(suffix);
    const QJsonObject invalidVideo{
        {QStringLiteral("path"), QDir::temp().filePath(QStringLiteral("invalid-%1.mp4").arg(suffix))},
        {QStringLiteral("fileName"), fileName},
        {QStringLiteral("fileSize"), 10},
        {QStringLiteral("note"), QStringLiteral("must not be imported")},
        {QStringLiteral("tags"), QJsonArray{
            QJsonObject{{QStringLiteral("category"), categoryName},
                        {QStringLiteral("name"), QStringLiteral("UndeclaredTag")}}
        }}
    };
    const QJsonDocument document(QJsonObject{
        {QStringLiteral("format"), QStringLiteral("lightmediabrowser-tag-data")},
        {QStringLiteral("version"), 1},
        {QStringLiteral("categories"), QJsonArray{
            QJsonObject{{QStringLiteral("name"), categoryName},
                        {QStringLiteral("tags"), QJsonArray{}}}
        }},
        {QStringLiteral("videos"), QJsonArray{invalidVideo}}
    });

    TagDataImportSummary summary;
    QVERIFY(!database.importTagData(document, &summary, &error));
    QVERIFY(!error.isEmpty());
    for (const TagInfo &entry : database.tagsWithCategories()) {
        QVERIFY(entry.category != categoryName);
    }
    int count = -1;
    QVERIFY2(database.countVideosLight(&count, fileName, 0, false, 0, false, &error),
             qPrintable(error));
    QCOMPARE(count, 0);
}

void DatabaseTest::duplicateFilterMatchesFileSizeOrFileName()
{
    Database database;
    QString error;
    QVERIFY2(database.open(&error), qPrintable(error));

    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString marker = QStringLiteral("duplicates-%1").arg(
        QUuid::createUuid().toString(QUuid::WithoutBraces));
    bool sizeOk = false;
    const qint64 uniqueSize = QUuid::createUuid().toString(QUuid::Id128)
                                  .left(15).toLongLong(&sizeOk, 16);
    QVERIFY(sizeOk);

    Video sameSizeFirst;
    sameSizeFirst.filePath = temporaryDirectory.filePath(QStringLiteral("same-size-first.mp4"));
    sameSizeFirst.fileName = marker + QStringLiteral("-first.mp4");
    sameSizeFirst.fileSize = uniqueSize;
    sameSizeFirst.note = marker;

    Video sameSizeSecond;
    sameSizeSecond.filePath = temporaryDirectory.filePath(QStringLiteral("same-size-second.mp4"));
    sameSizeSecond.fileName = marker + QStringLiteral("-second.mp4");
    sameSizeSecond.fileSize = uniqueSize;
    sameSizeSecond.note = marker;

    Video sameNameDifferentSize;
    sameNameDifferentSize.filePath = temporaryDirectory.filePath(QStringLiteral("same-name.mp4"));
    sameNameDifferentSize.fileName = marker + QStringLiteral("-first.mp4");
    sameNameDifferentSize.fileSize = uniqueSize + 1;
    sameNameDifferentSize.note = marker;

    Video unique;
    unique.filePath = temporaryDirectory.filePath(QStringLiteral("unique.mp4"));
    unique.fileName = marker + QStringLiteral("-unique.mp4");
    unique.fileSize = uniqueSize + 2;
    unique.note = marker;

    QVERIFY2(database.upsertVideos(
                 {sameSizeFirst, sameSizeSecond, sameNameDifferentSize, unique}, &error),
             qPrintable(error));

    QList<VideoLightItem> duplicates;
    QVERIFY2(database.searchVideosLight(&duplicates, marker, 0, false, 0, true, {}, -1, 0,
                                        &error),
             qPrintable(error));
    QCOMPARE(duplicates.size(), 3);
    int count = 0;
    QVERIFY2(database.countVideosLight(&count, marker, 0, false, 0, true, &error),
             qPrintable(error));
    QCOMPARE(count, 3);
}

QTEST_GUILESS_MAIN(DatabaseTest)
#include "DatabaseTest.moc"
