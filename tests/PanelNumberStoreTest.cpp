#include "persistence/PanelNumberStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using ArchDock::PanelNumberStore;
using Kind = ArchDock::PanelNumberStore::Kind;

namespace
{
bool writeFile(const QString &path, const QByteArray &bytes)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) return false;
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(bytes) == bytes.size();
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}

constexpr QFileDevice::Permissions kOwnerAll =
    QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner;
}

// The highest panel numbers given out: what counts as a number, the saved
// numbers (missing, good, damaged, raised but never lowered, written in place
// of a link), and the search of Arch Dock's saved files (each place, what is
// left out, and what is skipped and named).
class PanelNumberStoreTest final : public QObject
{
    Q_OBJECT

private slots:
    void countsOnlyWholeNumberedIds_data();
    void countsOnlyWholeNumberedIds();
    void findsTheHighestNumberInAText();
    void readsTheSavedNumbers();
    void treatsADamagedFileAsMissing_data();
    void treatsADamagedFileAsMissing();
    void neverReadsThroughALinkAFolderOrAnOversizedFile();
    void raisesButNeverLowers();
    void writesInPlaceOfALinkAndAnewOverADamagedFile();
    void refusesANumberOutOfRangeAndSaysWhenItCannotWrite();
    void findsNumbersInEverySavedPlace_data();
    void findsNumbersInEverySavedPlace();
    void leavesOutItsOwnFileAndABackupsThemesAndPresets();
    void skipsAndNamesWhatItCannotRead();
    void readsAtMostTheFileLimit();
};

void PanelNumberStoreTest::countsOnlyWholeNumberedIds_data()
{
    QTest::addColumn<QString>("id");
    QTest::addColumn<qint64>("free");
    QTest::addColumn<qint64>("panel");

    QTest::newRow("free panel") << QStringLiteral("free-1") << qint64(1) << qint64(0);
    QTest::newRow("edge panel or bar") << QStringLiteral("panel-12") << qint64(0) << qint64(12);
    QTest::newRow("highest") << QStringLiteral("free-999999999") << qint64(999999999) << qint64(0);
    QTest::newRow("ten digits") << QStringLiteral("free-1234567890") << qint64(0) << qint64(0);
    QTest::newRow("bottom") << QStringLiteral("bottom") << qint64(0) << qint64(0);
    QTest::newRow("top") << QStringLiteral("top") << qint64(0) << qint64(0);
    QTest::newRow("side") << QStringLiteral("side") << qint64(0) << qint64(0);
    QTest::newRow("trial free panel") << QStringLiteral("free-x1a2b3c4d") << qint64(0) << qint64(0);
    QTest::newRow("trial bar") << QStringLiteral("panel-x12345678") << qint64(0) << qint64(0);
    QTest::newRow("imported free panel")
        << QStringLiteral("free-p0123456789abcdef0123456789abcdef") << qint64(0) << qint64(0);
    QTest::newRow("imported edge panel")
        << QStringLiteral("panel-p0123456789abcdef0123456789abcdef") << qint64(0) << qint64(0);
    QTest::newRow("template") << QStringLiteral("template-3") << qint64(0) << qint64(0);
    QTest::newRow("owner token")
        << QStringLiteral("archdock-free-6f1c2d3e-4b5a-6978-8a9b-0c1d2e3f4a5b") << qint64(0) << qint64(0);
    QTest::newRow("legacy") << QStringLiteral("legacy-free-3") << qint64(0) << qint64(0);
    QTest::newRow("zero") << QStringLiteral("free-0") << qint64(0) << qint64(0);
    QTest::newRow("leading zero") << QStringLiteral("free-007") << qint64(0) << qint64(0);
    QTest::newRow("letters after") << QStringLiteral("free-3a") << qint64(0) << qint64(0);
    QTest::newRow("underscore after") << QStringLiteral("panel-3_old") << qint64(0) << qint64(0);
    QTest::newRow("space before") << QStringLiteral(" free-3") << qint64(0) << qint64(0);
    QTest::newRow("empty") << QString{} << qint64(0) << qint64(0);
}

