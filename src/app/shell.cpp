#include "shell.h"
#include "audio/meters.h"
#include "core/placement.h"
#include "outputscale.h"
#include <KGlobalAccel>
#include <KStatusNotifierItem>
#include <LayerShellQt/Window>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDir>
#include <QFile>
#include <QHostInfo>
#include <QIcon>
#include <QJsonDocument>
#include <QMenu>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlContext>
#include <QRegularExpression>
#include <QScreen>
#include <QStandardPaths>
#include <QUrl>

void registerQmlTypes()
{
    qmlRegisterType<LevelMeter>("Pawdio", 1, 0, "LevelMeter");
    qmlRegisterType<SpectrumTap>("Pawdio", 1, 0, "SpectrumTap");
    qmlRegisterType<SpeakerTest>("Pawdio", 1, 0, "SpeakerTest");
    qmlRegisterUncreatableType<DeviceEntry>("Pawdio", 1, 0, "DeviceEntry", "");
    qmlRegisterUncreatableType<StreamEntry>("Pawdio", 1, 0, "StreamEntry", "");
    qmlRegisterUncreatableType<AppEntry>("Pawdio", 1, 0, "AppEntry", "");
    qmlRegisterUncreatableType<AppModel>("Pawdio", 1, 0, "AppModel", "");
    qmlRegisterUncreatableType<ChainModel>("Pawdio", 1, 0, "ChainModel", "");
}

Shell::Shell(Store *store, AudioBackend *audio, Processing *proc, Profiles *profiles, QObject *parent)
    : QObject(parent), m_store(store), m_audio(audio), m_proc(proc), m_profiles(profiles), m_visualizer(store)
{
    auto *c = m_engine.rootContext();
    c->setContextProperty("Audio", audio);
    c->setContextProperty("Processing", proc);
    c->setContextProperty("Profiles", profiles);
    c->setContextProperty("Settings", store->settings());
    c->setContextProperty("Store", store);
    c->setContextProperty("Shell", this);
    c->setContextProperty("Visualizer", &m_visualizer);
    connect(&m_visualizer, &Visualizer::failed, this, &Shell::setNotice);
    connect(&m_visualizer, &Visualizer::started, this, [this] { if (!m_store->setting("popupPinned").toBool()) closePopup(); });

    m_hidden.start();
    // Close when focus goes to another program, but not when it goes to our own drop-down.
    m_focus.setSingleShot(true);
    m_focus.setInterval(120);
    connect(&m_focus, &QTimer::timeout, this, [this] {
        if (popupVisible() && !QGuiApplication::focusWindow() && !m_store->setting("popupPinned").toBool())
            closePopup();
    });
    connect(qGuiApp, &QGuiApplication::focusWindowChanged, this, [this](QWindow *w) { w ? m_focus.stop() : m_focus.start(); });

    m_noticeTimer.setSingleShot(true);
    m_noticeTimer.setInterval(6000);
    connect(&m_noticeTimer, &QTimer::timeout, this, [this] { m_notice.clear(); Q_EMIT noticeChanged(); });
    connect(audio, &AudioBackend::deviceRemoved, this, [this](const QString &, const QString &label, bool) { setNotice(label + " was disconnected"); });
    connect(audio, &AudioBackend::deviceAdded, this, [this](const QString &, const QString &label, bool) {
        if (m_hidden.elapsed() > 5000 || popupVisible()) // not the initial listing
            setNotice(label + " is connected");
    });
    connect(this, &Shell::noticeChanged, this, [this] {
        if (m_notice.isEmpty() || popupVisible() || !m_store->setting("notifyDevices").toBool())
            return;
        auto m = QDBusMessage::createMethodCall("org.freedesktop.Notifications", "/org/freedesktop/Notifications", "org.freedesktop.Notifications", "Notify");
        m.setArguments({"Pawdio", 0u, "org.pawdio.Pawdio", m_notice, QString(), QStringList(), QVariantMap{{"transient", true}, {"desktop-entry", "org.pawdio.Pawdio"}}, 4000});
        QDBusConnection::sessionBus().asyncCall(m);
    });
}
Shell::~Shell()
{
    delete m_popup;
    delete m_center;
    delete m_tray; // also deletes the menu it was given
}

QString Shell::version() const { return QCoreApplication::applicationVersion(); }
void Shell::setNotice(const QString &t)
{
    m_notice = t;
    m_noticeTimer.start();
    Q_EMIT noticeChanged();
}

