// DockModel: pinned and running applications as dock entries. Desktop
// entries are read through KService, windows come from WindowModel, and
// window actions are sent to KWin through windowActionRequested.
#include "DockModel.h"

#include "WindowModel.h"
#include "content/WindowPreviewModel.h"
#include "model/FolderContentModel.h"
#include "model/NetworkDrives.h"
#include "model/IconEntryIdentity.h"
#include "model/PanelIconCapacity.h"

#include <KConfigGroup>
#include <KDesktopFile>
#include <KFileItem>
#include <KIO/ApplicationLauncherJob>
#include <KIO/DesktopExecParser>
#include <KIO/JobUiDelegate>
#include <KIO/JobUiDelegateFactory>
#include <KIO/OpenUrlJob>
#include <KService>
#include <KServiceAction>
#include <KSycoca>
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeDatabase>
#include <QSettings>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>
#include <utility>

namespace
{
    // What a panel starts for a desktop file, the user's own copy of it where
    // there is one: the same file its icon and name are read from.
    KService::Ptr launchableService(const QString &path)
    {
        if (!ArchDock::NetworkDrives::instance().answers(path))
        {
            return {};
        }
        const QFileInfo file(DockModel::withUsersCopy(path));
        if (!file.isFile() || !KDesktopFile::isDesktopFile(file.absoluteFilePath())
            || !KDesktopFile::isAuthorizedDesktopFile(file.absoluteFilePath()))
        {
            return {};
        }
        KService::Ptr service(new KService(file.absoluteFilePath()));
        return service->isValid() && service->isApplication() && !service->isDeleted()
            ? service : KService::Ptr{};
    }

    bool canReach(const QUrl &url)
    {
        return url.isValid()
            && (!url.isLocalFile() || ArchDock::NetworkDrives::instance().answers(url.toLocalFile()));
    }


    bool visibleDesktopAction(const KServiceAction &action)
    {
        return !action.isSeparator() && !action.noDisplay()
            && !action.name().isEmpty() && !action.text().isEmpty()
            && !action.exec().trimmed().isEmpty();
    }

    // The fields the dock shows from a desktop file, read with KDE's reader
    // (the Desktop Entry rules: escapes, translated names; a generic INI
    // reader splits values at commas). The dock is rebuilt whenever a running
    // window's title or state changes, so each file is parsed again only when
    // it changes.
    struct DesktopEntryFields
    {
        QDateTime modified;
        qint64 size = -1;
        QString name;
        QString icon;
        QString exec;
        QString windowClass;
        bool hidden = false;
    };

    DesktopEntryFields desktopEntryFields(const QString &path)
    {
        static QHash<QString, DesktopEntryFields> cache;
        const QFileInfo info(path);
        auto cached = cache.find(path);
        if (cached != cache.end() && cached->modified == info.lastModified()
            && cached->size == info.size())
        {
            return cached.value();
        }
        if (cache.size() >= 256)
        {
            cache.clear();
        }
        const KDesktopFile file(path);
        return cache.insert(path, {info.lastModified(), info.size(), file.readName(), file.readIcon(),
                                   file.desktopGroup().readEntry("Exec", QString{}),
                                   file.desktopGroup().readEntry("StartupWMClass", QString{}).trimmed(),
                                   file.desktopGroup().readEntry("Hidden", false)}).value();
    }

    QString desktopFilePath(const QString &desktopFileName)
    {
        if (desktopFileName.isEmpty())
        {
            return {};
        }

        // A name alone is looked for among the applications only: the program's
        // own folder is the home folder, where a game's folder may have it.
        QString inApplications = QStringLiteral("applications/") + desktopFileName;
        QStringList found;
        if (QDir::isAbsolutePath(desktopFileName))
        {
            const qsizetype folder = desktopFileName.lastIndexOf(QStringLiteral("/applications/"));
            if (ArchDock::NetworkDrives::pathExists(desktopFileName))
            {
                if (folder < 0 || !desktopEntryFields(desktopFileName).hidden)
                {
                    return desktopFileName;
                }
                found.append(desktopFileName);
            }
            else if (folder < 0 || !ArchDock::NetworkDrives::instance().answers(desktopFileName))
            {
                return {};
            }
            // The application installed from another place (Flatpak, then the
            // distribution's package) keeps its file's name. (Not one on a
            // drive that does not answer.)
            inApplications = desktopFileName.mid(folder + 1);
        }

        // A file that says it is hidden takes the application out of the menus,
        // and often holds nothing else: the installed one still describes it.
        const QString first = QStandardPaths::locate(QStandardPaths::GenericDataLocation, inApplications);
        if (!first.isEmpty() && !desktopEntryFields(first).hidden)
        {
            return first;
        }
        if (!first.isEmpty())
        {
            found += QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, inApplications);
        }
        const auto shown = std::find_if(found.cbegin(), found.cend(),
                                        [](const QString &path) { return !desktopEntryFields(path).hidden; });
        return shown == found.cend() ? found.value(0) : *shown;
    }

    // KWin names a window's desktop file without its ending, in the case the
    // file has.
    QString withDesktopEnding(const QString &identifier)
    {
        const QString name = identifier.trimmed();
        return name.isEmpty() || name.endsWith(QStringLiteral(".desktop"), Qt::CaseInsensitive)
            ? name : name + QStringLiteral(".desktop");
    }

    // Ids that begin with "status:" belong to Arch Dock's own readings
    // (SystemStatus), and an application may call itself anything.
    QString withoutStatusPrefix(const QString &id)
    {
        return id.startsWith(QStringLiteral("status:")) ? QStringLiteral("window:") + id : id;
    }

}

