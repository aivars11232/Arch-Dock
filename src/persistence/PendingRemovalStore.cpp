#include "persistence/PendingRemovalStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

namespace ArchDock
{
namespace
{
void fail(QString *error, const QString &message)
{
    if (error) *error = message;
}
}

QString PendingRemovalStore::defaultPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("pending-removals.json"));
}

PendingRemovalStore::PendingRemovalStore(QString path)
    : m_path(QFileInfo(path).absoluteFilePath())
{
}

bool PendingRemovalStore::isEmpty() const
{
    return !QFileInfo::exists(m_path);
}

QList<PendingRemovalStore::Removal> PendingRemovalStore::removals(const QString &plasma, QString *error) const
{
    QList<Removal> result;
    const QFileInfo info(m_path);
    if (plasma.isEmpty() || !info.exists()) return result;
    // A regular file of reasonable size only: never follow a link elsewhere.
    if (info.isSymLink() || !info.isFile() || info.size() > MaximumBytes)
    {
        fail(error, QStringLiteral("pending-removals-file-unsafe"));
        return result;
    }
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly))
    {
        fail(error, QStringLiteral("pending-removals-file-unreadable"));
        return result;
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
    {
        fail(error, QStringLiteral("pending-removals-file-invalid"));
        return result;
    }
    if (document.object().value(QStringLiteral("plasma")).toString() != plasma) return result;
    const QJsonArray written = document.object().value(QStringLiteral("removals")).toArray();
    for (const QJsonValue &value : written)
    {
        const QJsonObject object = value.toObject();
        const Removal removal{object.value(QStringLiteral("panel")).toString(),
                              object.value(QStringLiteral("widget")).toInt(-1),
                              object.value(QStringLiteral("token")).toString()};
        if (removal.panelId.isEmpty() || removal.ownerToken.isEmpty()) continue;
        result.append(removal);
        if (result.size() >= MaximumRemovals) break;
    }
    return result;
}

bool PendingRemovalStore::save(const QString &plasma, const QList<Removal> &removals, QString *error) const
{
    const QFileInfo info(m_path);
    if (plasma.isEmpty() || removals.isEmpty())
    {
        if ((!info.exists() && !info.isSymLink()) || QFile::remove(m_path)) return true;
        fail(error, QStringLiteral("pending-removals-file-unwritable"));
        return false;
    }
    QJsonArray written;
    for (const Removal &removal : removals)
    {
        if (written.size() >= MaximumRemovals) break;
        written.append(QJsonObject{{QStringLiteral("panel"), removal.panelId},
                                   {QStringLiteral("widget"), removal.appletId},
                                   {QStringLiteral("token"), removal.ownerToken}});
    }
    if (!QDir().mkpath(info.absolutePath()))
    {
        fail(error, QStringLiteral("pending-removals-folder-unwritable"));
        return false;
    }
    // The file is written in place of a link, never through it.
    if (info.isSymLink() && !QFile::remove(m_path))
    {
        fail(error, QStringLiteral("pending-removals-file-unsafe"));
        return false;
    }
    QSaveFile file(m_path);
    const QJsonObject document{{QStringLiteral("plasma"), plasma}, {QStringLiteral("removals"), written}};
    if (!file.open(QIODevice::WriteOnly) ||
        file.write(QJsonDocument(document).toJson(QJsonDocument::Indented)) < 0 || !file.commit())
    {
        fail(error, QStringLiteral("pending-removals-file-unwritable"));
        return false;
    }
    return true;
}
}