// ---------------------------------------------------------------- windows

QQuickWindow *Shell::createWindow(const QString &file)
{
    QQmlComponent comp(&m_engine, QUrl("qrc:/qml/" + file));
    QObject *o = comp.create();
    auto *w = qobject_cast<QQuickWindow *>(o);
    if (!w) {
        qCritical().noquote() << "Pawdio could not load" << file << comp.errorString();
        delete o;
    }
    return w;
}

void Shell::togglePopup(const QPoint &icon)
{
    if (popupVisible()) {
        closePopup();
        return;
    }
    // The click that took focus away already closed the popup; it must not reopen it.
    if (m_hidden.elapsed() < 250 && m_popup)
        return;
    if (!m_popup) {
        m_popup = createWindow("Popup.qml");
        if (!m_popup)
            return;
        connect(m_popup, &QWindow::visibleChanged, this, [this](bool v) {
            if (!v) {
                m_hidden.restart();
                m_audio->prune();
            }
            Q_EMIT popupVisibleChanged();
        });
    }
    const QList<QScreen *> screens = QGuiApplication::screens();
    QList<ScreenInfo> infos;
    const auto pixels = icon.isNull() ? QHash<QString, QSize>() : waylandOutputPixels();
    for (QScreen *s : screens) {
        const QSize px = pixels.value(s->name());
        infos << ScreenInfo{s->geometry(), px.isEmpty() ? s->devicePixelRatio() : double(px.width()) / s->geometry().width()};
    }
    IconSpot spot = icon.isNull() ? IconSpot() : locateIcon(infos, icon);
    if (spot.screen >= 0)
        m_iconPos = spot.pos;
    if (spot.screen < 0) { // a shortcut or a script: use the last click, or ask Plasma
        for (const QPoint &p : {m_iconPos, m_iconPos.isNull() ? askPlasmaForTray() : QPoint()})
            for (int i = 0; i < screens.size() && spot.screen < 0 && !p.isNull(); ++i)
                if (screens[i]->geometry().contains(p))
                    spot = {i, p};
    }
    QScreen *screen = spot.screen >= 0 ? screens[spot.screen] : QGuiApplication::primaryScreen();
    const QRect g = screen->geometry(), a = screen->availableGeometry();
    const QPoint p = spot.screen >= 0 ? spot.pos : g.bottomRight();
    const bool wayland = QGuiApplication::platformName() == u"wayland";
    m_popup->setScreen(screen);
    m_popup->setMaximumHeight(g.height() - 80);
    const QMargins reserved = wayland ? QMargins() : QMargins(a.left() - g.left(), a.top() - g.top(), g.right() - a.right(), g.bottom() - a.bottom());
    const Placement at = placePopup(g, p, m_popup->size(), 6, reserved);
    if (wayland) {
        using W = LayerShellQt::Window;
        W *l = W::get(m_popup);
        const bool horizontal = at.edge == Qt::BottomEdge || at.edge == Qt::TopEdge;
        W::Anchors anchors = at.edge == Qt::BottomEdge ? W::AnchorBottom : at.edge == Qt::TopEdge ? W::AnchorTop : at.edge == Qt::LeftEdge ? W::AnchorLeft : W::AnchorRight;
        anchors |= horizontal ? W::AnchorLeft : W::AnchorTop;
        l->setAnchors(anchors);
        l->setMargins(horizontal ? QMargins(at.pos.x(), 6, 0, 6) : QMargins(6, at.pos.y(), 6, 0));
        l->setScreen(screen); // QWindow::setScreen alone is ignored before the first show
        l->setLayer(W::LayerTop);
        l->setExclusiveZone(0); // sit next to panels, whatever their size, and reserve nothing
        l->setKeyboardInteractivity(W::KeyboardInteractivityOnDemand);
        l->setScope("pawdio-mixer");
    } else {
        m_popup->setPosition(g.topLeft() + at.pos);
    }
    m_popup->show();
    if (!m_store->setting("popupPinned").toBool())
        m_popup->requestActivate();
}
// Where the panel with the system tray is, in logical coordinates. Null outside Plasma.
QPoint Shell::askPlasmaForTray() const
{
    auto m = QDBusMessage::createMethodCall("org.kde.plasmashell", "/PlasmaShell", "org.kde.PlasmaShell", "evaluateScript");
    m.setAutoStartService(false);
    m.setArguments({QStringLiteral(
        "panels().forEach(function(p) { var t = p.widgets('org.kde.plasma.systemtray'); if (!t.length) return;"
        "var g = screenGeometry(p.screen), r = t[0].geometry, h = p.location == 'top' || p.location == 'bottom';"
        "var room = h ? g.width : g.height, start = p.alignment == 'left' ? 0 : p.alignment == 'right' ? room - p.length : (room - p.length) / 2;"
        "var along = start + (h ? r.x + r.width / 2 : r.y + r.height / 2);"
        "print([h ? g.x + along : p.location == 'left' ? g.x + 1 : g.x + g.width - 2, h ? (p.location == 'top' ? g.y + 1 : g.y + g.height - 2) : g.y + along].map(Math.round).join(' ') + ';'); });")});
    const QDBusMessage r = QDBusConnection::sessionBus().call(m, QDBus::Block, 400);
    const QStringList xy = r.arguments().value(0).toString().section(u';', 0, 0).split(u' ');
    return r.type() == QDBusMessage::ReplyMessage && xy.size() == 2 ? QPoint(xy[0].toInt(), xy[1].toInt()) : QPoint();
}

