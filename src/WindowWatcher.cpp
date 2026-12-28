#include "WindowWatcher.h"

#include "WindowModel.h"

#include <KDesktopFile>
#include <KSycoca>

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusError>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>
#include <QStandardPaths>

#include <algorithm>

namespace
{
    // KWin reapplies installed-package enablement on configuration reload and
    // Plasma startup. A backend-owned instance must not use the package id:
    // the package is not user-enabled and KWin would silently unload it.
    const QString PackageScriptName = QStringLiteral("org.archdock.windowwatcher");
    const QString RuntimeScriptName = QStringLiteral("org.archdock.windowwatcher.runtime");

    QString findIconName(const QString &desktopFileName,
                         const QString &resourceClass)
    {
        const QStringList identifiers = {
            desktopFileName.trimmed(),
            resourceClass.trimmed()};

        for (QString identifier : identifiers)
        {
            if (identifier.isEmpty())
            {
                continue;
            }

            QString desktopFilePath;

            if (QDir::isAbsolutePath(identifier) && QFileInfo::exists(identifier))
            {
                desktopFilePath = identifier;
            }
            else
            {
                if (!identifier.endsWith(QStringLiteral(".desktop")))
                {
                    identifier += QStringLiteral(".desktop");
                }

                desktopFilePath = QStandardPaths::locate(
                    QStandardPaths::GenericDataLocation,
                    QStringLiteral("applications/") + identifier);
            }

            if (desktopFilePath.isEmpty())
            {
                continue;
            }

            // KDE's own reader: a generic INI reader splits values at
            // commas and cuts them at semicolons.
            const QString iconName = KDesktopFile(desktopFilePath).readIcon().trimmed();
            if (!iconName.isEmpty())
            {
                return iconName;
            }
        }

        return {};
    }

    // KWin reports a window on every change, a dragged one on every frame.
    // The icon depends only on the window's desktop file name and class, so
    // it is looked up (a file search and parse) once per pair, and again
    // after the installed applications change.
    QHash<QString, QString> &knownIconNames()
    {
        static QHash<QString, QString> iconNames;
        return iconNames;
    }

    QString resolveIconName(const QString &desktopFileName,
                            const QString &resourceClass)
    {
        QHash<QString, QString> &iconNames = knownIconNames();
        const QString key = desktopFileName + QChar(0x1f) + resourceClass;
        const auto cached = iconNames.constFind(key);
        if (cached != iconNames.cend())
        {
            return cached.value();
        }
        if (iconNames.size() >= 512)
        {
            iconNames.clear();
        }
        const QString iconName = findIconName(desktopFileName, resourceClass);
        iconNames.insert(key, iconName);
        return iconName;
    }

    QJsonObject windowState(const QString &stateJson)
    {
        const QJsonDocument document = QJsonDocument::fromJson(stateJson.toUtf8());
        return document.isObject() ? document.object() : QJsonObject{};
    }

    int resolvedScreenIndex(const QJsonObject &state)
    {
        const QList<QScreen *> screens = QGuiApplication::screens();
        if (screens.isEmpty())
        {
            return -1;
        }

        const int namedIndex = WindowWatcher::screenIndexOfOutput(state.value(QStringLiteral("outputName")).toString());
        if (namedIndex >= 0)
        {
            return namedIndex;
        }

        const int fallbackIndex = state.value(QStringLiteral("screen")).toInt(-1);
        return fallbackIndex >= 0 && fallbackIndex < screens.size() ? fallbackIndex : -1;
    }

