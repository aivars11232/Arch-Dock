#include "content/OverlayModel.h"

#include <QSignalSpy>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <KService>
#include <QTest>
#include <limits>

using ArchDock::OverlayModel;

// A time by which every short message is over, in milliseconds.
static constexpr qint64 LongAfter = 3600000;

class OverlayModelTest final : public QObject
{
    Q_OBJECT
private slots:
    void idleExpiryStopsWithoutLosingSourceRecovery()
    {
        OverlayModel model;
        auto *expiry = model.findChild<QTimer *>(QStringLiteral("overlay-expiry"));
        QVERIFY(expiry);
        QVERIFY(!expiry->isActive());
        model.setPublishing(false);
        // What an application reports stays as long as the application does:
        // it reports again only when something changes.
        QVERIFY(model.ingest(":1.42", "sample.desktop", {{"count", 3}, {"count-visible", true}}, 0));
        QVERIFY(!expiry->isActive());
        model.setTemporaryStatus("sample.desktop", "Launch request failed");
        QVERIFY(expiry->isActive());
        model.expire(LongAfter);
        QVERIFY(!expiry->isActive());
        QVERIFY(model.snapshot("sample.desktop").value("temporaryStatus").toString().isEmpty());
        QCOMPARE(model.snapshot("sample.desktop").value("badgeText").toString(), "3");
        QVERIFY(model.ingest(":1.42", "sample.desktop", {{"count", 4}}, LongAfter));
        QCOMPARE(model.snapshot("sample.desktop").value("badgeText").toString(), "4");
        model.removeSource(":1.42");
        QVERIFY(!model.available());
        QVERIFY(model.snapshot("sample.desktop").value("badgeText").toString().isEmpty());
        model.setPublishing(true);
        QVERIFY(model.ingest(":1.44", "sample.desktop", {{"urgent", true}}, 20));
        QVERIFY(model.snapshot("sample.desktop").value("urgent").toBool());
    }

