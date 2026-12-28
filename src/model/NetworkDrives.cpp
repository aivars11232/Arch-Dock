// NetworkDrives: which paths lie on a network drive, and whether that drive
// answers, asked without holding up the asking thread.
#include "NetworkDrives.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QMetaObject>
#include <QStringList>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <iterator>
#include <mutex>
#include <optional>
#include <system_error>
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
}

// Of two mounted at one point, the later lies on top.
QHash<QString, NetworkDrives::Mount> NetworkDrives::readMounts(const QByteArray &table)
{
    QHash<QString, Mount> mounts;
    const QList<QByteArray> lines = table.split('\n');
    for (const QByteArray &line : lines)
    {
        const QList<QByteArray> fields = line.split(' ');
        const qsizetype separator = fields.indexOf(QByteArray("-"), 6);
        if (separator < 0 || separator + 1 >= fields.size())
            continue;
        const QByteArray &type = fields.at(separator + 1);
        Mount mount;
        mount.network = isNetworkType(type, fields.value(separator + 2));
        mount.automount = type == "autofs";
        // An automounter's map of many servers (/net), and GNOME's folder of
        // everything it has open. The folder itself always answers.
        mount.holdsShares = type == "fuse.gvfsd-fuse"
            || (mount.automount && fields.value(separator + 3).split(',').contains("indirect"));
        mount.number = fields.at(0);
        const QString point = QFile::decodeName(withoutEscapes(fields.at(4)));
        const Mount below = mounts.value(point);
        mount.automounted = below.automount || below.automounted;
        mounts.insert(point, mount);
    }
    return mounts;
}

QHash<QString, QByteArray> NetworkDrives::localDrives(const QHash<QString, Mount> &mounts)
{
    QHash<QString, QByteArray> drives;
    for (auto mount = mounts.cbegin(); mount != mounts.cend(); ++mount)
    {
        bool own = !mount->network && !mount->automounted;
        for (qsizetype slash = mount.key().lastIndexOf(QLatin1Char('/')); own && slash > 0;
             slash = mount.key().lastIndexOf(QLatin1Char('/'), slash - 1))
        {
            const Mount above = mounts.value(mount.key().left(slash));
            own = !above.automount && !above.automounted;
        }
        if (own)
            drives.insert(mount.key(), mount->number);
    }
    return drives;
}

void NetworkDrives::watchLocalDrives()
{
    if (m_mountsWatch)
        return;
    m_localDrives = localDrives(readMounts(m_system.mountTable()));
    m_mountList.setFileName(QStringLiteral("/proc/self/mountinfo"));
    if (!m_mountList.open(QIODevice::ReadOnly | QIODevice::Unbuffered))
        return;
    // Several mounts often come together.
    m_mountsSettle.setSingleShot(true);
    m_mountsSettle.setInterval(500);
    connect(&m_mountsSettle, &QTimer::timeout, this, &NetworkDrives::lookAtLocalDrives, Qt::UniqueConnection);
    m_mountsWatch = std::make_unique<QSocketNotifier>(m_mountList.handle(), QSocketNotifier::Exception);
    connect(m_mountsWatch.get(), &QSocketNotifier::activated, &m_mountsSettle, [this]
            {
                if (!m_mountsSettle.isActive())
                    m_mountsSettle.start();
            });
}

void NetworkDrives::lookAtLocalDrives()
{
    const QHash<QString, QByteArray> before = std::exchange(m_localDrives, localDrives(readMounts(m_system.mountTable())));
    QStringList changed;
    for (auto drive = m_localDrives.cbegin(); drive != m_localDrives.cend(); ++drive)
    {
        if (before.value(drive.key()) != drive.value())
            changed.append(drive.key());
    }
    for (auto drive = before.cbegin(); drive != before.cend(); ++drive)
    {
        if (!m_localDrives.contains(drive.key()))
            changed.append(drive.key());
    }
    if (changed.isEmpty())
        return;
    m_mountsRead.invalidate();
    emit localDrivesChanged(changed);
}

