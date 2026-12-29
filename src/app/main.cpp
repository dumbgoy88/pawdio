#include "audio/meters.h"
#include "shell.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QCursor>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDir>
#include <QIcon>
#include <QLibraryInfo>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <cstdio>

// Application icons from the user's icon theme, with a kit icon as the last resort.
class IconProvider : public QQuickImageProvider
{
public:
    IconProvider() : QQuickImageProvider(Pixmap) {}
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &want) override
    {
        const QSize s = want.isValid() ? want : QSize(24, 24);
        const QString name = QUrl::fromPercentEncoding(id.toUtf8());
        QIcon icon = name.startsWith(u'/') ? QIcon(name) : QIcon::fromTheme(name);
        if (icon.isNull()) icon = QIcon::fromTheme(name.toLower());
        if (icon.isNull()) icon = QIcon::fromTheme(name.section(u'.', -1).toLower());
        if (icon.isNull()) icon = QIcon::fromTheme("applications-multimedia");
        QPixmap p = icon.pixmap(s);
        if (p.isNull()) {
            p = QPixmap(s);
            p.fill(Qt::transparent);
        }
        if (size) *size = p.size();
        return p;
    }
};

// Renders the real windows to PNG files, for documentation and visual tests.
static int snapshot(Shell &shell, const QString &dir, const QStringList &pages)
{
    QDir().mkpath(dir);
    const auto wait = [](int ms) { QEventLoop l; QTimer::singleShot(ms, &l, &QEventLoop::quit); l.exec(); };
    int failures = 0;
    QCursor::setPos(5000, 5000);
    for (const QString &p : pages) {
        const bool popup = p == u"popup";
        if (!popup) shell.openCenter(p);
        QQuickWindow *w = popup ? shell.createWindow("Popup.qml") : nullptr;
        if (popup && w) w->show();
        if (!popup)
            for (QWindow *t : QGuiApplication::topLevelWindows())
                if (t->isVisible() && t->objectName() == u"center") w = qobject_cast<QQuickWindow *>(t);
        wait(1200);
        if (!w || !w->grabWindow().save(dir + '/' + p + ".png")) ++failures;
        if (popup) delete w;
    }
    return failures;
}

int main(int argc, char **argv)
{
    // The interface is small and mostly still; one render thread less per window.
    if (!qEnvironmentVariableIsSet("QSG_RENDER_LOOP")) qputenv("QSG_RENDER_LOOP", "basic");
    QApplication app(argc, argv);
    app.setApplicationName("pawdio");
    app.setApplicationDisplayName("Pawdio");
    app.setOrganizationDomain("pawdio.org");
    app.setDesktopFileName("org.pawdio.Pawdio");
    app.setApplicationVersion(PAWDIO_VERSION);
    app.setQuitOnLastWindowClosed(false);
    QIcon icon;
    for (int s : {16, 22, 24, 32, 48, 64, 128, 256})
        icon.addFile(QStringLiteral(":/assets/icons/pawdio-%1.png").arg(s), QSize(s, s));
    app.setWindowIcon(icon);

    QCommandLineParser cli;
    cli.setApplicationDescription("Audio control center for the system tray");
    cli.addHelpOption();
    cli.addVersionOption();
    const QCommandLineOption center("center", "Open the control center"), page("page", "Page to open", "page");
    QCommandLineOption snap("snapshot", "Render windows into a directory and exit", "dir");
    snap.setFlags(QCommandLineOption::HiddenFromHelp);
    cli.addOptions({center, page, snap});
    cli.process(app);

    auto bus = QDBusConnection::sessionBus();
    if (!cli.isSet(snap) && !bus.registerService("org.pawdio.Pawdio")) {
        QDBusInterface other("org.pawdio.Pawdio", "/Control", "org.pawdio.Control", bus);
        cli.isSet(center) || cli.isSet(page) ? other.call("OpenCenter", cli.value(page)) : other.call("ToggleMixer");
        return 0;
    }

    qmlRegisterType<LevelMeter>("Pawdio", 1, 0, "LevelMeter");
    qmlRegisterType<SpectrumTap>("Pawdio", 1, 0, "SpectrumTap");
    qmlRegisterType<SpeakerTest>("Pawdio", 1, 0, "SpeakerTest");
    qmlRegisterUncreatableType<DeviceEntry>("Pawdio", 1, 0, "DeviceEntry", "");
    qmlRegisterUncreatableType<StreamEntry>("Pawdio", 1, 0, "StreamEntry", "");
    qmlRegisterUncreatableType<AppEntry>("Pawdio", 1, 0, "AppEntry", "");
    qmlRegisterUncreatableType<AppModel>("Pawdio", 1, 0, "AppModel", "");
    qmlRegisterUncreatableType<ChainModel>("Pawdio", 1, 0, "ChainModel", "");

    Store store;
    AudioBackend audio(&store);
    Processing processing(&store, &audio);
    Profiles profiles(&store, &audio, &processing);
    Shell shell(&store, &audio, &processing, &profiles);
    shell.engine()->addImageProvider("icon", new IconProvider);

    if (cli.isSet(snap)) {
        int rc = 0;
        QTimer::singleShot(1200, &app, [&] {
            rc = snapshot(shell, cli.value(snap), cli.positionalArguments().isEmpty() ? QStringList{"mixer", "popup", "devices", "surround", "effects", "profiles", "microphone", "settings"} : cli.positionalArguments());
            app.quit();
        });
        app.exec();
        return rc;
    }
    Control control(&shell, &audio, &processing, &profiles, &store);
    bus.registerObject("/Control", &control, QDBusConnection::ExportScriptableContents);
    shell.createTray();
    if (cli.isSet(center) || cli.isSet(page))
        shell.openCenter(cli.value(page));
    // The session ended without a signal: do not linger as an orphan.
    bus.connect(QString(), "/org/freedesktop/DBus/Local", "org.freedesktop.DBus.Local", "Disconnected", &app, SLOT(quit()));
    return app.exec();
}