void PanelNumberStoreTest::countsOnlyWholeNumberedIds()
{
    QFETCH(QString, id);
    QFETCH(qint64, free);
    QFETCH(qint64, panel);
    QCOMPARE(PanelNumberStore::numberOf(id, Kind::Free), free);
    QCOMPARE(PanelNumberStore::numberOf(id, Kind::Panel), panel);
}

void PanelNumberStoreTest::findsTheHighestNumberInAText()
{
    const QByteArray text = QByteArrayLiteral(
        R"([{"id":"free-3"},{"id":"panel-7","edge":"top"},{"panelId":"free-11"},)"
        R"("legacy-free-40","archdock-free-50a","free-12_x","free-0","free-007","template-90",)"
        R"("free-1234567890","panel-x12345678","free-p0123456789abcdef0123456789abcdef"])");
    QCOMPARE(PanelNumberStore::highestIn(text, Kind::Free), qint64(11));
    QCOMPARE(PanelNumberStore::highestIn(text, Kind::Panel), qint64(7));
    QCOMPARE(PanelNumberStore::highestIn({}, Kind::Free), qint64(0));
    // The settings file's own escaping keeps the ids whole.
    const QByteArray settingsLine("panels=\"@ByteArray([{\\\"id\\\":\\\"panel-21\\\"}])\"");
    QCOMPARE(PanelNumberStore::highestIn(settingsLine, Kind::Panel), qint64(21));
}

void PanelNumberStoreTest::readsTheSavedNumbers()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const PanelNumberStore store(directory.path());
    QCOMPARE(store.path(), QDir(directory.path()).filePath(QStringLiteral("panel-numbers.json")));

    // No file yet: no numbers, and reading writes nothing.
    QString problem;
    QCOMPARE(store.saved(Kind::Free, &problem), qint64(0));
    QVERIFY(problem.isEmpty());
    QVERIFY(!QFileInfo::exists(store.path()));

    QVERIFY(writeFile(store.path(), QByteArrayLiteral(R"({"free": 12, "panel": 3})")));
    QCOMPARE(store.saved(Kind::Free, &problem), qint64(12));
    QCOMPARE(store.saved(Kind::Panel, &problem), qint64(3));
    QVERIFY(problem.isEmpty());

    // A kind not written yet has no number.
    QVERIFY(writeFile(store.path(), QByteArrayLiteral(R"({"free": 5})")));
    QCOMPARE(store.saved(Kind::Panel, &problem), qint64(0));
    QVERIFY(problem.isEmpty());
}

void PanelNumberStoreTest::treatsADamagedFileAsMissing_data()
{
    QTest::addColumn<QByteArray>("contents");
    QTest::newRow("broken") << QByteArrayLiteral("{\"free\": 4");
    QTest::newRow("empty") << QByteArray{};
    QTest::newRow("not an object") << QByteArrayLiteral("[4]");
    QTest::newRow("negative") << QByteArrayLiteral(R"({"free": -3})");
    QTest::newRow("fractional") << QByteArrayLiteral(R"({"free": 2.5})");
    QTest::newRow("too big") << QByteArrayLiteral(R"({"free": 1000000000})");
    QTest::newRow("text") << QByteArrayLiteral(R"({"free": "7"})");
}

void PanelNumberStoreTest::treatsADamagedFileAsMissing()
{
    QFETCH(QByteArray, contents);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const PanelNumberStore store(directory.path());
    QVERIFY(writeFile(store.path(), contents));
    QString problem;
    QCOMPARE(store.saved(Kind::Free, &problem), qint64(0));
    QCOMPARE(problem, QStringLiteral("panel-numbers-file-invalid"));
}

