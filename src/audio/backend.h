// QML-facing view of the audio server. Entries are long-lived objects, so sliders are never
// rebuilt underneath the pointer, and the order of applications only changes at the end.
#pragma once
#include "core/appid.h"
#include <PulseAudioQt/Context>
#include <PulseAudioQt/Sink>
#include <PulseAudioQt/SinkInput>
#include <PulseAudioQt/Source>
#include <PulseAudioQt/SourceOutput>
#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class AudioBackend;
class Store;

QString shortChannel(const QString &pulseName); // "front-left" -> "FL"
QString channelLabel(const QString &pos);       // "FL" -> "Front left"

class VolumeEntry : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString label READ label NOTIFY labelChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
public:
    using QObject::QObject;
    virtual QString label() const = 0;
    virtual double volume() const = 0;
    virtual void setVolume(double v) = 0;
    virtual bool muted() const = 0;
    virtual void setMuted(bool m) = 0;
Q_SIGNALS:
    void labelChanged();
    void volumeChanged();
    void mutedChanged();
};

class DeviceEntry : public VolumeEntry
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString description READ description NOTIFY labelChanged)
    Q_PROPERTY(QString kind READ kind NOTIFY labelChanged)
    Q_PROPERTY(bool input READ isInput CONSTANT)
    Q_PROPERTY(bool isVirtual READ isVirtual CONSTANT)
    Q_PROPERTY(bool isDefault READ isDefault NOTIFY defaultChanged)
    Q_PROPERTY(bool favorite READ favorite WRITE setFavorite NOTIFY labelChanged)
    Q_PROPERTY(QStringList channels READ channels NOTIFY channelsChanged)
    Q_PROPERTY(QString layout READ layout NOTIFY channelsChanged)
    Q_PROPERTY(QVariantList channelVolumes READ channelVolumes NOTIFY volumeChanged)
    Q_PROPERTY(double balance READ balance WRITE setBalance NOTIFY volumeChanged)
    Q_PROPERTY(double limit READ limit WRITE setLimit NOTIFY limitChanged)
    Q_PROPERTY(QVariantList ports READ ports NOTIFY portsChanged)
    Q_PROPERTY(int port READ port WRITE setPort NOTIFY portsChanged)
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
    Q_PROPERTY(int profile READ profile WRITE setProfile NOTIFY profilesChanged)
    Q_PROPERTY(bool headphones READ headphones NOTIFY portsChanged)
    Q_PROPERTY(QString format READ format NOTIFY formatChanged)
public:
    DeviceEntry(AudioBackend *b, PulseAudioQt::Device *d, bool input);
    PulseAudioQt::Device *device() const { return m_dev; }
    QString name() const { return m_name; }
    QString label() const override;
    QString description() const;
    QString kind() const;
    bool isInput() const { return m_input; }
    bool isVirtual() const { return m_virtual; }
    bool isDefault() const;
    bool favorite() const;
    void setFavorite(bool f);
    double volume() const override;
    void setVolume(double v) override;
    bool muted() const override;
    void setMuted(bool m) override;
    QStringList channels() const;
    QString layout() const;
    QVariantList channelVolumes() const;
    Q_INVOKABLE void setChannelVolume(int channel, double v);
    double balance() const;
    void setBalance(double b);
    double limit() const;
    void setLimit(double l);
    QVariantList ports() const;
    int port() const;
    void setPort(int p);
    QVariantList profiles() const;
    int profile() const;
    void setProfile(int p);
    bool headphones() const;
    QString format() const { return m_format; }
    Q_INVOKABLE void makeDefault();
    Q_INVOKABLE void rename(const QString &label);
    Q_INVOKABLE void refreshFormat();
    void setFormat(const QString &f) { if (f != m_format) { m_format = f; Q_EMIT formatChanged(); } }
Q_SIGNALS:
    void defaultChanged();
    void channelsChanged();
    void portsChanged();
    void profilesChanged();
    void limitChanged();
    void formatChanged();
