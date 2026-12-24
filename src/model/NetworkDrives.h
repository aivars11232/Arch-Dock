#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QString>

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
    // Whether the drive mounted at a folder can be used. May block for as
    // long as the drive does.
    std::function<bool(const QString &mountPoint)> responds;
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

    // Whether there is a file or folder at `path`; none on a drive that does
    // not answer, as on one that is not mounted.
    [[nodiscard]] static bool pathExists(const QString &path);

signals:
    // A drive that counted as away can be used again, or is no longer
    // mounted.
    void answeredAgain();

private:
    struct Question;
    struct Drive
    {
        std::shared_ptr<Question> question;
        // Since when its answer is known.
        QElapsedTimer known;
        bool away = false;
    };

    [[nodiscard]] QString networkMountOf(const QString &path);
    void forgetDrives();
    void cameBack(const QString &mountPoint, bool usable);

    NetworkDriveSystem m_system;
    // The mount points and whether each is a network drive, read again after
    // a second: one panel's entries ask many times in a row.
    QHash<QString, bool> m_mounts;
    QElapsedTimer m_mountsRead;
    QHash<QString, Drive> m_drives;
};
}
