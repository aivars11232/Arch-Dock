#pragma once

#include <QRect>
#include <QString>

// One application window as the KWin watcher reports it: identity, title,
// geometry and state.
class WindowItem
{
public:
    QString internalId;
    QString desktopFileName;
    QString iconName;
    QString resourceClass;
    QString resourceName;
    QString caption;
    QRect frameGeometry;

    // The name of the screen it is on, as KWin and Qt know it, and that
    // screen's number when the window was reported. Numbers change as screens
    // come and go, the name does not (WindowWatcher::screenIndexOfOutput).
    QString outputName;
    int screenIndex = -1;
    bool active = false;
    bool minimized = false;
    bool maximized = false;
    bool fullScreen = false;
    // On the virtual desktop and activity in use (a window elsewhere covers
    // nothing on the screen).
    bool onCurrentDesktop = true;
    // Kept out of sight by KWin: it covers nothing. (Show Desktop, which
    // KWin's scripts do not see, is heard from KWin itself: PanelWindow.)
    bool hidden = false;
    // How solid KWin draws it, 1 for not see-through at all.
    double opacity = 1.0;
    // Kept off the taskbar by KWin (KRunner, other overlays, tool windows):
    // no application's window on the dock.
    bool skipTaskbar = false;
    bool canActivate = false;
    bool canMinimize = false;
    bool canClose = false;
};
