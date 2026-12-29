#include "model/FolderContentModel.h"
#include "model/NetworkDrives.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QScopeGuard>
#include <QSemaphore>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>

using ArchDock::FolderContentModel;

namespace
{
bool writeFile(const QString &path, const QByteArray &text = "test document\n")
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(text) > 0;
}

bool makeExecutable(const QString &path)
{
    return QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

QStringList shownNames(const QUrl &folder, const ArchDock::FolderOrder &order = {})
{
    QStringList names;
    for (const auto &value : FolderContentModel::snapshot(folder, order).value("entries").toList())
        names.append(value.toMap().value("name").toString());
    return names;
}

// A network drive played by the test: asked, it answers as often as the test
// lets it, and holds the asking thread until then.
struct PlayedDrive
{
    std::atomic<int> asked = 0;
    std::atomic<bool> usable = true;
    QSemaphore answers;
    std::mutex mutex;
    QByteArray table;

    void setTable(const QByteArray &text)
    {
        const std::lock_guard<std::mutex> lock(mutex);
        table = text;
    }

    static ArchDock::NetworkDriveSystem system(const std::shared_ptr<PlayedDrive> &drive)
    {
        ArchDock::NetworkDriveSystem system;
        system.mountTable = [drive]
        {
            const std::lock_guard<std::mutex> lock(drive->mutex);
            return drive->table;
        };
        system.responds = [drive](const QString &, bool)
        {
            ++drive->asked;
            drive->answers.acquire();
            return drive->usable.load();
        };
        system.patienceMs = 200;
        system.keptMs = 60000;
        system.retryMs = 10;
        return system;
    }
};
}

