#pragma once

#include <QList>
#include <QString>

namespace ArchDock
{
// The panels their owner removed in Plasma whose removal Arch Dock still
// waits to see confirmed (PanelWindow::checkRequestedRemovals), written down
// so that Arch Dock stopping and starting meanwhile does not take such a
// panel for one Plasma lost and put it back. They are the word of the Plasma
// that was running: another Plasma, or the same one started again, has none.
class PendingRemovalStore final
{
public:
    struct Removal
    {
        QString panelId;
        // The widget that reported, or -1 from an older widget.
        int appletId = -1;
        // The panel's ownership token when the report came.
        QString ownerToken;

        bool operator==(const Removal &other) const = default;
    };

    static constexpr int MaximumRemovals = 64;
    static constexpr qint64 MaximumBytes = 64 * 1024;

    static QString defaultPath();
    explicit PendingRemovalStore(QString path = defaultPath());

    // The removals reported while `plasma` ran (what names one run of
    // plasmashell; empty for one that is not known, which has none).
    [[nodiscard]] QList<Removal> removals(const QString &plasma, QString *error = nullptr) const;
    // Whether any are written down at all, whichever Plasma they are from.
    [[nodiscard]] bool isEmpty() const;
    // Writes these down in place of what was there; with none, or for a
    // Plasma not known, the file goes.
    [[nodiscard]] bool save(const QString &plasma, const QList<Removal> &removals,
                            QString *error = nullptr) const;

private:
    QString m_path;
};
}
