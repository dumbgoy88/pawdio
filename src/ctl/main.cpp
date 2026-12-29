// pawdioctl: scripting, key bindings, and recovery that works without the interface.
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QThread>
#include <cstdio>

static int fail(const QString &m) { fprintf(stderr, "pawdioctl: %s\n", qPrintable(m)); return 1; }

static QDBusMessage call(const char *method, const QVariantList &args = {})
{
    auto m = QDBusMessage::createMethodCall("org.pawdio.Pawdio", "/Control", "org.pawdio.Control", QLatin1String(method));
    m.setArguments(args);
    m.setAutoStartService(false);
    return QDBusConnection::sessionBus().call(m, QDBus::Block, 5000);
}
static int run(const char *method, const QVariantList &args = {})
{
    const QDBusMessage r = call(method, args);
    if (r.type() == QDBusMessage::ErrorMessage)
        return fail(r.errorName() == u"org.freedesktop.DBus.Error.ServiceUnknown" ? "Pawdio is not running." : r.errorMessage());
    if (!r.arguments().isEmpty()) {
        if (r.arguments()[0].metaType().id() == QMetaType::Bool)
            return r.arguments()[0].toBool() ? 0 : fail("no match for “" + args.value(0).toString() + "”. Try: pawdioctl status");
        puts(qPrintable(r.arguments()[0].toString().trimmed()));
    }
    return 0;
}

// Stops all processing and sets its settings aside. Needs neither the interface nor a
// healthy engine, and never touches PipeWire's own configuration.
static int recover()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/pawdio/";
    call("Quit");
    auto bus = QDBusConnection::sessionBus();
    auto quit = QDBusMessage::createMethodCall("org.pawdio.Engine", "/Engine", "org.pawdio.Engine", "Quit");
    quit.setAutoStartService(false);
    bus.call(quit, QDBus::Block, 2000);
    if (!qEnvironmentVariableIsSet("PAWDIO_SANDBOX"))
        QProcess::execute("systemctl", {"--user", "--quiet", "stop", "pawdio-engine.service"});
    const auto alive = [&](const char *s) { return bus.interface()->isServiceRegistered(QLatin1String(s)).value(); };
    for (int i = 0; i < 20 && (alive("org.pawdio.Engine") || alive("org.pawdio.Pawdio")); ++i)
        QThread::msleep(100);
    for (const char *s : {"org.pawdio.Engine", "org.pawdio.Pawdio"})
        if (alive(s)) { // it does not answer: end exactly that process
            const uint pid = bus.interface()->servicePid(QLatin1String(s));
            if (pid > 1) QProcess::execute("kill", {"-9", QString::number(pid)});
        }
    puts("Pawdio and its audio engine are stopped.");

    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss");
    if (QFile::exists(dir + "engine.json") && QFile::rename(dir + "engine.json", dir + "engine.json.before-recovery-" + stamp))
        puts("The engine's settings were set aside.");
    QFile f(dir + "config.json");
    if (f.open(QIODevice::ReadOnly)) {
        const QByteArray raw = f.readAll();
        f.close();
        QFile::copy(f.fileName(), f.fileName() + ".before-recovery-" + stamp);
        QJsonObject o = QJsonDocument::fromJson(raw).object();
        o.remove("processing");
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.write(QJsonDocument(o).toJson());
            printf("Processing is off. A copy of your settings is in %sconfig.json.before-recovery-%s\n", qPrintable(dir), qPrintable(stamp));
        }
    }
    QProcess p;
    p.start("pactl", {"get-default-sink"});
    p.waitForFinished(3000);
    const QString sink = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
    if (sink.isEmpty() || sink == u"@DEFAULT_SINK@") {
        puts("There is no default output. If sound is still missing, restart the audio server with:\n"
             "  systemctl --user restart wireplumber pipewire pipewire-pulse");
        return 1;
    }
    printf("Sound now plays directly on: %s\n", qPrintable(sink));
    return 0;
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationVersion(PAWDIO_VERSION);
    const QStringList a = app.arguments().mid(1);
    const QString c = a.value(0), v = a.value(1);
    if (c == u"volume" && !v.isEmpty()) {
        QString n = v;
        n.remove(u'%');
        bool ok = false;
        const double x = n.toDouble(&ok);
        if (!ok) return fail("“" + v + "” is not a volume. Examples: 40, +5, -5");
        return n.startsWith(u'+') || n.startsWith(u'-') ? run("ChangeVolume", {x}) : run("SetVolume", {x});
    }
    if (c == u"app" && a.size() == 3) {
        bool ok = false;
        const double x = QString(a[2]).remove(u'%').toDouble(&ok);
        return ok ? run("SetAppVolume", {v, x}) : fail("“" + a[2] + "” is not a volume.");
    }
    if (c == u"mute") return run("ToggleMute");
    if (c == u"mic") return run("ToggleMicrophone");
    if (c == u"mixer") return run("ToggleMixer");
    if (c == u"center") return run("OpenCenter", {v});
    if (c == u"profile" && !v.isEmpty()) return run("SetProfile", {v});
    if (c == u"surround" && !v.isEmpty()) return run("SetSurround", {v});
    if (c == u"output" && !v.isEmpty()) return run("SetOutput", {v});
    if (c == u"bypass") return v == u"on" ? run("SetBypass", {true}) : v == u"off" ? run("SetBypass", {false}) : run("ToggleBypass");
    if (c == u"undo") return run("Undo");
    if (c == u"status") return run("Status");
    if (c == u"diagnostics") return run("Diagnostics");
    if (c == u"quit") return run("Quit");
    if (c == u"recover") return recover();
    if (c == u"--version") { puts(PAWDIO_VERSION); return 0; }
    puts("Usage: pawdioctl <command>\n\n"
         "  volume 40 | +5 | -5      set or change the output volume, in percent\n"
         "  app <name> <percent>     set one application's volume\n"
         "  mute                     mute or unmute the output\n"
         "  mic                      mute or unmute the microphone\n"
         "  output <name>            choose the output device\n"
         "  profile <name>           switch profile\n"
         "  surround <mode>          off, duplicate, surround, music, cinema, rear, matrix\n"
         "  bypass [on|off]          turn all processing off or back on\n"
         "  undo                     undo the last processing change\n"
         "  mixer                    show or hide the mixer\n"
         "  center [page]            open the control center\n"
         "  status                   current state as JSON\n"
         "  diagnostics              technical report without personal details\n"
         "  quit                     close the tray program; processing keeps running\n"
         "  recover                  stop all processing and restore plain audio");
    return c.isEmpty() || c == u"help" || c == u"--help" || c == u"-h" ? 0 : 2;
}