private:
    AudioBackend *m_backend;
    QPointer<PulseAudioQt::Device> m_dev;
    QString m_name, m_format;
    bool m_input, m_virtual;
};

class StreamEntry : public VolumeEntry
{
    Q_OBJECT
    Q_PROPERTY(int index READ index CONSTANT)
    Q_PROPERTY(QString title READ title NOTIFY labelChanged)
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(QString device READ device NOTIFY deviceChanged)
public:
    StreamEntry(AudioBackend *b, PulseAudioQt::Stream *s, bool input);
    PulseAudioQt::Stream *stream() const { return m_stream; }
    AppIdentity identity() const { return m_id; }
    int index() const { return m_index; }
    bool isInput() const { return m_input; }
    QString label() const override { return m_id.name; }
    QString title() const;
    bool active() const;
    QString device() const;
    double volume() const override;
    void setVolume(double v) override;
    bool muted() const override;
    void setMuted(bool m) override;
    Q_INVOKABLE void moveTo(const QString &deviceName);
    QElapsedTimer age;
Q_SIGNALS:
    void activeChanged();
    void deviceChanged();
private:
    AudioBackend *m_backend;
    QPointer<PulseAudioQt::Stream> m_stream;
    AppIdentity m_id;
    int m_index;
    bool m_input;
};

class AppEntry : public VolumeEntry
{
    Q_OBJECT
    Q_PROPERTY(QString key READ key CONSTANT)
    Q_PROPERTY(QString icon READ icon NOTIFY labelChanged)
    Q_PROPERTY(bool event READ isEvent CONSTANT)
    Q_PROPERTY(bool present READ present NOTIFY streamsChanged)
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(bool pinned READ pinned WRITE setPinned NOTIFY rulesChanged)
    Q_PROPERTY(bool hidden READ hidden WRITE setHidden NOTIFY rulesChanged)
    Q_PROPERTY(bool remembered READ remembered NOTIFY rulesChanged)
    Q_PROPERTY(QString output READ output WRITE setOutput NOTIFY outputChanged)
    Q_PROPERTY(QString processing READ processing WRITE setProcessing NOTIFY rulesChanged)
    Q_PROPERTY(QList<QObject *> streams READ streamObjects NOTIFY streamsChanged)
public:
    AppEntry(AudioBackend *b, const AppIdentity &id, bool input);
    QString key() const { return m_id.key; }
    QString label() const override;
    QString icon() const { return m_id.icon; }
    bool isEvent() const { return m_id.event; }
    bool present() const { return !m_streams.isEmpty() || m_id.event; }
    bool active() const;
    bool pinned() const;
    void setPinned(bool p);
    bool hidden() const;
    void setHidden(bool h);
    bool remembered() const;
    double volume() const override;
    void setVolume(double v) override;
    bool muted() const override;
    void setMuted(bool m) override;
    QString output() const; // "" follows the default device
    void setOutput(const QString &name);
    QString processing() const; // "", "noupmix", "direct"
    void setProcessing(const QString &mode);
    QList<QObject *> streamObjects() const;
    const QList<StreamEntry *> &streams() const { return m_streams; }
    void attach(StreamEntry *s);
    void detach(StreamEntry *s);
    Q_INVOKABLE void rename(const QString &name);
    Q_INVOKABLE void mergeInto(const QString &otherKey); // correct a wrong match
    Q_INVOKABLE void resetRules();
    QElapsedTimer lastSeen;
Q_SIGNALS:
    void activeChanged();
    void rulesChanged();
    void outputChanged();
    void streamsChanged();
private:
    void saveRule(const QString &field, const QJsonValue &v);
    AudioBackend *m_backend;
    AppIdentity m_id;
    bool m_input;
    QList<StreamEntry *> m_streams;
    double m_lastVolume = 1;
    bool m_lastMuted = false;
};

class AppModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    using QAbstractListModel::QAbstractListModel;
    int rowCount(const QModelIndex & = {}) const override { return m_items.size(); }
    QVariant data(const QModelIndex &i, int role) const override;
    QHash<int, QByteArray> roleNames() const override { return {{Qt::UserRole, "app"}}; }
    const QList<AppEntry *> &items() const { return m_items; }
    AppEntry *find(const QString &key) const;
    void insert(AppEntry *e);
    void remove(AppEntry *e);
Q_SIGNALS:
    void countChanged();
private:
    QList<AppEntry *> m_items;
};

class AudioBackend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(QList<QObject *> outputs READ outputObjects NOTIFY devicesChanged)
    Q_PROPERTY(QList<QObject *> inputs READ inputObjects NOTIFY devicesChanged)
    Q_PROPERTY(DeviceEntry *output READ output NOTIFY defaultsChanged)
    Q_PROPERTY(DeviceEntry *input READ input NOTIFY defaultsChanged)
    Q_PROPERTY(AppModel *apps READ apps CONSTANT)
    Q_PROPERTY(AppModel *recorders READ recorders CONSTANT)
    Q_PROPERTY(bool recording READ recording NOTIFY recordingChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(QVariantList cards READ cards NOTIFY cardsChanged)
    Q_PROPERTY(QString serverText READ serverText NOTIFY readyChanged)
    Q_PROPERTY(QString foreignProcessor READ foreignProcessor NOTIFY devicesChanged)
public:
    explicit AudioBackend(Store *store, QObject *parent = nullptr);
    Store *store() const { return m_store; }
    bool ready() const;
    QList<QObject *> outputObjects() const;
    QList<QObject *> inputObjects() const;
    const QList<DeviceEntry *> &outputs() const { return m_outputs; }
    const QList<DeviceEntry *> &inputs() const { return m_inputs; }
    DeviceEntry *output() const { return m_output; }
    DeviceEntry *input() const { return m_input; }
    Q_INVOKABLE DeviceEntry *device(const QString &name) const;
    DeviceEntry *deviceByIndex(quint32 index, bool input) const;
    AppModel *apps() { return &m_apps; }
    AppModel *recorders() { return &m_recorders; }
    bool recording() const;
    bool playing() const;
    QVariantList cards() const;
    QString serverText() const;
    // Another program's processing sink in the signal path, if any (for a warning).
    QString foreignProcessor() const;
    Q_INVOKABLE void setCardProfile(int cardIndex, int profileIndex);
    Q_INVOKABLE void stepOutputVolume(double step);
    Q_INVOKABLE QString channelName(const QString &pos) const { return channelLabel(pos); }
    Q_INVOKABLE void prune(); // drop entries that have been gone for a while; call when hidden
    double maxVolume() const;
    static bool ours(const QString &nodeName) { return nodeName.startsWith(u"pawdio."); }
    static qint64 toPulse(double v) { return qRound64(v * PulseAudioQt::normalVolume()); }
    static double fromPulse(qint64 v) { return double(v) / PulseAudioQt::normalVolume(); }
    void remerge(const QString &key);
Q_SIGNALS:
    void readyChanged();
    void devicesChanged();
    void defaultsChanged();
    void recordingChanged();
    void playingChanged();
    void cardsChanged();
    void streamsChanged();
    void deviceAdded(const QString &name, const QString &label, bool input);
    void deviceRemoved(const QString &name, const QString &label, bool input);
    void appRulesChanged();
private:
    void addDevice(PulseAudioQt::Device *d, bool input);
    void removeDevice(PulseAudioQt::Device *d, bool input);
    void addStream(PulseAudioQt::Stream *s, bool input);
    void placeStream(StreamEntry *e);
    void removeStream(quint32 index, bool input);
    void updateDefaults();
    Store *m_store;
    QList<DeviceEntry *> m_outputs, m_inputs;
    QPointer<DeviceEntry> m_output, m_input;
    QList<StreamEntry *> m_streams;
    AppModel m_apps, m_recorders;
    QTimer m_prune;
};
