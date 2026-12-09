#include "trackerscanner.h"
#include "advertisementdecoder.h"
#include "sightingstore.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

static const int  kScanSeconds    = 25;   // discovery window
static const int  kCycleSeconds  = 300;  // 5 min between windows
static const int  kAlertCooldown = 360;  // re-alert after 6 h per tag
static const int  kPruneHours    = 48;   // MAC rotation horizon

TrackerScanner::TrackerScanner(bool headless, QObject *parent)
    : QObject(parent), m_headless(headless)
{
    m_dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(m_dataDir);
    m_store = new SightingStore(m_dataDir);
    m_store->load();
    m_store->pruneOlderThanHours(kPruneHours);

    m_cycleTimer.setSingleShot(true);
    connect(&m_cycleTimer, &QTimer::timeout, this, &TrackerScanner::startWindow);
}

void TrackerScanner::start()
{
    if (m_running)
        return;
    m_running = true;
    connectSignals();
    setupGeoclue();
    startWindow();
    emit stateChanged();
}

void TrackerScanner::stop()
{
    if (!m_running)
        return;
    m_running = false;
    m_cycleTimer.stop();
    QDBusMessage stop = QDBusMessage::createMethodCall(
        QStringLiteral("org.bluez"), adapterPath(),
        QStringLiteral("org.bluez.Adapter1"), QStringLiteral("StopDiscovery"));
    QDBusConnection::systemBus().asyncCall(stop);
    m_store->save();
    emit stateChanged();
}

QString TrackerScanner::adapterPath()
{
    if (m_adapterPath.isEmpty())
        m_adapterPath = QStringLiteral("/org/bluez/hci0"); // single adapter on Sailfish
    return m_adapterPath;
}

void TrackerScanner::connectSignals()
{
    static bool connected = false;
    if (connected)
        return;
    connected = true;

    auto sys = QDBusConnection::systemBus();
    sys.connect(QStringLiteral("org.bluez"), QStringLiteral("/"),
                QStringLiteral("org.freedesktop.DBus.ObjectManager"),
                QStringLiteral("InterfacesAdded"), this,
                SLOT(onInterfacesAdded(QDBusObjectPath,QVariantMap)));
    sys.connect(QStringLiteral("org.bluez"), adapterPath(),
                QStringLiteral("org.freedesktop.DBus.Properties"),
                QStringLiteral("PropertiesChanged"), this,
                SLOT(onPropertiesChanged(QString,QVariantMap,QStringList)));
}

void TrackerScanner::startWindow()
{
    if (!m_running)
        return;

    // Headless instance yields to the UI app while it is open, so we never
    // run two discovery sessions at once.
    if (m_headless) {
        QFileInfo uiLock(m_dataDir + QStringLiteral("/ui.lock"));
        if (uiLock.exists()
            && uiLock.lastModified().secsTo(QDateTime::currentDateTime()) < 60) {
            m_cycleTimer.start(kCycleSeconds * 1000);
            return;
        }
    }

    m_seenThisWindow.clear();

    auto callAdapter = [](const QString &method, const QVariant &arg = QVariant()) {
        QDBusMessage m = QDBusMessage::createMethodCall(
            QStringLiteral("org.bluez"), QStringLiteral("/org/bluez/hci0"),
            QStringLiteral("org.bluez.Adapter1"), method);
        if (arg.isValid())
            m << arg;
        return QDBusConnection::systemBus().asyncCall(m);
    };

    QVariantMap filter;
    filter.insert(QStringLiteral("Transport"), QStringLiteral("le"));
    filter.insert(QStringLiteral("DuplicateData"), false);
    callAdapter(QStringLiteral("SetDiscoveryFilter"), filter);
    callAdapter(QStringLiteral("StartDiscovery"));

    QTimer::singleShot(kScanSeconds * 1000, this, &TrackerScanner::endWindow);
}

void TrackerScanner::endWindow()
{
    QDBusMessage stop = QDBusMessage::createMethodCall(
        QStringLiteral("org.bluez"), adapterPath(),
        QStringLiteral("org.bluez.Adapter1"), QStringLiteral("StopDiscovery"));
    QDBusConnection::systemBus().asyncCall(stop);

    for (const QString &key : m_seenThisWindow) {
        Sighting *s = m_store->find(key);
        if (s)
            s->scanWindows++;
    }

    m_store->pruneOlderThanHours(kPruneHours);
    m_store->save();
    evaluateAlerts();
    emit stateChanged();

    m_cycleTimer.start(kCycleSeconds * 1000);
}

