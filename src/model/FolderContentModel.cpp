// FolderContentModel: one page of a folder's immediate children, and the
// checks that a selected child is still that folder's and safe to open.
#include "FolderContentModel.h"

#include "NetworkDrives.h"

#include <KFileItem>
#include <KIO/OpenUrlJob>
#include <QDateTime>
#include <QDirListing>
#include <QFileInfo>
#include <QList>
#include <QMimeDatabase>
#include <QMimeType>

#include <algorithm>

namespace ArchDock
{
namespace
{
const QLatin1String childPrefix("folder-child:");

QString childAddress(const QString &path)
{
    return QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded);
}

// The file `name` in the folder `root`. (QDir takes a name that begins with
// a colon for a path of its own.)
QFileInfo fileIn(const QString &root, const QString &name)
{
    return QFileInfo(root.endsWith(QLatin1Char('/')) ? root + name : root + QLatin1Char('/') + name);
}

// The folder's own path, or, where it cannot be read, why not.
struct ReadableFolder
{
    QString root;
    QString status;
    QString errorCode;
};

ReadableFolder readableFolder(const QUrl &folderUrl)
{
    if (!folderUrl.isValid() || !folderUrl.isLocalFile() || !folderUrl.host().isEmpty()
        || folderUrl.hasQuery() || folderUrl.hasFragment()
        || folderUrl.toLocalFile().contains(QChar::Null))
    {
        return {{}, QStringLiteral("error"), QStringLiteral("invalid-folder-url")};
    }
    if (!NetworkDrives::instance().answers(folderUrl.toLocalFile()))
        return {{}, QStringLiteral("unavailable"), QStringLiteral("folder-unreadable")};
    const QFileInfo folder(folderUrl.toLocalFile());
    if (!folder.exists())
        return {{}, QStringLiteral("unavailable"), QStringLiteral("folder-missing")};
    if (!folder.isDir())
        return {{}, QStringLiteral("unavailable"), QStringLiteral("not-a-folder")};
    if (!folder.isReadable() || !folder.isExecutable())
        return {{}, QStringLiteral("unavailable"), QStringLiteral("folder-unreadable")};
    return {folder.canonicalFilePath(), {}, {}};
}

// A program or a script. The executable bit alone does not make one: on NTFS
// and exFAT drives every file carries it.
bool isProgram(const QFileInfo &file, const QMimeDatabase &mimeDatabase)
{
    if (file.suffix().compare(QStringLiteral("desktop"), Qt::CaseInsensitive) == 0
        || file.suffix().compare(QStringLiteral("exe"), Qt::CaseInsensitive) == 0)
    {
        return true;
    }
    if (!file.isExecutable())
        return false;
    // By name, then by content: a program often has no ending. One can also
    // be taken for a shared library, which its file looks like.
    const QMimeType type = mimeDatabase.mimeTypeForFile(file);
    return type.inherits(QStringLiteral("application/x-sharedlib"))
        || KIO::OpenUrlJob::isExecutableFile(QUrl::fromLocalFile(file.absoluteFilePath()), type.name());
}

QVariantMap childEntry(const QFileInfo &file, const QMimeDatabase &mimeDatabase)
{
    const QString path = file.absoluteFilePath();
    const QString url = childAddress(path);
    QVariantMap entry{
        {QStringLiteral("id"), childPrefix + url},
        {QStringLiteral("url"), url},
        {QStringLiteral("name"), file.fileName()},
        {QStringLiteral("displayName"), file.fileName()}};
    // Another drive may be mounted there: reading anything of one that does
    // not answer would hold up the panel as long as the drive does.
    const NetworkDrives::Entry state = NetworkDrives::instance().entry(path);
    if (state != NetworkDrives::Entry::Answers)
    {
        const bool away = state == NetworkDrives::Entry::Away;
        entry.insert({
            {QStringLiteral("isDirectory"), true},
            {QStringLiteral("iconName"), QStringLiteral("folder")},
            {QStringLiteral("selectable"), !away},
            {QStringLiteral("blockedReason"), away ? QStringLiteral("child-unavailable") : QString{}},
            {QStringLiteral("driveAway"), away},
            {QStringLiteral("modified"), qint64(0)},
            {QStringLiteral("size"), qint64(0)}});
        return entry;
    }

    QString blocked;
    if (file.isSymLink())
        blocked = QStringLiteral("symbolic-link");
    else if (!file.exists() || !file.isReadable())
        blocked = QStringLiteral("child-unavailable");
    else if (!file.isDir() && !file.isFile())
        blocked = QStringLiteral("unsupported-file-type");
    else if (file.isFile() && isProgram(file, mimeDatabase))
        blocked = QStringLiteral("executable-entry");

    const bool folder = file.isDir() && !file.isSymLink();
    entry.insert({
        {QStringLiteral("isDirectory"), folder},
        {QStringLiteral("iconName"), folder ? KFileItem(QUrl::fromLocalFile(path)).iconName()
            : mimeDatabase.mimeTypeForFile(file, QMimeDatabase::MatchExtension).iconName()},
        {QStringLiteral("selectable"), blocked.isEmpty()},
        {QStringLiteral("blockedReason"), blocked},
        {QStringLiteral("modified"), file.lastModified().toMSecsSinceEpoch()},
        {QStringLiteral("size"), file.size()}});
    return entry;
}

// What the order needs to know of a child, and no more: a folder can hold
// many thousands.
struct ListedChild
{
    QString name;
    QString foldedName;
    QString suffix;
    qint64 amount = 0;
    bool folder = false;
};

// The first `limit` names of a folder in the order asked for. Hidden names
// are left out, and nothing below the folder is read.
QStringList firstNames(const QString &root, const FolderOrder &order, int limit, bool *more)
{
    const bool byType = order.sort == QLatin1String("type");
    const bool byDate = order.sort == QLatin1String("date");
    const bool bySize = order.sort == QLatin1String("size");
    QList<ListedChild> children;
    for (const auto &entry : QDirListing(root))
    {
        ListedChild child;
        child.name = entry.fileName();
        child.foldedName = child.name.toLower();
        const bool answers = NetworkDrives::instance().entry(entry.filePath()) == NetworkDrives::Entry::Answers;
        child.folder = !answers || (!entry.isSymLink() && entry.isDir());
        if (byType)
        {
            const qsizetype dot = child.foldedName.lastIndexOf(QLatin1Char('.'));
            child.suffix = dot > 0 ? child.foldedName.mid(dot + 1) : QString{};
        }
        else if (byDate && answers)
        {
            child.amount = entry.fileInfo().lastModified().toMSecsSinceEpoch();
        }
        else if (bySize && answers)
        {
            child.amount = entry.size();
        }
        children.append(child);
    }
    const auto before = [&order](const ListedChild &left, const ListedChild &right)
    {
        if (order.foldersFirst && left.folder != right.folder)
            return left.folder;
        int compared = QString::compare(left.suffix, right.suffix);
        if (compared == 0)
            compared = left.amount < right.amount ? -1 : left.amount > right.amount ? 1 : 0;
        if (compared == 0)
            compared = left.foldedName.localeAwareCompare(right.foldedName);
        if (compared == 0)
            return left.name < right.name;
        return order.descending ? compared > 0 : compared < 0;
    };
    *more = children.size() > limit;
    const auto end = children.begin() + std::min<qsizetype>(limit, children.size());
    std::partial_sort(children.begin(), end, children.end(), before);
    QStringList names;
    for (auto child = children.begin(); child != end; ++child)
        names.append(child->name);
    return names;
}
}

