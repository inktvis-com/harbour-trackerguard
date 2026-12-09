#include <sailfishapp.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickView>
#include <QStringList>
#include <QTimer>
#include <QtGlobal>
#include <QtQml>
#include <QStandardPaths>

#include "trackerscanner.h"

static void touchUiLock()
{
    const QString dataDir =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);
    QFile f(dataDir + QStringLiteral("/ui.lock"));
    if (f.open(QIODevice::WriteOnly)) {
        f.write("1");
        f.close();
    }
}

int main(int argc, char *argv[])
{
    // Background daemon mode: no GUI, run the scan cycle + notifications.
    if (QCoreApplication::arguments().contains(QStringLiteral("--daemon"))) {
        QCoreApplication app(argc, argv);
        app.setApplicationName(QStringLiteral("harbour-trackerguard"));
        TrackerScanner scanner(/*headless=*/true);
        scanner.startBackgroundService(); // no-op in daemon mode; scanner.start() below
        scanner.start();
        return app.exec();
    }

    // Normal UI mode
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    QScopedPointer<QQuickView> view(SailfishApp::createView());

    qmlRegisterType<TrackerScanner>("harbour.trackerguard", 1, 0, "TrackerScanner");

    QObject::connect(view->engine(), &QQmlEngine::quit,
                     app.data(), &QCoreApplication::quit);

    // Keep a "ui.lock" marker so the headless service steps aside while the
    // UI is open.
    touchUiLock();
    QTimer *lockTimer = new QTimer(app.data());
    QObject::connect(lockTimer, &QTimer::timeout, &touchUiLock);
    lockTimer->start(10 * 1000);

    view->setSource(QUrl(QStringLiteral("qml/harbour-trackerguard.qml")));
    view->show();
    return app->exec();
}