QString DockModel::withUsersCopy(const QString &path)
{
    const QStringList folders = QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation);
    for (const QString &folder : folders)
    {
        const QString applications = folder + QStringLiteral("/applications/");
        if (path.startsWith(applications))
        {
            const QString copy = folders.constFirst() + QStringLiteral("/applications/")
                + path.mid(applications.size());
            // A hidden copy only takes the application out of the menus, and
            // often holds no command at all.
            if (QFileInfo::exists(copy) && !desktopEntryFields(copy).hidden)
            {
                return copy;
            }
            break;
        }
    }
    // Hidden itself, or gone: the application may be installed under the same
    // name elsewhere. (A hidden copy left of one no longer installed is none.)
    const QString installed = KDesktopFile::isDesktopFile(path) ? desktopFilePath(path) : QString{};
    return installed.isEmpty() || desktopEntryFields(installed).hidden ? path : installed;
}

DockModel::DockModel(WindowModel &windowModel, QObject *parent)
    : QAbstractListModel(parent), m_windowModel(windowModel)
{
    loadPinnedApplications();

    const auto refresh = [this]
    {
        rebuild();
    };

    connect(&m_windowModel, &QAbstractItemModel::modelReset, this, refresh);
    connect(&m_windowModel, &QAbstractItemModel::rowsInserted, this, refresh);
    connect(&m_windowModel, &QAbstractItemModel::rowsRemoved, this, refresh);
    // The dock shows no window geometry, screen, virtual desktop, maximized
    // or fullscreen state. A window being dragged reports its geometry on
    // every frame, and another virtual desktop changes many windows at once;
    // such updates must not rebuild every entry and refresh every panel.
    connect(&m_windowModel, &QAbstractItemModel::dataChanged, this,
            [this](const QModelIndex &, const QModelIndex &, const QList<int> &roles)
            {
                static const QList<int> ignored{
                    WindowModel::FrameGeometryRole, WindowModel::ScreenIndexRole,
                    WindowModel::MaximizedRole, WindowModel::FullScreenRole,
                    WindowModel::HiddenRole, WindowModel::OpacityRole,
                    WindowModel::OnCurrentDesktopRole};
                const bool shown = roles.isEmpty() || std::any_of(roles.cbegin(), roles.cend(),
                    [](int role) { return !ignored.contains(role); });
                if (shown)
                    rebuild();
            });
    // An application installed, removed or given another name or icon: the
    // panels follow, once for the several signals one installation can cause.
    m_applicationsTimer.setSingleShot(true);
    m_applicationsTimer.setInterval(200);
    connect(&m_applicationsTimer, &QTimer::timeout, this, [this]
            {
                rebuild(true);
                emit applicationsChanged();
            });
    connect(KSycoca::self(), &KSycoca::databaseChanged, this,
            [this]
            {
                m_desktopFileByResourceClass.clear();
                m_applicationsTimer.start();
            });

    rebuild();
}

int DockModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant DockModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
    {
        return {};
    }

    const DockApplication &application = m_items.at(index.row());
    const bool running = !application.windows.isEmpty();
    const bool active = std::any_of(
        application.windows.cbegin(),
        application.windows.cend(),
        [](const WindowItem &window)
        {
            return window.active;
        });
    const bool minimized = running && std::all_of(
        application.windows.cbegin(),
        application.windows.cend(),
        [](const WindowItem &window)
        {
            return window.minimized;
        });

    switch (role)
    {
    case AppIdRole:
        return application.appId;
    case StableIdentityRole:
        return ArchDock::IconEntryIdentity::forApplication(
            application.appId, application.desktopFileName);
    case DesktopFileNameRole:
        return application.desktopFileName;
    case BaseIconNameRole:
        return application.iconName;
    case IconNameRole:
        return application.iconName;
    case BaseDisplayNameRole:
        return application.displayName;
    case DisplayNameRole:
        return application.displayName;
    case PinnedRole:
        return application.pinned;
    case RunningRole:
        return running;
    case ActiveRole:
        return active;
    case MinimizedRole:
        return minimized;
    case WindowCountRole:
        return application.windows.size();
    case WindowIdsRole:
    {
        QStringList ids;
        ids.reserve(application.windows.size());
        for (const WindowItem &window : application.windows)
        {
            ids.append(window.internalId);
        }
        return ids;
    }
    case WindowTitlesRole:
    {
        QStringList titles;
        titles.reserve(application.windows.size());
        for (const WindowItem &window : application.windows)
        {
            titles.append(window.caption.isEmpty() ? application.displayName : window.caption);
        }
        return titles;
    }
    case FolderRole:
        return !folderPath(application).isEmpty();
    case WindowPreviewsRole:
        return ArchDock::WindowPreviewModel::entries(
            application.windows, application.displayName);
    default:
        return {};
    }
}

QHash<int, QByteArray> DockModel::roleNames() const
{
    return {
        {AppIdRole, "appId"},
        {StableIdentityRole, "stableIdentity"},
        {DesktopFileNameRole, "desktopFileName"},
        {BaseIconNameRole, "baseIconName"},
        {IconNameRole, "iconName"},
        {BaseDisplayNameRole, "baseDisplayName"},
        {DisplayNameRole, "displayName"},
        {PinnedRole, "pinned"},
        {RunningRole, "running"},
        {ActiveRole, "active"},
        {MinimizedRole, "minimized"},
        {WindowCountRole, "windowCount"},
        {WindowIdsRole, "windowIds"},
        {WindowTitlesRole, "windowTitles"},
        {FolderRole, "isFolder"},
        {WindowPreviewsRole, "windowPreviews"}};
}

void DockModel::activate(int row)
{
    if (row < 0 || row >= m_items.size())
    {
        return;
    }

    const DockApplication &application = m_items.at(row);
    if (application.windows.isEmpty())
    {
        launch(row);
        return;
    }

    const int windowIndex = preferredWindowIndex(application);
    const WindowItem &window = application.windows.at(windowIndex);
    requestAction(window.internalId, window.active && !window.minimized
                                        ? QStringLiteral("minimize")
                                        : QStringLiteral("activate"));
}

void DockModel::activateWindow(int row, int windowIndex)
{
    if (row < 0 || row >= m_items.size())
    {
        return;
    }

    const DockApplication &application = m_items.at(row);
    if (windowIndex < 0 || windowIndex >= application.windows.size())
    {
        return;
    }

    requestAction(application.windows.at(windowIndex).internalId,
                  QStringLiteral("activate"));
}

