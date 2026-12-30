#include "DatabaseBenchmark.h"

#include "database/Database.h"
#include "scanner/MediaScanner.h"

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QStandardPaths>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

#include <algorithm>
#include <functional>

#ifndef LMB_BENCHMARK_BUILD_TYPE
#define LMB_BENCHMARK_BUILD_TYPE "unknown"
#endif

namespace
{
constexpr int MaximumVideoCount = 1'000'000;
constexpr int SearchSamples = 21;
constexpr int PageSize = 100;

bool setError(QString *error, const QString &message)
{
    if (error) *error = message;
    return false;
}

double medianMilliseconds(const std::function<bool()> &operation)
{
    QList<double> samples;
    for (int i = 0; i <= SearchSamples; ++i) {
        QElapsedTimer timer;
        timer.start();
        if (!operation()) {
            return -1.0;
        }
        const double elapsed = static_cast<double>(timer.nsecsElapsed()) / 1'000'000.0;
        if (i > 0) samples.append(elapsed);
    }

    std::sort(samples.begin(), samples.end());
    return samples.at(samples.size() / 2);
}
}

bool runDatabaseBenchmark(const QString &videoDirectory, const QList<int> &counts,
                          QJsonObject *report, QString *error)
{
    if (!report) return setError(error, QStringLiteral("Benchmark report output is unavailable."));

    const QString xdgDataHome = qEnvironmentVariable("XDG_DATA_HOME");
    if (xdgDataHome.isEmpty() || !QDir::isAbsolutePath(xdgDataHome)) {
        return setError(error, QStringLiteral("Set XDG_DATA_HOME to an absolute, isolated directory."));
    }

    QCoreApplication::setOrganizationName(QStringLiteral("LightMediaBrowser"));
    QCoreApplication::setApplicationName(QStringLiteral("LightMediaBrowser"));

    const QString dataDirectory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString relativeDataDirectory = QDir(xdgDataHome).relativeFilePath(dataDirectory);
    if (dataDirectory.isEmpty() || relativeDataDirectory == QStringLiteral("..") ||
        relativeDataDirectory.startsWith(QStringLiteral("../")) ||
        QDir::isAbsolutePath(relativeDataDirectory)) {
        return setError(error, QStringLiteral("Application data path is outside XDG_DATA_HOME."));
    }
    const QString databasePath = QDir(dataDirectory).filePath(QStringLiteral("database.sqlite"));
    if (QFileInfo::exists(databasePath) || QFileInfo::exists(databasePath + QStringLiteral("-wal")) ||
        QFileInfo::exists(databasePath + QStringLiteral("-shm"))) {
        return setError(error, QStringLiteral("Benchmark database already exists: %1").arg(databasePath));
    }

    if (counts.isEmpty() || counts.size() > 10) {
        return setError(error, QStringLiteral("Provide between one and ten benchmark sizes."));
    }
    int previousCount = 0;
    for (const int count : counts) {
        if (count <= previousCount || count > MaximumVideoCount) {
            return setError(error, QStringLiteral("Benchmark sizes must increase from 1 to %1.")
                                              .arg(MaximumVideoCount));
        }
        previousCount = count;
    }

    QList<Video> videos;
    int finishedCount = 0;
    bool scanComplete = false;
    QStringList scanErrors;
    MediaScanner scanner;
    QEventLoop scanLoop;
    QObject::connect(&scanner, &MediaScanner::videosDiscovered, &scanLoop,
                     [&videos](const QList<Video> &discovered) { videos = discovered; });
    QObject::connect(&scanner, &MediaScanner::finished, &scanLoop,
                     [&scanLoop, &finishedCount, &scanComplete, &scanErrors]
                     (int count, bool complete, const QStringList &errors) {
        finishedCount = count;
        scanComplete = complete;
        scanErrors = errors;
        scanLoop.quit();
    });

    QElapsedTimer scanTimer;
    scanTimer.start();
    scanner.scan(videoDirectory);
    scanLoop.exec();
    const double scanMilliseconds = static_cast<double>(scanTimer.nsecsElapsed()) / 1'000'000.0;
    if (!scanComplete) {
        return setError(error, QStringLiteral("Video scan was incomplete: %1").arg(scanErrors.join(QStringLiteral("; "))));
    }
    if (finishedCount != videos.size() || videos.size() != counts.last()) {
        return setError(error, QStringLiteral("Expected %1 videos, but scanned %2.")
                                          .arg(counts.last()).arg(videos.size()));
    }

    Database database;
    QString databaseError;
    if (!database.open(&databaseError)) {
        return setError(error, QStringLiteral("Could not create benchmark database: %1").arg(databaseError));
    }

    QSqlQuery sqliteVersionQuery(QSqlDatabase::database(QStringLiteral("lightmediabrowser"), false));
    if (!sqliteVersionQuery.exec(QStringLiteral("SELECT sqlite_version()")) ||
        !sqliteVersionQuery.next()) {
        return setError(error, QStringLiteral("Could not read SQLite version: %1")
                                          .arg(sqliteVersionQuery.lastError().text()));
    }
    const QString sqliteVersion = sqliteVersionQuery.value(0).toString();
    sqliteVersionQuery.finish();

    const QSqlDatabase benchmarkConnection =
        QSqlDatabase::database(QStringLiteral("lightmediabrowser"), false);
    QSqlQuery trigramSetupQuery(benchmarkConnection);
    const bool trigramSupported = trigramSetupQuery.exec(QStringLiteral(
        "CREATE VIRTUAL TABLE benchmark_trigram_search "
        "USING fts5(file_name, note, tokenize='trigram')"));
    const QString trigramSetupError = trigramSupported
        ? QString()
        : trigramSetupQuery.lastError().text();

    QJsonArray points;
    int previous = 0;
    for (const int count : counts) {
        QList<Video> batch;
        for (int i = previous; i < count; ++i) batch.append(videos.at(i));

        qint64 previousVideoId = 0;
        if (trigramSupported) {
            QSqlQuery previousIdQuery(benchmarkConnection);
            if (!previousIdQuery.exec(QStringLiteral("SELECT COALESCE(MAX(id), 0) FROM videos")) ||
                !previousIdQuery.next()) {
                return setError(error, QStringLiteral("Could not read the last indexed video ID: %1")
                                          .arg(previousIdQuery.lastError().text()));
            }
            previousVideoId = previousIdQuery.value(0).toLongLong();
        }

        QElapsedTimer insertTimer;
        insertTimer.start();
        if (!database.upsertVideos(batch, &databaseError)) {
            return setError(error, QStringLiteral("Could not register benchmark videos: %1").arg(databaseError));
        }
        const double insertMilliseconds = static_cast<double>(insertTimer.nsecsElapsed()) / 1'000'000.0;

        double trigramIndexMilliseconds = -1.0;
        if (trigramSupported) {
            QElapsedTimer trigramIndexTimer;
            trigramIndexTimer.start();
            QSqlQuery indexQuery(benchmarkConnection);
            if (!indexQuery.prepare(QStringLiteral(
                    "INSERT INTO benchmark_trigram_search(rowid, file_name, note) "
                    "SELECT id, file_name, COALESCE(note, '') FROM videos WHERE id > ?"))) {
                return setError(error, QStringLiteral("Could not prepare trigram index update: %1")
                                          .arg(indexQuery.lastError().text()));
            }
            indexQuery.addBindValue(previousVideoId);
            if (!indexQuery.exec()) {
                return setError(error, QStringLiteral("Could not update trigram benchmark index: %1")
                                          .arg(indexQuery.lastError().text()));
            }
            trigramIndexMilliseconds =
                static_cast<double>(trigramIndexTimer.nsecsElapsed()) / 1'000'000.0;
        }

        const QString queryText = videos.at(count - 1).fileName;
        int searchResultCount = 0;
        qint64 searchResultId = 0;
        QString searchError;
        const auto search = [&database, &queryText, &searchResultCount, &searchResultId,
                             &searchError] {
            QList<VideoLightItem> results;
            QString queryError;
            if (!database.searchVideosLight(&results, queryText, 0, false, 0, false,
                                            {}, PageSize, 0, &queryError)) {
                searchError = queryError;
                return false;
            }
            searchResultCount = results.size();
            if (!results.isEmpty()) searchResultId = results.first().id;
            return searchResultCount == 1;
        };
        const double searchMedian = medianMilliseconds(search);
        if (searchMedian < 0.0) {
            return setError(error, searchError.isEmpty()
                ? QStringLiteral("Search did not return exactly one matching video.")
                : searchError);
        }

        QString countError;
        const auto countSearch = [&database, &queryText, &countError] {
            int resultCount = 0;
            QString queryError;
            if (!database.countVideosLight(&resultCount, queryText, 0, false, 0, false,
                                           &queryError)) {
                countError = queryError;
                return false;
            }
            return resultCount == 1;
        };
        const double countMedian = medianMilliseconds(countSearch);
        if (countMedian < 0.0) {
            return setError(error, countError.isEmpty()
                ? QStringLiteral("Search count did not return exactly one matching video.")
                : countError);
        }

        double trigramSearchMedian = -1.0;
        double trigramCountMedian = -1.0;
        int trigramResultCount = 0;
        if (trigramSupported) {
            QString matchPhrase = queryText;
            matchPhrase.replace(QLatin1Char('"'), QStringLiteral("\"\""));
            matchPhrase = QLatin1Char('"') + matchPhrase + QLatin1Char('"');

            QString trigramSearchError;
            const auto trigramSearch = [&benchmarkConnection, &matchPhrase, &searchResultCount,
                                        &searchResultId, &trigramResultCount,
                                        &trigramSearchError] {
                QSqlQuery query(benchmarkConnection);
                if (!query.prepare(QStringLiteral(
                        "SELECT rowid FROM benchmark_trigram_search "
                        "WHERE benchmark_trigram_search MATCH ?"))) {
                    trigramSearchError = query.lastError().text();
                    return false;
                }
                query.addBindValue(matchPhrase);
                if (!query.exec()) {
                    trigramSearchError = query.lastError().text();
                    return false;
                }

                qint64 resultId = 0;
                trigramResultCount = 0;
                while (query.next()) {
                    resultId = query.value(0).toLongLong();
                    ++trigramResultCount;
                }
                if (query.lastError().isValid()) {
                    trigramSearchError = query.lastError().text();
                    return false;
                }
                return trigramResultCount == searchResultCount
                    && (trigramResultCount != 1 || resultId == searchResultId);
            };
            trigramSearchMedian = medianMilliseconds(trigramSearch);
            if (trigramSearchMedian < 0.0) {
                return setError(error, trigramSearchError.isEmpty()
                    ? QStringLiteral("Trigram search did not match the baseline results.")
                    : QStringLiteral("Trigram search failed: %1").arg(trigramSearchError));
            }

            QString trigramCountError;
            const auto trigramCountSearch = [&benchmarkConnection, &matchPhrase,
                                             &searchResultCount, &trigramCountError] {
                QSqlQuery query(benchmarkConnection);
                if (!query.prepare(QStringLiteral(
                        "SELECT COUNT(*) FROM benchmark_trigram_search "
                        "WHERE benchmark_trigram_search MATCH ?"))) {
                    trigramCountError = query.lastError().text();
                    return false;
                }
                query.addBindValue(matchPhrase);
                if (!query.exec() || !query.next()) {
                    trigramCountError = query.lastError().text();
                    return false;
                }
                return query.value(0).toInt() == searchResultCount;
            };
            trigramCountMedian = medianMilliseconds(trigramCountSearch);
            if (trigramCountMedian < 0.0) {
                return setError(error, trigramCountError.isEmpty()
                    ? QStringLiteral("Trigram count did not match the baseline result count.")
                    : QStringLiteral("Trigram count failed: %1").arg(trigramCountError));
            }
        }

        const int expectedPageSize = qMin(count, PageSize);
        QString pageError;
        const auto loadPage = [&database, expectedPageSize, &pageError] {
            QList<VideoLightItem> results;
            QString queryError;
            if (!database.searchVideosLight(&results, {}, 0, false, 0, false,
                                            {}, PageSize, 0, &queryError)) {
                pageError = queryError;
                return false;
            }
            return results.size() == expectedPageSize;
        };
        const double pageMedian = medianMilliseconds(loadPage);
        if (pageMedian < 0.0) {
            return setError(error, pageError.isEmpty()
                ? QStringLiteral("Library page returned an unexpected number of videos.")
                : pageError);
        }

        QJsonObject point;
        point.insert(QStringLiteral("video_count"), count);
        point.insert(QStringLiteral("batch_insert_ms"), insertMilliseconds);
        point.insert(QStringLiteral("search_result_count"), searchResultCount);
        point.insert(QStringLiteral("search_median_ms"), searchMedian);
        point.insert(QStringLiteral("count_median_ms"), countMedian);
        point.insert(QStringLiteral("page_size"), expectedPageSize);
        point.insert(QStringLiteral("page_median_ms"), pageMedian);
        if (trigramSupported) {
            point.insert(QStringLiteral("fts5_trigram_index_ms"), trigramIndexMilliseconds);
            point.insert(QStringLiteral("fts5_trigram_result_count"), trigramResultCount);
            point.insert(QStringLiteral("fts5_trigram_search_median_ms"), trigramSearchMedian);
            point.insert(QStringLiteral("fts5_trigram_count_median_ms"), trigramCountMedian);
        }
        points.append(point);
        previous = count;
    }

    report->insert(QStringLiteral("database_path"), databasePath);
    report->insert(QStringLiteral("qt_version"), QString::fromLatin1(qVersion()));
    report->insert(QStringLiteral("sqlite_version"), sqliteVersion);
    const QString buildType = QString::fromLatin1(LMB_BENCHMARK_BUILD_TYPE);
    report->insert(QStringLiteral("build_type"),
                   buildType.isEmpty() ? QStringLiteral("unspecified") : buildType);
    report->insert(QStringLiteral("scanned_video_count"), finishedCount);
    report->insert(QStringLiteral("scan_ms"), scanMilliseconds);
    report->insert(QStringLiteral("search_samples"), SearchSamples);
    report->insert(QStringLiteral("fts5_trigram_supported"), trigramSupported);
    if (!trigramSupported) {
        report->insert(QStringLiteral("fts5_trigram_error"), trigramSetupError);
    }
    report->insert(QStringLiteral("points"), points);
    return true;
}
