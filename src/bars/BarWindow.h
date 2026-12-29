// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <PlasmaQuick/ContainmentView>

#include <QEvent>
#include <QLoggingCategory>
#include <QPointer>
#include <QQuickWindow>
#include <QTimer>

#include <algorithm>
#include <memory>

class QScreen;

Q_DECLARE_LOGGING_CATEGORY(archdockBars)

namespace LayerShellQt
{
class Window;
}

namespace ArchDock::Bars
{
class AutoHideEdge;
class ScreenEdgeManager;

// One Arch Dock bar on the screen: a window showing the bar's containment, as
// Plasma shows a panel's, but a layer-shell surface of Arch Dock's own above
// windows, placed along its edge by the bar host. It keeps no room for itself
// (other bars may stand beside it on the same edge); the edge's reserved
// strip keeps windows clear of it.
class BarWindow : public PlasmaQuick::ContainmentView
{
    Q_OBJECT
    // Read by the dock in the bar (its widget's host state).
    Q_PROPERTY(bool concealed READ concealed NOTIFY concealedChanged)

public:
    // How far the bar's window reaches past the bar's start and end, in
    // pixels: for edit mode's +, which stands outside the bar, and for its
    // dock's glow, where the pointer passes through.
    struct EndRoom
    {
        int editBefore = 0;
        int editAfter = 0;
        int glowBefore = 0;
        int glowAfter = 0;
        [[nodiscard]] int before() const { return std::max(editBefore, glowBefore); }
        [[nodiscard]] int after() const { return std::max(editAfter, glowAfter); }
    };

    BarWindow(Plasma::Corona *corona, Plasma::Containment *containment, const QUrl &view);
    ~BarWindow() override;

    // How long the bar's widgets want it to be along its edge.
    [[nodiscard]] int wantedLength() const;
    // The same with what a widget that fills its free room (a list of tasks)
    // would like: how long a bar set to the length of what it holds is.
    [[nodiscard]] int fittingLength() const;
    // How deep it asks to be for its widgets to stand inside its look (0: as
    // deep as it was set).
    [[nodiscard]] int wantedThickness() const;
    // How many times as wide as usual the viewer has its look made: it may be
    // so much deeper.
    [[nodiscard]] double widerBy() const;
    // How far past the bar's inner side what it shows reaches (its dock's
    // stands and holograms): its window is that much deeper, so that they
    // are not cut at the window's edge, take their own clicks and hide with
    // the bar. The dock is never drawn in a second window over the bar,
    // which took the clicks meant for the bar's widgets.
    [[nodiscard]] int wantedReach() const;
    // How far its dock's glow reaches past the bar's outer side, toward the
    // screen's edge: a bar standing off that edge has its window cover so
    // much of the gap, so that the glow is not cut there.
    [[nodiscard]] int wantedEdgeReach() const;
    // Whether the pointer thrown against the screen's edge is meant for the
    // bar standing off it: one that rests collapsed opens at a touch.
    [[nodiscard]] bool wantsEdgePointer() const;
    // How far its dock's glow reaches past the bar's ends.
    [[nodiscard]] int wantedEndReach() const;
    // Whether its widgets run from its end back to its start.
    [[nodiscard]] bool runsBack() const;
    // The bar on the screen: its window without the room past its inner side
    // and its ends and the gap its window covers at the screen's edge.
    [[nodiscard]] QRect barGeometry() const;
    // Stands the bar on this screen against `edge`, `start` pixels along it
    // from the edge's start (its left, or its top on a side edge), `length`
    // long, `thickness` deep and `margin` pixels off the edge. Shown unless
    // it has no length. Its window reaches as far past its ends as `ends`
    // says and the wanted reach past its inner side. Of the margin, `edgeGap`
    // pixels next to the bar are covered by its window. A bar that hides at
    // times, with nothing between it and the screen's edge, covers its whole
    // floating gap and takes the pointer there (`gapTakesPointer`): KWin
    // shows such a bar when the pointer hits the screen's edge, which then
    // lies in the bar's window, so the bar knows when the pointer came and
    // went. So does a bar that opens at a touch (`wantsEdgePointer`). A gap
    // covered for the dock's glow alone lets the pointer through.
    void place(QScreen *screen, const QString &edge, int start, int length, int thickness, int margin,
               const EndRoom &ends, int edgeGap, bool gapTakesPointer);

