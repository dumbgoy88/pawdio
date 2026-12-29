// Named sets of audio settings, and rules that pick one automatically.
#pragma once
#include "processing.h"

class Profiles : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)       // [{text, value, builtin, about}]
    Q_PROPERTY(QString current READ current NOTIFY changed)      // id
    Q_PROPERTY(QString currentName READ currentName NOTIFY changed)
    Q_PROPERTY(bool modified READ modified NOTIFY changed)
    Q_PROPERTY(QVariantList rules READ rules NOTIFY changed)
    Q_PROPERTY(QString activeRule READ activeRule NOTIFY changed) // why the profile was chosen
public:
    Profiles(Store *store, AudioBackend *backend, Processing *processing, QObject *parent = nullptr);
    QVariantList list() const;
    QString current() const;
    QString currentName() const;
    bool modified() const;
    Q_INVOKABLE void select(const QString &id); // by hand
    Q_INVOKABLE void selectNext();
    Q_INVOKABLE QString create(const QString &name);       // from the current settings
    Q_INVOKABLE QString duplicate(const QString &id);
    Q_INVOKABLE void rename(const QString &id, const QString &name);
    Q_INVOKABLE void update(const QString &id);            // overwrite with the current settings
    Q_INVOKABLE void remove(const QString &id);
    Q_INVOKABLE void resetBuiltin(const QString &id);
    Q_INVOKABLE QVariantMap details(const QString &id) const;
    // Which parts a profile carries: "output", "input", "volume", "apps", "mic", "speakers".
    Q_INVOKABLE void include(const QString &id, const QString &part, bool on);
    Q_INVOKABLE QString exportTo(const QString &id, const QUrl &file) const;
    Q_INVOKABLE QVariantMap importFrom(const QUrl &file);

    QVariantList rules() const { return m_store->list("rules").toVariantList(); }
    QString activeRule() const { return m_activeText; }
    Q_INVOKABLE void addRule(const QString &when, const QString &value, const QString &profile);
    Q_INVOKABLE void setRule(int row, const QString &key, const QVariant &value);
    Q_INVOKABLE void moveRule(int from, int to); // earlier rules win
    Q_INVOKABLE void removeRule(int row);
    Q_INVOKABLE QString describe(const QVariantMap &rule) const;
    void evaluate();
Q_SIGNALS:
    void changed();
    void applied(const QString &name, bool automatic);
private:
    static QJsonArray builtins();
    QJsonArray all() const;
    QJsonObject find(const QString &id) const;
    void put(const QJsonObject &profile, const QString &what);
    void apply(const QString &id, bool automatic);
    QJsonObject capture(const QJsonObject &parts) const;
    bool matches(const QJsonObject &rule) const;
    Store *m_store;
    AudioBackend *m_backend;
    Processing *m_proc;
    QString m_lastRule, m_before, m_activeText;
    QTimer m_evaluate;
    bool m_applying = false;
};