    // One window as the KWin script reports it.
    WindowItem windowItem(const QString &internalId,
                          const QString &desktopFileName,
                          const QString &resourceClass,
                          const QString &resourceName,
                          const QString &caption,
                          bool active,
                          bool minimized,
                          const QJsonObject &state)
    {
        WindowItem window;
        window.internalId = internalId;
        window.desktopFileName = desktopFileName;
        window.iconName = resolveIconName(desktopFileName, resourceClass);
        window.resourceClass = resourceClass;
        window.resourceName = resourceName;
        window.caption = caption;
        window.frameGeometry = QRect(qRound(state.value(QStringLiteral("x")).toDouble()),
                                     qRound(state.value(QStringLiteral("y")).toDouble()),
                                     qMax(0, qRound(state.value(QStringLiteral("width")).toDouble())),
                                     qMax(0, qRound(state.value(QStringLiteral("height")).toDouble())));
        window.outputName = state.value(QStringLiteral("outputName")).toString().trimmed();
        window.screenIndex = resolvedScreenIndex(state);
        window.active = active;
        window.minimized = minimized;
        window.maximized = state.value(QStringLiteral("maximized")).toBool();
        window.fullScreen = state.value(QStringLiteral("fullScreen")).toBool();
        window.onCurrentDesktop = state.value(QStringLiteral("onCurrentDesktop")).toBool(true);
        window.hidden = state.value(QStringLiteral("hidden")).toBool();
        window.opacity = std::clamp(state.value(QStringLiteral("opacity")).toDouble(1.0), 0.0, 1.0);
        window.skipTaskbar = state.value(QStringLiteral("skipTaskbar")).toBool();
        window.canActivate = state.value(QStringLiteral("canActivate")).toBool();
        window.canMinimize = state.value(QStringLiteral("canMinimize")).toBool();
        window.canClose = state.value(QStringLiteral("canClose")).toBool();
        return window;
    }
}

int WindowWatcher::screenIndexOfOutput(const QString &outputName)
{
    const QString name = outputName.trimmed();
    if (name.isEmpty())
    {
        return -1;
    }
    const QList<QScreen *> screens = QGuiApplication::screens();
    for (int index = 0; index < screens.size(); ++index)
    {
        if (screens.at(index)->name().trimmed() == name)
        {
            return index;
        }
    }
    return -1;
}

WindowWatcher::WindowWatcher(WindowModel &windowModel,
                             QObject *parent)
    : QObject(parent), m_windowModel(windowModel)
{
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, [] { knownIconNames().clear(); });

    auto sessionBus = QDBusConnection::sessionBus();

    const bool objectRegistered = sessionBus.registerObject(
            QStringLiteral("/WindowWatcher"),
            this,
            QDBusConnection::ExportAllSlots);
    if (!objectRegistered)
    {
        qWarning() << "Failed to register WindowWatcher D-Bus object:"
                   << sessionBus.lastError().message();
        return;
    }

    m_available = loadKWinScript();
    if (m_available)
    {
        emit availableChanged();
    }

    // A KWin that restarts (after a crash, Qt's clients reconnect) knows
    // nothing of the script, and the windows the old one reported never
    // close: both are put right when its name changes hands.
    m_kwinWatcher.setConnection(sessionBus);
    m_kwinWatcher.setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
    m_kwinWatcher.addWatchedService(QStringLiteral("org.kde.KWin"));
    connect(&m_kwinWatcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &oldOwner, const QString &newOwner)
            {
                kwinChanged(oldOwner, newOwner);
            });
    m_reloadTimer.setSingleShot(true);
    m_reloadTimer.setInterval(500);
    connect(&m_reloadTimer, &QTimer::timeout, this, &WindowWatcher::reloadKWinScript);
    // KWin's scripting may not be up yet when Arch Dock starts with the
    // session: tried again as after a KWin restart.
    if (!m_available)
    {
        m_reloadTimer.start();
    }
}

void WindowWatcher::kwinChanged(const QString &oldOwner, const QString &newOwner)
{
    if (oldOwner == newOwner)
    {
        return;
    }
    qInfo() << "KWin" << (newOwner.isEmpty() ? "went away" : "is back") << "- its windows are read anew";
    m_windowModel.clearWindows();
    m_namelessWindows.clear();
    if (!m_nativePanels.isEmpty())
    {
        m_nativePanels.clear();
        emit nativePanelsChanged();
    }
    if (!m_untrackedWindows.isEmpty())
    {
        m_untrackedWindows.clear();
        emit untrackedWindowsChanged();
    }
    if (m_available)
    {
        m_available = false;
        emit availableChanged();
    }
    emit kwinOwnerChanged(!newOwner.isEmpty());
    m_reloadAttempts = 0;
    if (newOwner.isEmpty())
    {
        m_reloadTimer.stop();
    }
    else
    {
        m_reloadTimer.start();
    }
}

