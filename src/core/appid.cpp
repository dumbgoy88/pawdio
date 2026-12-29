#include "appid.h"
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSet>

static QString clean(QString s)
{
    s = s.trimmed().toLower();
    static const QRegularExpression odd("[^a-z0-9._+-]+");
    return s.replace(odd, "-");
}

// Steam sets this for every game it launches; it survives Proton updates and new PIDs.
static QString steamAppId(const QVariantMap &p)
{
    bool ok = false;
    const int pid = p.value("application.process.id").toInt(&ok);
    if (!ok || pid <= 1)
        return {};
    QFile f(QStringLiteral("/proc/%1/environ").arg(pid));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    for (const QByteArray &e : f.read(256 * 1024).split('\0'))
        if (e.startsWith("SteamAppId=") && e.size() > 11 && e.mid(11) != "0")
            return QString::fromLatin1(e.mid(11));
    return {};
}

AppIdentity identifyApp(const QVariantMap &p)
{
    const auto s = [&](const char *k) { return p.value(QLatin1String(k)).toString().trimmed(); };
    AppIdentity id;
    const QString role = s("media.role"), binary = s("application.process.binary");
    const QString bin = binary.section(u'/', -1).section(u'\\', -1);
    QString name = s("application.name");
    if (name.isEmpty())
        name = s("node.description").isEmpty() ? s("node.name") : s("node.description");
    // "PipeWire ALSA [fooyin]" and "ALSA plug-in [fooyin]" hide the real name.
    static const QRegularExpression wrapped("^(?:PipeWire ALSA|ALSA plug-in|alsa_playback\\.|alsa_capture\\.)\\s*\\[?([^\\]]+)\\]?$");
    if (const auto m = wrapped.match(name); m.hasMatch())
        name = m.captured(1);

    id.icon = s("application.icon-name").isEmpty() ? s("application.icon_name") : s("application.icon-name");
    id.event = role == u"event" || role == u"Notification" || role == u"notification" || s("event.id").size() > 0 || name == u"libcanberra";

    static const QSet<QString> hosts = {"wine", "wine64", "wine-preloader", "wine64-preloader", "wine64-preloade", "wineserver"};
    const bool windows = bin.endsWith(".exe", Qt::CaseInsensitive) || hosts.contains(bin) || name.endsWith(".exe", Qt::CaseInsensitive);
    static const QSet<QString> generic = {"", "electron", "chromium", "python", "python3", "java", "audio-stream", "audiostream", "sdl-application", "chromium-input", "playstream", "pipewire", "pw-cat", "audio-src", "webrtc-voiceengine"};

    if (const QString steam = id.event || bin == u"steam" || bin == u"steamwebhelper" ? QString() : steamAppId(p); !steam.isEmpty()) {
        id.key = "steam:" + steam;
        id.icon = "steam_icon_" + steam;
    } else if (windows) {
        const QString exe = name.endsWith(".exe", Qt::CaseInsensitive) || hosts.contains(bin) ? name : bin;
        id.key = "wine:" + clean(exe);
        if (id.icon.isEmpty())
            id.icon = "wine";
    } else if (const QString app = s("application.id"); !app.isEmpty() && !app.startsWith("org.PulseAudio") && !app.startsWith("org.kde.libcanberra")) {
        id.key = clean(app);
    } else {
        // Helper processes: the application's own name says more than "electron" does.
        const QString b = clean(bin), n = clean(name);
        id.key = generic.contains(b) ? n : b;
        if (id.key.isEmpty())
            id.key = n.isEmpty() ? QStringLiteral("unknown") : n;
    }
    // Suffixes that vary between builds of the same program.
    static const QRegularExpression tail("(-bin|\\.bin|-wrapped|\\.appimage)$");
    id.key.remove(tail);

    if (name.endsWith(".exe", Qt::CaseInsensitive))
        name.chop(4);
    if (generic.contains(clean(name)) && !bin.isEmpty() && !generic.contains(clean(bin)))
        name = bin;
    if (!name.isEmpty() && name == name.toLower())
        name[0] = name[0].toUpper();
    id.name = name.isEmpty() ? QStringLiteral("Unknown application") : name;
    if (id.icon.isEmpty())
        id.icon = id.key.section(u':', -1);
    return id;
}
