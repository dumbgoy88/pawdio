#include "visualizer.h"
#include <KApplicationTrader>
#include <KIO/ApplicationLauncherJob>
#include <KSycoca>
#include <algorithm>

int Visualizer::rank(const QString &text)
{
    const QString t = text.toLower();
    int n = 0;
    for (const char *word : {"milkdrop", "projectm", "music visuali", "audio visuali"}) {
        if (t.contains(QLatin1String(word)))
            return n;
        ++n;
    }
    return -1;
}
static int rankOf(const KService::Ptr &s)
{
    return Visualizer::rank(QStringList{s->name(), s->desktopEntryName(), s->exec(), s->genericName(), s->comment()}.join(u'\n'));
}

Visualizer::Visualizer(Store *store, QObject *parent) : QObject(parent), m_store(store)
{
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, &Visualizer::search);
    connect(store->settings(), &QQmlPropertyMap::valueChanged, this, [this](const QString &key) { if (key == u"visualizer") choose(); });
    search();
}

void Visualizer::search()
{
    m_found = KApplicationTrader::query([](const KService::Ptr &s) { return !s->noDisplay() && rankOf(s) >= 0; });
    std::sort(m_found.begin(), m_found.end(), [](const auto &a, const auto &b) {
        const int x = rankOf(a), y = rankOf(b);
        return x != y ? x < y : QString::compare(a->name(), b->name(), Qt::CaseInsensitive) < 0;
    });
    choose();
}

void Visualizer::choose()
{
    const QString want = m_store->setting("visualizer").toString();
    m_current = {};
    if (want != u"none" && !m_found.isEmpty()) {
        const auto it = std::find_if(m_found.cbegin(), m_found.cend(), [&](const auto &s) { return s->storageId() == want; });
        m_current = it != m_found.cend() ? *it : m_found.first(); // a removed choice falls back to the best match
    }
    Q_EMIT changed();
}

QString Visualizer::label() const
{
    if (!m_current)
        return {};
    const int r = rankOf(m_current);
    return r == 0 ? QStringLiteral("MilkDrop") : r == 1 ? QStringLiteral("projectM") : QStringLiteral("Visualizer");
}

QVariantList Visualizer::choices() const
{
    QVariantList l{QVariantMap{{"text", "Automatic"}, {"value", ""}}};
    for (const auto &s : m_found)
        l << QVariantMap{{"text", s->name()}, {"value", s->storageId()}};
    l << QVariantMap{{"text", "No button"}, {"value", "none"}};
    return l;
}

void Visualizer::launch()
{
    // It can take seconds to appear; an impatient second click must not start it twice.
    if (!m_current || (m_last.isValid() && m_last.elapsed() < 4000))
        return;
    m_last.start();
    auto *job = new KIO::ApplicationLauncherJob(m_current, this);
    connect(job, &KJob::result, this, [this, name = m_current->name()](KJob *j) {
        if (!j->error()) {
            Q_EMIT started();
            return;
        }
        m_last.invalidate();
        Q_EMIT failed(name + " could not be started. " + j->errorString());
    });
    job->start();
}