QVariantMap FolderContentModel::snapshot(const QUrl &folderUrl, const FolderOrder &order)
{
    const ReadableFolder folder = readableFolder(folderUrl);
    QVariantMap result{
        {QStringLiteral("status"), folder.status},
        {QStringLiteral("errorCode"), folder.errorCode},
        {QStringLiteral("folderUrl"), folderUrl.toString(QUrl::FullyEncoded)},
        {QStringLiteral("entries"), QVariantList{}},
        {QStringLiteral("truncated"), false},
        {QStringLiteral("limit"), EntryLimit}};
    if (!folder.errorCode.isEmpty())
        return result;

    NetworkDrives::instance().askInside(folder.root);
    bool truncated = false;
    const QStringList names = firstNames(folder.root, order, EntryLimit, &truncated);
    const QMimeDatabase mimeDatabase;
    QVariantList entries;
    entries.reserve(names.size());
    for (const QString &name : names)
        entries.append(childEntry(fileIn(folder.root, name), mimeDatabase));

    const ReadableFolder after = readableFolder(folderUrl);
    if (!after.errorCode.isEmpty() || after.root != folder.root)
    {
        result[QStringLiteral("status")] = QStringLiteral("unavailable");
        result[QStringLiteral("errorCode")] = QStringLiteral("folder-changed");
        return result;
    }
    result[QStringLiteral("status")] = entries.isEmpty()
        ? QStringLiteral("empty") : QStringLiteral("ready");
    result[QStringLiteral("entries")] = entries;
    result[QStringLiteral("truncated")] = truncated;
    return result;
}

QUrl FolderContentModel::resolveChild(const QUrl &folderUrl, const QString &childId,
                                    QString *errorCode)
{
    const ReadableFolder folder = readableFolder(folderUrl);
    QString error = folder.errorCode;
    if (error.isEmpty())
    {
        error = QStringLiteral("child-not-listed");
        // The child itself, wherever it stands in the folder's order: one of
        // the names the folder lists, by the address the list gives it.
        const QUrl url = QUrl::fromEncoded(childId.mid(childPrefix.size()).toUtf8());
        const QFileInfo file = fileIn(folder.root, QFileInfo(url.toLocalFile()).fileName());
        const bool asked = childId == childPrefix + childAddress(file.absoluteFilePath())
            && !file.fileName().isEmpty();
        // This mounts the drive of an automount point.
        if (asked && !NetworkDrives::instance().answers(file.absoluteFilePath()))
        {
            error = QStringLiteral("child-unavailable");
        }
        else if (asked && !file.isHidden() && file.exists())
        {
            const QVariantMap entry = childEntry(file, QMimeDatabase{});
            error = entry.value(QStringLiteral("blockedReason")).toString();
            if (error.isEmpty())
            {
                if (errorCode)
                    errorCode->clear();
                return QUrl(entry.value(QStringLiteral("url")).toString());
            }
        }
    }
    if (errorCode)
        *errorCode = error;
    return {};
}
}