class FolderContentModelTest final : public QObject
{
    Q_OBJECT

private slots:
    void reportsEmptyMissingAndUnreadable()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto url = QUrl::fromLocalFile(directory.path());
        auto snapshot = FolderContentModel::snapshot(url);
        QCOMPARE(snapshot.value("status").toString(), QStringLiteral("empty"));
        QVERIFY(snapshot.value("entries").toList().isEmpty());
        QVERIFY(!snapshot.value("truncated").toBool());
        QCOMPARE(FolderContentModel::snapshot(QUrl("https://example.test/folder"))
                     .value("errorCode").toString(), QStringLiteral("invalid-folder-url"));
        QCOMPARE(FolderContentModel::snapshot(QUrl::fromLocalFile(directory.filePath("missing")))
                     .value("errorCode").toString(), QStringLiteral("folder-missing"));
        QVERIFY(writeFile(directory.filePath("file")));
        QCOMPARE(FolderContentModel::snapshot(QUrl::fromLocalFile(directory.filePath("file")))
                     .value("errorCode").toString(), QStringLiteral("not-a-folder"));
        const auto permissions = QFile::permissions(directory.path());
        const auto restore = qScopeGuard([&] { QFile::setPermissions(directory.path(), permissions); });
        QVERIFY(QFile::setPermissions(directory.path(), {}));
        QCOMPARE(FolderContentModel::snapshot(url).value("errorCode").toString(),
                 QStringLiteral("folder-unreadable"));
    }

    void preservesIdentityWithoutRecursiveEnumeration()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVERIFY(QDir(directory.path()).mkdir("nested"));
        QVERIFY(writeFile(directory.filePath("nested/inside.txt")));
        QFile metadata(directory.filePath("nested/.directory"));
        QVERIFY(metadata.open(QIODevice::WriteOnly));
        QVERIFY(metadata.write("[Desktop Entry]\nIcon=folder-documents\n") > 0);
        metadata.close();
        const QString document = directory.filePath(QString::fromUtf8("A # café.txt"));
        QVERIFY(writeFile(document));
        QVERIFY(writeFile(directory.filePath(".hidden")));
        const auto url = QUrl::fromLocalFile(directory.path());
        const auto rows = FolderContentModel::snapshot(url).value("entries").toList();
        QCOMPARE(rows.size(), 2);
        QVERIFY(rows.first().toMap().value("isDirectory").toBool());
        QCOMPARE(rows.first().toMap().value("iconName").toString(),
                 QStringLiteral("folder-documents"));
        const auto child = rows.last().toMap();
        QCOMPARE(child.value("name").toString(), QFileInfo(document).fileName());
        QVERIFY(child.value("selectable").toBool());
        QVERIFY(child.value("id").toString().contains("%23"));
        QCOMPARE(FolderContentModel::snapshot(url).value("entries").toList(), rows);
        QString error;
        QCOMPARE(FolderContentModel::resolveChild(url, child.value("id").toString(), &error),
                 QUrl::fromLocalFile(document));
        QVERIFY(error.isEmpty());
        QVERIFY(FolderContentModel::resolveChild(url, "folder-child:file:///etc/passwd", &error).isEmpty());
        QCOMPARE(error, QStringLiteral("child-not-listed"));
        QTemporaryDir other;
        QVERIFY(FolderContentModel::resolveChild(QUrl::fromLocalFile(other.path()),
                                                 child.value("id").toString()).isEmpty());
        QVERIFY(QFile::remove(document));
        QVERIFY(FolderContentModel::resolveChild(url, child.value("id").toString(), &error).isEmpty());
        QCOMPARE(error, QStringLiteral("child-not-listed"));
    }

    // A file or folder whose name begins with a colon opens like any other.
    void aNameThatBeginsWithAColonOpens()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString file = directory.path() + QStringLiteral("/:notes.txt");
        const QString folder = directory.path() + QStringLiteral("/:more");
        QVERIFY(writeFile(file));
        QVERIFY(QDir().mkdir(folder));
        const auto url = QUrl::fromLocalFile(directory.path());
        const auto rows = FolderContentModel::snapshot(url).value("entries").toList();
        QCOMPARE(rows.size(), 2);
        QVERIFY(rows.first().toMap().value("isDirectory").toBool());
        for (const auto &row : rows)
        {
            const QString path = row.toMap().value("isDirectory").toBool() ? folder : file;
            QVERIFY2(row.toMap().value("selectable").toBool(), qPrintable(path));
            QString error;
            QCOMPARE(FolderContentModel::resolveChild(url, row.toMap().value("id").toString(), &error),
                     QUrl::fromLocalFile(path));
            QVERIFY2(error.isEmpty(), qPrintable(error));
        }
    }

    void blocksUnsafeChildrenAndRevalidatesReplacements()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto url = QUrl::fromLocalFile(directory.path());
        const QString document = directory.filePath("script");
        QVERIFY(writeFile(document, "#!/bin/sh\nexit 0\n"));
        const auto shown = FolderContentModel::snapshot(url).value("entries").toList().first().toMap();
        QVERIFY(shown.value("selectable").toBool());
        const QString id = shown.value("id").toString();
        QVERIFY(makeExecutable(document));
        QString error;
        QVERIFY(FolderContentModel::resolveChild(url, id, &error).isEmpty());
        QCOMPARE(error, QStringLiteral("executable-entry"));
        QVERIFY(QFile::link(document, directory.filePath("link.txt")));
        QVERIFY(writeFile(directory.filePath("launcher.desktop")));
        const auto rows = FolderContentModel::snapshot(url).value("entries").toList();
        QCOMPARE(rows.size(), 3);
        for (const auto &value : rows)
        {
            const auto entry = value.toMap();
            QVERIFY(!entry.value("selectable").toBool());
            QVERIFY(!entry.value("blockedReason").toString().isEmpty());
            QVERIFY(FolderContentModel::resolveChild(url, entry.value("id").toString()).isEmpty());
        }
        QVERIFY(QDir(directory.path()).removeRecursively());
        QCOMPARE(FolderContentModel::snapshot(url).value("status").toString(), QStringLiteral("unavailable"));
    }

    // On an NTFS or exFAT drive every file carries the executable bit:
    // documents open all the same, programs and scripts do not.
    void documentsWithTheExecutableBitOpen()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto url = QUrl::fromLocalFile(directory.path());
        QVERIFY(writeFile(directory.filePath("notes.txt")));
        QVERIFY(writeFile(directory.filePath("paper.pdf"), "%PDF-1.4\n"));
        QVERIFY(writeFile(directory.filePath("setup.exe"), "MZ"));
        QVERIFY(writeFile(directory.filePath("start.sh"), "#!/bin/sh\nexit 0\n"));
        QVERIFY(QFile::copy(QCoreApplication::applicationFilePath(), directory.filePath("program")));
        for (const auto &name : shownNames(url))
            QVERIFY(makeExecutable(directory.filePath(name)));
        const auto rows = FolderContentModel::snapshot(url).value("entries").toList();
        QCOMPARE(rows.size(), 5);
        for (const auto &value : rows)
        {
            const auto entry = value.toMap();
            const QString name = entry.value("name").toString();
            const bool document = name == "notes.txt" || name == "paper.pdf";
            QVERIFY2(entry.value("selectable").toBool() == document, qPrintable(name));
            QCOMPARE(entry.value("blockedReason").toString(), document ? QString() : QStringLiteral("executable-entry"));
            QCOMPARE(!FolderContentModel::resolveChild(url, entry.value("id").toString()).isEmpty(), document);
        }
    }

    // The 48 a long folder shows are the first in the order asked for, out of
    // all it holds, and one that is not shown opens too: the folder may have
    // changed since it was.
    void aLongFolderShowsTheFirstInItsOrder()
    {
        using ArchDock::FolderOrder;
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto url = QUrl::fromLocalFile(directory.path());
        constexpr int count = FolderContentModel::EntryLimit + 40;
        const QDateTime now = QDateTime::currentDateTime();
        const auto nameOf = [](int index)
        {
            return QStringLiteral("file-%1.%2").arg(index, 3, 10, QLatin1Char('0'))
                .arg(index % 2 ? QStringLiteral("aaa") : QStringLiteral("bbb"));
        };
        // The later a file's name, the newer and the smaller it is.
        for (int step = 0; step < count; ++step)
        {
            const int index = (step * 37) % count;
            QFile file(directory.filePath(nameOf(index)));
            QVERIFY(file.open(QIODevice::WriteOnly));
            QVERIFY(file.write(QByteArray(1 + count - index, 'x')) > 0);
            QVERIFY(file.flush());
            QVERIFY(file.setFileTime(now.addSecs(60 * (index - count)), QFileDevice::FileModificationTime));
        }
        QVERIFY(QDir(directory.path()).mkdir("zz folder"));

        const auto expected = [&](const std::function<int(int)> &indexAt, int size)
        {
            QStringList names;
            for (int place = 0; place < size; ++place)
                names.append(nameOf(indexAt(place)));
            return names;
        };
        constexpr int beside = FolderContentModel::EntryLimit - 1;
        const QStringList folder{QStringLiteral("zz folder")};
        const auto same = [](int place) { return place; };
        const auto fromTheEnd = [](int place) { return count - 1 - place; };
        QCOMPARE(shownNames(url), folder + expected(same, beside));
        QCOMPARE(shownNames(url, {"name", true, true}), folder + expected(fromTheEnd, beside));
        QCOMPARE(shownNames(url, {"name", false, false}), expected(same, FolderContentModel::EntryLimit));
        QCOMPARE(shownNames(url, {"date", true, true}), folder + expected(fromTheEnd, beside));
        QCOMPARE(shownNames(url, {"size", false, true}), folder + expected(fromTheEnd, beside));
        const QStringList byType = shownNames(url, {"type", false, true});
        QCOMPARE(byType.mid(1, count / 2), expected([](int place) { return 2 * place + 1; }, count / 2));
        QCOMPARE(byType.mid(1 + count / 2), expected([](int place) { return 2 * place; }, beside - count / 2));

        const QString last = nameOf(count - 1);
        QVERIFY(!shownNames(url).contains(last));
        const auto newest = FolderContentModel::snapshot(url, {"date", true, false}).value("entries").toList();
        const auto child = std::find_if(newest.cbegin(), newest.cend(), [&last](const QVariant &value)
                                        { return value.toMap().value("name").toString() == last; });
        QVERIFY(child != newest.cend());
        QString error;
        QCOMPARE(FolderContentModel::resolveChild(url, child->toMap().value("id").toString(), &error),
                 QUrl::fromLocalFile(directory.filePath(last)));
        QVERIFY(error.isEmpty());

        // Only a name listed directly in the folder is one of its children.
        QVERIFY(writeFile(directory.filePath(".hidden")));
        QVERIFY(writeFile(directory.filePath("zz folder/inside.txt")));
        const QString address = QStringLiteral("folder-child:") + url.toString(QUrl::FullyEncoded);
        for (const char *name : {"", "/", "/.", "/..", "/.hidden", "/zz%20folder/inside.txt", "/zz%20folder/../file-000.bbb"})
        {
            QVERIFY(FolderContentModel::resolveChild(url, address + QLatin1String(name), &error).isEmpty());
            QCOMPARE(error, QStringLiteral("child-not-listed"));
        }
    }

    // Which paths lie on a network drive is read from the mounts' text: only
    // those are asked about.
    void onlyNetworkDrivesAreAsked()
    {
        const auto drive = std::make_shared<PlayedDrive>();
        drive->setTable("22 1 8:1 / / rw,relatime shared:1 - ext4 /dev/sda1 rw\n"
                        "40 22 0:50 / /srv/My\\040Files rw,relatime shared:9 master:3 - nfs4 box:/files rw\n"
                        "41 40 8:17 / /srv/My\\040Files/stick rw - vfat /dev/sdb1 rw\n"
                        "42 22 0:51 / /home/one/remote rw - fuse.sshfs one@box:/ rw\n"
                        "43 22 0:52 / /srv/web rw - fuse https://box/dav rw\n"
                        "44 22 0:53 / /srv/over rw - cifs //box/over rw\n"
                        "45 44 8:33 / /srv/over rw - ext4 /dev/sdc1 rw\n"
                        "46 22 0:54 / /srv/image rw - fuse.fuseiso fuseiso rw\n"
                        "a line cut short\n");
        drive->answers.release(100);
        ArchDock::NetworkDrives drives(PlayedDrive::system(drive));
        for (const char *path : {"/", "/etc/fstab", "/srv/My FilesToo/a", "/srv/My Files/stick/a.txt", "/srv/over/a",
                                 "/srv/image/a", "/home/one/remotely", "relative/remote", ""})
            QVERIFY(drives.answers(QString::fromLatin1(path)));
        QCOMPARE(drive->asked.load(), 0);
        int asked = 0;
        for (const char *path : {"/srv/My Files", "/home/one/remote/deep/a.txt", "/srv/web/a"})
        {
            QVERIFY(drives.answers(QString::fromLatin1(path)));
            QCOMPARE(drive->asked.load(), ++asked);
        }
        // An answer holds for a while: one question for a panel's entries.
        QVERIFY(drives.answers(QStringLiteral("/srv/My Files/other/b.txt")));
        QCOMPARE(drive->asked.load(), asked);
    }

    // This computer's own drives are told of when one is mounted, mounted anew
    // or taken off, but not one that a look at an automount point mounts.
    void localDrivesComeAndGo()
    {
        const auto drive = std::make_shared<PlayedDrive>();
        const QByteArray always = "22 1 8:1 / / rw - ext4 /dev/sda1 rw\n"
                                  "30 22 0:40 / /misc rw - autofs /etc/auto.misc rw,indirect\n"
                                  "31 22 0:41 / /disk rw - autofs systemd-1 rw,direct\n";
        drive->setTable(always);
        ArchDock::NetworkDrives drives(PlayedDrive::system(drive));
        drives.watchLocalDrives();
        QSignalSpy told(&drives, &ArchDock::NetworkDrives::localDrivesChanged);
        const auto now = [&](const QByteArray &more)
        {
            told.clear();
            drive->setTable(always + more);
            drives.lookAtLocalDrives();
            return told.isEmpty() ? QStringList{} : told.takeFirst().first().toStringList();
        };
        const QByteArray stick = " 22 8:17 / /run/media/one/My\\040stick rw - vfat /dev/sdb1 rw\n";
        QCOMPARE(now("40" + stick), QStringList{QStringLiteral("/run/media/one/My stick")});
        QCOMPARE(now("40" + stick), QStringList{});
        QCOMPARE(now("44" + stick), QStringList{QStringLiteral("/run/media/one/My stick")});
        QCOMPARE(now({}), QStringList{QStringLiteral("/run/media/one/My stick")});
        QCOMPARE(now("50 31 8:33 / /disk rw - ext4 /dev/sdc1 rw\n51 30 11:0 / /misc/cd ro - iso9660 /dev/sr0 ro\n"
                     "52 22 0:50 / /srv/files rw - nfs4 box:/files rw\n"), QStringList{});
    }

    // A drive that does not answer is waited for once and counts as away
    // until it does; then those who asked are told.
    void aSilentDriveIsAwayUntilItAnswers()
    {
        const auto drive = std::make_shared<PlayedDrive>();
        drive->setTable("40 22 0:50 / /srv/files rw - nfs box:/files rw\n");
        const QString path = QStringLiteral("/srv/files/a.txt");
        ArchDock::NetworkDrives drives(PlayedDrive::system(drive));
        QSignalSpy back(&drives, &ArchDock::NetworkDrives::answeredAgain);
        QVERIFY(!drives.answers(path));
        QElapsedTimer timer;
        timer.start();
        for (int again = 0; again < 20; ++again)
            QVERIFY(!drives.answers(path));
        QVERIFY2(timer.elapsed() < 200, "it is not waited for again");
        QCOMPARE(drive->asked.load(), 1);
        // It says no, and is asked on until it says yes.
        drive->usable = false;
        drive->answers.release(1);
        QTRY_COMPARE(drive->asked.load(), 2);
        QVERIFY(!drives.answers(path));
        QCOMPARE(back.size(), 0);
        drive->usable = true;
        drive->answers.release(2);
        QTRY_COMPARE(back.size(), 1);
        // That yes counts: those told use the drive without asking it again.
        const int asked = drive->asked.load();
        QVERIFY(drives.answers(path));
        QCOMPARE(drive->asked.load(), asked);
        drive->answers.tryAcquire(drive->answers.available());

        // Taken off while it was away: told as well, and asked no more.
        drives.setSystem(PlayedDrive::system(drive));
        drive->usable = false;
        QVERIFY(!drives.answers(path));
        drive->setTable("22 1 8:1 / / rw - ext4 /dev/sda1 rw\n");
        drive->answers.release(1);
        QTRY_COMPARE(back.size(), 2);
        QCOMPARE(drive->asked.load(), asked + 1);
    }

    // A drive that answers late is back when it only had to wake up; one
    // that is slow each time stays away and has nothing drawn again.
    void aSlowDriveIsBackOnceItIsQuick()
    {
        const auto waits = std::make_shared<std::atomic<int>>(300);
        const auto asked = std::make_shared<std::atomic<int>>(0);
        ArchDock::NetworkDriveSystem system;
        system.mountTable = [] { return QByteArray("40 22 0:50 / /srv/files rw - nfs box:/files rw\n"); };
        system.responds = [waits, asked](const QString &, bool)
        {
            ++*asked;
            QThread::msleep(waits->load());
            return true;
        };
        system.patienceMs = 100;
        system.keptMs = 60000;
        system.retryMs = 10;
        system.longestRetryMs = 20;
        const QString path = QStringLiteral("/srv/files/a.txt");
        ArchDock::NetworkDrives drives(system);
        QSignalSpy back(&drives, &ArchDock::NetworkDrives::answeredAgain);
        QVERIFY(!drives.answers(path));
        QTRY_VERIFY(asked->load() >= 4);
        QCOMPARE(back.size(), 0);
        QVERIFY(!drives.answers(path));
        waits->store(0);
        QTRY_COMPARE(back.size(), 1);
        QVERIFY(drives.answers(path));
        QTest::qWait(100);
        QCOMPARE(back.size(), 1);
    }

    // A drive that goes on saying no is asked less and less often: asking an
    // automount point starts a mount.
    void aDriveThatSaysNoIsAskedLessOften()
    {
        const auto drive = std::make_shared<PlayedDrive>();
        drive->setTable("40 22 0:50 / /srv/files rw - autofs systemd-1 rw\n");
        drive->usable = false;
        drive->answers.release(1000);
        auto system = PlayedDrive::system(drive);
        system.retryMs = 20;
        system.longestRetryMs = 160;
        {
            ArchDock::NetworkDrives drives(system);
            QVERIFY(!drives.answers(QStringLiteral("/srv/files")));
            // After 20, 40, 80, 160, 160 and 160 ms, not every 20.
            QTest::qWait(700);
            const int asked = drive->asked.load();
            QVERIFY2(asked >= 3 && asked <= 15, qPrintable(QString::number(asked)));
        }
    }

    // Taken off by force and mounted again at the same place, a drive is
    // asked anew: the first question may wait for the old mount for good.
    void aDriveMountedAnewIsAskedAgain()
    {
        const auto drive = std::make_shared<PlayedDrive>();
        drive->setTable("40 22 0:50 / /srv/files rw - nfs box:/files rw\n");
        const QString path = QStringLiteral("/srv/files/a.txt");
        const auto oldMount = std::make_shared<QSemaphore>();
        auto system = PlayedDrive::system(drive);
        system.responds = [drive, oldMount](const QString &, bool)
        {
            if (++drive->asked == 1)
                oldMount->acquire();
            return true;
        };
        const auto release = qScopeGuard([&] { oldMount->release(1); });
        ArchDock::NetworkDrives drives(system);
        QSignalSpy back(&drives, &ArchDock::NetworkDrives::answeredAgain);
        QVERIFY(!drives.answers(path));
        drive->setTable("57 22 0:61 / /srv/files rw - nfs box:/files rw\n");
        // The table is read again after a second.
        QTRY_VERIFY(drives.answers(path));
        QCOMPARE(drive->asked.load(), 2);
        QTRY_COMPARE(back.size(), 1);
        // What the first question hears at last is no news.
        oldMount->release(1);
        QTest::qWait(50);
        QCOMPARE(back.size(), 1);
        const int asked = drive->asked.load();
        QVERIFY(drives.answers(path));
        QCOMPARE(drive->asked.load(), asked);
    }

    // A silent drive taken off its automount point leaves the point as one
    // that can be opened, which mounts it anew.
    void aDriveTakenOffItsAutomountPointCanBeOpened()
    {
        using Entry = ArchDock::NetworkDrives::Entry;
        const auto drive = std::make_shared<PlayedDrive>();
        const QByteArray point = "42 22 0:52 / /srv/files rw - autofs systemd-1 rw,direct\n";
        drive->setTable(point + "57 42 0:61 / /srv/files rw - nfs box:/files rw\n");
        auto system = PlayedDrive::system(drive);
        const auto release = qScopeGuard([&] { drive->answers.release(100); });
        ArchDock::NetworkDrives drives(system);
        const QString path = QStringLiteral("/srv/files");
        QVERIFY(!drives.answers(path));
        QCOMPARE(drives.entry(path), Entry::Away);
        drive->setTable(point);
        // The table is read again after a second.
        QTRY_COMPARE(drives.entry(path), Entry::Unmounted);
    }

    // The silent shares in GNOME's folder are waited for together, as drives
    // mounted in any other folder are.
    void silentSharesOfOneMountAreWaitedForTogether()
    {
        using Entry = ArchDock::NetworkDrives::Entry;
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QStringList shares{QStringLiteral("smb-share:server=one"), QStringLiteral("smb-share:server=two"),
                                 QStringLiteral("smb-share:server=three")};
        for (const QString &name : shares)
            QVERIFY(QDir(directory.path()).mkdir(name));
        QVERIFY(QDir(directory.path()).mkdir(QStringLiteral(".hidden")));
        const auto drive = std::make_shared<PlayedDrive>();
        drive->setTable("52 22 0:62 / " + QFile::encodeName(directory.path())
                        + " rw - fuse.gvfsd-fuse gvfsd-fuse rw\n");
        auto system = PlayedDrive::system(drive);
        system.patienceMs = 600;
        const auto release = qScopeGuard([&] { drive->answers.release(100); });
        ArchDock::NetworkDrives drives(system);
        QElapsedTimer timer;
        timer.start();
        drives.askInside(directory.path());
        for (const QString &name : shares)
            QCOMPARE(drives.entry(directory.filePath(name)), Entry::Away);
        QVERIFY2(timer.elapsed() < 1100, qPrintable(QString::number(timer.elapsed())));
        QCOMPARE(drive->asked.load(), 3);
    }

    // One mount can hold the shares of many servers: each share is asked
    // about by itself, with a slash at its end, which starts its mount.
    void eachShareAnswersForItself()
    {
        const auto asked = std::make_shared<PlayedDrive>();
        const auto questions = std::make_shared<QStringList>();
        asked->setTable("50 22 0:60 / /net rw - autofs -hosts rw,fd=7,timeout=300,minproto=5,maxproto=5,indirect\n"
                        "51 22 0:61 / /srv/direct rw - autofs systemd-1 rw,fd=8,direct\n"
                        "52 22 0:62 / /run/user/1000/gvfs rw - fuse.gvfsd-fuse gvfsd-fuse rw\n");
        const auto silent = std::make_shared<QSemaphore>();
        auto system = PlayedDrive::system(asked);
        system.responds = [asked, questions, silent](const QString &folder, bool missingAnswers)
        {
            {
                const std::lock_guard<std::mutex> lock(asked->mutex);
                questions->append(folder + (missingAnswers ? QStringLiteral(" or missing") : QString{}));
            }
            if (folder.contains(QLatin1String("dead")))
                silent->acquire();
            return true;
        };
        const auto release = qScopeGuard([&] { silent->release(100); });
        ArchDock::NetworkDrives drives(system);
        QVERIFY(drives.answers(QStringLiteral("/net")));
        QVERIFY(drives.answers(QStringLiteral("/net/box/files/a.txt")));
        QVERIFY(!drives.answers(QStringLiteral("/net/dead/files/a.txt")));
        QVERIFY(drives.answers(QStringLiteral("/net/box")));
        QVERIFY(drives.answers(QStringLiteral("/srv/direct/a.txt")));
        QVERIFY(drives.answers(QStringLiteral("/run/user/1000/gvfs/smb-share:server=box/a.txt")));
        QVERIFY(!drives.answers(QStringLiteral("/run/user/1000/gvfs/smb-share:server=dead/a.txt")));
        QVERIFY(drives.answers(QStringLiteral("/run/user/1000/gvfs/smb-share:server=box/b.txt")));
        const std::lock_guard<std::mutex> lock(asked->mutex);
        QCOMPARE(*questions, (QStringList{
            QStringLiteral("/net"), QStringLiteral("/net/box/"), QStringLiteral("/net/dead/"),
            QStringLiteral("/srv/direct"),
            QStringLiteral("/run/user/1000/gvfs/smb-share:server=box/ or missing"),
            QStringLiteral("/run/user/1000/gvfs/smb-share:server=dead/ or missing")}));
    }

    // Arch Dock ends while a drive is still being asked: nothing waits for it.
    void aSilentDriveHoldsUpNoEnd()
    {
        const auto drive = std::make_shared<PlayedDrive>();
        drive->setTable("40 22 0:50 / /srv/files rw - nfs box:/files rw\n");
        {
            ArchDock::NetworkDrives drives(PlayedDrive::system(drive));
            QVERIFY(!drives.answers(QStringLiteral("/srv/files")));
        }
        QCOMPARE(drive->asked.load(), 1);
        // It says no, for which it would be asked again if anyone were left
        // to tell. (A late yes is asked about once more in any case.)
        drive->usable = false;
        drive->answers.release(1);
        QTest::qWait(50);
        QCOMPARE(drive->asked.load(), 1);
    }

    // A folder on such a drive is one that cannot be read.
    void aFolderOnASilentDriveIsUnavailable()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVERIFY(writeFile(directory.filePath("a.txt")));
        const auto url = QUrl::fromLocalFile(directory.path());
        const QString child = FolderContentModel::snapshot(url).value("entries").toList().first()
                                  .toMap().value("id").toString();
        const auto drive = std::make_shared<PlayedDrive>();
        drive->setTable("40 22 0:50 / " + QFile::encodeName(directory.path()) + " rw - nfs box:/files rw\n");
        auto &drives = ArchDock::NetworkDrives::instance();
        drives.setSystem(PlayedDrive::system(drive));
        const auto restore = qScopeGuard([&]
        {
            drives.setSystem(ArchDock::NetworkDriveSystem::ofThisComputer());
            drive->answers.release(100);
        });
        const auto snapshot = FolderContentModel::snapshot(url);
        QCOMPARE(snapshot.value("status").toString(), QStringLiteral("unavailable"));
        QCOMPARE(snapshot.value("errorCode").toString(), QStringLiteral("folder-unreadable"));
        QVERIFY(snapshot.value("entries").toList().isEmpty());
        QString error;
        QVERIFY(FolderContentModel::resolveChild(url, child, &error).isEmpty());
        QCOMPARE(error, QStringLiteral("folder-unreadable"));
        QSignalSpy back(&drives, &ArchDock::NetworkDrives::answeredAgain);
        drive->answers.release(100);
        QTRY_COMPARE(back.size(), 1);
        QCOMPARE(FolderContentModel::snapshot(url).value("entries").toList().size(), 1);
    }

    // A silent drive mounted inside a folder is one entry that cannot be
    // opened: the folder's others are shown and nothing waits for it, for two
    // of them no longer than for one. A drive that is only mounted when it is
    // opened is neither looked at nor asked until then.
    void silentDrivesInsideAFolderAreEntriesOfIt()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        for (const char *name : {"drive", "other drive", "later", ".hidden drive"})
            QVERIFY(QDir(directory.path()).mkdir(name));
        QFile icon(directory.filePath("later/.directory"));
        QVERIFY(icon.open(QIODevice::WriteOnly));
        QVERIFY(icon.write("[Desktop Entry]\nIcon=folder-documents\n") > 0);
        icon.close();
        QVERIFY(writeFile(directory.filePath("a.txt")));
        const auto url = QUrl::fromLocalFile(directory.path());
        const auto drive = std::make_shared<PlayedDrive>();
        const QByteArray root = QFile::encodeName(directory.path());
        drive->setTable("40 22 0:50 / " + root + "/drive rw - nfs box:/files rw\n"
                        "41 22 0:51 / " + root + "/other\\040drive rw - cifs //box/other rw\n"
                        "42 22 0:52 / " + root + "/later rw - autofs systemd-1 rw,direct\n"
                        "43 22 0:53 / " + root + "/.hidden\\040drive rw - fuse.sshfs box:/ rw\n");
        auto system = PlayedDrive::system(drive);
        system.patienceMs = 1000;
        auto &drives = ArchDock::NetworkDrives::instance();
        drives.setSystem(system);
        const auto restore = qScopeGuard([&]
        {
            drives.setSystem(ArchDock::NetworkDriveSystem::ofThisComputer());
            drive->answers.release(100);
        });
        const auto entries = [&url](const QString &sort)
        {
            QHash<QString, QVariantMap> byName;
            for (const auto &value : FolderContentModel::snapshot(url, {.sort = sort}).value("entries").toList())
                byName.insert(value.toMap().value("name").toString(), value.toMap());
            return byName;
        };
        QElapsedTimer timer;
        timer.start();
        for (const char *sort : {"name", "type", "date", "size"})
        {
            const auto shown = entries(QString::fromLatin1(sort));
            QCOMPARE(shown.size(), 4);
            QVERIFY(shown.value("a.txt").value("selectable").toBool());
            QVERIFY(!shown.value("a.txt").value("isDirectory").toBool());
            for (const char *name : {"drive", "other drive"})
            {
                const auto away = shown.value(QString::fromLatin1(name));
                QVERIFY(away.value("isDirectory").toBool());
                QVERIFY(away.value("driveAway").toBool());
                QVERIFY(!away.value("selectable").toBool());
                QCOMPARE(away.value("blockedReason").toString(), QStringLiteral("child-unavailable"));
                QCOMPARE(away.value("modified").toLongLong(), 0);
                QString error;
                QVERIFY(FolderContentModel::resolveChild(url, away.value("id").toString(), &error).isEmpty());
                QCOMPARE(error, QStringLiteral("child-unavailable"));
            }
            const auto later = shown.value("later");
            QVERIFY(later.value("isDirectory").toBool());
            QVERIFY(later.value("selectable").toBool());
            QVERIFY(!later.value("driveAway").toBool());
            QCOMPARE(later.value("iconName").toString(), QStringLiteral("folder"));
            QCOMPARE(later.value("modified").toLongLong(), 0);
        }
        QVERIFY2(timer.elapsed() < 1900, qPrintable(QString::number(timer.elapsed())));
        QCOMPARE(drive->asked.load(), 2);
        // Opened, it is asked, and counts as away when it does not answer.
        QString error;
        QVERIFY(FolderContentModel::resolveChild(url, entries("name").value("later").value("id").toString(), &error)
                    .isEmpty());
        QCOMPARE(error, QStringLiteral("child-unavailable"));
        QCOMPARE(drive->asked.load(), 3);
        QVERIFY(entries("name").value("later").value("driveAway").toBool());
        QSignalSpy back(&drives, &ArchDock::NetworkDrives::answeredAgain);
        drive->answers.release(100);
        QTRY_COMPARE(back.size(), 3);
        const auto shown = entries("name");
        for (const auto &entry : shown)
            QVERIFY(entry.value("selectable").toBool());
    }

    // A folder on a drive that is mounted as it is opened shows what is on it
    // at once: the mounts are read again.
    void anAutomountedFolderIsReadAsMounted()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVERIFY(writeFile(directory.filePath("a.txt")));
        const auto drive = std::make_shared<PlayedDrive>();
        const QByteArray root = QFile::encodeName(directory.path());
        const QByteArray point = "42 22 0:52 / " + root + " rw - autofs systemd-1 rw,direct\n";
        drive->setTable(point);
        auto system = PlayedDrive::system(drive);
        system.responds = [drive, mounted = point + "43 42 0:53 / " + root + " rw - nfs box:/files rw\n"](const QString &, bool)
        {
            ++drive->asked;
            drive->setTable(mounted);
            return true;
        };
        auto &drives = ArchDock::NetworkDrives::instance();
        drives.setSystem(system);
        const auto restore = qScopeGuard([&] { drives.setSystem(ArchDock::NetworkDriveSystem::ofThisComputer()); });
        const auto entries = FolderContentModel::snapshot(QUrl::fromLocalFile(directory.path())).value("entries").toList();
        QCOMPARE(entries.size(), 1);
        QVERIFY(!entries.first().toMap().value("isDirectory").toBool());
        QVERIFY(entries.first().toMap().value("selectable").toBool());
    }

    void boundsLargeFoldersAndReportsTruncation()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        for (int index = 0; index < FolderContentModel::EntryLimit + 12; ++index)
            QVERIFY(writeFile(directory.filePath(QString::number(index) + ".txt")));
        const auto snapshot = FolderContentModel::snapshot(QUrl::fromLocalFile(directory.path()));
        QCOMPARE(snapshot.value("status").toString(), QStringLiteral("ready"));
        QCOMPARE(snapshot.value("entries").toList().size(), FolderContentModel::EntryLimit);
        QCOMPARE(snapshot.value("limit").toInt(), FolderContentModel::EntryLimit);
        QVERIFY(snapshot.value("truncated").toBool());
        QSet<QString> ids;
        for (const auto &value : snapshot.value("entries").toList())
            ids.insert(value.toMap().value("id").toString());
        QCOMPARE(ids.size(), FolderContentModel::EntryLimit);
    }
};

QTEST_GUILESS_MAIN(FolderContentModelTest)
#include "FolderContentModelTest.moc"
