// Desktop integration: tray icon, windows, shortcuts, on-screen display, D-Bus control.
#pragma once
#include "profiles.h"
#include "visualizer.h"
#include <QElapsedTimer>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickWindow>

class KStatusNotifierItem;
class QAction;
class QMenu;

void registerQmlTypes();

class Shell : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool popupVisible READ popupVisible NOTIFY popupVisibleChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged) // e.g. a device just left
public:
    Shell(Store *store, AudioBackend *audio, Processing *proc, Profiles *profiles, QObject *parent = nullptr);
    ~Shell() override;
    void createTray();
    QQmlEngine *engine() { return &m_engine; }
    QQuickWindow *createWindow(const QString &file);

    bool popupVisible() const { return m_popup && m_popup->isVisible(); }
    QString version() const;
    QString notice() const { return m_notice; }
    Q_INVOKABLE void openCenter(const QString &page = {});
    Q_INVOKABLE void closePopup();
    Q_INVOKABLE void openShortcutSettings();
    Q_INVOKABLE QString diagnostics() const;
    Q_INVOKABLE QString saveText(const QString &text, const QUrl &file) const;
    Q_INVOKABLE void copyText(const QString &text) const;
    Q_INVOKABLE void setAutostart(bool on);
    Q_INVOKABLE bool autostart() const;
    Q_INVOKABLE QUrl iconSource(const QString &name) const;
    Q_INVOKABLE QString pendingPage() { return std::exchange(m_page, {}); }
    void togglePopup(const QPoint &icon);
    void step(double delta);
    void toggleMute();
    void toggleMic();
    void showOsd();
Q_SIGNALS:
    void popupVisibleChanged();
    void noticeChanged();
    void pageRequested(const QString &page);
private:
    void updateTray();
    QPoint askPlasmaForTray() const;
    void fillMenu();
    void setupShortcuts();
    void setNotice(const QString &text);
    Store *m_store;
    AudioBackend *m_audio;
    Processing *m_proc;
    Profiles *m_profiles;
    Visualizer m_visualizer;
    QQmlEngine m_engine;
    KStatusNotifierItem *m_tray = nullptr;
    QMenu *m_menu = nullptr;
    QPointer<QQuickWindow> m_popup, m_center;
    QElapsedTimer m_hidden;
    QTimer m_focus, m_noticeTimer, m_trayTimer, m_release;
    QString m_notice, m_page, m_trayIcon;
    QPoint m_iconPos;
    bool m_talking = false;
};

// org.pawdio.Pawdio /Control: used by pawdioctl and for scripting.
class Control : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.pawdio.Control")
public:
    Control(Shell *s, AudioBackend *a, Processing *p, Profiles *r, Store *st) : QObject(s), m_shell(s), m_audio(a), m_proc(p), m_profiles(r), m_store(st) {}
public Q_SLOTS:
    Q_SCRIPTABLE void ToggleMixer();
    Q_SCRIPTABLE void OpenCenter(const QString &page) { m_shell->openCenter(page); }
    Q_SCRIPTABLE void ChangeVolume(double percent) { m_shell->step(percent / 100); }
    Q_SCRIPTABLE void SetVolume(double percent);
    Q_SCRIPTABLE void ToggleMute() { m_shell->toggleMute(); }
    Q_SCRIPTABLE void ToggleMicrophone() { m_shell->toggleMic(); }
    Q_SCRIPTABLE bool SetAppVolume(const QString &app, double percent);
    Q_SCRIPTABLE bool SetProfile(const QString &nameOrId);
    Q_SCRIPTABLE bool SetSurround(const QString &mode);
    Q_SCRIPTABLE bool SetOutput(const QString &nameOrLabel);
    Q_SCRIPTABLE void SetBypass(bool on) { m_proc->setBypass(on); }
    Q_SCRIPTABLE void ToggleBypass() { m_proc->setBypass(!m_proc->bypass()); }
    Q_SCRIPTABLE void Undo() { m_store->undo(); }
    Q_SCRIPTABLE QString Status() const;
    Q_SCRIPTABLE QString Diagnostics() const { return m_shell->diagnostics(); }
    Q_SCRIPTABLE void Quit();
private:
    Shell *m_shell;
    AudioBackend *m_audio;
    Processing *m_proc;
    Profiles *m_profiles;
    Store *m_store;
};