void DockModel::toggleMinimized(int row)
{
    if (row < 0 || row >= m_items.size())
    {
        return;
    }

    const DockApplication &application = m_items.at(row);
    if (application.windows.isEmpty())
    {
        return;
    }

    const int windowIndex = preferredWindowIndex(application);
    const WindowItem &window = application.windows.at(windowIndex);
    requestAction(window.internalId,
                  window.minimized ? QStringLiteral("activate")
                                   : QStringLiteral("minimize"));
}

bool DockModel::launch(int row)
{
    if (row < 0 || row >= m_items.size())
    {
        return false;
    }

    const DockApplication &application = m_items.at(row);
    // A pinned file opens with its default application.
    if (application.appId.startsWith(QStringLiteral("file:")))
    {
        return openUrl(QUrl::fromLocalFile(application.appId.mid(5)));
    }

    // An application starts through KDE's launcher, as Plasma's own launchers
    // do: it honours Terminal=, Path= and D-Bus activation, puts the program
    // in its own systemd scope (so it outlives Arch Dock) and only runs
    // desktop files KDE trusts. Running the Exec= line directly bypassed all
    // of that, including the trust check that stops a downloaded desktop
    // file from running a command.
    const QString path = desktopFilePath(application.desktopFileName);
    const KService::Ptr service = path.isEmpty() ? KService::Ptr{} : launchableService(path);
    if (!service)
    {
        return false;
    }
    // A program that is not installed fails at once rather than later. A
    // command that needs a shell names none, and KDE's launcher runs it.
    const QString program = KIO::DesktopExecParser::executablePath(service->exec());
    if (!program.isEmpty() && QStandardPaths::findExecutable(program).isEmpty())
    {
        return false;
    }
    auto *job = new KIO::ApplicationLauncherJob(service, this);
    job->setStartupId(takeActivationToken());
    const QString appId = application.appId;
    connect(job, &KJob::result, this, [this, appId](KJob *result)
            {
                if (result->error())
                {
                    qWarning() << "Arch Dock could not start" << appId << result->errorText();
                }
                emit launchFinished(appId, result->error() == 0, result->errorText());
            });
    job->start();
    return true;
}

void DockModel::close(int row, int windowIndex)
{
    if (row < 0 || row >= m_items.size())
    {
        return;
    }

    const DockApplication &application = m_items.at(row);
    if (application.windows.isEmpty())
    {
        return;
    }

    if (windowIndex < 0 || windowIndex >= application.windows.size())
    {
        windowIndex = preferredWindowIndex(application);
    }

    requestAction(application.windows.at(windowIndex).internalId,
                  QStringLiteral("close"));
}

void DockModel::closeAll(int row)
{
    if (row < 0 || row >= m_items.size())
    {
        return;
    }

    for (const WindowItem &window : m_items.at(row).windows)
    {
        requestAction(window.internalId, QStringLiteral("close"));
    }
}

void DockModel::togglePinned(int row)
{
    if (row < 0 || row >= m_items.size())
    {
        return;
    }

    if (m_items.at(row).pinned)
    {
        unpin(row);
    }
    else
    {
        pin(row);
    }
}

void DockModel::pin(int row)
{
    if (row < 0 || row >= m_items.size() || m_items.at(row).pinned ||
        pinnedCount() >= ArchDock::edgePanelIconLimit)
    {
        return;
    }

    const DockApplication &application = m_items.at(row);
    m_pinnedApplications.append(
        {application.appId,
         application.desktopFileName,
         application.defaultIconName.isEmpty()
             ? application.iconName
             : application.defaultIconName,
         application.displayName,
         application.launchCommand});
    if (!m_order.contains(application.appId))
    {
        m_order.append(application.appId);
    }

    savePinnedApplications();
    rebuild();
}

void DockModel::unpin(int row)
{
    if (row < 0 || row >= m_items.size())
    {
        return;
    }

    const QString appId = m_items.at(row).appId;
    for (int index = 0; index < m_pinnedApplications.size(); ++index)
    {
        if (m_pinnedApplications.at(index).appId == appId)
        {
            m_pinnedApplications.removeAt(index);
            break;
        }
    }

    savePinnedApplications();
    rebuild();
}

namespace
{
// A desktop file that starts an application. One that links to a place (the
// Trash, Home or a "Link to Location" on the desktop) is opened as files are.
bool startsApplication(const QFileInfo &file)
{
    return file.suffix().compare(QStringLiteral("desktop"), Qt::CaseInsensitive) == 0
        && !KDesktopFile(file.absoluteFilePath()).hasLinkType();
}
}

bool DockModel::pinUrl(const QUrl &url)
{
    if (!url.isLocalFile())
    {
        return false;
    }

    const QFileInfo fileInfo(url.toLocalFile());
    if (!ArchDock::NetworkDrives::pathExists(fileInfo.filePath()))
    {
        return false;
    }

    PinnedApplication application;
    if (startsApplication(fileInfo))
    {
        const KDesktopFile desktopEntry(fileInfo.absoluteFilePath());
        application.appId = normalizedDesktopId(fileInfo.absoluteFilePath());
        application.desktopFileName = fileInfo.absoluteFilePath();
        application.iconName = desktopEntry.readIcon();
        application.displayName = desktopEntry.readName();
        if (application.displayName.isEmpty())
        {
            application.displayName = fileInfo.completeBaseName();
        }
        application.launchCommand = desktopEntry.desktopGroup().readEntry("Exec", QString{});
    }
    else
    {
        application.appId = QStringLiteral("file:") + fileInfo.canonicalFilePath();
        application.displayName = fileInfo.fileName();
        application.launchCommand = QStringLiteral("xdg-open ") + url.toString(QUrl::FullyEncoded);
        if (fileInfo.isDir())
        {
            application.iconName = KFileItem(url).iconName();
        }
        else if (fileInfo.suffix().compare(QStringLiteral("desktop"), Qt::CaseInsensitive) == 0)
        {
            const KDesktopFile link(fileInfo.absoluteFilePath());
            application.iconName = link.readIcon();
            application.displayName = link.readName().isEmpty() ? fileInfo.completeBaseName() : link.readName();
        }
        else
        {
            QMimeDatabase mimeDatabase;
            application.iconName = mimeDatabase.mimeTypeForFile(fileInfo).iconName();
        }
    }

    if (application.appId.isEmpty() || application.launchCommand.isEmpty())
    {
        return false;
    }

    for (const PinnedApplication &existing : std::as_const(m_pinnedApplications))
    {
        if (existing.appId == application.appId)
        {
            return true;
        }
    }
    if (pinnedCount() >= ArchDock::edgePanelIconLimit)
    {
        return false;
    }

    m_pinnedApplications.append(application);
    if (!m_order.contains(application.appId))
    {
        m_order.append(application.appId);
    }
    savePinnedApplications();
    rebuild();
    return true;
}

