// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "BarRecord.h"

#include <Plasma/Corona>

#include <QHash>
#include <QPointer>
#include <QRect>
#include <QSet>
#include <QTimer>
#include <QUrl>

namespace Plasma
{
class Applet;
class Containment;
}

namespace ArchDock::Bars
{
// The Plasma side of Arch Dock's bars: a corona of the bar host's own, as
// Plasma's plasmoidviewer (plasma-sdk) has one, whose containments are the
// bars (org.archdock.bar), each holding Arch Dock's dock widget and the
// Plasma widgets its record lists, in the record's order. Its layout lives in the bar host's own file, never in the user's
// Plasma layout.
class BarCorona : public Plasma::Corona
{
    Q_OBJECT

public:
    static constexpr const char *ContainmentPlugin = "org.archdock.bar";
    static constexpr const char *DockPlugin = "org.archdock.dock";

    explicit BarCorona(QObject *parent = nullptr);

    uint numScreens() const override;
    QRect screenGeometry(uint id) const override;

    // The containment of this bar, made the first time it is asked for. Its
    // edge, its dock (whether there is one, and what it shows) and its
    // widgets follow the record each time. Nothing when the bar's containment
    // plugin is missing.
    Plasma::Containment *barContainment(const BarRecord &record);
    // Every bar this corona holds, and which bar a containment is.
    QList<Plasma::Containment *> barContainments() const;
    static QString barId(const Plasma::Containment *containment);
    // Keeps the settings and keyboard shortcuts of the widgets of a bar about
    // to be removed, and their places along it, for a bar that comes back:
    // with a profile under its own id, or as a removed panel brought back,
    // which has a new id and is known by its widgets' keys. They are let go
    // once the bar is back under its own id. What is kept of a widget taken
    // out of a bar that stays, or that comes back without it, waits for that
    // widget's key to be listed on that bar again.
    void keepForLater(const Plasma::Containment *containment);
    // Takes a bar off the screen, with what it holds. What is to come back
    // is kept first (keepForLater).
    void removeBar(Plasma::Containment *containment);
    // A Plasma widget dropped on a bar (from Plasma's widget explorer) at a
    // place along it, counted in the bar's widgets before the drop.
    Q_INVOKABLE void dropWidget(QObject *containment, const QString &plugin, int index);
    // A bar's widget dragged to another place along it, already drawn there;
    // the bar's Arrangement, AppletGaps and HeadsAway settings from before the
    // drag are kept until Arch Dock has answered.
    Q_INVOKABLE void moveWidget(QObject *containment, QObject *applet, int index, const QString &placesBefore,
                                const QString &gapsBefore, const QString &awayBefore);
    // A move in a bar's record asked for from the bar itself, which already
    // shows it: the bar's arrangement stays as it is once the record follows.
    void expectMove(const QString &barId, const QString &key, int index);
    // Arch Dock refused a move made by dragging on the bar: the bar stands
    // as before the drag again, unless it was arranged anew since.
    void takeBackMove(const QString &bar, const QString &key, int index);
    // The key a widget brought back by Plasma's Undo now has in its bar's
    // record, empty when it could not be added there. Whether it stays.
    bool keepRestoredWidget(const QString &barId, Plasma::Applet *applet, const QString &key);
    // A bar's widget taken out with its remove button in edit mode.
    Q_INVOKABLE void removeWidget(QObject *containment, QObject *applet);
    // The icons the viewer chose for the buttons of a bar's power widget, or
    // for its user switcher, by the button's name there. They are kept with the
    // widget's own settings, and go where those go. A picture whose file is
    // gone is left out.
    Q_INVOKABLE QVariantMap ownIcons(QObject *applet) const;
    // No icon lets go of the one chosen.
    Q_INVOKABLE void setOwnIcon(QObject *applet, const QString &button, const QString &icon);
    // The colours the viewer gave the buttons drawn on the panel for one of
    // its widgets, by the button's name: { button, symbol } each, "#rrggbb",
    // or empty where that is as the look has it. Kept with the icons above.
    Q_INVOKABLE QVariantMap buttonColours(QObject *applet) const;
    // Two empty ones let go of what was chosen.
    Q_INVOKABLE void setButtonColours(QObject *applet, const QString &key, const QString &button, const QString &symbol);
    // Plasma's own widget explorer page, which a bar's widget window holds.
    Q_INVOKABLE QUrl widgetExplorerUrl() const;
    // Puts a bar's widget window, before it is shown, on the screen the bar's
    // own window stands on: Qt would show it on the primary one.
    Q_INVOKABLE void putOnBarScreen(QObject *widgetWindow, QObject *barWindow);
    // Where this bar's widget window shows on the screen; empty once it
    // closed.
    Q_INVOKABLE void setWidgetWindow(QObject *containment, const QRect &area);
    // Whether the widget window that shows now is that bar's.
    [[nodiscard]] bool widgetWindowIsFor(const QString &barId) const;

Q_SIGNALS:
    // A widget was removed from a bar through its own menu, not because the
    // bar's record no longer lists it.
    void widgetRemovedByUser(const QString &barId, const QString &key);
    // A widget the user removed is back (Plasma's Undo), for Arch Dock to add
    // to the bar's record again; keepRestoredWidget answers. The key is the
    // one it had.
    void widgetRestoredByUser(const QString &barId, const QString &key, Plasma::Applet *applet);
    // A widget dropped on a bar, for Arch Dock to add to the bar's record.
    void widgetDropped(const QString &barId, const QString &plugin, int index);
    // A widget made again has what it was set to before, its icons and
    // colours of the buttons too: read them again.
    void widgetSettingsReturned(QObject *applet);
    // A bar's widget moved along it, for Arch Dock to move in the record.
    void widgetMoved(const QString &barId, const QString &key, int index);
    // A bar's widget to take out of the record.
    void widgetRemoveRequested(const QString &barId, const QString &key);
    // A bar's edit mode entered from its menu: Panel Studio opens for it.
    void studioRequested(const QString &barId);
    // A bar's widget window showed or closed: the bars keep clear of it.
    void widgetWindowChanged(const QRect &area);

private:
    // `keptAs` is the id under which what this bar held was kept, for a bar
    // just made; empty for any other.
    void followRecord(Plasma::Containment *containment, const BarRecord &record, const QString &keptAs);
    void followWidgets(Plasma::Containment *containment, Plasma::Applet *dock, const BarRecord &record,
                       const QString &keptAs);
    void rememberWidget(Plasma::Applet *applet, const QString &key);
    void trimMenus(Plasma::Applet *applet);
    void watchWidgets(Plasma::Containment *containment);

