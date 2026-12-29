#pragma once

#include <QAbstractListModel>
#include <QDeadlineTimer>
#include <QHash>
#include <QList>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include "WindowItem.h"

class KJob;
class WindowModel;

// The dock's applications: pinned launchers merged with the running windows
// the KWin watcher reports (WindowModel), one row per application. It
// launches, raises, minimizes and closes them, keeps the pinned order in the
// user's settings, and gives every panel its entries (panelEntries): a
// launcher panel shows the pinned ones, a tasks panel the running ones, a
// hybrid panel both.
class DockModel final : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Role
    {
        AppIdRole = Qt::UserRole + 1,
        StableIdentityRole,
        DesktopFileNameRole,
        BaseIconNameRole,
        IconNameRole,
        BaseDisplayNameRole,
        DisplayNameRole,
        PinnedRole,
        RunningRole,
        ActiveRole,
        MinimizedRole,
        WindowCountRole,
        WindowIdsRole,
        WindowTitlesRole,
        FolderRole,
        WindowPreviewsRole
    };
    Q_ENUM(Role)

    // What actually happened when an entry was activated.
    //
    // A click asks for an activation; only some answers are verifiable. An
    // application is started through KDE's launcher (its terminal, working
    // directory, D-Bus activation, own systemd scope and trust rules): a
    // missing program or an untrusted desktop file fails at once, otherwise
    // the start is a request whose result arrives as launchFinished().
    // Raising an existing window is handed to the compositor, which does not
    // report back, so it is a request too and never a verified success.
    enum class ActivationOutcome
    {
        UnknownEntry,
        LaunchRequested,
        ActivationRequested,
        Failed
    };
    Q_ENUM(ActivationOutcome)

    explicit DockModel(WindowModel &windowModel, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index,
                  int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void activate(int row);
    Q_INVOKABLE void activateWindow(int row, int windowIndex);
    Q_INVOKABLE void toggleMinimized(int row);
    Q_INVOKABLE bool launch(int row);
    Q_INVOKABLE void close(int row, int windowIndex = -1);
    Q_INVOKABLE void closeAll(int row);
    Q_INVOKABLE void togglePinned(int row);
    Q_INVOKABLE void pin(int row);
    Q_INVOKABLE void unpin(int row);
    Q_INVOKABLE void move(int from, int to);
    Q_INVOKABLE bool pinUrl(const QUrl &url);
    // Whether the pinned items stay within what the edge panels, which share
    // them, may hold (edgePanelIconLimit) with these pinned too; items pinned
    // already need no room.
    [[nodiscard]] bool hasRoomToPin(const QList<QUrl> &urls) const;
    [[nodiscard]] int pinnedCount() const { return int(m_pinnedApplications.size()); }
    [[nodiscard]] QString applicationIdForUrl(const QUrl &url) const;
    [[nodiscard]] QUrl urlForApplicationId(const QString &appId) const;
    // Where the pinned files and folders lie.
    [[nodiscard]] QStringList pinnedFiles() const;
    void removePinnedApplications(const QStringList &appIds);
    Q_INVOKABLE bool isFolder(int row) const;
    Q_INVOKABLE QVariantList folderEntries(int row) const;
    // Opens an address as a click on it does: an application's desktop file
    // starts the application, anything else goes to its default application.
    Q_INVOKABLE bool openUrl(const QUrl &url);
    // Asks with KDE's own window which application opens the address.
    bool openUrlWith(const QUrl &url);
    // Starts a KDE job that opens something: it may ask the user, and says
    // what went wrong.
    void startWithDialogs(KJob *job);
    // Leave for the next thing opened to come to the front (ClickToken), from
    // the panel that was clicked. It holds for a moment only.
    void giveActivationToken(const QString &token);
    Q_INVOKABLE bool panelEntryMatches(int row, const QString &panelType) const;
    Q_INVOKABLE int panelEntryPosition(int row, const QString &panelType) const;
    Q_INVOKABLE int panelEntryCount(const QString &panelType) const;
    [[nodiscard]] QVariantList panelEntries(const QString &panelType) const;
    [[nodiscard]] QVariantList panelEntriesForIds(const QStringList &appIds) const;
    // One entry snapshot regardless of pinned or running state; empty when the
    // model does not know the application.
    [[nodiscard]] QVariantMap applicationEntry(const QString &appId) const;
    // The absolute desktop-file path for a known application, or empty when
    // none can be located. Used to pin a running application to a free panel
    // as a panel-specific desktop entry.
    [[nodiscard]] QString desktopFileForApplication(const QString &appId) const;
    bool activateApplication(const QString &appId);
    ActivationOutcome activateApplicationOutcome(const QString &appId);
    bool activateApplicationWindow(const QString &appId, const QString &windowId);
    bool requestApplicationWindowAction(const QString &appId, const QString &windowId,
                                        const QString &action);
    // KDE's menu editor leaves an installed desktop file as it is and writes a
    // changed copy into the user's own folder. That copy, or `path` itself
    // where there is none, or the file of that name that is installed where
    // `path` is gone or hidden: what an application shows and starts is read
    // there, while the address a panel keeps stays as it was put there.
    [[nodiscard]] static QString withUsersCopy(const QString &path);
    [[nodiscard]] static QVariantMap desktopEntryActions(const QString &desktopPath);
    // True means the native asynchronous launch was accepted, not completed.
    bool launchDesktopEntry(const QString &desktopPath, const QString &actionName);
    bool minimizeApplication(const QString &appId);
    bool closeApplication(const QString &appId);
    bool closeAllApplication(const QString &appId);
    bool togglePinnedApplication(const QString &appId);
    bool moveApplicationBefore(const QString &appId, const QString &beforeAppId);
    [[nodiscard]] QVariantList folderEntriesForApplication(const QString &appId) const;

signals:
    void countChanged();
    // The installed applications changed: told once for a burst of changes,
    // also where none of the dock's own applications is among them.
    void applicationsChanged();
    // The result of a launch activateApplicationOutcome() accepted: whether
    // KDE's launcher started the program, and why not.
    void launchFinished(const QString &appId, bool started, const QString &errorText);
    void windowActionRequested(const QString &internalId,
                               const QString &action);

private:
    struct PinnedApplication
    {
        QString appId;
        QString desktopFileName;
        QString iconName;
        QString displayName;
        QString launchCommand;
    };

    struct DockApplication
    {
        QString appId;
        QString desktopFileName;
        QString defaultIconName;
        QString iconName;
        QString displayName;
        QString launchCommand;
        QList<WindowItem> windows;
        bool pinned = false;
    };

    QString applicationIdForWindow(const WindowItem &window);
    static QString normalizedDesktopId(const QString &identifier);
    // The installed desktop file whose StartupWMClass names this window
    // class, one the menus show before others.
    QString desktopFileForResourceClass(const QString &resourceClass);
    // The desktop file a window names; where neither a file nor a pinned
    // application has that name, the one its window class leads to, a pinned
    // application's first.
    QString desktopFileNamedByWindow(const WindowItem &window);
    // The desktop file of a window's application, `pinnedFileName` where the
    // application is pinned.
    QString desktopFileNameForWindow(const WindowItem &window, const QString &pinnedFileName);
    static void hydrateDesktopEntry(DockApplication &application);
    static QString folderPath(const DockApplication &application);

    void loadPinnedApplications();
    void savePinnedApplications() const;
    // `onlyIfChanged`: panels are told nothing when no application, icon or
    // name is another one. (What windows change reports itself.)
    void rebuild(bool onlyIfChanged = false);
    void requestAction(const QString &internalId, const QString &action);
    int preferredWindowIndex(const DockApplication &application);
    int indexForApplication(const QString &appId) const;
    static bool matchesPanelType(const DockApplication &application, const QString &panelType);
    [[nodiscard]] QVariantMap entrySnapshot(const DockApplication &application) const;
    QByteArray takeActivationToken();

    WindowModel &m_windowModel;
    QList<PinnedApplication> m_pinnedApplications;
    QList<DockApplication> m_items;
    QStringList m_order;
    QHash<QString, QString> m_legacyCustomIcons;
    QHash<QString, int> m_nextWindowByApplication;
    // Answers of desktopFileForResourceClass(), empty ones too, kept until
    // the installed applications change.
    QHash<QString, QString> m_desktopFileByResourceClass;
    QTimer m_applicationsTimer;
    // Given by the last click, empty once used.
    QByteArray m_activationToken;
    QDeadlineTimer m_activationTokenEnds;
};