bool DockModel::hasRoomToPin(const QList<QUrl> &urls) const
{
    QSet<QString> added;
    for (const QUrl &url : urls)
    {
        const QString appId = applicationIdForUrl(url);
        if (!appId.isEmpty() &&
            std::none_of(m_pinnedApplications.cbegin(), m_pinnedApplications.cend(),
                         [&appId](const PinnedApplication &pinned) { return pinned.appId == appId; }))
        {
            added.insert(appId);
        }
    }
    return added.isEmpty() || pinnedCount() + added.size() <= ArchDock::edgePanelIconLimit;
}

QString DockModel::applicationIdForUrl(const QUrl &url) const
{
    if (!url.isLocalFile())
    {
        return {};
    }
    const QFileInfo fileInfo(url.toLocalFile());
    if (!ArchDock::NetworkDrives::pathExists(fileInfo.filePath()))
    {
        return {};
    }
    if (startsApplication(fileInfo))
    {
        return normalizedDesktopId(fileInfo.absoluteFilePath());
    }
    return QStringLiteral("file:") + fileInfo.canonicalFilePath();
}

QStringList DockModel::pinnedFiles() const
{
    QStringList paths;
    for (const PinnedApplication &application : m_pinnedApplications)
    {
        if (application.appId.startsWith(QStringLiteral("file:")))
        {
            paths.append(application.appId.mid(5));
        }
    }
    return paths;
}

QUrl DockModel::urlForApplicationId(const QString &appId) const
{
    if (appId.startsWith(QStringLiteral("file:")))
    {
        return QUrl::fromLocalFile(appId.mid(5));
    }
    for (const PinnedApplication &application : m_pinnedApplications)
    {
        if (application.appId == appId)
        {
            const QString path = desktopFilePath(application.desktopFileName);
            return path.isEmpty() ? QUrl{} : QUrl::fromLocalFile(path);
        }
    }
    return {};
}

void DockModel::removePinnedApplications(const QStringList &appIds)
{
    const QSet<QString> removed(appIds.cbegin(), appIds.cend());
    const qsizetype oldSize = m_pinnedApplications.size();
    m_pinnedApplications.removeIf(
        [&removed](const PinnedApplication &application)
        {
            return removed.contains(application.appId);
        });
    if (m_pinnedApplications.size() == oldSize)
    {
        return;
    }
    for (const QString &appId : removed)
    {
        m_order.removeAll(appId);
    }
    savePinnedApplications();
    rebuild();
}

bool DockModel::isFolder(int row) const
{
    return row >= 0 && row < m_items.size() && !folderPath(m_items.at(row)).isEmpty();
}

QVariantList DockModel::folderEntries(int row) const
{
    if (row < 0 || row >= m_items.size())
    {
        return {};
    }

    const QString path = folderPath(m_items.at(row));
    if (path.isEmpty())
    {
        return {};
    }

    return ArchDock::FolderContentModel::snapshot(QUrl::fromLocalFile(path))
        .value(QStringLiteral("entries")).toList();
}

void DockModel::giveActivationToken(const QString &token)
{
    m_activationToken = token.toUtf8();
    m_activationTokenEnds.setRemainingTime(2000);
}

QByteArray DockModel::takeActivationToken()
{
    const QByteArray token = std::exchange(m_activationToken, {});
    return m_activationTokenEnds.hasExpired() ? QByteArray{} : token;
}

void DockModel::startWithDialogs(KJob *job)
{
    // KIO's widget library brings the dialogs once it is loaded; naming its
    // class here is what links it.
    KJobUiDelegate *dialogs = KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, nullptr);
    if (!qobject_cast<KIO::JobUiDelegate *>(dialogs))
        qWarning() << "Arch Dock cannot ask how to open an address: KDE's dialogs are missing.";
    job->setUiDelegate(dialogs);
    const QByteArray token = takeActivationToken();
    if (auto *opening = dynamic_cast<KIO::OpenUrlJob *>(job))
    {
        opening->setStartupId(token);
    }
    else if (auto *launch = dynamic_cast<KIO::ApplicationLauncherJob *>(job))
    {
        launch->setStartupId(token);
    }
    connect(job, &KJob::result, job, [](KJob *result) {
        if (result->error() && result->error() != KIO::ERR_USER_CANCELED)
            qWarning() << "Arch Dock could not open an address:" << result->errorText();
    });
    job->start();
}

bool DockModel::openUrl(const QUrl &url)
{
    if (!canReach(url))
    {
        return false;
    }
    if (url.isLocalFile() && launchDesktopEntry(url.toLocalFile(), QString{}))
    {
        return true;
    }
    auto *job = new KIO::OpenUrlJob(url, this);
    job->setShowOpenOrExecuteDialog(true);
    startWithDialogs(job);
    return true;
}

bool DockModel::openUrlWith(const QUrl &url)
{
    if (!canReach(url))
    {
        return false;
    }
    // KDE's launcher asks for the application when it is given none.
    auto *job = new KIO::ApplicationLauncherJob(this);
    job->setUrls({url});
    startWithDialogs(job);
    return true;
}