void Shell::closePopup()
{
    if (m_popup)
        m_popup->hide();
}

void Shell::openCenter(const QString &page)
{
    if (!m_store->setting("popupPinned").toBool())
        closePopup();
    m_page = page;
    if (!m_center) {
        m_center = createWindow("Center.qml");
        if (!m_center)
            return;
        // Free the whole scene when closed; only the tray needs to stay resident.
        connect(m_center, &QWindow::visibleChanged, this, [this](bool v) {
            if (!v && m_center) {
                m_center->deleteLater();
                m_center.clear();
            }
        });
    } else if (!page.isEmpty()) {
        Q_EMIT pageRequested(page);
    }
    m_center->show();
    m_center->raise();
    m_center->requestActivate();
}

// ---------------------------------------------------------------- tray

static QIcon trayIcon(const QString &state)
{
    QIcon i;
    for (int s : {16, 22, 24, 32, 44, 48, 64})
        i.addFile(QStringLiteral(":/assets/tray/pawdio-tray-%1-%2.png").arg(state).arg(s), QSize(s, s));
    return i;
}

void Shell::createTray()
{
    m_tray = new KStatusNotifierItem("pawdio", this);
    m_tray->setCategory(KStatusNotifierItem::Hardware);
    m_tray->setStatus(KStatusNotifierItem::Active);
    m_tray->setTitle("Pawdio");
    m_tray->setStandardActionsEnabled(false);
    m_menu = new QMenu;
    connect(m_menu, &QMenu::aboutToShow, this, &Shell::fillMenu);
    fillMenu();
    m_tray->setContextMenu(m_menu);
    connect(m_tray, &KStatusNotifierItem::activateRequested, this, [this](bool, const QPoint &p) { togglePopup(p); });
    connect(m_tray, &KStatusNotifierItem::secondaryActivateRequested, this, &Shell::toggleMute);
    connect(m_tray, &KStatusNotifierItem::scrollRequested, this, [this](int delta, Qt::Orientation o) {
        if (o == Qt::Vertical && delta)
            step(delta / 120.0 * m_store->setting("scrollStep").toDouble() / 100);
    });
    m_trayTimer.setSingleShot(true);
    m_trayTimer.setInterval(40);
    connect(&m_trayTimer, &QTimer::timeout, this, &Shell::updateTray);
    const auto later = [this] { m_trayTimer.start(); };
    const auto follow = [this, later] {
        if (auto *o = m_audio->output()) {
            connect(o, &VolumeEntry::volumeChanged, &m_trayTimer, qOverload<>(&QTimer::start), Qt::UniqueConnection);
            connect(o, &VolumeEntry::mutedChanged, &m_trayTimer, qOverload<>(&QTimer::start), Qt::UniqueConnection);
            connect(o, &VolumeEntry::labelChanged, &m_trayTimer, qOverload<>(&QTimer::start), Qt::UniqueConnection);
        }
        if (auto *i = m_audio->input())
            connect(i, &VolumeEntry::mutedChanged, &m_trayTimer, qOverload<>(&QTimer::start), Qt::UniqueConnection);
        later();
    };
    connect(m_audio, &AudioBackend::defaultsChanged, this, follow);
    connect(m_audio, &AudioBackend::recordingChanged, this, later);
    connect(m_audio, &AudioBackend::readyChanged, this, later);
    connect(m_profiles, &Profiles::changed, this, later);
    connect(m_proc, &Processing::statusChanged, this, later);
    follow();
    updateTray();
    setupShortcuts();
}

