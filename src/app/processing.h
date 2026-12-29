// The processing settings of the current devices, and the link to the engine that runs them.
#pragma once
#include "audio/backend.h"
#include "dsp/graph.h"
#include "store.h"
#include <QAbstractListModel>
#include <QJsonObject>

class Processing;

// Effects of one device in processing order. Edits keep rows in place.
class ChainModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY changed)
public:
    enum Roles { Type = Qt::UserRole, Name, Blurb, Enabled, Params, Specs, Available, Needs };
    ChainModel(Processing *p, bool mic);
    int rowCount(const QModelIndex & = {}) const override { return m_chain.size(); }
    QVariant data(const QModelIndex &i, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void sync(const QJsonArray &chain);
    QJsonArray chain() const { return m_chain; }
    Q_INVOKABLE void add(const QString &type);
    Q_INVOKABLE void removeAt(int row);
    Q_INVOKABLE void moveRow(int from, int to);
    Q_INVOKABLE void setEnabled(int row, bool on);
    Q_INVOKABLE void setParam(int row, const QString &key, const QVariant &value);
    Q_INVOKABLE void resetRow(int row);
    Q_INVOKABLE QVariantMap params(int row) const;
    Q_INVOKABLE QVariantList available() const; // effects to offer in the "add" menu
    Q_INVOKABLE int find(const QString &type) const;
    Q_INVOKABLE int ensure(const QString &type); // row of the effect, adding it if necessary
Q_SIGNALS:
    void changed();
private:
    void commit(const QString &what);
    Processing *m_proc;
    bool m_mic;
    QJsonArray m_chain;
};

class Processing : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.pawdio.Processing")
    Q_PROPERTY(ChainModel *chain READ chain CONSTANT)
    Q_PROPERTY(ChainModel *micChain READ micChain CONSTANT)
    Q_PROPERTY(bool bypass READ bypass WRITE setBypass NOTIFY statusChanged)
    Q_PROPERTY(bool monitor READ monitor WRITE setMonitor NOTIFY statusChanged)
    Q_PROPERTY(bool active READ active NOTIFY statusChanged)
    Q_PROPERTY(bool micActive READ micActive NOTIFY statusChanged)
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)
    Q_PROPERTY(double latency READ latency NOTIFY statusChanged)
    Q_PROPERTY(QVariantMap status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool canProcess READ canProcess NOTIFY configChanged)
    Q_PROPERTY(QString upmixMode READ upmixMode WRITE setUpmixMode NOTIFY configChanged)
    Q_PROPERTY(QVariantMap upmix READ upmix NOTIFY configChanged)
    Q_PROPERTY(bool upmixModified READ upmixModified NOTIFY configChanged)
    Q_PROPERTY(QVariantMap matrix READ matrix NOTIFY configChanged)
    Q_PROPERTY(QVariantMap downmix READ downmix NOTIFY configChanged)
    Q_PROPERTY(QVariantMap speakers READ speakers NOTIFY configChanged)
    Q_PROPERTY(bool speakersModified READ speakersModified NOTIFY configChanged)
    Q_PROPERTY(bool protect READ protect WRITE setProtect NOTIFY configChanged)
    Q_PROPERTY(bool bassRedirect READ bassRedirect NOTIFY configChanged)
    Q_PROPERTY(double bassCrossover READ bassCrossover NOTIFY configChanged)
    Q_PROPERTY(QStringList combine READ combine WRITE setCombine NOTIFY configChanged)
public:
    Processing(Store *store, AudioBackend *backend, QObject *parent = nullptr);
    ChainModel *chain() { return &m_chain; }
    ChainModel *micChain() { return &m_mic; }
    Store *store() const { return m_store; }

    QJsonObject outputConfig(const QString &sink = {}) const;
    QJsonObject inputConfig(const QString &source = {}) const;
    void setOutputConfig(const QJsonObject &o, const QString &what, const QString &sink = {});
    void setInputConfig(const QJsonObject &o, const QString &what, const QString &source = {});

    bool bypass() const { return m_status["bypass"].toBool(); }
    void setBypass(bool on);
    bool monitor() const { return m_status["monitor"].toBool(); }
    void setMonitor(bool on);
    bool active() const { return m_status["active"].toBool() && !bypass(); }
    bool micActive() const { return m_status["micActive"].toBool(); }
    QString error() const;
    double latency() const { return m_status["latencyMs"].toDouble(); }
    QVariantMap status() const { return m_status.toVariantMap(); }
    dsp::Caps caps() const { return m_caps; }
    bool canProcess() const { return m_backend->output() && (!m_backend->output()->isVirtual() || m_backend->output()->name().startsWith(u"test_") || m_backend->output()->name() == u"pawdio_everywhere"); }

    QString upmixMode() const;
    void setUpmixMode(const QString &mode);
    QVariantMap upmix() const;
    bool upmixModified() const;
    QVariantMap matrix() const;
    Q_INVOKABLE void setUpmixParam(const QString &key, const QVariant &v);
    Q_INVOKABLE void setMatrixCell(const QString &channel, int side, double v);
    Q_INVOKABLE void resetUpmix();
    QVariantMap downmix() const;
    Q_INVOKABLE void setDownmixParam(const QString &key, const QVariant &v);
    QVariantMap speakers() const { return outputConfig()["speakers"].toObject().toVariantMap(); }
    bool speakersModified() const { return !dsp::speakersAreDefault(outputConfig()); }
    Q_INVOKABLE void setSpeaker(const QString &channel, const QString &key, const QVariant &v);
    Q_INVOKABLE void swapSpeakers(const QString &a, const QString &b);
    Q_INVOKABLE void resetSpeakers();
    bool protect() const { return outputConfig()["protect"].toBool(true); }
    void setProtect(bool p);
    bool bassRedirect() const { return outputConfig()["bassRedirect"].toBool(); }
    double bassCrossover() const { return outputConfig()["bassCrossover"].toDouble(80); }
    Q_INVOKABLE void setBass(bool on, double crossover);
    QStringList combine() const;
    void setCombine(const QStringList &devices);

    Q_INVOKABLE QVariantList response(const QVariantMap &eq, const QString &side, int points) const;
    Q_INVOKABLE double suggestedPreamp(const QVariantMap &eq) const;
    Q_INVOKABLE QVariantList graphicBands(int count) const;
    Q_INVOKABLE QVariantMap importEq(const QUrl &file); // {ok, message}; replaces the equalizer
    Q_INVOKABLE QString exportEq(const QVariantMap &eq, const QUrl &file) const;
    Q_INVOKABLE QVariantMap inspectImpulse(const QUrl &file) const;
    Q_INVOKABLE void copyTo(const QString &sink); // equalizer and effects of this device
    Q_INVOKABLE void flat(); // one click back to untouched audio
    Q_INVOKABLE QVariantList eqPresets() const;
    Q_INVOKABLE void saveEqPreset(const QString &name, const QVariantMap &eq);
    Q_INVOKABLE void deleteEqPreset(const QString &name);
    Q_INVOKABLE void restartEngine();
    bool needsEngine() const;
Q_SIGNALS:
    void statusChanged();
    void configChanged();
    void edited(); // by the user, as opposed to by a profile
public Q_SLOTS:
    void onStatus(const QString &json);
private:
    void reload();
    void push();
    void ensureEngine();
    void call(const QString &method, const QVariantList &args = {});
    Store *m_store;
    AudioBackend *m_backend;
    dsp::Caps m_caps;
    ChainModel m_chain, m_mic;
    QJsonObject m_status;
    QTimer m_push;
    qint64 m_lastStart = 0;
    int m_starts = 0;
};
