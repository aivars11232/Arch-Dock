#pragma once

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QString>
#include <QUrl>
#include <QVariant>

namespace ArchDock
{
// Arch Dock's own copies of artwork are recorded by their whole path. In a home
// folder that stands elsewhere than it did (another computer, another user
// name) they lie at the same place in the data folder of now: a saved record,
// its lists and maps read through, is put right where the file it names is
// gone and that one is there. True when anything was.
inline bool followMovedData(QVariant &value)
{
    if (value.metaType().id() == QMetaType::QVariantMap)
    {
        QVariantMap map = value.toMap();
        bool moved = false;
        for (auto entry = map.begin(); entry != map.end(); ++entry)
            moved = followMovedData(entry.value()) || moved;
        if (moved) value = map;
        return moved;
    }
    if (value.metaType().id() == QMetaType::QVariantList)
    {
        QVariantList list = value.toList();
        bool moved = false;
        for (QVariant &entry : list)
            moved = followMovedData(entry) || moved;
        if (moved) value = list;
        return moved;
    }
    if (value.metaType().id() != QMetaType::QString) return false;
    const QString text = value.toString();
    const bool url = text.startsWith(QStringLiteral("file:"));
    if (!url && !text.startsWith(QLatin1Char('/'))) return false;
    const QString path = url ? QUrl(text).toLocalFile() : text;
    const QDir data(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    const QString folder = QLatin1Char('/')
        + QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)).relativeFilePath(data.path())
        + QLatin1Char('/');
    const qsizetype at = path.indexOf(folder);
    if (at < 0 || path.startsWith(data.path() + QLatin1Char('/')) || QFileInfo::exists(path)) return false;
    const QString now = data.filePath(path.mid(at + folder.size()));
    if (!QFileInfo::exists(now)) return false;
    value = url ? QUrl::fromLocalFile(now).toString() : now;
    return true;
}

inline bool followMovedData(QVariantMap &record)
{
    QVariant value = record;
    if (!followMovedData(value)) return false;
    record = value.toMap();
    return true;
}
}