void Shell::updateTray()
{
    if (!m_tray)
        return;
    auto *o = m_audio->output();
    const QString state = !o ? "none" : o->muted() || o->volume() < 0.005 ? "muted" : o->volume() < 0.34 ? "low" : o->volume() > 0.67 ? "high" : "normal";
    if (state != m_trayIcon) {
        m_trayIcon = state;
        m_tray->setIconByPixmap(trayIcon(state));
        m_tray->setToolTipIconByPixmap(QIcon(":/assets/icons/pawdio-64.png"));
    }
    QStringList lines;
    if (!o) {
        m_tray->setToolTipTitle("Pawdio");
        lines << (m_audio->ready() ? "No output device" : "Waiting for the audio server");
    } else {
        m_tray->setToolTipTitle(o->label() + (o->muted() ? ": muted" : QStringLiteral(": %1%").arg(qRound(o->volume() * 100))));
        QString p = "Profile: " + m_profiles->currentName();
        if (m_proc->bypass())
            p += " (bypassed)";
        else if (m_profiles->modified())
            p += " (adjusted)";
        lines << p;
    }
    if (m_store->setting("micInTray").toBool() && m_audio->input()) {
        QStringList who;
        for (AppEntry *a : m_audio->recorders()->items())
            if (a->active())
                who << a->label();
        lines << (m_audio->input()->muted() ? "Microphone muted" : who.isEmpty() ? "Microphone ready" : "Microphone in use by " + who.join(", "));
    }
    m_tray->setToolTipSubTitle(lines.join("<br>"));
}

void Shell::fillMenu()
{
    m_menu->clear();
    const auto check = [&](QMenu *m, const QString &t, bool on, auto fn) {
        QAction *a = m->addAction(t);
        a->setCheckable(true);
        a->setChecked(on);
        connect(a, &QAction::triggered, this, fn);
    };
    auto *o = m_audio->output();
    auto *i = m_audio->input();
    check(m_menu, "Mute", o && o->muted(), [this] { toggleMute(); });
    check(m_menu, "Mute microphone", i && i->muted(), [this] { toggleMic(); });
    check(m_menu, "Bypass processing", m_proc->bypass(), [this] { m_proc->setBypass(!m_proc->bypass()); });
    m_menu->addSeparator();
    QMenu *out = m_menu->addMenu("Output");
    for (QObject *d : m_audio->outputObjects()) {
        auto *e = static_cast<DeviceEntry *>(d);
        check(out, e->label(), e == o, [this, n = e->name()] { if (auto *d = m_audio->device(n)) d->makeDefault(); });
    }
    QMenu *prof = m_menu->addMenu("Profile");
    for (const QVariant &v : m_profiles->list()) {
        const QVariantMap p = v.toMap();
        check(prof, p["text"].toString(), p["value"].toString() == m_profiles->current(), [this, id = p["value"].toString()] { m_profiles->select(id); });
    }
    m_menu->addSeparator();
    connect(m_menu->addAction("Open control center"), &QAction::triggered, this, [this] { openCenter(); });
    connect(m_menu->addAction("Settings…"), &QAction::triggered, this, [this] { openCenter("settings"); });
    m_menu->addSeparator();
    connect(m_menu->addAction("Quit Pawdio"), &QAction::triggered, qApp, &QCoreApplication::quit);
}

// ---------------------------------------------------------------- actions

void Shell::step(double d)
{
    m_audio->stepOutputVolume(d);
    showOsd();
}
void Shell::toggleMute()
{
    if (auto *o = m_audio->output()) {
        o->setMuted(!o->muted());
        showOsd();
    }
}
void Shell::toggleMic()
{
    if (auto *i = m_audio->input())
        i->setMuted(!i->muted());
}
void Shell::showOsd()
{
    if (!m_store->setting("osd").toBool() || popupVisible())
        return;
    QTimer::singleShot(30, this, [this] {
        auto *o = m_audio->output();
        if (!o)
            return;
        auto m = QDBusMessage::createMethodCall("org.kde.plasmashell", "/org/kde/osdService", "org.kde.osdService", "volumeChanged");
        m.setArguments({o->muted() ? 0 : qRound(o->volume() * 100), qRound(std::max(1.0, m_audio->maxVolume()) * 100)});
        m.setAutoStartService(false);
        QDBusConnection::sessionBus().asyncCall(m);
    });
}

