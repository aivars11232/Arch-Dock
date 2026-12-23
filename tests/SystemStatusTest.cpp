#include "SystemStatus.h"
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class SystemStatusTest final : public QObject
{
    Q_OBJECT
    static bool write(const QString &path, const QByteArray &value)
    {
        if (!QDir().mkpath(QFileInfo(path).absolutePath())) return false;
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(value) == value.size();
    }
private slots:
    void readingsRequireValidSourcesAndCpuDelta()
    {
        QTemporaryDir root;
        const auto proc = root.path() + "/proc";
        const auto sys = root.path() + "/sys";
        auto missing = SystemStatus::readSample(proc, sys, {}, false);
        for (const auto &value : missing.metrics)
            QVERIFY(!value.toMap().value("available").toBool());
        QVERIFY(write(proc + "/stat", "cpu 100 0 0 100 0 0 0 0 10 0\n"));
        QVERIFY(write(proc + "/meminfo", "MemTotal: 1000 kB\nMemAvailable: 250 kB\n"));
        QVERIFY(write(sys + "/class/power_supply/BAT0/type", "Battery"));
        QVERIFY(write(sys + "/class/power_supply/BAT0/capacity", "0"));
        QVERIFY(write(sys + "/class/drm/card0/device/gpu_busy_percent", "0"));
        auto first = SystemStatus::readSample(proc, sys, {}, false);
        QVERIFY(!first.metrics.value("cpu").toMap().value("available").toBool());
        QCOMPARE(first.metrics.value("memory").toMap().value("value").toInt(), 75);
        QVERIFY(first.metrics.value("battery").toMap().value("available").toBool());
        QVERIFY(first.metrics.value("gpu").toMap().value("available").toBool());
        QVERIFY(write(proc + "/stat", "cpu 150 0 0 150 0 0 0 0 50 0\n"));
        auto second = SystemStatus::readSample(proc, sys, first, false);
        QVERIFY(second.metrics.value("cpu").toMap().value("available").toBool());
        QCOMPARE(second.metrics.value("cpu").toMap().value("value").toInt(), 50);
        QVERIFY(write(proc + "/stat", "cpu 1 0 0 1\n"));
        QVERIFY(write(proc + "/meminfo", "MemTotal: 1000 kB\n"));
        QVERIFY(write(sys + "/class/power_supply/BAT0/capacity", "invalid"));
        QVERIFY(QFile::remove(sys + "/class/drm/card0/device/gpu_busy_percent"));
        auto invalid = SystemStatus::readSample(proc, sys, second, false);
        for (const auto &value : invalid.metrics)
            QVERIFY(!value.toMap().value("available").toBool());
        QVERIFY(write(sys + "/class/drm/card0/device/gpu_busy_percent", "42"));
        auto recovered = SystemStatus::readSample(proc, sys, invalid, false);
        QCOMPARE(recovered.metrics.value("gpu").toMap().value("value").toInt(), 42);
        QVERIFY(recovered.metrics.value("gpu").toMap().value("available").toBool());
    }
    // The battery of a wireless mouse is not the computer's, also when its
    // name sorts before the computer's own.
    void deviceBatteriesAreNotTheComputers()
    {
        QTemporaryDir root;
        const auto proc = root.path() + "/proc";
        const auto sys = root.path() + "/sys";
        const auto battery = [&] { return SystemStatus::readSample(proc, sys, {}, false).metrics.value("battery").toMap(); };
        QVERIFY(write(sys + "/class/power_supply/A_mouse/type", "Battery\n"));
        QVERIFY(write(sys + "/class/power_supply/A_mouse/scope", "Device\n"));
        QVERIFY(write(sys + "/class/power_supply/A_mouse/capacity", "30\n"));
        QVERIFY(!battery().value("available").toBool());
        QVERIFY(write(sys + "/class/power_supply/BAT0/type", "Battery\n"));
        QVERIFY(write(sys + "/class/power_supply/BAT0/capacity", "80\n"));
        QVERIFY(battery().value("available").toBool());
        QCOMPARE(battery().value("value").toInt(), 80);
        QVERIFY(write(sys + "/class/power_supply/BAT0/scope", "System\n"));
        QCOMPARE(battery().value("value").toInt(), 80);
    }
    void discoveryIsBoundedAndSamplingFollowsDemand()
    {
        SystemStatus status;
        QSignalSpy changes(&status, &SystemStatus::statusChanged);
        QTRY_VERIFY(status.sampleCount() >= 2);
        const auto discovered = status.sampleCount();
        QTest::qWait(2100);
        QCOMPARE(status.sampleCount(), discovered);
        status.setEnabled(true);
        QTRY_VERIFY(status.sampleCount() > discovered);
        QVERIFY(!changes.isEmpty());
        QVERIFY(!status.entries().isEmpty());
        status.setEnabled(false);
        QTest::qWait(150);
        const auto stopped = status.sampleCount();
        QTest::qWait(2100);
        QCOMPARE(status.sampleCount(), stopped);
    }
    // Sampling started again after its last reading went stale: until the
    // first new sample lands, the sources found stay available (a Panel
    // Studio edit choosing Status checks them in that same moment) and are
    // listed by name alone, with no old value.
    void awaitingSampleKeepsFoundSources()
    {
        SystemStatus status;
        QTRY_VERIFY(status.sampleCount() >= 2);
        const QStringList found = status.availableSources();
        QVERIFY(found.contains(QStringLiteral("status:memory")));
        QTest::qWait(6200);
        status.setEnabled(true);
        QCOMPARE(status.availableSources(), found);
        const auto memory = [&status]() {
            for (const QVariant &value : status.entries())
                if (value.toMap().value(QStringLiteral("appId")).toString() == QStringLiteral("status:memory"))
                    return value.toMap();
            return QVariantMap{};
        };
        QVERIFY(memory().value(QStringLiteral("statusAvailable")).toBool());
        QCOMPARE(memory().value(QStringLiteral("statusText")).toString(), QString());
        QTRY_VERIFY(memory().value(QStringLiteral("statusText")).toString().endsWith(QLatin1Char('%')));
        status.setEnabled(false);
    }
};
QTEST_GUILESS_MAIN(SystemStatusTest)
#include "SystemStatusTest.moc"