bool DockModel::panelEntryMatches(int row, const QString &panelType) const
{
    return row >= 0 && row < m_items.size() && matchesPanelType(m_items.at(row), panelType);
}

int DockModel::panelEntryPosition(int row, const QString &panelType) const
{
    if (row < 0 || row >= m_items.size() || !matchesPanelType(m_items.at(row), panelType))
    {
        return -1;
    }

    int position = 0;
    for (int index = 0; index < row; ++index)
    {
        if (matchesPanelType(m_items.at(index), panelType))
        {
            ++position;
        }
    }
    return position;
}

int DockModel::panelEntryCount(const QString &panelType) const
{
    int count = 0;
    for (const DockApplication &application : m_items)
    {
        if (matchesPanelType(application, panelType))
        {
            ++count;
        }
    }
    return count;
}

QVariantMap DockModel::entrySnapshot(const DockApplication &application) const
{
    const bool running = !application.windows.isEmpty();
    const bool active = std::any_of(
        application.windows.cbegin(),
        application.windows.cend(),
        [](const WindowItem &window)
        {
            return window.active;
        });
    const bool minimized = running && std::all_of(
        application.windows.cbegin(),
        application.windows.cend(),
        [](const WindowItem &window)
        {
            return window.minimized;
        });

    QStringList windowIds;
    QStringList windowTitles;
    windowIds.reserve(application.windows.size());
    windowTitles.reserve(application.windows.size());
    for (const WindowItem &window : application.windows)
    {
        windowIds.append(window.internalId);
        windowTitles.append(window.caption.isEmpty() ? application.displayName : window.caption);
    }

    const QString desktopPath = desktopFileForApplication(application.appId);
    const QVariantMap launcher = desktopEntryActions(desktopPath);
    return QVariantMap{
        {QStringLiteral("appId"), application.appId},
        {QStringLiteral("stableIdentity"),
         ArchDock::IconEntryIdentity::forApplication(
             application.appId, application.desktopFileName)},
        {QStringLiteral("desktopFileName"), application.desktopFileName},
        {QStringLiteral("baseIconName"), application.iconName},
        {QStringLiteral("iconName"), application.iconName},
        {QStringLiteral("baseDisplayName"), application.displayName},
        {QStringLiteral("displayName"), application.displayName},
        {QStringLiteral("pinned"), application.pinned},
        {QStringLiteral("canPin"), application.pinned || !desktopPath.isEmpty()},
        {QStringLiteral("canNewInstance"), launcher.value(QStringLiteral("canNewInstance"))},
        {QStringLiteral("desktopActions"), launcher.value(QStringLiteral("desktopActions"))},
        {QStringLiteral("canOpenWith"), !desktopPath.isEmpty()
             || application.appId.startsWith(QStringLiteral("file:"))},
        {QStringLiteral("running"), running},
        {QStringLiteral("active"), active},
        {QStringLiteral("minimized"), minimized},
        {QStringLiteral("windowCount"), application.windows.size()},
        {QStringLiteral("windowIds"), windowIds},
        {QStringLiteral("windowTitles"), windowTitles},
        {QStringLiteral("windowPreviews"), ArchDock::WindowPreviewModel::entries(
             application.windows, application.displayName)},
        {QStringLiteral("isFolder"), !folderPath(application).isEmpty()}};
}

QVariantList DockModel::panelEntries(const QString &panelType) const
{
    QVariantList entries;
    for (const DockApplication &application : m_items)
    {
        if (!matchesPanelType(application, panelType))
        {
            continue;
        }
        entries.append(entrySnapshot(application));
    }
    return entries;
}

QVariantMap DockModel::applicationEntry(const QString &appId) const
{
    const int row = indexForApplication(appId);
    if (row < 0)
    {
        return {};
    }
    return entrySnapshot(m_items.at(row));
}

QString DockModel::desktopFileForApplication(const QString &appId) const
{
    const int row = indexForApplication(appId);
    if (row < 0)
    {
        return {};
    }
    const DockApplication &application = m_items.at(row);
    QString path = desktopFilePath(
        application.desktopFileName.isEmpty()
            ? application.appId
            : application.desktopFileName);
    // Another window of the application may name a file that is there.
    for (auto window = application.windows.cbegin();
         path.isEmpty() && window != application.windows.cend(); ++window)
    {
        path = desktopFilePath(withDesktopEnding(window->desktopFileName));
    }
    return path.isEmpty() ? QString{} : QFileInfo(path).absoluteFilePath();
}

QVariantList DockModel::panelEntriesForIds(const QStringList &appIds) const
{
    const QSet<QString> requested(appIds.cbegin(), appIds.cend());
    QVariantList entries;
    for (const QVariant &entry : panelEntries(QStringLiteral("launcher")))
    {
        if (requested.contains(entry.toMap().value(QStringLiteral("appId")).toString()))
        {
            entries.append(entry);
        }
    }
    return entries;
}

DockModel::ActivationOutcome DockModel::activateApplicationOutcome(
    const QString &appId)
{
    const int row = indexForApplication(appId);
    if (row < 0)
    {
        return ActivationOutcome::UnknownEntry;
    }

    if (m_items.at(row).windows.isEmpty())
    {
        // A missing program or an untrusted desktop file fails at once; a
        // start KDE's launcher accepted is a request (see launchFinished()).
        return launch(row) ? ActivationOutcome::LaunchRequested
                           : ActivationOutcome::Failed;
    }
    // Raising a window is a request to the compositor with no reply.
    activate(row);
    return ActivationOutcome::ActivationRequested;
}

bool DockModel::activateApplication(const QString &appId)
{
    const ActivationOutcome outcome = activateApplicationOutcome(appId);
    return outcome == ActivationOutcome::LaunchRequested
        || outcome == ActivationOutcome::ActivationRequested;
}

bool DockModel::activateApplicationWindow(const QString &appId, const QString &windowId)
{
    return requestApplicationWindowAction(appId, windowId, QStringLiteral("activate"));
}

