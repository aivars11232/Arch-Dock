#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QFile>
#include <QObject>
#include <QSocketNotifier>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <functional>
#include <memory>

namespace ArchDock
{
// What NetworkDrives reads and asks. Both functions are called from its own
// threads too.
struct NetworkDriveSystem
{
    // The mounts, as /proc/self/mountinfo lists them.
    std::function<QByteArray()> mountTable;
    // Whether the drive a folder lies on can be used, asked of that folder.
    // `missingAnswers`: that there is no such folder is an answer too. May
    // block for as long as the drive does.
    std::function<bool(const QString &folder, bool missingAnswers)> responds;
    // How long an answer is waited for, and how long a yes holds.
    int patienceMs = 1000;
    int keptMs = 3000;
    // How long until a drive that said no is asked again: twice as long after
    // each no, up to the longest. Asking an automount point starts a mount.
    int retryMs = 15000;
    int longestRetryMs = 300000;

    // The real ones.
    static NetworkDriveSystem ofThisComputer();
};

// Whether files on a network drive can be used now. A file system call on a
// mounted drive whose server is gone waits for it, some without end, and
// Arch Dock answers every panel from one thread. So that thread asks here
// before it touches an address the user chose. Used from that thread only.
class NetworkDrives final : public QObject
{
    Q_OBJECT

public:
    explicit NetworkDrives(NetworkDriveSystem system = NetworkDriveSystem::ofThisComputer(),
                           QObject *parent = nullptr);
    ~NetworkDrives() override;

    static NetworkDrives &instance();
    // For tests: as if made anew.
    void setSystem(NetworkDriveSystem system);

    // Yes at once for a path that is on no network drive, decided by its text
    // alone. For one that is, the drive is asked in a thread of its own and
    // waited for a moment; one that does not answer counts as away, without
    // another wait, until it answers quickly.
    [[nodiscard]] bool answers(const QString &path);
    // An entry of a folder that answers: another drive may be mounted there.
    // An automount point is not asked, as asking mounts its drive, and is not
    // to be looked at: that waits for a mount under way.
    enum class Entry { Answers, Away, Unmounted };
    [[nodiscard]] Entry entry(const QString &path);
    // Asks the drives mounted directly in a folder, and the shares of one
    // mount that holds many, all at once and before its entries are, so that
    // several without an answer are waited for together.
    void askInside(const QString &folder);

    // Whether there is a file or folder at `path`; none on a drive that does
    // not answer, as on one that is not mounted.
    [[nodiscard]] static bool pathExists(const QString &path);

    // This computer's own drives need no asking, but come and go: from now on
    // it is told when one was mounted or taken off (localDrivesChanged).
    void watchLocalDrives();
    // Compares the mounts with those it knew.
    void lookAtLocalDrives();

signals:
    // A drive that counted as away can be used again, or is no longer
    // mounted.
    void answeredAgain();
    // Drives of this computer were mounted or taken off at these folders.
    void localDrivesChanged(const QStringList &mountPoints);

private:
    struct Question;
    struct Mount
    {
        bool network = false;
        bool automount = false;
        // Mounted on an automount point, by a look at it.
        bool automounted = false;
        // Its folders are the shares of many servers, each with its own answer.
        bool holdsShares = false;
        // The mount's own number: another one means it was mounted anew.
        QByteArray number;
    };
    // The drive a path lies on: where it is mounted, and the folder it is
    // asked about, the share's own where one mount holds several.
    struct Share
    {
        QString mountPoint;
        QString folder;
        Mount mount;
    };
    struct Drive
    {
        std::shared_ptr<Question> question;
        QByteArray mountNumber;
        QElapsedTimer asked;
        // Its answer was waited for; since when it is known.
        bool settled = false;
        QElapsedTimer known;
        bool away = false;
        // It counted as away before it was mounted anew.
        bool wasAway = false;
    };

    [[nodiscard]] static QHash<QString, Mount> readMounts(const QByteArray &table);
    // The numbers of the mounts of this computer's own drives, by where they
    // are; without those an automount point mounts, which come and go with
    // every look at them.
    [[nodiscard]] static QHash<QString, QByteArray> localDrives(const QHash<QString, Mount> &mounts);
    // Without a mount point for a path on no network drive.
    [[nodiscard]] Share networkShareOf(const QString &path);
    // Starts the question, unless it is open or its answer still counts.
    void ask(const Share &share);
    void forgetDrives();
    void cameBack(const QString &folder, bool usable);

    NetworkDriveSystem m_system;
    // The mount points, read again after a second: one panel's entries ask
    // many times in a row.
    QHash<QString, Mount> m_mounts;
    QElapsedTimer m_mountsRead;
    // By the folder each is asked about.
    QHash<QString, Drive> m_drives;

    // The kernel tells a program that has the list of mounts open when it
    // changes.
    QFile m_mountList;
    std::unique_ptr<QSocketNotifier> m_mountsWatch;
    QTimer m_mountsSettle;
    QHash<QString, QByteArray> m_localDrives;
};
}
