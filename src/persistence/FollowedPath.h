#pragma once

#include <QDir>
#include <QFileInfo>
#include <QString>

namespace ArchDock
{
// Where a file or folder of the viewer's really lies: links in the part of its
// path that exists are followed, for a home folder on another drive is often
// reached through one. What does not exist yet keeps the rest of its path as
// it is given, and so does a link that leads nowhere: writing there is refused
// as through any other link.
inline QString followedPath(const QString &path)
{
    if (path.isEmpty())
        return path;
    const QString whole = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    QString there = whole;
    for (;;)
    {
        const QFileInfo info(there);
        if (info.isSymLink() && !info.exists())
            return whole;
        if (info.exists())
        {
            const QString real = info.canonicalFilePath();
            return real.isEmpty() ? whole : QDir::cleanPath(real + whole.mid(there.endsWith(QLatin1Char('/')) ? there.size() - 1
                                                                                                                 : there.size()));
        }
        const QString parent = info.absolutePath();
        if (parent == there)
            return whole;
        there = parent;
    }
}
}