void WindowWatcher::reloadKWinScript()
{
    // KWin's scripting comes up a moment after its name: tried a few times.
    if (loadKWinScript())
    {
        m_available = true;
        emit availableChanged();
        return;
    }
    if (++m_reloadAttempts < 10)
    {
        m_reloadTimer.start();
    }
}

bool WindowWatcher::available() const
{
    return m_available;
}

void WindowWatcher::releaseKWinScripts()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    const QString kwin = QStringLiteral("org.kde.KWin");
    if (!bus.isConnected() || !bus.interface()->isServiceRegistered(kwin).value())
    {
        return;
    }
    for (const QString &name : {RuntimeScriptName, PackageScriptName})
    {
        QDBusMessage call = QDBusMessage::createMethodCall(
            kwin, QStringLiteral("/Scripting"), QStringLiteral("org.kde.kwin.Scripting"),
            QStringLiteral("unloadScript"));
        call << name;
        // KWin may be ending with the session; never hold a stop for long.
        const QDBusMessage reply = bus.call(call, QDBus::Block, 2000);
        if (reply.type() == QDBusMessage::ErrorMessage)
        {
            qWarning() << "Could not unload the Arch Dock KWin script" << name << ':'
                       << reply.errorMessage();
        }
    }
}

QVariantMap WindowWatcher::nativePanelState(const QRectF &bounds) const
{
    QVariantMap result{{QStringLiteral("available"), false}};
    if (!bounds.isValid()) return result;
    int matches = 0;
    for (auto it = m_nativePanels.cbegin(); it != m_nativePanels.cend(); ++it) {
        const QRectF frame = it->value(QStringLiteral("bounds")).toRectF();
        // Qt's client position can differ by the floating panel's margins.
        // Require matching dimensions and majority overlap, and never choose
        // between overlapping candidates. This read-only observation grants
        // no authority to mutate a containment or compositor window.
        const QRectF overlap = frame.intersected(bounds);
        if (qAbs(frame.width() - bounds.width()) >= 1
            || qAbs(frame.height() - bounds.height()) >= 1
            || overlap.width() * overlap.height() <= bounds.width() * bounds.height() / 2) continue;
        ++matches;
        result.insert(QStringLiteral("windowId"), it.key());
        result.insert(QStringLiteral("hidden"), it->value(QStringLiteral("hidden")));
        result.insert(QStringLiteral("x"), frame.x());
        result.insert(QStringLiteral("y"), frame.y());
    }
    return matches == 1 ? QVariantMap{{QStringLiteral("available"), true},
        {QStringLiteral("windowId"), result.value(QStringLiteral("windowId"))},
        {QStringLiteral("hidden"), result.value(QStringLiteral("hidden"))},
        // Where KWin shows it, which Qt's own position can miss.
        {QStringLiteral("x"), result.value(QStringLiteral("x"))},
        {QStringLiteral("y"), result.value(QStringLiteral("y"))}}
        : QVariantMap{{QStringLiteral("available"), false}};
}

QHash<QString, QRectF> WindowWatcher::nativePanelFrames() const
{
    QHash<QString, QRectF> frames;
    for (auto panel = m_nativePanels.cbegin(); panel != m_nativePanels.cend(); ++panel)
    {
        frames.insert(panel.key(), panel->value(QStringLiteral("bounds")).toRectF());
    }
    return frames;
}

QList<QRectF> WindowWatcher::dockWindowBounds() const
{
    QList<QRectF> bounds;
    for (const QVariantMap &panel : m_nativePanels)
    {
        if (!panel.value(QStringLiteral("hidden")).toBool())
            bounds.append(panel.value(QStringLiteral("bounds")).toRectF());
    }
    return bounds;
}

QList<QRect> WindowWatcher::shownNativePanels() const
{
    QList<QRect> shown;
    for (const QVariantMap &observation : m_nativePanels)
        if (!observation.value(QStringLiteral("hidden")).toBool())
            shown.append(observation.value(QStringLiteral("bounds")).toRectF().toAlignedRect());
    return shown;
}