bool DockModel::requestApplicationWindowAction(
    const QString &appId, const QString &windowId, const QString &action)
{
    const int row = indexForApplication(appId);
    if (row < 0 || windowId.isEmpty())
    {
        return false;
    }

    const DockApplication &application = m_items.at(row);
    for (const WindowItem &window : application.windows)
    {
        if (window.internalId == windowId)
        {
            const bool allowed = action == QStringLiteral("activate") ? window.canActivate
                : action == QStringLiteral("minimize") ? window.canMinimize && !window.minimized
                : action == QStringLiteral("restore") ? window.canMinimize && window.minimized
                : action == QStringLiteral("close") && window.canClose;
            if (!allowed)
            {
                return false;
            }
            requestAction(windowId, action);
            return true;
        }
    }
    return false;
}

QVariantMap DockModel::desktopEntryActions(const QString &desktopPath)
{
    const auto service = launchableService(desktopPath);
    QVariantList actions;
    if (service)
    {
        for (const auto &action : service->actions())
        {
            if (visibleDesktopAction(action))
            {
                actions.append(QVariantMap{
                    {QStringLiteral("id"), action.name()},
                    {QStringLiteral("text"), action.text()},
                    {QStringLiteral("iconName"), action.icon()}});
            }
        }
    }
    return {{QStringLiteral("canNewInstance"), bool(service)},
            {QStringLiteral("desktopActions"), actions}};
}

bool DockModel::launchDesktopEntry(const QString &desktopPath, const QString &actionName)
{
    const auto service = launchableService(desktopPath);
    if (!service)
    {
        return false;
    }
    KIO::ApplicationLauncherJob *job = nullptr;
    if (actionName.isEmpty())
    {
        job = new KIO::ApplicationLauncherJob(service, this);
    }
    else
    {
        for (const auto &action : service->actions())
        {
            if (action.name() == actionName && visibleDesktopAction(action))
            {
                job = new KIO::ApplicationLauncherJob(action, this);
                break;
            }
        }
    }
    if (!job)
    {
        return false;
    }
    startWithDialogs(job);
    return true;
}

bool DockModel::minimizeApplication(const QString &appId)
{
    const int row = indexForApplication(appId);
    if (row < 0 || m_items.at(row).windows.isEmpty())
    {
        return false;
    }

    toggleMinimized(row);
    return true;
}

bool DockModel::closeApplication(const QString &appId)
{
    const int row = indexForApplication(appId);
    if (row < 0 || m_items.at(row).windows.isEmpty())
    {
        return false;
    }

    close(row);
    return true;
}

bool DockModel::closeAllApplication(const QString &appId)
{
    const int row = indexForApplication(appId);
    if (row < 0 || m_items.at(row).windows.isEmpty())
    {
        return false;
    }

    closeAll(row);
    return true;
}

bool DockModel::togglePinnedApplication(const QString &appId)
{
    const int row = indexForApplication(appId);
    if (row < 0)
    {
        return false;
    }

    const bool pinned = m_items.at(row).pinned;
    if (!pinned && pinnedCount() >= ArchDock::edgePanelIconLimit)
    {
        return false;
    }
    togglePinned(row);
    return true;
}

bool DockModel::moveApplicationBefore(const QString &appId, const QString &beforeAppId)
{
    const int from = indexForApplication(appId);
    if (from < 0)
    {
        return false;
    }

    int to = beforeAppId.isEmpty() ? m_items.size() - 1 : indexForApplication(beforeAppId);
    if (to < 0)
    {
        return false;
    }

    if (!beforeAppId.isEmpty() && from < to)
    {
        --to;
    }

    move(from, to);
    return true;
}

QVariantList DockModel::folderEntriesForApplication(const QString &appId) const
{
    return folderEntries(indexForApplication(appId));
}

void DockModel::move(int from, int to)
{
    if (from < 0 || to < 0 || from >= m_items.size() || to >= m_items.size() || from == to)
    {
        return;
    }

    QStringList order;
    order.reserve(m_items.size());
    for (const DockApplication &application : m_items)
    {
        order.append(application.appId);
    }

    order.move(from, to);
    for (const QString &appId : std::as_const(m_order))
    {
        if (!order.contains(appId))
        {
            order.append(appId);
        }
    }

    m_order = order;
    savePinnedApplications();
    rebuild();
}

QString DockModel::desktopFileNamedByWindow(const WindowItem &window)
{
    const auto known = [this](const QString &name)
    {
        const QString id = normalizedDesktopId(name);
        return !desktopFilePath(name).isEmpty() || !desktopFilePath(id).isEmpty() ||
            std::any_of(m_pinnedApplications.cbegin(), m_pinnedApplications.cend(),
                        [&id](const PinnedApplication &pinned) { return pinned.appId == id; });
    };
    const QString ownName = withDesktopEnding(window.desktopFileName);
    if (!ownName.isEmpty() && known(ownName))
    {
        return ownName;
    }
    // Several installed files may name one class (two versions of a program):
    // the one the user pinned is the application then.
    const QString windowClass = window.resourceClass.trimmed();
    for (const PinnedApplication &pinned : std::as_const(m_pinnedApplications))
    {
        const QString path = windowClass.isEmpty() ? QString{} : desktopFilePath(pinned.desktopFileName);
        if (!path.isEmpty() &&
            desktopEntryFields(path).windowClass.compare(windowClass, Qt::CaseInsensitive) == 0)
        {
            return pinned.desktopFileName;
        }
    }
    const QString classFile = desktopFileForResourceClass(window.resourceClass);
    if (!classFile.isEmpty() || !ownName.isEmpty())
    {
        return classFile.isEmpty() ? ownName : classFile;
    }
    // A window that gives nothing but its class: most applications' files are
    // called the same.
    const QString className = withDesktopEnding(windowClass);
    return !desktopFilePath(className).isEmpty() ? className
        : known(className) ? normalizedDesktopId(className) : QString{};
}