    // How long the bar may be before the free room between what stands on it
    // gives way, and how long it can be on its edge at all, before its icons are
    // drawn smaller (the bar's own view does both).
    void setMostLong(int length, int room);
    // Whether the bar hides at times (it auto-hides or keeps out of windows'
    // way): it then has KWin's auto-hide edge along its screen edge, by which
    // KWin shows it again when the pointer hits that edge, as it shows
    // Plasma's own panels.
    void setHides(bool hides, ScreenEdgeManager *edges);
    // Whether the bar should be hidden now. It shows at once and hides a
    // moment later, so that the pointer passing between the bar and its
    // popups does not make it blink.
    void setConcealWanted(bool conceal);
    // Something the bar opened is open: a widget's popup, the tray's, a menu
    // or a tooltip. The bar's content is told: it does not fold up under it.
    void setPopupOpen(bool open);
    // Hidden now: the dock in it rests its motion, nothing of it being seen.
    [[nodiscard]] bool concealed() const { return m_concealed; }
    // The pointer is on the bar, or something dragged over it, or a finger.
    [[nodiscard]] bool pointerInside() const { return m_mouseInside || m_dragInside || m_touched; }

    // Whether this Qt has the window part through which a bar asks KWin's
    // screen edge to hide it. It is one of Qt's private interfaces, which a
    // Qt update can take away; without it a bar that hides stays shown.
    [[nodiscard]] static bool waylandWindowPartAvailable();

Q_SIGNALS:
    void wantedLengthChanged();
    void fittingLengthChanged();
    void wantedThicknessChanged();
    void wantedReachChanged();
    void wantedEdgeReachChanged();
    void wantsEdgePointerChanged();
    void wantedEndReachChanged();
    void runsBackChanged();
    void pointerInsideChanged();
    void concealedChanged();

protected:
    bool event(QEvent *event) override;

private:
    void attachEdge();
    void setConcealed(bool concealed);
    void followPointer(QEvent::Type type);

    LayerShellQt::Window *m_layer = nullptr;
    QPointer<QScreen> m_screen;
    QString m_edge;
    // The room the window reaches past the bar's inner side, the gap it
    // covers between the screen's edge and the bar, and its room past the
    // bar's start and end.
    int m_reach = 0;
    int m_gap = 0;
    int m_before = 0;
    int m_after = 0;
    QPointer<ScreenEdgeManager> m_edges;
    std::unique_ptr<AutoHideEdge> m_autoHide;
    QTimer m_concealTimer;
    // The surface has its layer-shell role: only then may it get an edge.
    bool m_roleReady = false;
    bool m_hides = false;
    bool m_concealed = false;
    // Kept apart: a drag takes the pointer from the bar before it gives it
    // back, and a finger lifted leaves a mouse where it rests.
    bool m_mouseInside = false;
    bool m_dragInside = false;
    bool m_touched = false;
};

// The room a screen edge's bars take: a see-through strip along the whole
// edge, under windows, taking no input, whose only work is to reserve the
// depth of the edge's deepest bar so that maximised windows stop above it.
// One window per edge because the compositor keeps no room for a window
// anchored to a corner, as a bar standing beside another must be.
class ReservedStrip : public QQuickWindow
{
    Q_OBJECT

public:
    ReservedStrip(QScreen *screen, const QString &edge);

    void setDepth(int depth);
    [[nodiscard]] QScreen *placedScreen() const { return m_screen; }

private:
    LayerShellQt::Window *m_layer = nullptr;
    QPointer<QScreen> m_screen;
    int m_depth = -1;
};
}
