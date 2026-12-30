#pragma once

#include "domain/Video.h"

#include <QObject>
#include <QFutureWatcher>
#include <QList>
#include <QString>
#include <QStringList>

class MediaScanner : public QObject
{
    Q_OBJECT
public:
    explicit MediaScanner(QObject *parent = nullptr);
    ~MediaScanner() override;
    bool scan(const QString &folder);
    bool scanFolders(const QStringList &folders);
    bool isScanning() const { return m_scanning; }

signals:
    void videosDiscovered(const QList<Video> &videos);
    void progress(int count);
    void finished(int count, bool complete, const QStringList &errors);
    void scanStateChanged(bool scanning);

private:
    struct ScanResult
    {
        QList<Video> videos;
        QStringList errors;
        bool complete = true;
    };

    QFutureWatcher<ScanResult> m_watcher;
    bool m_scanning = false;
};