void WindowWatcher::observeNativePanel(const QString &internalId, const QJsonObject &state)
{
    if (!state.value(QStringLiteral("dock")).toBool()
        || !state.value(QStringLiteral("hidden")).isBool()) {
        if (m_nativePanels.remove(internalId)) emit nativePanelsChanged();
        return;
    }
    const QRectF bounds(state.value(QStringLiteral("x")).toDouble(), state.value(QStringLiteral("y")).toDouble(),
                        state.value(QStringLiteral("width")).toDouble(), state.value(QStringLiteral("height")).toDouble());
    const QVariantMap observation{{QStringLiteral("bounds"), bounds},
        {QStringLiteral("hidden"), state.value(QStringLiteral("hidden")).toBool()}};
    if (m_nativePanels.value(internalId) == observation
        || (!m_nativePanels.contains(internalId) && m_nativePanels.size() >= 128)) return;
    m_nativePanels.insert(internalId, observation);
    emit nativePanelsChanged();
}

void WindowWatcher::windowAdded(const QString &internalId,
                                const QString &desktopFileName,
                                const QString &resourceClass,
                                const QString &resourceName,
                                const QString &caption,
                                bool active,
                                bool minimized,
                                const QString &stateJson)
{
    qDebug() << "Window added:"
             << "id:" << internalId
             << "desktopFileName:" << desktopFileName
             << "resourceClass:" << resourceClass
             << "resourceName:" << resourceName
             << "caption:" << caption;

    // The bar host's windows: a bar is named after the program, a bar's
    // popup after its desktop file.
    if (resourceClass == QStringLiteral("arch-dock-bars") ||
        resourceClass == QStringLiteral("org.archdock.ArchDock.Bars"))
    {
        qDebug() << "Ignoring Arch Dock's own bar window:" << internalId;
        return;
    }

    // Arch Dock's own windows (Panel Studio) and Spectacle's stay off the
    // task list, but still cover a bar that keeps out of windows' way.
    if (resourceClass == QStringLiteral("arch-dock") ||
        resourceClass == QStringLiteral("org.kde.spectacle"))
    {
        qDebug() << "Keeping window off the task list:" << internalId << resourceClass;
        m_untrackedWindows.insert(internalId, windowItem(internalId, desktopFileName, resourceClass, resourceName,
                                                         caption, active, minimized, windowState(stateJson)));
        emit untrackedWindowsChanged();
        return;
    }

    if (resourceClass == QStringLiteral("org.kde.plasmashell") ||
        resourceClass == QStringLiteral("plasmashell"))
    {
        observeNativePanel(internalId, windowState(stateJson));
        qDebug() << "Ignoring Plasma shell window:" << internalId;
        return;
    }

    if (desktopFileName.trimmed().isEmpty() && resourceClass.trimmed().isEmpty())
    {
        // Some programs name their window only after showing it; it is
        // taken then (windowUpdated).
        qDebug() << "Ignoring window without an icon identifier:"
                 << internalId
                 << caption;
        m_namelessWindows.insert(internalId);
        return;
    }

    m_windowModel.addWindow(windowItem(internalId, desktopFileName, resourceClass, resourceName, caption,
                                       active, minimized, windowState(stateJson)));
}

void WindowWatcher::windowRemoved(const QString &internalId)
{
    if (m_nativePanels.remove(internalId)) emit nativePanelsChanged();
    if (m_untrackedWindows.remove(internalId)) emit untrackedWindowsChanged();
    m_namelessWindows.remove(internalId);
    m_windowModel.removeWindow(internalId);
}