QString DockModel::applicationIdForWindow(const WindowItem &window)
{
    const QString desktopId = normalizedDesktopId(desktopFileNamedByWindow(window));
    if (!desktopId.isEmpty())
    {
        return desktopId;
    }

    const QString resourceClass = window.resourceClass.trimmed().toLower();
    return withoutStatusPrefix(
        resourceClass.isEmpty() ? window.resourceName.trimmed().toLower() : resourceClass);
}

QString DockModel::desktopFileNameForWindow(const WindowItem &window, const QString &pinnedFileName)
{
    // The file system tells capital letters from small ones, so the file is
    // looked for by its real name; the small-letter id finds one whose
    // window names it in another case.
    for (const QString &name : {pinnedFileName, desktopFileNamedByWindow(window)})
    {
        if (!desktopFilePath(name).isEmpty())
        {
            return name;
        }
    }
    return normalizedDesktopId(window.desktopFileName);
}

QString DockModel::folderPath(const DockApplication &application)
{
    static const QString prefix = QStringLiteral("file:");
    if (!application.appId.startsWith(prefix))
    {
        return {};
    }

    const QFileInfo fileInfo(application.appId.mid(prefix.size()));
    if (!ArchDock::NetworkDrives::instance().answers(fileInfo.filePath()) || !fileInfo.isDir())
    {
        return {};
    }
    return fileInfo.canonicalFilePath();
}

QString DockModel::normalizedDesktopId(const QString &identifier)
{
    QString desktopId = QFileInfo(identifier.trimmed()).fileName();
    if (desktopId.isEmpty())
    {
        return {};
    }

    if (!desktopId.endsWith(QStringLiteral(".desktop"), Qt::CaseInsensitive))
    {
        desktopId += QStringLiteral(".desktop");
    }

    return withoutStatusPrefix(desktopId.toLower());
}

QString DockModel::desktopFileForResourceClass(const QString &resourceClass)
{
    const QString normalizedResourceClass = resourceClass.trimmed().toLower();
    if (normalizedResourceClass.isEmpty())
    {
        return {};
    }

    const auto cached = m_desktopFileByResourceClass.constFind(normalizedResourceClass);
    if (cached != m_desktopFileByResourceClass.cend())
    {
        return cached.value();
    }

    const QStringList applicationDirectories = QStandardPaths::locateAll(
        QStandardPaths::GenericDataLocation,
        QStringLiteral("applications"),
        QStandardPaths::LocateDirectory);
    // A file kept out of the menus (a handler beside the application's own)
    // names the window only where no shown one does. One of the same name in
    // a later folder is the file it stands in for, not another one.
    QString hiddenFile;
    for (const QString &applicationDirectory : applicationDirectories)
    {
        QDirIterator entries(
            applicationDirectory,
            {QStringLiteral("*.desktop")},
            QDir::Files,
            QDirIterator::Subdirectories);
        while (entries.hasNext())
        {
            const QString desktopFilePath = entries.next();
            QSettings desktopEntry(desktopFilePath, QSettings::IniFormat);
            desktopEntry.beginGroup(QStringLiteral("Desktop Entry"));
            const QString startupWmClass = desktopEntry.value(
                QStringLiteral("StartupWMClass")).toString().trimmed().toLower();
            const bool hidden = desktopEntry.value(QStringLiteral("NoDisplay")).toBool();
            desktopEntry.endGroup();

            if (startupWmClass != normalizedResourceClass)
            {
                continue;
            }
            if (hidden || normalizedDesktopId(desktopFilePath) == normalizedDesktopId(hiddenFile))
            {
                if (hiddenFile.isEmpty())
                {
                    hiddenFile = desktopFilePath;
                }
                continue;
            }

            m_desktopFileByResourceClass.insert(normalizedResourceClass, desktopFilePath);
            return desktopFilePath;
        }
    }

    m_desktopFileByResourceClass.insert(normalizedResourceClass, hiddenFile);
    return hiddenFile;
}

void DockModel::hydrateDesktopEntry(DockApplication &application)
{
    // A pinned file: a link, too, has the name and picture it was pinned with,
    // and is no application that happens to be called the same.
    if (application.appId.startsWith(QStringLiteral("file:")))
    {
        return;
    }
    if (application.desktopFileName.isEmpty() &&
        application.appId.endsWith(QStringLiteral(".desktop")))
    {
        application.desktopFileName = application.appId;
    }

    const QString path = desktopFilePath(application.desktopFileName);
    if (path.isEmpty())
    {
        return;
    }

    const DesktopEntryFields desktopEntry = desktopEntryFields(withUsersCopy(path));
    if (!desktopEntry.name.isEmpty())
    {
        application.displayName = desktopEntry.name;
    }
    // The icon it was pinned with, or its window's, stands in only where the
    // file names none: an update of the application may name another one.
    if (!desktopEntry.icon.isEmpty())
    {
        application.defaultIconName = desktopEntry.icon;
        application.iconName = desktopEntry.icon;
    }
    if (application.launchCommand.isEmpty())
    {
        application.launchCommand = desktopEntry.exec;
    }
}

void DockModel::loadPinnedApplications()
{
    QSettings settings;
    m_order = settings.value(QStringLiteral("dock/order")).toStringList();

    const QJsonDocument customIconsDocument = QJsonDocument::fromJson(
        settings.value(QStringLiteral("dock/customIcons")).toByteArray());
    if (customIconsDocument.isObject())
    {
        const QJsonObject customIcons = customIconsDocument.object();
        for (auto iterator = customIcons.constBegin(); iterator != customIcons.constEnd(); ++iterator)
        {
            const QString iconName = iterator.value().toString().trimmed();
            if (!iconName.isEmpty())
            {
                m_legacyCustomIcons.insert(iterator.key(), iconName);
            }
        }
    }

    const QJsonDocument document = QJsonDocument::fromJson(
        settings.value(QStringLiteral("dock/pinnedApplications")).toByteArray());
    if (!document.isArray())
    {
        return;
    }

    for (const QJsonValue &value : document.array())
    {
        const QJsonObject object = value.toObject();
        const QString appId = object.value(QStringLiteral("appId")).toString();
        if (appId.isEmpty())
        {
            continue;
        }

        m_pinnedApplications.append(
            {appId,
             object.value(QStringLiteral("desktopFileName")).toString(),
             object.value(QStringLiteral("iconName")).toString(),
             object.value(QStringLiteral("displayName")).toString(),
             object.value(QStringLiteral("launchCommand")).toString()});
    }
}

