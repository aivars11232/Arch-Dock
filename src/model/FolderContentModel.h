#pragma once

#include <QString>
#include <QUrl>
#include <QVariantMap>

namespace ArchDock
{
// The order a folder's contents are shown in: by "name", "type" (the name's
// ending), "date" or "size".
struct FolderOrder
{
    QString sort = QStringLiteral("name");
    bool descending = false;
    bool foldersFirst = true;
};

// Value snapshots serve both native application entries and free URL entries.
// No recursive traversal, launch policy, or second panel-content store lives here.
class FolderContentModel final
{
public:
    static constexpr int EntryLimit = 48;

    // The folder's first children in `order`, EntryLimit of them at most;
    // `truncated` says there are more.
    static QVariantMap snapshot(const QUrl &folderUrl, const FolderOrder &order = {});
    static QUrl resolveChild(const QUrl &folderUrl, const QString &childId,
                             QString *errorCode = nullptr);
};
}
