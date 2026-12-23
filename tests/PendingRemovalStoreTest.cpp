#include "persistence/PendingRemovalStore.h"

#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using ArchDock::PendingRemovalStore;

// The removals Arch Dock still waits for, written down over a stop: they
// come back for the Plasma they were reported in and no other, the file goes
// with the last of them, and nothing is read or written through a link.
class PendingRemovalStoreTest final : public QObject
{
    Q_OBJECT

private slots:
    void comeBackForTheSamePlasmaOnly();
    void theFileGoesWithTheLastRemoval();
    void refusesALinkAndReplacesADamagedFile();
};

namespace
{
const QList<PendingRemovalStore::Removal> two{
    {QStringLiteral("free-3"), 71, QStringLiteral("token-a")},
    {QStringLiteral("left"), -1, QStringLiteral("token-b")}};
}

void PendingRemovalStoreTest::comeBackForTheSamePlasmaOnly()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    // The folder is made when it is not there yet.
    const QString path = directory.filePath(QStringLiteral("data/pending-removals.json"));
    const PendingRemovalStore store(path);
    QVERIFY(store.isEmpty());
    QVERIFY(store.removals(QStringLiteral("this Plasma")).isEmpty());
    QVERIFY(store.save(QStringLiteral("this Plasma"), two));

    const PendingRemovalStore later(path);
    QVERIFY(!later.isEmpty());
    QCOMPARE(later.removals(QStringLiteral("this Plasma")), two);
    QVERIFY(later.removals(QStringLiteral("another Plasma")).isEmpty());
    QVERIFY(later.removals({}).isEmpty());
}

void PendingRemovalStoreTest::theFileGoesWithTheLastRemoval()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("pending-removals.json"));
    const PendingRemovalStore store(path);
    // None to write, and no file made for it.
    QVERIFY(store.save(QStringLiteral("this Plasma"), {}));
    QVERIFY(!QFileInfo::exists(path));

    QVERIFY(store.save(QStringLiteral("this Plasma"), two));
    QVERIFY(store.save(QStringLiteral("this Plasma"), {two.last()}));
    QCOMPARE(store.removals(QStringLiteral("this Plasma")), QList{two.last()});
    QVERIFY(store.save(QStringLiteral("this Plasma"), {}));
    QVERIFY(!QFileInfo::exists(path));

    // Of a Plasma that is not known, nothing could be taken up again.
    QVERIFY(store.save(QStringLiteral("this Plasma"), two));
    QVERIFY(store.save({}, two));
    QVERIFY(!QFileInfo::exists(path));
}

void PendingRemovalStoreTest::refusesALinkAndReplacesADamagedFile()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString elsewhere = directory.filePath(QStringLiteral("elsewhere.json"));
    QVERIFY(PendingRemovalStore(elsewhere).save(QStringLiteral("this Plasma"), two));
    const QString linked = directory.filePath(QStringLiteral("linked.json"));
    QVERIFY(QFile::link(elsewhere, linked));
    QString error;
    const PendingRemovalStore linkedStore(linked);
    QVERIFY(linkedStore.removals(QStringLiteral("this Plasma"), &error).isEmpty());
    QCOMPARE(error, QStringLiteral("pending-removals-file-unsafe"));
    QVERIFY(linkedStore.save(QStringLiteral("this Plasma"), {two.first()}));
    QVERIFY(!QFileInfo(linked).isSymLink());
    QCOMPARE(PendingRemovalStore(elsewhere).removals(QStringLiteral("this Plasma")), two);

    const QString damaged = directory.filePath(QStringLiteral("damaged.json"));
    {
        QFile file(damaged);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("not json");
    }
    const PendingRemovalStore store(damaged);
    error.clear();
    QVERIFY(store.removals(QStringLiteral("this Plasma"), &error).isEmpty());
    QCOMPARE(error, QStringLiteral("pending-removals-file-invalid"));
    QVERIFY(store.save(QStringLiteral("this Plasma"), two));
    QCOMPARE(store.removals(QStringLiteral("this Plasma")), two);
}

QTEST_GUILESS_MAIN(PendingRemovalStoreTest)
#include "PendingRemovalStoreTest.moc"