    // Widgets this corona is removing itself, which are no user's removal.
    QSet<Plasma::Applet *> m_removing;
    // Widgets brought back by Plasma's Undo that the bar's record does not
    // list yet: they stay until Arch Dock has answered.
    QSet<Plasma::Applet *> m_returning;
    QSet<Plasma::Containment *> m_watched;
    QSet<Plasma::Applet *> m_trimmed;
    // The key each bar widget was made with: a widget's own settings go with
    // it when it is removed.
    QHash<Plasma::Applet *, QString> m_widgetKeys;
    // The moves asked for from each bar itself, one after the other, until its
    // record has followed: the widget's key and its place, and for one dragged
    // there how the bar stood before the drag and after it.
    struct OwnMove
    {
        QString key;
        int index = 0;
        BarArrangement before = {};
        BarArrangement dragged = {};
        QString awayBefore = {};
    };
    QHash<QString, QList<OwnMove>> m_ownMoves;
    // A widget this corona is adding to a bar from its record.
    bool m_creating = false;
    // Where a bar's widget window shows, empty while none does, and the
    // containment of that bar.
    QRect m_widgetWindow;
    QPointer<QObject> m_widgetWindowBar;
    // A bar's edit mode, entered or left from its menu a moment later.
    QPointer<Plasma::Containment> m_toggling;
    QTimer m_toggle;
    // What the widget watching above is connected through. Plasma deletes
    // the bars and their widgets as the corona closes, after this corona's
    // own parts are gone; being last, this goes first and takes the watching
    // with it, so closing removes nothing from any bar's record.
    QObject m_widgetWatch;
};
}