void Shell::setupShortcuts()
{
    // Registered without default keys: Plasma already owns the media keys.
    const auto add = [this](const char *id, const QString &text, auto fn) {
        auto *a = new QAction(text, this);
        a->setObjectName(QLatin1String(id));
        a->setProperty("componentName", "org.pawdio.Pawdio");
        a->setProperty("componentDisplayName", "Pawdio");
        KGlobalAccel::self()->setDefaultShortcut(a, {});
        KGlobalAccel::self()->setShortcut(a, {});
        if constexpr (!std::is_null_pointer_v<decltype(fn)>)
            connect(a, &QAction::triggered, this, fn);
        return a;
    };
    const auto amount = [this] { return m_store->setting("scrollStep").toDouble() / 100; };
    add("mixer", "Show or hide the mixer", [this] { togglePopup({}); });
    add("volume-up", "Raise volume", [this, amount] { step(amount()); });
    add("volume-down", "Lower volume", [this, amount] { step(-amount()); });
    add("volume-up-fine", "Raise volume by 1%", [this] { step(0.01); });
    add("volume-down-fine", "Lower volume by 1%", [this] { step(-0.01); });
    add("mute", "Mute or unmute", [this] { toggleMute(); });
    add("mic-mute", "Mute or unmute the microphone", [this] { toggleMic(); });
    add("bypass", "Turn processing on or off", [this] { m_proc->setBypass(!m_proc->bypass()); });
    add("next-profile", "Switch to the next profile", [this] { m_profiles->selectNext(); });
    auto *ptt = add("push-to-talk", "Push to talk (hold)", nullptr);
    connect(KGlobalAccel::self(), &KGlobalAccel::globalShortcutActiveChanged, this, [this, ptt](QAction *a, bool active) {
        if (a == ptt && m_audio->input())
            m_audio->input()->setMuted(!active);
    });
}
void Shell::openShortcutSettings() { QProcess::startDetached("systemsettings", {"kcm_keys", "--args", "org.pawdio.Pawdio"}); }

static QString autostartPath() { return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/autostart/org.pawdio.Pawdio.desktop"; }
bool Shell::autostart() const { return QFile::exists(autostartPath()); }
void Shell::setAutostart(bool on)
{
    if (!on) {
        QFile::remove(autostartPath());
        return;
    }
    QDir().mkpath(QFileInfo(autostartPath()).path());
    QFile f(autostartPath());
    if (f.open(QIODevice::WriteOnly))
        f.write("[Desktop Entry]\nType=Application\nName=Pawdio\nIcon=org.pawdio.Pawdio\nExec=" + QCoreApplication::applicationFilePath().toUtf8() + "\nX-KDE-autostart-phase=2\n");
}
QUrl Shell::iconSource(const QString &name) const { return QUrl("image://icon/" + QString::fromUtf8(QUrl::toPercentEncoding(name))); }
QString Shell::saveText(const QString &text, const QUrl &file) const
{
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::WriteOnly))
        return "The file could not be written: " + f.errorString();
    f.write(text.toUtf8());
    return {};
}
void Shell::copyText(const QString &t) const { QGuiApplication::clipboard()->setText(t); }

