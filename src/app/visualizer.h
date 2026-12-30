// Finds and starts a music visualizer: MilkDrop, projectM or similar.
#pragma once
#include "store.h"
#include <KService>
#include <QElapsedTimer>
#include <QVariantList>

class Visualizer : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)   // the application's full name
    Q_PROPERTY(QString label READ label NOTIFY changed) // short, for the button
    Q_PROPERTY(QVariantList choices READ choices NOTIFY changed)
public:
    explicit Visualizer(Store *store, QObject *parent = nullptr);
    bool available() const { return m_current; }
    QString name() const { return m_current ? m_current->name() : QString(); }
    QString label() const;
    QVariantList choices() const;
    Q_INVOKABLE void launch();
    // 0 is MilkDrop itself, higher is a worse match, -1 is something else.
    static int rank(const QString &text);
Q_SIGNALS:
    void changed();
    void started();
    void failed(const QString &message);
private:
    void search();
    void choose();
    Store *m_store;
    KService::List m_found; // best first
    KService::Ptr m_current;
    QElapsedTimer m_last;
};
