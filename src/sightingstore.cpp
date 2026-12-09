#include "sightingstore.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>
#include <QDebug>

#include <cmath>

static const int kAlertMinWindows      = 2;    // seen in >= 2 scan windows
static const int kAlertMinMinutes      = 15;   // spanning >= 15 minutes
static const int kPersistenceWindows   = 3;
static const int kPersistenceMinutes   = 30;   // for tags without a separated flag
static const double kClusterDistanceKm = 0.1;   // 100 m counts as "moved"

SightingStore::SightingStore(const QString &dataDir)
    : m_filePath(dataDir + QStringLiteral("/sightings.json"))
{
}

Sighting &SightingStore::observe(const QString &key, const QString &kindName,
                                 bool separated, int rssi,
                                 bool hasPos, double lat, double lon)
{
    Sighting &s = m_sightings[key];
    const QDateTime now = QDateTime::currentDateTimeUtc();

    if (s.key.isEmpty()) {
        s.key = key;
        s.firstSeen = now;
        s.minRssi = rssi;
        s.maxRssi = rssi;
    }
    s.kindName = kindName;
    s.separated = separated;
    s.lastSeen = now;
    s.seenCount++;
    s.minRssi = qMin(s.minRssi, rssi);
    s.maxRssi = qMax(s.maxRssi, rssi);

    if (hasPos) {
        bool newCluster = s.positions.isEmpty();
        for (const auto &p : s.positions) {
            const double dLat = p.first - lat, dLon = p.second - lon;
            if (std::sqrt(dLat*dLat + dLon*dLon) * 111.3 > kClusterDistanceKm) {
                newCluster = true;
                break;
            }
        }
        if (newCluster)
            s.positions.append(qMakePair(lat, lon));
    }
    return s;
}

bool SightingStore::shouldAlert(const Sighting &s) const
{
    const int minutes = s.firstSeen.secsTo(s.lastSeen) / 60;

    // Rule 1: a tag separated from its owner, seen over time.
    if (s.separated && s.scanWindows >= kAlertMinWindows
        && minutes >= kAlertMinMinutes)
        return true;

    // Rule 2: persistence only (Tile / Chipolo / unknown state).
    if (s.scanWindows >= kPersistenceWindows
        && (minutes >= kPersistenceMinutes || s.positions.count() >= 2))
        return true;

    return false;
}

void SightingStore::markAlerted(const QString &key)
{
    Sighting *s = find(key);
    if (s) {
        s->lastAlert = QDateTime::currentDateTimeUtc();
        s->alertRaised = true;
    }
}

bool SightingStore::alertRecentlySent(const Sighting &s, int cooldownMinutes) const
{
    return s.lastAlert.isValid()
        && s.lastAlert.secsTo(QDateTime::currentDateTimeUtc()) < cooldownMinutes * 60;
}

void SightingStore::pruneOlderThanHours(int hours)
{
    const QDateTime cutoff = QDateTime::currentDateTimeUtc().addSecs(-hours * 3600);
    for (auto it = m_sightings.begin(); it != m_sightings.end(); ) {
        if (it.value().lastSeen < cutoff)
            it = m_sightings.erase(it);
        else
            ++it;
    }
}

void SightingStore::clear() { m_sightings.clear(); }

QList<Sighting> SightingStore::all() const { return m_sightings.values(); }

Sighting *SightingStore::find(const QString &key)
{
    const auto it = m_sightings.find(key);
    return (it != m_sightings.end()) ? &it.value() : nullptr;
}

QJsonObject SightingStore::toJson(const Sighting &s)
{
    QJsonObject o;
    o[QStringLiteral("kindName")]  = s.kindName;
    o[QStringLiteral("separated")] = s.separated;
    o[QStringLiteral("firstSeen")] = s.firstSeen.toMSecsSinceEpoch();
    o[QStringLiteral("lastSeen")]  = s.lastSeen.toMSecsSinceEpoch();
    o[QStringLiteral("seenCount")] = s.seenCount;
    o[QStringLiteral("scanWindows")] = s.scanWindows;
    o[QStringLiteral("minRssi")] = s.minRssi;
    o[QStringLiteral("maxRssi")] = s.maxRssi;
    QJsonArray pos;
    for (const auto &p : s.positions) {
        pos.append(p.first); pos.append(p.second);
    }
    o[QStringLiteral("positions")] = pos;
    o[QStringLiteral("lastAlert")] = s.lastAlert.isValid() ? s.lastAlert.toMSecsSinceEpoch() : 0;
    o[QStringLiteral("alertRaised")] = s.alertRaised;
    return o;
}

Sighting SightingStore::fromJson(const QString &key, const QJsonObject &o)
{
    Sighting s;
    s.key = key;
    s.kindName  = o[QStringLiteral("kindName")].toString();
    s.separated = o[QStringLiteral("separated")].toBool();
    s.firstSeen = QDateTime::fromMSecsSinceEpoch(o[QStringLiteral("firstSeen")].toLongLong());
    s.lastSeen  = QDateTime::fromMSecsSinceEpoch(o[QStringLiteral("lastSeen")].toLongLong());
    s.seenCount   = o[QStringLiteral("seenCount")].toInt();
    s.scanWindows = o[QStringLiteral("scanWindows")].toInt();
    s.minRssi = o[QStringLiteral("minRssi")].toInt();
    s.maxRssi = o[QStringLiteral("maxRssi")].toInt();
    const QJsonArray pos = o[QStringLiteral("positions")].toArray();
    for (int i = 0; i + 1 < pos.size(); i += 2)
        s.positions.append(qMakePair(pos.at(i).toDouble(), pos.at(i+1).toDouble()));
    const qint64 la = o[QStringLiteral("lastAlert")].toLongLong();
    if (la > 0) s.lastAlert = QDateTime::fromMSecsSinceEpoch(la);
    s.alertRaised = o[QStringLiteral("alertRaised")].toBool();
    return s;
}

void SightingStore::load()
{
    m_sightings.clear();
    QFile f(m_filePath);
    if (!f.open(QIODevice::ReadOnly))
        return;
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning() << "sightings.json unreadable:" << err.errorString();
        return;
    }
    const QJsonObject root = doc.object();
    for (auto it = root.begin(); it != root.end(); ++it) {
        const Sighting s = fromJson(it.key(), it.value().toObject());
        if (!s.key.isEmpty())
            m_sightings.insert(s.key, s);
    }
}

void SightingStore::save() const
{
    QJsonObject root;
    for (const Sighting &s : m_sightings)
        root.insert(s.key, toJson(s));
    QSaveFile f(m_filePath);
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write(QJsonDocument(root).toJson());
    f.commit();
}