QString Shell::diagnostics() const
{
    QString s;
    const auto line = [&](const QString &k, const QString &v) { s += k + ": " + v + '\n'; };
    line("Pawdio", version());
    line("Qt", QString::fromLatin1(qVersion()) + " on " + QGuiApplication::platformName());
    line("Server", m_audio->serverText());
    const QVariantMap st = m_proc->status();
    line("Engine", st["connected"].toBool() ? "running" : m_proc->needsEngine() ? "not running" : "not needed");
    line("Processing", m_proc->bypass() ? "bypassed" : st["active"].toBool() ? "on, stages: " + st["stages"].toStringList().join(" + ") : "off");
    line("Added latency", QStringLiteral("%1 ms").arg(m_proc->latency()));
    if (!m_proc->error().isEmpty()) line("Problem", m_proc->error());
    if (const auto sk = st["skipped"].toStringList(); !sk.isEmpty()) line("Effects left out", sk.join(", "));
    const auto c = m_proc->caps();
    line("Plugins", QStringLiteral("LSP %1, Calf %2, RNNoise %3").arg(c.lsp ? "yes" : "no", c.calf ? "yes" : "no", c.rnnoise ? "yes" : "no"));
    line("Profile", m_profiles->currentName() + (m_profiles->modified() ? " (adjusted)" : ""));
    line("Surround mode", m_proc->upmixMode());
    line("Other processing", m_audio->foreignProcessor().isEmpty() ? "none" : m_audio->foreignProcessor());
    for (const auto &list : {m_audio->outputs(), m_audio->inputs()})
        for (DeviceEntry *d : list)
            line(QString(d->isInput() ? "Input" : "Output") + (d->isDefault() ? " (default)" : ""), QStringLiteral("%1, %2, %3, %4%, %5").arg(d->kind(), d->layout(), d->format()).arg(qRound(d->volume() * 100)).arg(d->name()));
    line("Applications", QStringLiteral("%1 playing or recent, %2 recording").arg(m_audio->apps()->rowCount()).arg(m_audio->recorders()->rowCount()));
    // No names of people, machines, or individual devices leave in a report.
    s.replace(QRegularExpression("([0-9A-Fa-f]{2}[:_]){5}[0-9A-Fa-f]{2}"), "xx:xx:xx:xx:xx:xx");
    s.replace(QRegularExpression("(usb-[^\\s,]*?)_[0-9A-Za-z]{8,}(-[0-9]{2})"), "\\1_SERIAL\\2");
    for (const QString &priv : {QHostInfo::localHostName(), QString::fromLocal8Bit(qgetenv("USER")), QDir::home().dirName()})
        if (priv.size() > 2)
            s.replace(priv, "[hidden]", Qt::CaseInsensitive);
    return s;
}

// ---------------------------------------------------------------- D-Bus control

void Control::ToggleMixer() { m_shell->togglePopup({}); }
void Control::SetVolume(double p)
{
    if (auto *o = m_audio->output()) {
        o->setVolume(p / 100);
        m_shell->showOsd();
    }
}
bool Control::SetAppVolume(const QString &app, double p)
{
    for (AppEntry *a : m_audio->apps()->items())
        if (a->key() == app.toLower() || !a->label().compare(app, Qt::CaseInsensitive)) {
            a->setVolume(p / 100);
            return true;
        }
    return false;
}
bool Control::SetProfile(const QString &n)
{
    for (const QVariant &v : m_profiles->list()) {
        const QVariantMap p = v.toMap();
        if (p["value"].toString() == n || !p["text"].toString().compare(n, Qt::CaseInsensitive)) {
            m_profiles->select(p["value"].toString());
            return true;
        }
    }
    return false;
}
bool Control::SetSurround(const QString &m)
{
    if (!dsp::upmixModes().contains(m))
        return false;
    m_proc->setUpmixMode(m);
    return true;
}
bool Control::SetOutput(const QString &n)
{
    for (DeviceEntry *d : m_audio->outputs())
        if (d->name() == n || !d->label().compare(n, Qt::CaseInsensitive)) {
            d->makeDefault();
            return true;
        }
    return false;
}
QString Control::Status() const
{
    auto *o = m_audio->output();
    auto *i = m_audio->input();
    QJsonArray apps, outs;
    for (AppEntry *a : m_audio->apps()->items())
        apps.append(QJsonObject{{"key", a->key()}, {"name", a->label()}, {"volume", qRound(a->volume() * 100)}, {"muted", a->muted()}, {"playing", a->active()}, {"streams", a->streams().size()}});
    for (DeviceEntry *d : m_audio->outputs())
        outs.append(QJsonObject{{"name", d->name()}, {"label", d->label()}, {"default", d == o}});
    return QString::fromUtf8(QJsonDocument(QJsonObject{{"output", o ? o->label() : QString()}, {"volume", o ? qRound(o->volume() * 100) : 0}, {"muted", o && o->muted()},
        {"microphoneMuted", i && i->muted()}, {"recording", m_audio->recording()}, {"profile", m_profiles->currentName()}, {"surround", m_proc->upmixMode()},
        {"bypass", m_proc->bypass()}, {"processing", m_proc->active()}, {"applications", apps}, {"outputs", outs}, {"popup", m_shell->popupVisible()}}).toJson());
}
void Control::Quit() { QCoreApplication::quit(); }