void PanelNumberStoreTest::neverReadsThroughALinkAFolderOrAnOversizedFile()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const PanelNumberStore store(directory.path());
    QString problem;

    const QString elsewhere = directory.filePath(QStringLiteral("elsewhere.json"));
    QVERIFY(writeFile(elsewhere, QByteArrayLiteral(R"({"free": 40})")));
    QVERIFY(QFile::link(elsewhere, store.path()));
    QCOMPARE(store.saved(Kind::Free, &problem), qint64(0));
    QCOMPARE(problem, QStringLiteral("panel-numbers-file-unsafe"));
    QVERIFY(QFile::remove(store.path()));

    QVERIFY(QDir().mkpath(store.path()));
    problem.clear();
    QCOMPARE(store.saved(Kind::Free, &problem), qint64(0));
    QCOMPARE(problem, QStringLiteral("panel-numbers-file-unsafe"));
    QVERIFY(QDir(store.path()).removeRecursively());

    QByteArray oversized(PanelNumberStore::MaximumFileBytes + 1, ' ');
    oversized.replace(0, 12, QByteArrayLiteral(R"({"free": 9 })"));
    QVERIFY(writeFile(store.path(), oversized));
    problem.clear();
    QCOMPARE(store.saved(Kind::Free, &problem), qint64(0));
    QCOMPARE(problem, QStringLiteral("panel-numbers-file-unsafe"));

    QVERIFY(writeFile(store.path(), QByteArrayLiteral(R"({"free": 9})")));
    QVERIFY(QFile::setPermissions(store.path(), {}));
    const auto restore = qScopeGuard([&] { QFile::setPermissions(store.path(), kOwnerAll); });
    problem.clear();
    QCOMPARE(store.saved(Kind::Free, &problem), qint64(0));
    QCOMPARE(problem, QStringLiteral("panel-numbers-file-unreadable"));
}

void PanelNumberStoreTest::raisesButNeverLowers()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    // Its folder is made when the first number is written.
    const PanelNumberStore store(directory.filePath(QStringLiteral("new/data")));
    QString error;
    QVERIFY2(store.raise(Kind::Free, 5, &error), qPrintable(error));
    QCOMPARE(store.saved(Kind::Free), qint64(5));
    QCOMPARE(store.saved(Kind::Panel), qint64(0));

    QVERIFY2(store.raise(Kind::Free, 3, &error), qPrintable(error));
    QCOMPARE(store.saved(Kind::Free), qint64(5));

    // The two kinds stay apart.
    QVERIFY2(store.raise(Kind::Panel, 2, &error), qPrintable(error));
    QCOMPARE(store.saved(Kind::Free), qint64(5));
    QCOMPARE(store.saved(Kind::Panel), qint64(2));
    QVERIFY2(store.raise(Kind::Free, 9, &error), qPrintable(error));
    QCOMPARE(store.saved(Kind::Free), qint64(9));
    QCOMPARE(store.saved(Kind::Panel), qint64(2));

    QVERIFY2(store.raise(Kind::Panel, PanelNumberStore::Highest, &error), qPrintable(error));
    QCOMPARE(store.saved(Kind::Panel), PanelNumberStore::Highest);
    const QJsonObject saved = QJsonDocument::fromJson(readFile(store.path())).object();
    QCOMPARE(saved.keys(), QStringList({QStringLiteral("free"), QStringLiteral("panel")}));
    QCOMPARE(saved.value(QStringLiteral("free")).toInteger(), qint64(9));
    QCOMPARE(saved.value(QStringLiteral("panel")).toInteger(), PanelNumberStore::Highest);
}

void PanelNumberStoreTest::writesInPlaceOfALinkAndAnewOverADamagedFile()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const PanelNumberStore store(directory.path());
    QString error;

    // A link in its place is replaced; what it points to is not touched.
    const QString elsewhere = directory.filePath(QStringLiteral("elsewhere.json"));
    const QByteArray elsewhereBytes = QByteArrayLiteral(R"({"free": 40})");
    QVERIFY(writeFile(elsewhere, elsewhereBytes));
    QVERIFY(QFile::link(elsewhere, store.path()));
    QVERIFY2(store.raise(Kind::Free, 4, &error), qPrintable(error));
    QVERIFY(!QFileInfo(store.path()).isSymLink());
    QCOMPARE(readFile(elsewhere), elsewhereBytes);
    QCOMPARE(store.saved(Kind::Free), qint64(4));

    // A damaged number is written anew; the other kind's good one is kept.
    QVERIFY(writeFile(store.path(), QByteArrayLiteral(R"({"free": -1, "panel": 6})")));
    QVERIFY2(store.raise(Kind::Free, 2, &error), qPrintable(error));
    QCOMPARE(store.saved(Kind::Free), qint64(2));
    QCOMPARE(store.saved(Kind::Panel), qint64(6));

    // A broken file is written anew.
    QVERIFY(writeFile(store.path(), QByteArrayLiteral("{broken")));
    QVERIFY2(store.raise(Kind::Panel, 3, &error), qPrintable(error));
    QString problem;
    QCOMPARE(store.saved(Kind::Panel, &problem), qint64(3));
    QCOMPARE(store.saved(Kind::Free, &problem), qint64(0));
    QVERIFY(problem.isEmpty());
}