void TrackerScanner::onInterfacesAdded(const QDBusObjectPath &path,
                                       const QVariantMap &interfaces)
{
    if (interfaces.contains(QStringLiteral("org.bluez.Device1")))
        inspectDevice(path.path());
}

void TrackerScanner::inspectDevice(const QString &path)
{
    QDBusInterface dev(QStringLiteral("org.bluez"), path,
                       QStringLiteral("org.bluez.Device1"),
                       QDBusConnection::systemBus());
    QDBusReply<QVariantMap> reply =
        dev.call(QStringLiteral("GetAll"), QStringLiteral("org.bluez.Device1"));
    if (reply.isValid())
        updateFromProps(reply.value());
}

void TrackerScanner::onPropertiesChanged(const QString &interface,
                                         const QVariantMap &changed,
                                         const QStringList &)
{
    if (interface != QStringLiteral("org.bluez.Device1"))
        return;
    updateFromProps(changed);
}

void TrackerScanner::updateFromProps(const QVariantMap &props)
{
    if (props.isEmpty())
        return;

    const QVariant msdV  = props.value(QStringLiteral("ManufacturerData"));
    const QVariant srvV  = props.value(QStringLiteral("ServiceData"));
    const QVariant addrV = props.value(QStringLiteral("Address"));
    const QVariant rssiV = props.value(QStringLiteral("RSSI"));
    const QVariant nameV = props.value(QStringLiteral("Alias"));

    const QString mac = addrV.toString().toUpper();
    if (mac.isEmpty())
        return;
    const int rssi = rssiV.isValid() ? rssiV.toInt() : -100;

    TrackerObservation obs;

    if (msdV.isValid()) {
        const QVariantMap msd = msdV.toMap();
        if (msd.contains(QStringLiteral("76")))      // 0x004C Apple
            obs = AdvDecode::decodeApple(msd.value(QStringLiteral("76")).toByteArray());
    }
    if (!obs.valid && srvV.isValid()) {
        const QVariantMap srv = srvV.toMap();
        // 16-bit service UUID keys as string ints: 0xFD5A = 64858, 0xFEED = 65261
        if (srv.contains(QStringLiteral("64858")))
            obs = AdvDecode::decodeSamsung(srv.value(QStringLiteral("64858")).toByteArray());
        else if (srv.contains(QStringLiteral("65261")))
            obs = AdvDecode::decodeTile(srv.value(QStringLiteral("65261")).toByteArray());
    }
    if (!obs.valid && nameV.isValid())
        obs = AdvDecode::decodeChipolo(nameV.toString());

    if (!obs.valid)
        return;

    m_store->observe(mac, obs.kindName, obs.separatedFromOwner, rssi,
                     m_hasFix, m_lat, m_lon);
    if (!m_seenThisWindow.contains(mac))
        m_seenThisWindow.append(mac);
}

void TrackerScanner::evaluateAlerts()
{
    for (const Sighting &s : m_store->all()) {
        if (!m_store->shouldAlert(s))
            continue;
        if (m_store->alertRecentlySent(s, kAlertCooldown))
            continue;

        const QString title = QStringLiteral("A tracker may be following you");
        const QString body = QStringLiteral("%1 has been detected near you for %2 minutes "
                                            "(%3 scan windows). If this tag is not yours, "
                                            "search your belongings - it may be hidden in a "
                                            "bag or coat pocket.")
            .arg(s.kindName)
            .arg(s.firstSeen.secsTo(s.lastSeen) / 60)
            .arg(s.scanWindows);

        m_store->markAlerted(s.key);
        emit alertRaised(title, body);
        postNotification(title, body);
    }
    m_store->save();
}