    void supportedDbusSourceUpdatesAndDisconnects()
    {
        if (!qEnvironmentVariableIsSet("ARCHDOCK_OVERLAY_SOURCE_TEST"))
            QSKIP("Run by the disposable overlay-source-smoke D-Bus test");
        QTemporaryDir root;
        QVERIFY(root.isValid());
        qputenv("XDG_DATA_HOME", (root.path() + "/data").toUtf8());
        qputenv("XDG_CONFIG_HOME", (root.path() + "/config").toUtf8());
        qputenv("XDG_CACHE_HOME", (root.path() + "/cache").toUtf8());
        QVERIFY(QDir().mkpath(root.path() + "/data/applications"));
        QFile desktop(root.path() + "/data/applications/org.archdock.overlayfixture.desktop");
        QVERIFY(desktop.open(QIODevice::WriteOnly));
        desktop.write("[Desktop Entry]\nType=Application\nName=Overlay fixture\nExec=/usr/bin/true\nIcon=applications-system\n");
        desktop.close();
        QVERIFY(KService::serviceByStorageId(QStringLiteral("org.archdock.overlayfixture.desktop")));
        OverlayModel model;
        QSignalSpy changes(&model, &OverlayModel::changed);
        {
            auto sender = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("overlay-fixture"));
            QVERIFY(sender.isConnected());
            for (int i = 0; i < 100; ++i) {
                auto signal = QDBusMessage::createSignal(QStringLiteral("/Overlay"),
                    QStringLiteral("com.canonical.Unity.LauncherEntry"), QStringLiteral("Update"));
                signal << QStringLiteral("application://org.archdock.overlayfixture.desktop")
                       << QVariantMap{{"count", qlonglong(i)}, {"count-visible", true},
                                      {"progress", i / 100.0}, {"progress-visible", true}, {"urgent", true}};
                QVERIFY(sender.send(signal));
            }
            QTRY_COMPARE(model.snapshot("org.archdock.overlayfixture.desktop").value("badgeText").toString(), "99");
            QCOMPARE(model.snapshot("org.archdock.overlayfixture.desktop").value("progress").toDouble(), 0.99);
            QVERIFY(model.snapshot("org.archdock.overlayfixture.desktop").value("urgent").toBool());
            QTRY_VERIFY(!changes.isEmpty());
            QVERIFY(changes.count() < 10);
            QDBusConnection::disconnectFromBus(QStringLiteral("overlay-fixture"));
        }
        QTRY_VERIFY(!model.snapshot("org.archdock.overlayfixture.desktop").value("overlayAvailable").toBool());
        // Programs that end as soon as they have told, as gdbus does: each is
        // heard, however many there were, and none stays for ever.
        for (int i = 1; i <= 140; ++i)
        {
            const auto name = QStringLiteral("overlay-short-%1").arg(i);
            {
                auto sender = QDBusConnection::connectToBus(QDBusConnection::SessionBus, name);
                QVERIFY(sender.isConnected());
                auto signal = QDBusMessage::createSignal(QStringLiteral("/Overlay"),
                    QStringLiteral("com.canonical.Unity.LauncherEntry"), QStringLiteral("Update"));
                signal << QStringLiteral("application://org.archdock.overlayfixture.desktop")
                       << QVariantMap{{"count", qlonglong(i)}, {"count-visible", true}};
                QVERIFY(sender.send(signal));
            }
            QDBusConnection::disconnectFromBus(name);
            QTRY_COMPARE(model.snapshot("org.archdock.overlayfixture.desktop").value("badgeText").toString(), QString::number(i));
        }
        QTest::qWait(200);
        model.expire(LongAfter);
        QVERIFY(!model.available());
    }
    void partialUpdatesAndSourceLoss()
    {
        OverlayModel model;
        QVERIFY(model.ingest(":1.42", "sample.desktop", {{"count", 12LL},
            {"count-visible", true}, {"progress", 0.4}, {"progress-visible", true}}, 0));
        QCOMPARE(model.snapshot("sample.desktop").value("badgeText").toString(), "12");
        QCOMPARE(model.snapshot("sample.desktop").value("progress").toDouble(), 0.4);
        QVERIFY(model.ingest(":1.42", "sample.desktop", {{"urgent", true}}, 10));
        QVERIFY(model.snapshot("sample.desktop").value("urgent").toBool());
        QCOMPARE(model.snapshot("sample.desktop").value("badgeText").toString(), "12");
        QVERIFY(model.ingest(":1.42", "sample.desktop", {{"count-visible", false}}, 20));
        QVERIFY(model.snapshot("sample.desktop").value("badgeText").toString().isEmpty());
        model.removeSource(":1.42");
        QVERIFY(!model.available());
        QCOMPARE(model.snapshot("sample.desktop").value("progress").toDouble(), -1.0);
    }
    // A program that ended before the bus could be asked about it: what it told
    // stays for five minutes and takes no other program's place.
    void whatAnEndedProgramToldGoesAfterAWhile()
    {
        OverlayModel model;
        auto *expiry = model.findChild<QTimer *>(QStringLiteral("overlay-expiry"));
        const auto badge = [&model] { return model.snapshot("sample.desktop").value("badgeText").toString(); };
        for (int i = 0; i < 200; ++i)
        {
            const auto sender = QStringLiteral(":1.%1").arg(100 + i);
            QVERIFY(model.ingest(sender, "sample.desktop", {{"count", i}, {"count-visible", true}}, i));
            model.keepForAWhile(sender);
        }
        QVERIFY(expiry->isActive());
        QCOMPARE(badge(), "199");
        QVERIFY(model.ingest(":1.42", "other.desktop", {{"urgent", true}}, 200));
        model.expire(299999);
        QCOMPARE(badge(), "199");
        QVERIFY(expiry->isActive());
        model.expire(300199);
        QVERIFY(badge().isEmpty());
        QVERIFY(!expiry->isActive());
        QVERIFY(model.snapshot("other.desktop").value("urgent").toBool());
    }
    // A script may say once that its bar shows, and then tell each step as
    // another program that ends at once: the bar stays while it does.
    void whatEndedProgramsToldGoesTogether()
    {
        OverlayModel model;
        int sender = 100;
        const auto tell = [&](const QVariantMap &values, qint64 now)
        {
            const auto name = QStringLiteral(":1.%1").arg(++sender);
            QVERIFY(model.ingest(name, "sample.desktop", values, now));
            model.keepForAWhile(name);
        };
        const auto progress = [&model] { return model.snapshot("sample.desktop").value("progress").toDouble(); };
        tell({{"progress-visible", true}, {"progress", 0.0}}, 0);
        for (qint64 now = 60000; now <= 600000; now += 60000)
        {
            tell({{"progress", now / 1000000.0}}, now);
            model.expire(now + 1000);
            QCOMPARE(progress(), now / 1000000.0);
        }
        model.expire(899999);
        QCOMPARE(progress(), 0.6);
        model.expire(900000);
        QCOMPARE(progress(), -1.0);
        QVERIFY(!model.available());
    }
    void rejectsMalformedDataWithoutChangingGoodState()
    {
        OverlayModel model;
        QVERIFY(model.ingest(":1.42", "sample.desktop", {{"count", 3}, {"count-visible", true}}, 0));
        for (const QVariantMap &values : {QVariantMap{{"count", -1}},
             QVariantMap{{"count", "8"}}, QVariantMap{{"count-visible", 1}},
             QVariantMap{{"progress", 1.1}}, QVariantMap{{"progress", -0.1}},
             QVariantMap{{"progress", std::numeric_limits<double>::quiet_NaN()}},
             QVariantMap{{"count", 9}, {"urgent", "true"}}})
            QVERIFY(!model.ingest(":1.42", "sample.desktop", values, 10));
        QVERIFY(!model.ingest(":1.42", "../sample.desktop", {{"count", 9}}, 10));
        QCOMPARE(model.snapshot("sample.desktop").value("badgeText").toString(), "3");
        QVERIFY(!model.snapshot("other.desktop").value("overlayAvailable").toBool());
    }
    // Two programs may report for one application, such as a browser and its
    // downloads: of each value the one told last counts, as in Plasma.
    void whatWasToldLastCounts()
    {
        OverlayModel model;
        const auto shown = [&model](const char *key) { return model.snapshot("sample.desktop").value(key); };
        QVERIFY(model.ingest(":1.42", "sample.desktop", {{"urgent", true}, {"count", 2}, {"count-visible", true}}, 0));
        QVERIFY(model.ingest(":1.43", "sample.desktop", {{"urgent", false}, {"progress", 0.5}, {"progress-visible", true}}, 10));
        QVERIFY(shown("overlayAvailable").toBool());
        QVERIFY(!shown("urgent").toBool());
        QCOMPARE(shown("badgeText").toString(), "2");
        QCOMPARE(shown("progress").toDouble(), 0.5);
        QVERIFY(model.ingest(":1.43", "sample.desktop", {{"count", 5}}, 15));
        QVERIFY(model.ingest(":1.42", "sample.desktop", {{"urgent", true}}, 20));
        QVERIFY(shown("urgent").toBool());
        QCOMPARE(shown("badgeText").toString(), "5");
        model.removeSource(":1.42");
        QVERIFY(!shown("urgent").toBool());
        QVERIFY(shown("badgeText").toString().isEmpty());
        model.removeSource(":1.43");
        QVERIFY(!shown("overlayAvailable").toBool());
        model.setTemporaryStatus("sample.desktop", "Launch request failed");
        QVERIFY(!model.snapshot("sample.desktop").value("temporaryStatus").toString().isEmpty());
        model.expire(LongAfter);
        QVERIFY(model.snapshot("sample.desktop").value("temporaryStatus").toString().isEmpty());
    }
    void hiddenUpdatesCoalesceAndRevealPublishesOnce()
    {
        OverlayModel model;
        QSignalSpy changes(&model, &OverlayModel::changed);
        model.setPublishing(false);
        for (int i = 0; i < 100; ++i)
            QVERIFY(model.ingest(":1.42", "sample.desktop", {{"count", i}, {"count-visible", true}}, i));
        QTest::qWait(130);
        QCOMPARE(changes.count(), 0);
        model.setPublishing(true);
        QTRY_COMPARE(changes.count(), 1);
        QCOMPARE(model.snapshot("sample.desktop").value("badgeText").toString(), "99");
    }
};

QTEST_GUILESS_MAIN(OverlayModelTest)
#include "OverlayModelTest.moc"
