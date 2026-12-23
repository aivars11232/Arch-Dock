#pragma once

#include <QDBusServiceWatcher>
#include <QObject>
#include <QString>
#include <QHash>
#include <QSet>
#include <QTimer>
#include <QVariantMap>
#include <QRectF>

#include "WindowItem.h"

#ifdef ARCHDOCK_TESTING
#include <QJsonObject>
#endif

class QJsonObject;

class WindowModel;

// Receives window events from a KWin script it installs: Wayland gives an
// ordinary client no list of other applications' windows, so a KWin script
// calls these slots over D-Bus as windows appear, change and close. Feeds
// WindowModel, and reports what native panels overlap for visibility.
class WindowWatcher final : public QObject
{
    Q_OBJECT
    // Keep the KWin script's interface independent of the executable name.
    Q_CLASSINFO("D-Bus Interface", "local.WindowWatcher")
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
    explicit WindowWatcher(WindowModel &windowModel,
                           QObject *parent = nullptr);
    [[nodiscard]] bool available() const;
    [[nodiscard]] QVariantMap nativePanelState(const QRectF &bounds) const;
    // Where every Plasma panel window KWin reports stands - Plasma's own
    // panels and those Arch Dock asked Plasma for, not Arch Dock's bars nor
    // other programs' docks - in screen coordinates; hidden ones are left out.
    [[nodiscard]] QList<QRectF> dockWindowBounds() const;
    // The same windows by KWin's id for each, hidden ones too.
    [[nodiscard]] QHash<QString, QRectF> nativePanelFrames() const;
#ifdef ARCHDOCK_TESTING
    // Tests only: KWin reports a Plasma panel window (`bounds` empty: gone).
    void reportNativePanelForTesting(const QString &windowId, const QRectF &bounds, bool hidden = false)
    {
        observeNativePanel(windowId,
                           bounds.isEmpty()
                               ? QJsonObject{}
                               : QJsonObject{{QStringLiteral("dock"), true},
                                             {QStringLiteral("hidden"), hidden},
                                             {QStringLiteral("x"), bounds.x()},
                                             {QStringLiteral("y"), bounds.y()},
                                             {QStringLiteral("width"), bounds.width()},
                                             {QStringLiteral("height"), bounds.height()}});
    }
#endif
    // Windows kept off the task list (Arch Dock's own, Spectacle's) that may
    // still cover a bar.
    [[nodiscard]] QList<WindowItem> untrackedWindows() const { return m_untrackedWindows.values(); }
    // The number of the screen with this output name among the screens now,
    // -1 without one.
    [[nodiscard]] static int screenIndexOfOutput(const QString &outputName);
    // Unloads every KWin watcher instance. The watcher reports each window
    // event to Arch Dock, and a report to a stopped backend activates it.
    static void releaseKWinScripts();

public slots:
    void windowAdded(const QString &internalId,
                     const QString &desktopFileName,
                     const QString &resourceClass,
                     const QString &resourceName,
                     const QString &caption,
                     bool active,
                     bool minimized,
                     const QString &stateJson);

    void windowRemoved(const QString &internalId);

    void windowUpdated(const QString &internalId,
                       const QString &desktopFileName,
                       const QString &resourceClass,
                       const QString &resourceName,
                       const QString &caption,
                       bool active,
                       bool minimized,
                       const QString &stateJson);

    // Plasma's own dock windows shown now (its panels, its widget explorer),
    // in screen coordinates.
    [[nodiscard]] QList<QRect> shownNativePanels() const;

signals:
    void availableChanged();
    void nativePanelsChanged();
    void untrackedWindowsChanged();
    // KWin went, or came back after a restart: the windows the old one
    // reported are forgotten, and the script is loaded into the new one.
    void kwinOwnerChanged(bool present);

private:
    bool loadKWinScript();
    void kwinChanged(const QString &oldOwner, const QString &newOwner);
    void reloadKWinScript();
    void observeNativePanel(const QString &internalId, const QJsonObject &state);

    WindowModel &m_windowModel;
    bool m_available = false;
    QHash<QString, QVariantMap> m_nativePanels;
    QHash<QString, WindowItem> m_untrackedWindows;
    // Open windows left out because they had no name yet.
    QSet<QString> m_namelessWindows;
    QDBusServiceWatcher m_kwinWatcher;
    QTimer m_reloadTimer;
    int m_reloadAttempts = 0;
};
