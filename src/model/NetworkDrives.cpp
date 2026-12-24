// NetworkDrives: which paths lie on a network drive, and whether that drive
// answers, asked without holding up the asking thread.
#include "NetworkDrives.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QMetaObject>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <iterator>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>

namespace ArchDock
{
namespace
{
bool isNetworkType(const QByteArray &type, const QByteArray &source)
{
    // An automount point may stand for a network drive that is not mounted
    // yet, and davfs2 calls its mounts plain fuse. Plain text: a thread left
    // to itself may still read it while Arch Dock ends.
    static constexpr const char *types[] = {
        "nfs", "nfs4", "cifs", "smb3", "smbfs", "ncpfs", "afs", "ceph", "coda", "9p", "davfs", "lustre",
        "glusterfs", "beegfs", "orangefs", "autofs",
        "fuse.sshfs", "fuse.rclone", "fuse.davfs2", "fuse.curlftpfs", "fuse.s3fs", "fuse.ceph",
        "fuse.glusterfs", "fuse.gvfsd-fuse", "fuse.kio-fuse"};
    return std::any_of(std::begin(types), std::end(types), [&type](const char *name) { return type == name; })
        || (type == "fuse" && source.contains("://"));
}

// The table writes a space, tab, line end or backslash in a path as three
// octal digits after a backslash.
QByteArray withoutEscapes(const QByteArray &field)
{
    const auto digit = [&field](qsizetype at) { return field.at(at) >= '0' && field.at(at) <= '7'; };
    QByteArray text;
    for (qsizetype at = 0; at < field.size(); ++at)
    {
        if (field.at(at) == '\\' && at + 3 < field.size() && digit(at + 1) && digit(at + 2) && digit(at + 3))
        {
            text.append(char((field.at(at + 1) - '0') * 64 + (field.at(at + 2) - '0') * 8 + (field.at(at + 3) - '0')));
            at += 3;
        }
        else
        {
            text.append(field.at(at));
        }
    }
    return text;
}

// Each mount point and whether a network drive is mounted there; of two
// mounted at one point, the later lies on top.
QHash<QString, bool> readMounts(const QByteArray &table)
{
    QHash<QString, bool> mounts;
    const QList<QByteArray> lines = table.split('\n');
    for (const QByteArray &line : lines)
    {
        const QList<QByteArray> fields = line.split(' ');
        const qsizetype separator = fields.indexOf(QByteArray("-"), 6);
        if (separator < 0 || separator + 1 >= fields.size())
            continue;
        mounts.insert(QFile::decodeName(withoutEscapes(fields.at(4))),
                      isNetworkType(fields.at(separator + 1), fields.value(separator + 2)));
    }
    return mounts;
}
}

NetworkDriveSystem NetworkDriveSystem::ofThisComputer()
{
    NetworkDriveSystem system;
    system.mountTable = []
    {
        QFile table(QStringLiteral("/proc/self/mountinfo"));
        return table.open(QIODevice::ReadOnly) ? table.readAll() : QByteArray{};
    };
    system.responds = [](const QString &mountPoint)
    {
        // Asked of the server itself: what is remembered of the drive can be
        // read long after its server is gone. All the usual facts are asked
        // for: NFS gives a folder's type alone from memory, whatever the
        // flags say.
        struct statx found;
        return ::statx(AT_FDCWD, QFile::encodeName(mountPoint).constData(), AT_STATX_FORCE_SYNC,
                       STATX_BASIC_STATS, &found) == 0;
    };
    return system;
}

// One drive's question, shared by the thread that asks and the object that
// wants to know; whichever ends last lets it go.
struct NetworkDrives::Question
{
    std::mutex mutex;
    std::condition_variable news;
    std::optional<bool> answer;
    // The thread asks no more.
    bool over = false;
    // The drive counts as away: the asker is told when that ends.
    bool givenUp = false;
    // Null once nobody wants to know.
    NetworkDrives *asker = nullptr;
};

NetworkDrives::NetworkDrives(NetworkDriveSystem system, QObject *parent)
    : QObject(parent), m_system(std::move(system))
{
}

NetworkDrives::~NetworkDrives()
{
    forgetDrives();
}

NetworkDrives &NetworkDrives::instance()
{
    static NetworkDrives drives;
    return drives;
}

void NetworkDrives::setSystem(NetworkDriveSystem system)
{
    forgetDrives();
    m_mountsRead.invalidate();
    m_system = std::move(system);
}

// The threads still asking are left to themselves: one can be stuck in the
// kernel, so nothing waits for it.
void NetworkDrives::forgetDrives()
{
    for (const Drive &drive : std::as_const(m_drives))
    {
        const std::lock_guard<std::mutex> lock(drive.question->mutex);
        drive.question->asker = nullptr;
    }
    m_drives.clear();
}

QString NetworkDrives::networkMountOf(const QString &path)
{
    if (!m_mountsRead.isValid() || m_mountsRead.hasExpired(1000))
    {
        m_mounts = readMounts(m_system.mountTable());
        m_mountsRead.start();
    }
    // The nearest mount point above the path is the one it lies on.
    QString folder = QDir::cleanPath(path);
    while (true)
    {
        const auto mount = m_mounts.constFind(folder);
        if (mount != m_mounts.cend())
            return *mount ? folder : QString{};
        const qsizetype slash = folder.lastIndexOf(QLatin1Char('/'));
        if (slash < 0 || folder.size() == 1)
            return {};
        folder = folder.left(std::max<qsizetype>(slash, 1));
    }
}

bool NetworkDrives::answers(const QString &path)
{
    if (!path.startsWith(QLatin1Char('/')))
        return true;
    const QString mountPoint = networkMountOf(path);
    if (mountPoint.isEmpty())
        return true;
    const auto known = m_drives.constFind(mountPoint);
    if (known != m_drives.cend() && (known->away || !known->known.hasExpired(m_system.keptMs)))
        return !known->away;

    Drive drive;
    drive.question = std::make_shared<Question>();
    drive.question->asker = this;
    std::thread([question = drive.question, system = m_system, mountPoint]
    {
        for (int pauseMs = system.retryMs; true; pauseMs = std::min(pauseMs * 2, system.longestRetryMs))
        {
            QElapsedTimer asked;
            asked.start();
            bool usable = system.responds(mountPoint);
            if (usable && asked.hasExpired(system.patienceMs))
            {
                // Late: a drive that only had to wake up is quick now. One
                // that is slow each time stays away, as the panels would wait
                // that long for every file on it.
                asked.restart();
                usable = system.responds(mountPoint) && !asked.hasExpired(system.patienceMs / 2);
            }
            // Taken off meanwhile, there is nothing left to wait for.
            const bool over = usable || !readMounts(system.mountTable()).value(mountPoint);
            {
                const std::lock_guard<std::mutex> lock(question->mutex);
                question->answer = usable;
                question->over = over;
                question->news.notify_all();
                NetworkDrives *asker = question->asker;
                if (over && asker && question->givenUp)
                    QMetaObject::invokeMethod(asker, [asker, mountPoint, usable] { asker->cameBack(mountPoint, usable); },
                                              Qt::QueuedConnection);
                if (over || !asker)
                    return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(pauseMs));
        }
    }).detach();
    {
        Question &question = *drive.question;
        std::unique_lock<std::mutex> lock(question.mutex);
        question.news.wait_for(lock, std::chrono::milliseconds(m_system.patienceMs),
                               [&question] { return question.answer.has_value(); });
        drive.away = !question.answer.value_or(false);
        // Just taken off: nothing to remember.
        if (drive.away && question.over)
            return false;
        question.givenUp = drive.away;
    }
    drive.known.start();
    m_drives.insert(mountPoint, drive);
    return !drive.away;
}

void NetworkDrives::cameBack(const QString &mountPoint, bool usable)
{
    const auto drive = m_drives.find(mountPoint);
    if (drive != m_drives.end() && usable)
    {
        // This is the answer: those told now need not ask, and wait, again.
        drive->away = false;
        drive->known.start();
    }
    else if (drive != m_drives.end())
    {
        m_drives.erase(drive);
    }
    emit answeredAgain();
}

bool NetworkDrives::pathExists(const QString &path)
{
    return instance().answers(path) && QFileInfo::exists(path);
}
}