void PanelNumberStoreTest::refusesANumberOutOfRangeAndSaysWhenItCannotWrite()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const PanelNumberStore store(directory.path());
    QString error;
    QVERIFY(!store.raise(Kind::Free, PanelNumberStore::Highest + 1, &error));
    QCOMPARE(error, QStringLiteral("panel-number-out-of-range"));
    error.clear();
    QVERIFY(!store.raise(Kind::Free, -1, &error));
    QCOMPARE(error, QStringLiteral("panel-number-out-of-range"));
    QVERIFY(!QFileInfo::exists(store.path()));

    const QString locked = directory.filePath(QStringLiteral("locked"));
    QVERIFY(QDir().mkpath(locked));
    QVERIFY(QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
    const auto restore = qScopeGuard([&] { QFile::setPermissions(locked, kOwnerAll); });
    const PanelNumberStore lockedStore(locked);
    error.clear();
    QVERIFY(!lockedStore.raise(Kind::Free, 1, &error));
    QCOMPARE(error, QStringLiteral("panel-numbers-file-unwritable"));
}

void PanelNumberStoreTest::findsNumbersInEverySavedPlace_data()
{
    QTest::addColumn<QString>("place");
    QTest::newRow("removed panels") << QStringLiteral("removed-panels.json");
    QTest::newRow("profile apply journal") << QStringLiteral("profile-apply-journal.json");
    QTest::newRow("profile apply journal's copy") << QStringLiteral("profile-apply-journal.json.backup.json");
    QTest::newRow("preset preview journal") << QStringLiteral("preset-preview-journal.json");
    QTest::newRow("saved profile") << QStringLiteral("profiles/evening.json");
    QTest::newRow("backup's settings")
        << QStringLiteral("config-backups/20261129010203004-ab12cd34/files/settings/settings.conf");
    QTest::newRow("backup's profile")
        << QStringLiteral("config-backups/20261129010203004-ab12cd34/files/profiles/evening.json");
    QTest::newRow("theme folders") << QStringLiteral("themes");
}

void PanelNumberStoreTest::findsNumbersInEverySavedPlace()
{
    QFETCH(QString, place);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QDir data(directory.path());
    if (place == QStringLiteral("themes"))
    {
        QVERIFY(QDir().mkpath(data.filePath(QStringLiteral("themes/free-7"))));
        QVERIFY(QDir().mkpath(data.filePath(QStringLiteral("themes/panel-8"))));
        QVERIFY(QDir().mkpath(data.filePath(QStringLiteral("themes/bottom"))));
    }
    else if (place.endsWith(QStringLiteral(".conf")))
    {
        // Written as the settings file is, with its escaping.
        QVERIFY(QDir().mkpath(QFileInfo(data.filePath(place)).absolutePath()));
        QSettings settings(data.filePath(place), QSettings::IniFormat);
        settings.setValue(QStringLiteral("dock/panels"),
                          QByteArrayLiteral(R"([{"id":"free-7","edge":"free"},{"id":"panel-8","edge":"top"}])"));
        settings.sync();
        QCOMPARE(settings.status(), QSettings::NoError);
    }
    else
    {
        QVERIFY(writeFile(data.filePath(place),
                          QByteArrayLiteral(R"({"panels":[{"id":"free-7"},{"id":"panel-8"},{"id":"bottom"}]})")));
    }
    QStringList skipped;
    const PanelNumberStore store(data.path());
    QCOMPARE(store.found(Kind::Free, &skipped), qint64(7));
    QCOMPARE(store.found(Kind::Panel, &skipped), qint64(8));
    QVERIFY2(skipped.isEmpty(), qPrintable(skipped.join(QStringLiteral(", "))));
}