void WindowWatcher::windowUpdated(const QString &internalId,
                                  const QString &desktopFileName,
                                  const QString &resourceClass,
                                  const QString &resourceName,
                                  const QString &caption,
                                  bool active,
                                  bool minimized,
                                  const QString &stateJson)
{
    const QJsonObject state = windowState(stateJson);
    if (resourceClass == QStringLiteral("org.kde.plasmashell")
        || resourceClass == QStringLiteral("plasmashell")) {
        observeNativePanel(internalId, state);
        return;
    }
    // Only a window known to be open is added here: a last report can follow
    // the one of its closing.
    if (m_namelessWindows.contains(internalId)
        && !(desktopFileName.trimmed().isEmpty() && resourceClass.trimmed().isEmpty()))
    {
        m_namelessWindows.remove(internalId);
        windowAdded(internalId, desktopFileName, resourceClass, resourceName, caption, active, minimized, stateJson);
        return;
    }
    const WindowItem window = windowItem(internalId, desktopFileName, resourceClass, resourceName, caption,
                                         active, minimized, state);
    if (m_untrackedWindows.contains(internalId))
    {
        m_untrackedWindows.insert(internalId, window);
        emit untrackedWindowsChanged();
        return;
    }
    m_windowModel.updateWindow(window);
}

bool WindowWatcher::loadKWinScript()
{
    const QString installedScriptPath = QStandardPaths::locate(
        QStandardPaths::GenericDataLocation,
        QStringLiteral("kwin/scripts/org.archdock.windowwatcher/contents/code/main.js"));
    const QString scriptPath = installedScriptPath.isEmpty()
                                   ? QString::fromUtf8(ARCHDOCK_SOURCE_KWIN_SCRIPT_PATH)
                                   : installedScriptPath;
    if (!QFileInfo::exists(scriptPath))
    {
        qWarning() << "Arch Dock KWin script is unavailable:" << scriptPath;
        return false;
    }

    QDBusInterface scripting(
        QStringLiteral("org.kde.KWin"),
        QStringLiteral("/Scripting"),
        QStringLiteral("org.kde.kwin.Scripting"),
        QDBusConnection::sessionBus());
    if (!scripting.isValid())
    {
        qWarning() << "KWin scripting D-Bus interface is unavailable.";
        return false;
    }

    const QString &packageName = PackageScriptName;
    const QString &pluginName = RuntimeScriptName;
    const QDBusReply<bool> legacyUnload = scripting.call(
        QStringLiteral("unloadScript"), packageName);
    if (!legacyUnload.isValid())
    {
        qWarning() << "Failed to unload the legacy Arch Dock KWin script:"
                   << legacyUnload.error().message();
        return false;
    }
    const QDBusReply<bool> unloadReply = scripting.call(
        QStringLiteral("unloadScript"), pluginName);
    if (!unloadReply.isValid())
    {
        qWarning() << "Failed to unload the prior Arch Dock KWin script:"
                   << unloadReply.error().message();
        return false;
    }

    const QDBusReply<bool> loadedAfterUnload = scripting.call(
        QStringLiteral("isScriptLoaded"), pluginName);
    if (!loadedAfterUnload.isValid() || loadedAfterUnload.value())
    {
        qWarning() << "Arch Dock KWin script did not reach the unloaded state:"
                   << loadedAfterUnload.error().message();
        return false;
    }

    const QDBusReply<int> loadReply = scripting.call(
        QStringLiteral("loadScript"),
        scriptPath,
        pluginName);
    if (!loadReply.isValid() || loadReply.value() < 0)
    {
        qWarning() << "Failed to load Arch Dock KWin script:"
                   << loadReply.error().message()
                   << "script id" << loadReply.value();
        return false;
    }

    QDBusInterface script(
        QStringLiteral("org.kde.KWin"),
        QStringLiteral("/Scripting/Script%1").arg(loadReply.value()),
        QStringLiteral("org.kde.kwin.Script"),
        QDBusConnection::sessionBus());
    if (!script.isValid())
    {
        qWarning() << "Loaded Arch Dock KWin script object is unavailable:"
                   << script.lastError().message();
        return false;
    }

    const QDBusMessage runReply = script.call(QStringLiteral("run"));
    if (runReply.type() == QDBusMessage::ErrorMessage)
    {
        qWarning() << "Failed to run Arch Dock KWin script:"
                   << runReply.errorMessage();
        return false;
    }

    const QDBusReply<bool> loadedAfterRun = scripting.call(
        QStringLiteral("isScriptLoaded"), pluginName);
    if (!loadedAfterRun.isValid() || !loadedAfterRun.value())
    {
        qWarning() << "Arch Dock KWin script did not remain loaded after run:"
                   << loadedAfterRun.error().message();
        return false;
    }
    return true;
}
