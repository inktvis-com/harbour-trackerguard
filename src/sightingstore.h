#ifndef SIGHTINGSTORE_H
#define SIGHTINGSTORE_H

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QPair>
#include <QString>

struct Sighting {
    QString key;
    QString kindName;
    bool separated = false;
    QDateTime firstSeen;
    QDateTime lastSeen;
    int seenCount = 0;
    int scanWindows = 0;
    int minRssi = 0;
    int maxRssi = 0;
    QList<QPair<double,double> > positions;
    QDateTime lastAlert;
    bool alertRaised = false;
};

class SightingStore
{
public:
    explicit SightingStore(const QString &dataDir);

    Sighting &observe(const QString &key, const QString &kindName,
                      bool separated, int rssi,
                      bool hasPos, double lat, double lon);

    bool shouldAlert(const Sighting &s) const;

    void pruneOlderThanHours(int hours);
    void clear();

    QList<Sighting> all() const;
    Sighting *find(const QString &key);

    void markAlerted(const QString &key);
    bool alertRecentlySent(const Sighting &s, int cooldownMinutes) const;

    void load();
    void save() const;

private:
    QString m_filePath;
    QMap<QString, Sighting> m_sightings;
    static QJsonObject toJson(const Sighting &s);
    static Sighting fromJson(const QString &key, const QJsonObject &o);
};

#endif