NetworkDriveSystem NetworkDriveSystem::ofThisComputer()
{
    NetworkDriveSystem system;
    system.mountTable = []
    {
        QFile table(QStringLiteral("/proc/self/mountinfo"));
        return table.open(QIODevice::ReadOnly) ? table.readAll() : QByteArray{};
    };
    system.responds = [](const QString &folder, bool missingAnswers)
    {
        // Asked of the server itself: what is remembered of the drive can be
        // read long after its server is gone. All the usual facts are asked
        // for: NFS gives a folder's type alone from memory, whatever the
        // flags say.
        struct statx found;
        return ::statx(AT_FDCWD, QFile::encodeName(folder).constData(), AT_STATX_FORCE_SYNC,
                       STATX_BASIC_STATS, &found) == 0
            || (missingAnswers && errno == ENOENT);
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

NetworkDrives::Share NetworkDrives::networkShareOf(const QString &path)
{
    if (!path.startsWith(QLatin1Char('/')))
        return {};
    if (!m_mountsRead.isValid() || m_mountsRead.hasExpired(1000))
    {
        m_mounts = readMounts(m_system.mountTable());
        m_mountsRead.start();
    }
    // The nearest mount point above the path is the one it lies on.
    const QString whole = QDir::cleanPath(path);
    QString folder = whole;
    while (true)
    {
        const auto mount = m_mounts.constFind(folder);
        if (mount != m_mounts.cend())
        {
            if (!mount->network)
                return {};
            if (!mount->holdsShares || whole == folder)
                return {folder, folder, *mount};
            // With a slash at its end the question starts an automount.
            const qsizetype name = folder.size() + 1;
            const qsizetype end = whole.indexOf(QLatin1Char('/'), name);
            return {folder, whole.left(end < 0 ? whole.size() : end) + QLatin1Char('/'), *mount};
        }
        const qsizetype slash = folder.lastIndexOf(QLatin1Char('/'));
        if (slash < 0 || folder.size() == 1)
            return {};
        folder = folder.left(std::max<qsizetype>(slash, 1));
    }
}

NetworkDrives::Entry NetworkDrives::entry(const QString &path)
{
    const Share share = networkShareOf(path);
    if (share.mountPoint.isEmpty())
        return Entry::Answers;
    if (share.mount.automount)
    {
        // What was mounted there and taken off again says nothing about it.
        const Drive known = m_drives.value(share.folder);
        return known.away && known.mountNumber == share.mount.number ? Entry::Away : Entry::Unmounted;
    }
    return answers(path) ? Entry::Answers : Entry::Away;
}

void NetworkDrives::askInside(const QString &folder)
{
    // As it reads the table.
    static_cast<void>(networkShareOf(folder));
    const QString inside = folder.endsWith(QLatin1Char('/')) ? folder : folder + QLatin1Char('/');
    QStringList points;
    for (auto mount = m_mounts.cbegin(); mount != m_mounts.cend(); ++mount)
    {
        const QString &point = mount.key();
        // A folder's hidden entries are not shown.
        if (mount->network && !mount->automount && point.size() > inside.size() && point.startsWith(inside)
            && point.at(inside.size()) != QLatin1Char('.') && point.indexOf(QLatin1Char('/'), inside.size()) < 0)
        {
            ask({point, point, *mount});
            points.append(point);
        }
    }
    // Where the folder is one mount with many servers' shares in it, the
    // shares, by their names alone: all else about one waits for its server.
    const Share whole = networkShareOf(folder);
    if (whole.mount.holdsShares && !whole.mount.automount && whole.folder == whole.mountPoint)
    {
        std::error_code error;
        std::filesystem::directory_iterator entry(QFile::encodeName(inside).toStdString(), error);
        for (; !error && entry != std::filesystem::directory_iterator{}; entry.increment(error))
        {
            const QString name = QFile::decodeName(entry->path().filename().c_str());
            if (name.startsWith(QLatin1Char('.')))
                continue;
            ask(networkShareOf(inside + name));
            points.append(inside + name);
        }
    }
    // An answer nobody waited for would count as new whenever it is wanted.
    for (const QString &point : std::as_const(points))
        static_cast<void>(answers(point));
}

void NetworkDrives::ask(const Share &share)
{
    const auto known = m_drives.find(share.folder);
    bool wasAway = false;
    if (known != m_drives.end())
    {
        if (known->mountNumber == share.mount.number
            && (!known->settled || known->away || !known->known.hasExpired(m_system.keptMs)))
            return;
        // Mounted anew, or asked long ago. The old question may wait for the
        // old mount without end.
        wasAway = known->away;
        {
            const std::lock_guard<std::mutex> lock(known->question->mutex);
            known->question->asker = nullptr;
        }
        m_drives.erase(known);
    }

    Drive drive;
    drive.question = std::make_shared<Question>();
    drive.question->asker = this;
    drive.mountNumber = share.mount.number;
    drive.wasAway = wasAway;
    drive.asked.start();
    std::thread([question = drive.question, system = m_system, share]
    {
        // The program behind GNOME's folder has replied when it knows of no
        // such share; an automounter says the same when a mount failed.
        const bool missingAnswers = share.mount.holdsShares && !share.mount.automount;
        for (int pauseMs = system.retryMs; true; pauseMs = std::min(pauseMs * 2, system.longestRetryMs))
        {
            QElapsedTimer asked;
            asked.start();
            bool usable = system.responds(share.folder, missingAnswers);
            if (usable && asked.hasExpired(system.patienceMs))
            {
                // Late: a drive that only had to wake up is quick now. One
                // that is slow each time stays away, as the panels would wait
                // that long for every file on it.
                asked.restart();
                usable = system.responds(share.folder, missingAnswers) && !asked.hasExpired(system.patienceMs / 2);
            }
            // Taken off meanwhile, there is nothing left to wait for.
            const bool over = usable || !readMounts(system.mountTable()).value(share.mountPoint).network;
            {
                const std::lock_guard<std::mutex> lock(question->mutex);
                question->answer = usable;
                question->over = over;
                question->news.notify_all();
                NetworkDrives *asker = question->asker;
                if (over && asker && question->givenUp)
                    QMetaObject::invokeMethod(asker, [asker, folder = share.folder, usable] { asker->cameBack(folder, usable); },
                                              Qt::QueuedConnection);
                if (over || !asker)
                    return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(pauseMs));
        }
    }).detach();
    m_drives.insert(share.folder, drive);
}

bool NetworkDrives::answers(const QString &path)
{
    const Share share = networkShareOf(path);
    if (share.mountPoint.isEmpty())
        return true;
    ask(share);
    const auto drive = m_drives.find(share.folder);
    if (drive->settled)
        return !drive->away;

    bool takenOff = false;
    {
        Question &question = *drive->question;
        std::unique_lock<std::mutex> lock(question.mutex);
        const qint64 left = std::max<qint64>(0, m_system.patienceMs - drive->asked.elapsed());
        question.news.wait_for(lock, std::chrono::milliseconds(left),
                               [&question] { return question.answer.has_value(); });
        drive->away = !question.answer.value_or(false);
        takenOff = drive->away && question.over;
        question.givenUp = drive->away && !takenOff;
    }
    drive->settled = true;
    drive->known.start();
    const bool usable = !drive->away;
    // The panels that counted it as away are told, as after its own answer.
    if (drive->wasAway && (usable || takenOff))
        QMetaObject::invokeMethod(this, &NetworkDrives::answeredAgain, Qt::QueuedConnection);
    // The question may have mounted an automount point's drive.
    if (usable && share.mount.automount)
        m_mountsRead.invalidate();
    // Just taken off: nothing to remember.
    if (takenOff)
        m_drives.erase(drive);
    return usable;
}

void NetworkDrives::cameBack(const QString &folder, bool usable)
{
    m_mountsRead.invalidate();
    const auto drive = m_drives.find(folder);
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
