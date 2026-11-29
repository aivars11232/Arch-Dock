#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace ArchDock
{
// The highest number Arch Dock has given out for a free panel ("free-N") and
// for an edge panel or bar ("panel-N"), so that a number is never given out
// again: a widget that a removed panel left in Plasma then never shows a
// newer panel. The numbers live in a file of their own, outside the settings
// file and its backups, so restoring a backup cannot lower them; every
// number still written in Arch Dock's saved files counts as well.
class PanelNumberStore final
{
public:
    enum class Kind
    {
        Free,
        Panel
    };

    static constexpr qint64 Highest = 999999999;
    static constexpr qint64 MaximumFileBytes = 8 * 1024 * 1024;
    static constexpr int MaximumFilesSearched = 4096;

    static QString defaultFolder();
    explicit PanelNumberStore(QString folder = defaultFolder());

    // The number in an id of this kind ("free-12" gives 12), or 0 for any
    // other id: a built-in, a trial's or an imported panel's, or a malformed one.
    [[nodiscard]] static qint64 numberOf(const QString &id, Kind kind);
    // The highest number of this kind written anywhere in a text.
    [[nodiscard]] static qint64 highestIn(const QByteArray &text, Kind kind);

    // The highest number saved, or 0 when there is none or it cannot be read
    // (then `problem` says why).
    [[nodiscard]] qint64 saved(Kind kind, QString *problem = nullptr) const;
    // The highest number still written in Arch Dock's saved files: the data
    // folder's own files, the saved profiles, the settings and profiles kept
    // in configuration backups, and the panels' theme folders. Files that
    // were not read (links, too big, unreadable) are named in `skipped`.
    [[nodiscard]] qint64 found(Kind kind, QStringList *skipped = nullptr) const;
    // Raises the saved number of this kind to `number`; it never lowers it.
    [[nodiscard]] bool raise(Kind kind, qint64 number, QString *error = nullptr) const;

    [[nodiscard]] QString path() const;

private:
    QString m_folder;
};
}
