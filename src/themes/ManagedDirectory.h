#pragma once

#include <QDir>
#include <QFileInfo>
#include <QString>

// How imported artwork gets into its managed folder, which is named after the
// content: built beside it and put in its place whole.
namespace ArchDock
{

// Whether what stands at `path` may be replaced by a fresh copy: a real folder.
// A link leads out of the managed root and is left alone.
inline bool isReplaceableDirectory(const QString &path)
{
    const QFileInfo info(path);
    return info.isDir() && !info.isSymLink();
}

// Moves the finished folder `staged` to `path`. With `replaceDamaged` the
// folder that stands there is moved aside first, put back when the new one
// cannot take its place, and deleted once it has.
inline bool publishDirectory(const QString &staged, const QString &path, bool replaceDamaged)
{
    if (!replaceDamaged)
        return QDir().rename(staged, path);
    const QString aside = staged + QStringLiteral(".replaced");
    if (!isReplaceableDirectory(path) || !QDir().rename(path, aside))
        return false;
    if (!QDir().rename(staged, path))
    {
        QDir().rename(aside, path);
        return false;
    }
    QDir(aside).removeRecursively();
    return true;
}

}
