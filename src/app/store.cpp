#include "store.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

QVariantMap SettingsMap::defaults()
{
    return {{"scrollStep", 5}, {"maxVolume", 100}, {"showMascot", true}, {"animations", true}, {"showInactive", true}, {"showMeters", true},
            {"rememberVolumes", true}, {"osd", true}, {"notifyDevices", false}, {"micInTray", true}, {"popupPinned", false}, {"micExpanded", false},
            {"autostart", false}, {"popupHeight", 460}, {"autoRules", true}, {"visualizer", ""}, {"lastPage", 0}, {"firstRun", true}};
}

SettingsMap::SettingsMap(QObject *parent) : QQmlPropertyMap(this, parent)
{
    const auto d = defaults();
    for (auto it = d.begin(); it != d.end(); ++it)
        insert(it.key(), it.value());
}

QVariant SettingsMap::updateValue(const QString &key, const QVariant &input)
{
    const QVariant def = defaults().value(key);
    QVariant v = input;
    return def.isValid() && v.convert(def.metaType()) ? v : input;
}

QString Store::defaultPath() { return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/pawdio/config.json"; }

Store::Store(const QString &path, QObject *parent) : QObject(parent), m_path(path.isEmpty() ? defaultPath() : path)
{
    m_save.setSingleShot(true);
    m_save.setInterval(400);
    connect(&m_save, &QTimer::timeout, this, &Store::saveNow);
    load();
    connect(&m_settings, &QQmlPropertyMap::valueChanged, this, [this] {
        QJsonObject s;
        const auto keys = m_settings.keys();
        for (const QString &k : keys)
            s[k] = QJsonValue::fromVariant(m_settings.value(k));
        m_doc["settings"] = s;
        m_save.start();
        Q_EMIT changed("settings");
    });
}
Store::~Store() { if (m_save.isActive()) saveNow(); }

void Store::load()
{
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly))
        return;
    QJsonParseError err;
    const QJsonDocument d = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (!d.isObject()) {
        // Keep the damaged file for inspection and start from defaults.
        const QString aside = m_path + ".damaged-" + QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss");
        QFile::rename(m_path, aside);
        m_warning = "Pawdio's settings file was damaged. It was kept as " + QFileInfo(aside).fileName() + " and defaults are in use.";
        return;
    }
    m_doc = d.object();
    const QJsonObject s = section("settings");
    const auto def = SettingsMap::defaults();
    for (auto it = s.begin(); it != s.end(); ++it) {
        QVariant v = it->toVariant();
        if (def.contains(it.key()) && v.convert(def[it.key()].metaType()))
            m_settings.insert(it.key(), v);
    }
}

void Store::saveNow()
{
    m_save.stop();
    QDir().mkpath(QFileInfo(m_path).path());
    QSaveFile f(m_path);
    m_doc["version"] = 1;
    if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(m_doc).toJson()) < 0 || !f.commit()) {
        m_warning = "Settings could not be saved: " + f.errorString();
        Q_EMIT warningChanged();
    }
}

void Store::write(const QString &name, const QJsonValue &value, const QString &what)
{
    if (m_doc[name] == value)
        return;
    if (!what.isEmpty()) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (m_undo.isEmpty() || m_undo.last().first != what || now - m_lastChange > 1500) {
            QJsonObject before;
            for (const char *k : {"processing", "profiles", "rules"})
                before[QLatin1String(k)] = m_doc[QLatin1String(k)];
            m_undo.append({what, before});
            if (m_undo.size() > 40)
                m_undo.removeFirst();
            Q_EMIT undoChanged();
        }
        m_lastChange = now;
    }
    m_doc[name] = value;
    m_save.start();
    Q_EMIT changed(name);
}

void Store::undo()
{
    if (m_undo.isEmpty())
        return;
    const QJsonObject before = m_undo.takeLast().second;
    for (auto it = before.begin(); it != before.end(); ++it)
        m_doc[it.key()] = it.value();
    m_lastChange = 0;
    m_save.start();
    for (auto it = before.begin(); it != before.end(); ++it)
        Q_EMIT changed(it.key());
    Q_EMIT undoChanged();
}

void Store::setApp(const QString &key, const QString &field, const QJsonValue &v)
{
    QJsonObject apps = section("apps"), a = apps[key].toObject();
    if (v.isNull() || v.isUndefined())
        a.remove(field);
    else
        a[field] = v;
    if (a.isEmpty())
        apps.remove(key);
    else
        apps[key] = a;
    write("apps", apps);
}