void PanelNumberStoreTest::leavesOutItsOwnFileAndABackupsThemesAndPresets()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QDir data(directory.path());
    const QString backup = QStringLiteral("config-backups/20261129010203004-ab12cd34/files/");
    QVERIFY(writeFile(data.filePath(backup + QStringLiteral("themes/free-30/theme.json")),
                      QByteArrayLiteral(R"({"panelId":"free-31"})")));
    QVERIFY(writeFile(data.filePath(backup + QStringLiteral("presets/panel/one.json")),
                      QByteArrayLiteral(R"({"id":"free-32"})")));
    // Its own numbers are read as saved numbers, never searched.
    const PanelNumberStore store(data.path());
    QVERIFY(writeFile(store.path(), QByteArrayLiteral(R"({"free": 2, "note": "free-33"})")));
    QStringList skipped;
    QCOMPARE(store.found(Kind::Free, &skipped), qint64(0));
    QVERIFY(skipped.isEmpty());
}

void PanelNumberStoreTest::skipsAndNamesWhatItCannotRead()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QDir data(directory.path());
    const QString target = data.filePath(QStringLiteral("elsewhere/target.json"));
    QVERIFY(writeFile(target, QByteArrayLiteral("free-60")));
    QVERIFY(QDir().mkpath(data.filePath(QStringLiteral("profiles"))));
    const QString link = data.filePath(QStringLiteral("profiles/link.json"));
    QVERIFY(QFile::link(target, link));
    QByteArray oversized(PanelNumberStore::MaximumFileBytes + 1, ' ');
    oversized.replace(0, 7, QByteArrayLiteral("free-61"));
    const QString big = data.filePath(QStringLiteral("profiles/big.json"));
    QVERIFY(writeFile(big, oversized));
    const QString locked = data.filePath(QStringLiteral("profiles/locked.json"));
    QVERIFY(writeFile(locked, QByteArrayLiteral("free-62")));
    QVERIFY(QFile::setPermissions(locked, {}));
    const auto restore = qScopeGuard([&] { QFile::setPermissions(locked, kOwnerAll); });
    QVERIFY(writeFile(data.filePath(QStringLiteral("profiles/readable.json")), QByteArrayLiteral("free-8")));
    QVERIFY(writeFile(data.filePath(QStringLiteral("elsewhere/backup/files/settings/settings.conf")),
                      QByteArrayLiteral("free-63")));
    QVERIFY(QDir().mkpath(data.filePath(QStringLiteral("config-backups"))));
    const QString linkedBackup = data.filePath(QStringLiteral("config-backups/linked"));
    QVERIFY(QFile::link(data.filePath(QStringLiteral("elsewhere/backup")), linkedBackup));

    QStringList skipped;
    QCOMPARE(PanelNumberStore(data.path()).found(Kind::Free, &skipped), qint64(8));
    skipped.sort();
    QStringList expected{big + QStringLiteral(" (too big)"),
                         link + QStringLiteral(" (a link)"),
                         locked + QStringLiteral(" (unreadable)"),
                         linkedBackup + QStringLiteral(" (a link)")};
    expected.sort();
    QCOMPARE(skipped, expected);
}

void PanelNumberStoreTest::readsAtMostTheFileLimit()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QDir profiles(directory.filePath(QStringLiteral("profiles")));
    for (int index = 0; index < PanelNumberStore::MaximumFilesSearched; ++index)
    {
        QVERIFY(writeFile(profiles.filePath(QStringLiteral("p%1.json").arg(index, 5, 10, QLatin1Char('0'))),
                          QByteArrayLiteral("free-1")));
    }
    const QString last = profiles.filePath(QStringLiteral("z-last.json"));
    QVERIFY(writeFile(last, QByteArrayLiteral("free-99")));
    QStringList skipped;
    QCOMPARE(PanelNumberStore(directory.path()).found(Kind::Free, &skipped), qint64(1));
    QCOMPARE(skipped, QStringList{last + QStringLiteral(" (past the file limit)")});
}

QTEST_GUILESS_MAIN(PanelNumberStoreTest)
#include "PanelNumberStoreTest.moc"