void TrackerScanner::postNotification(const QString &summary, const QString &body)
{
    QDBusMessage n = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("Notify"));
    QVariantMap hints;
    // Tapping the banner opens the app on Sailfish:
    hints.insert(QStringLiteral("x-nemo-desktop-entry"),
                 QStringLiteral("harbour-trackerguard"));
    n << QStringLiteral("harbour-trackerguard")
      << QVariant(Q_UINT64_C(0))
      << QStringLiteral("icon-lock-warning")
      << summary << body
      << QStringList{ QStringLiteral("default"), QStringLiteral("") }
      << hints
      << 0;
    QDBusConnection::sessionBus().asyncCall(n);
}

void TrackerScanner::startBackgroundService()
{
    QDBusMessage m = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.systemd1"),
        QStringLiteral("/org/freedesktop/systemd1"),
        QStringLiteral("org.freedesktop.systemd1.Manager"),
        QStringLiteral("StartUnit"));
    m << QStringLiteral("harbour-trackerguard.service") << QStringLiteral("replace");
    QDBusConnection::sessionBus().asyncCall(m);
}

bool TrackerScanner::hasAlerts() const
{
    for (const Sighting &s : m_store->all())
        if (s.alertRaised)
            return true;
    return false;
}

QVariantList TrackerScanner::sightings() const
{
    QVariantList list;
    for (const Sighting &s : m_store->all()) {
        QVariantMap m;
        m.insert(QStringLiteral("mac"), s.key);
        m.insert(QStringLiteral("kind"), s.kindName);
        m.insert(QStringLiteral("separated"), s.separated);
        m.insert(QStringLiteral("windows"), s.scanWindows);
        m.insert(QStringLiteral("count"), s.seenCount);
        m.insert(QStringLiteral("minutes"), s.firstSeen.secsTo(s.lastSeen) / 60);
        m.insert(QStringLiteral("rssi"), s.maxRssi);
        m.insert(QStringLiteral("alerted"), s.alertRaised);
        m.insert(QStringLiteral("lastSeen"), s.lastSeen.toLocalTime().toString(QStringLiteral("HH:mm")));
        m.insert(QStringLiteral("firstSeen"), s.firstSeen.toLocalTime().toString(QStringLiteral("ddd HH:mm")));
        list.append(m);
    }
    std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("lastSeen")).toString() >
               b.toMap().value(QStringLiteral("lastSeen")).toString();
    });
    return list;
}

void TrackerScanner::clearHistory()
{
    m_store->clear();
    m_store->save();
    emit stateChanged();
}

void TrackerScanner::setupGeoclue()
{
    auto ses = QDBusConnection::sessionBus();
    QDBusInterface manager(QStringLiteral("org.freedesktop.GeoClue2"),
                           QStringLiteral("/org/freedesktop/GeoClue2/Manager"),
                           QStringLiteral("org.freedesktop.GeoClue2.Manager"), ses);
    const QDBusReply<QString> reply = manager.call(QStringLiteral("GetClient"));
    if (!reply.isValid())
        return; // no position; persistence-by-time only
    m_geoClientPath = reply.value();

    ses.connect(QStringLiteral("org.freedesktop.GeoClue2"), m_geoClientPath,
                QStringLiteral("org.freedesktop.GeoClue2.Client"),
                QStringLiteral("LocationUpdated"), this,
                SLOT(onGeoLocationUpdated(QDBusObjectPath,QDBusObjectPath)));

    QDBusInterface client(QStringLiteral("org.freedesktop.GeoClue2"),
                          m_geoClientPath,
                          QStringLiteral("org.freedesktop.GeoClue2.Client"), ses);
    client.setProperty(QStringLiteral("DesktopId"), QStringLiteral("harbour-trackerguard"));
    client.setProperty(QStringLiteral("DistanceThreshold"), 100u); // metres
    client.call(QStringLiteral("Start"));
}

void TrackerScanner::onGeoLocationUpdated(const QDBusObjectPath &,
                                          const QDBusObjectPath &locationPath)
{
    QDBusInterface loc(QStringLiteral("org.freedesktop.GeoClue2"),
                       locationPath.path(),
                       QStringLiteral("org.freedesktop.GeoClue2.Location"),
                       QDBusConnection::sessionBus());
    m_lat = loc.property(QStringLiteral("Latitude")).toDouble();
    m_lon = loc.property(QStringLiteral("Longitude")).toDouble();
    m_hasFix = true;
}
