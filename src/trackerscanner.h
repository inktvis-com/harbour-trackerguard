#ifndef TRACKERSCANNER_H
#define TRACKERSCANNER_H

#include <QObject>
#include <QTimer>
#include <QVariantList>

class SightingStore;

class TrackerScanner : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool scanning READ scanning NOTIFY stateChanged)
    Q_PROPERTY(bool hasAlerts READ hasAlerts NOTIFY stateChanged)
    Q_PROPERTY(QVariantList sightings READ sightings NOTIFY stateChanged)

public:
    explicit TrackerScanner(bool headless, QObject *parent = nullptr);

    bool scanning() const { return m_running; }
    bool hasAlerts() const;
    QVariantList sightings() const;

    Q_INVOKABLE void start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE void startBackgroundService();

signals:
    void stateChanged();
    void alertRaised(const QString &title, const QString &body);

private slots:
    void startWindow();
    void endWindow();
    void onInterfacesAdded(const QDBusObjectPath &path, const QVariantMap &interfaces);
    void onPropertiesChanged(const QString &interface,
                             const QVariantMap &changed, const QStringList &invalidated);
    void onGeoLocationUpdated(const QDBusObjectPath &oldLocation,
                              const QDBusObjectPath &newLocation);

private:
    void connectSignals();
    QString adapterPath();
    void inspectDevice(const QString &path);
    void updateFromProps(const QVariantMap &props);
    void evaluateAlerts();
    void postNotification(const QString &summary, const QString &body);
    void setupGeoclue();

    bool m_headless;
    bool m_running = false;
    QTimer m_cycleTimer;
    QString m_adapterPath;
    SightingStore *m_store = nullptr;
    QStringList m_seenThisWindow;
    QString m_dataDir;

    QString m_geoClientPath;
    double m_lat = 0, m_lon = 0;
    bool m_hasFix = false;
};

#endif
