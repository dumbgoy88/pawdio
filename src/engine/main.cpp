#include "engine.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusError>
#include <csignal>
#include <sys/socket.h>
#include <unistd.h>

static int signalFd[2];

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationName("pawdio-engine");
    app.setApplicationVersion(PAWDIO_VERSION);

    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerService("org.pawdio.Engine")) {
        qInfo("the Pawdio engine is already running");
        return 0;
    }
    // Leave cleanly on SIGTERM so streams are handed back before the sinks go away.
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, signalFd) == 0) {
        auto *n = new QSocketNotifier(signalFd[1], QSocketNotifier::Read, &app);
        QObject::connect(n, &QSocketNotifier::activated, &app, &QCoreApplication::quit);
        for (int s : {SIGTERM, SIGINT, SIGHUP})
            std::signal(s, [](int) { char c = 1; [[maybe_unused]] auto r = ::write(signalFd[0], &c, 1); });
    }
    Engine engine;
    if (!engine.start())
        return 1;
    bus.registerObject("/Engine", &engine, QDBusConnection::ExportScriptableContents);
    // The session ended without a signal: do not linger as an orphan.
    bus.connect(QString(), "/org/freedesktop/DBus/Local", "org.freedesktop.DBus.Local", "Disconnected", &app, SLOT(quit()));
    return app.exec();
}