void DockModel::savePinnedApplications() const
{
    QJsonArray applications;
    for (const PinnedApplication &application : m_pinnedApplications)
    {
        applications.append(
            QJsonObject{
                {QStringLiteral("appId"), application.appId},
                {QStringLiteral("desktopFileName"), application.desktopFileName},
                {QStringLiteral("iconName"), application.iconName},
                {QStringLiteral("displayName"), application.displayName},
                {QStringLiteral("launchCommand"), application.launchCommand}});
    }

    QSettings settings;
    settings.setValue(
        QStringLiteral("dock/pinnedApplications"),
        QJsonDocument(applications).toJson(QJsonDocument::Compact));
    settings.setValue(QStringLiteral("dock/order"), m_order);
    settings.sync();
}

void DockModel::rebuild(bool onlyIfChanged)
{
    QHash<QString, DockApplication> applications;
    // The open applications in the order their windows came: the hash's own
    // order is another one in every process.
    QStringList openIds;
    for (const WindowItem &window : m_windowModel.windows())
    {
        if (window.skipTaskbar)
        {
            continue;
        }
        const QString appId = applicationIdForWindow(window);
        if (appId.isEmpty())
        {
            continue;
        }

        DockApplication &application = applications[appId];
        if (application.appId.isEmpty())
        {
            application.appId = appId;
            openIds.append(appId);
            const auto pinned = std::find_if(
                m_pinnedApplications.cbegin(), m_pinnedApplications.cend(),
                [&appId](const PinnedApplication &pinnedApplication) { return pinnedApplication.appId == appId; });
            application.desktopFileName = desktopFileNameForWindow(
                window, pinned == m_pinnedApplications.cend() ? QString{} : pinned->desktopFileName);
            application.defaultIconName = window.iconName;
            application.iconName = window.iconName;
            application.displayName = window.caption;
            hydrateDesktopEntry(application);
        }
        application.windows.append(window);
    }

    for (const PinnedApplication &pinnedApplication : m_pinnedApplications)
    {
        DockApplication &application = applications[pinnedApplication.appId];
        if (application.appId.isEmpty())
        {
            application.appId = pinnedApplication.appId;
            application.desktopFileName = pinnedApplication.desktopFileName;
            application.defaultIconName = pinnedApplication.iconName;
            application.iconName = pinnedApplication.iconName;
            application.displayName = pinnedApplication.displayName;
            application.launchCommand = pinnedApplication.launchCommand;
            hydrateDesktopEntry(application);
        }
        application.pinned = true;
    }

    for (auto iterator = applications.begin(); iterator != applications.end(); ++iterator)
    {
        const auto customIcon = m_legacyCustomIcons.constFind(iterator.key());
        if (customIcon != m_legacyCustomIcons.cend())
        {
            iterator->iconName = customIcon.value();
        }
    }

    QStringList orderedIds = m_order;
    for (const PinnedApplication &application : m_pinnedApplications)
    {
        if (!orderedIds.contains(application.appId))
        {
            orderedIds.append(application.appId);
        }
    }
    for (const QString &appId : std::as_const(openIds))
    {
        if (!orderedIds.contains(appId))
        {
            orderedIds.append(appId);
        }
    }

    QList<DockApplication> items;
    items.reserve(applications.size());
    for (const QString &appId : std::as_const(orderedIds))
    {
        const auto iterator = applications.constFind(appId);
        if (iterator != applications.cend())
        {
            items.append(iterator.value());
        }
    }

    if (onlyIfChanged &&
        std::equal(items.cbegin(), items.cend(), m_items.cbegin(), m_items.cend(),
                   [](const DockApplication &now, const DockApplication &before)
                   {
                       return now.appId == before.appId && now.desktopFileName == before.desktopFileName
                           && now.iconName == before.iconName && now.displayName == before.displayName
                           && now.defaultIconName == before.defaultIconName
                           && now.launchCommand == before.launchCommand && now.pinned == before.pinned
                           && std::equal(now.windows.cbegin(), now.windows.cend(),
                                         before.windows.cbegin(), before.windows.cend(),
                                         [](const WindowItem &one, const WindowItem &other)
                                         { return one.internalId == other.internalId; });
                   }))
    {
        return;
    }

    beginResetModel();
    m_items = std::move(items);
    endResetModel();
    emit countChanged();
}

void DockModel::requestAction(const QString &internalId, const QString &action)
{
    if (!internalId.isEmpty())
    {
        emit windowActionRequested(internalId, action);
    }
}

int DockModel::preferredWindowIndex(const DockApplication &application)
{
    if (application.windows.size() < 2)
    {
        return 0;
    }

    for (int index = 0; index < application.windows.size(); ++index)
    {
        if (application.windows.at(index).active)
        {
            return index;
        }
    }

    const int next = m_nextWindowByApplication.value(application.appId, 0) % application.windows.size();
    m_nextWindowByApplication.insert(application.appId, (next + 1) % application.windows.size());
    return next;
}

int DockModel::indexForApplication(const QString &appId) const
{
    for (int index = 0; index < m_items.size(); ++index)
    {
        if (m_items.at(index).appId == appId)
        {
            return index;
        }
    }
    return -1;
}

bool DockModel::matchesPanelType(const DockApplication &application, const QString &panelType)
{
    const QString normalized = panelType.trimmed().toLower();
    const bool running = !application.windows.isEmpty();
    if (normalized == QStringLiteral("empty"))
    {
        return false;
    }
    if (normalized == QStringLiteral("launcher"))
    {
        return application.pinned;
    }
    if (normalized == QStringLiteral("tasks"))
    {
        return running;
    }
    return application.pinned || running;
}
