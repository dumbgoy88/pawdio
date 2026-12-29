// Everything Pawdio remembers, as one JSON document with atomic writes and undo.
#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QQmlPropertyMap>
#include <QTimer>

class SettingsMap : public QQmlPropertyMap
{
    Q_OBJECT
public:
    explicit SettingsMap(QObject *parent = nullptr);
    static QVariantMap defaults();
protected:
    QVariant updateValue(const QString &key, const QVariant &input) override;
};

class Store : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY undoChanged)
    Q_PROPERTY(QString undoText READ undoText NOTIFY undoChanged)
    Q_PROPERTY(QString warning READ warning NOTIFY warningChanged)
public:
    explicit Store(const QString &path = {}, QObject *parent = nullptr);
    ~Store() override;
    static QString defaultPath();
    QString path() const { return m_path; }
    SettingsMap *settings() { return &m_settings; }
    QVariant setting(const char *key) const { return m_settings.value(QLatin1String(key)); }

    QJsonObject section(const QString &name) const { return m_doc[name].toObject(); }
    QJsonArray list(const QString &name) const { return m_doc[name].toArray(); }
    // `what` names the change for undo; empty means not undoable. Rapid changes with the
    // same name (a slider drag) become one step.
    void write(const QString &name, const QJsonValue &value, const QString &what = {});
    QJsonObject app(const QString &key) const { return section("apps")[key].toObject(); }
    void setApp(const QString &key, const QString &field, const QJsonValue &v);

    bool canUndo() const { return !m_undo.isEmpty(); }
    QString undoText() const { return m_undo.isEmpty() ? QString() : m_undo.last().first; }
    Q_INVOKABLE void undo();
    QString warning() const { return m_warning; }
    void saveNow();
Q_SIGNALS:
    void changed(const QString &section);
    void undoChanged();
    void warningChanged();
private:
    void load();
    QString m_path, m_warning;
    QJsonObject m_doc;
    SettingsMap m_settings;
    QList<QPair<QString, QJsonObject>> m_undo;
    qint64 m_lastChange = 0;
    QTimer m_save;
};
