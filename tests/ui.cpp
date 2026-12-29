// The real windows, driven with synthetic input and checked against the (virtual) audio server.
// Controls are found by accessible name, so this also guards what a screen reader sees.
#include "app/shell.h"
#include "audio/meters.h"
#include <QAccessible>
#include <QApplication>
#include <QProcess>
#include <QQuickImageProvider>
#include <QQuickItem>
#include <QTest>

struct Icons : QQuickImageProvider {
    Icons() : QQuickImageProvider(Pixmap) {}
    QPixmap requestPixmap(const QString &, QSize *, const QSize &) override { QPixmap p(16, 16); p.fill(Qt::gray); return p; }
};

class Ui : public QObject
{
    Q_OBJECT
    Store *store; AudioBackend *audio; Processing *proc; Profiles *profiles; Shell *shell; QStringList warnings;

    static QQuickItem *find(QObject *root, const QString &name, bool exact = false)
    {
        auto *w = qobject_cast<QQuickWindow *>(root);
        QList<QQuickItem *> todo{w->contentItem()};
        while (!todo.isEmpty()) {
            QQuickItem *i = todo.takeFirst();
            if (i->isVisible())
                if (auto *a = QAccessible::queryAccessibleInterface(i); a && a->role() != QAccessible::Grouping && (exact ? a->text(QAccessible::Name) == name : a->text(QAccessible::Name).startsWith(name)))
                    return i;
            todo += i->childItems();
        }
        return nullptr;
    }
    static QPoint center(QQuickItem *i, double fx = .5) { return i->mapToScene(QPointF(i->width() * fx, i->height() / 2)).toPoint(); }
    std::unique_ptr<QQuickWindow> window;
    QQuickWindow *open(const QString &file) { window.reset(); auto *w = shell->createWindow(file); w->show(); (void)QTest::qWaitForWindowExposed(w); QTest::qWait(150); window.reset(w); return w; }

private Q_SLOTS:
    void cleanup() { window.reset(); }
    void initTestCase()
    {
        store = new Store; audio = new AudioBackend(store); proc = new Processing(store, audio); profiles = new Profiles(store, audio, proc);
        shell = new Shell(store, audio, proc, profiles);
        shell->engine()->addImageProvider("icon", new Icons);
        connect(shell->engine(), &QQmlEngine::warnings, this, [this](const QList<QQmlError> &l) { for (const auto &e : l) warnings << e.toString(); });
        QTRY_VERIFY(audio->output());
        audio->output()->setVolume(0.5);
        QTRY_COMPARE(qRound(audio->output()->volume() * 100), 50);
    }
    void speakerTestHitsOneSpeaker()
    {
        LevelMeter m; m.setProperty("perChannel", true); m.setSource(audio->output()); m.setRunning(true);
        SpeakerTest t; t.setDevice(audio->output());
        const QStringList ch = audio->output()->channels();
        QCOMPARE(ch.size(), 6);
        for (int i = 0; i < ch.size(); ++i) {
            t.play(ch[i]);
            for (int z = 0; z < 3; ++z) { QTest::qWait(150); if (qEnvironmentVariableIsSet("V")) qInfo() << ch[i] << m.levels(); }
            const QVariantList l = m.levels();
            QCOMPARE(l.size(), 6);
            for (int k = 0; k < 6; ++k)
                QVERIFY2(k == i ? l[k].toDouble() > 0.15 : l[k].toDouble() < 0.01, qPrintable(QStringLiteral("testing %1, speaker %2 is at %3").arg(ch[i], ch[k]).arg(l[k].toDouble())));
            t.stop();
            QTRY_VERIFY_WITH_TIMEOUT(m.level() < 0.01, 1500);
        }
        QVERIFY(t.channel().isEmpty());
    }
    void sliderMovesTheRealVolume()
    {
        auto *w = open("Popup.qml");
        auto *s = find(w, "Master volume");
        QVERIFY(s);
        const QPoint from = center(s), to = center(s, .25);
        QTest::mousePress(w, Qt::LeftButton, {}, from);
        for (int i = 1; i <= 8; ++i) QTest::mouseMove(w, from + (to - from) * i / 8, 10);
        // Another program changes the volume mid-drag: the handle must stay under the pointer.
        const double during = s->property("displayValue").toDouble();
        QProcess::execute("pactl", {"set-sink-volume", audio->output()->name(), "90%"});
        QTest::qWait(150);
        QCOMPARE(s->property("displayValue").toDouble(), during);
        QTest::mouseMove(w, to - QPoint(2, 0), 10);
        QTest::mouseRelease(w, Qt::LeftButton, {}, to - QPoint(2, 0));
        if (qEnvironmentVariableIsSet("V")) for (int i = 0; i < 5; ++i) { QTest::qWait(100); qInfo() << audio->output()->volume() << s->property("value") << to << from; }
        QTRY_VERIFY(audio->output()->volume() < 0.35 && audio->output()->volume() > 0.12);
        window.reset();
    }
    void keyboardOnly()
    {
        audio->output()->setVolume(0.5);
        QTRY_COMPARE(qRound(audio->output()->volume() * 100), 50);
        auto *w = open("Popup.qml");
        auto *s = find(w, "Master volume");
        QVERIFY(s);
        QSet<QQuickItem *> seen;
        bool reached = false;
        for (int i = 0; i < 60; ++i) {
            QTest::keyClick(w, Qt::Key_Tab);
            QQuickItem *f = w->activeFocusItem();
            for (QQuickItem *p = f; p; p = p->parentItem()) reached |= p == s;
            if (reached) break;
            seen.insert(f);
        }
        QVERIFY2(reached, "Tab never reaches the master volume");
        QTest::keyClick(w, Qt::Key_Right);
        QTRY_COMPARE(qRound(audio->output()->volume() * 100), 55);
        QTest::keyClick(w, Qt::Key_Left, Qt::ShiftModifier);
        QTRY_VERIFY(qRound(audio->output()->volume() * 100) < 55 && audio->output()->volume() > 0.51);
        auto *mute = find(w, "Mute", true);
        QVERIFY(mute);
        mute->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(w, Qt::Key_Space);
        QTRY_VERIFY(audio->output()->muted());
        audio->output()->setMuted(false);
        window.reset();
    }
    void everyControlIsNamed()
    {
        QStringList anonymous;
        for (int page = 0; page < 7; ++page) {
            store->settings()->insert("lastPage", page);
            auto *w = open("Center.qml");
            QTest::qWait(200);
            QList<QQuickItem *> todo{w->contentItem()};
            while (!todo.isEmpty()) {
                QQuickItem *i = todo.takeFirst();
                if (!i->isVisible()) continue;
                todo += i->childItems();
                if (auto *a = QAccessible::queryAccessibleInterface(i))
                    if (QList<QAccessible::Role>{QAccessible::Button, QAccessible::CheckBox, QAccessible::Slider, QAccessible::ComboBox, QAccessible::Dial}.contains(a->role()) && a->text(QAccessible::Name).trimmed().isEmpty())
                        anonymous << QStringLiteral("page %1: %2 at %3,%4").arg(page).arg(i->metaObject()->className()).arg(center(i).x()).arg(center(i).y());
            }
            window.reset();
        }
        QVERIFY2(anonymous.isEmpty(), qPrintable(anonymous.join('\n')));
    }
    void surroundPageChangesSettings()
    {
        store->settings()->insert("lastPage", 2);
        auto *w = open("Center.qml");
        auto *b = find(w, "Cinema");
        QVERIFY(b);
        QTest::mouseClick(w, Qt::LeftButton, {}, center(b));
        QTRY_COMPARE(proc->upmixMode(), QStringLiteral("cinema"));
        QTRY_VERIFY_WITH_TIMEOUT(proc->active(), 6000);
        QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier);
        QTRY_COMPARE(proc->upmixMode(), QStringLiteral("off"));
        window.reset();
    }
    void hiddenWindowsDoNothing()
    {
        auto *w = open("Popup.qml");
        w->hide();
        QTest::qWait(300);
        int frames = 0;
        connect(w, &QQuickWindow::afterRendering, this, [&] { ++frames; }, Qt::DirectConnection);
        QTest::qWait(3000);
        QCOMPARE(frames, 0);
        QProcess p;
        p.start("pactl", {"list", "short", "source-outputs"});
        p.waitForFinished();
        QCOMPARE(p.readAllStandardOutput().trimmed(), QByteArray()); // no meter is recording
        window.reset();
    }
    void noQmlWarnings() { QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n'))); }
    void cleanupTestCase() { proc->restartEngine(); delete shell; delete profiles; delete proc; delete audio; delete store; }
};

int main(int argc, char **argv)
{
    if (!qEnvironmentVariableIsSet("PAWDIO_SANDBOX")) { qCritical("run through tests/sandbox.sh"); return 2; }
    qputenv("QSG_RENDER_LOOP", "basic");
    QApplication app(argc, argv);
    QAccessible::setActive(true);
    registerQmlTypes();
    Ui t;
    return QTest::qExec(&t, argc, argv);
}
#include "ui.moc"
