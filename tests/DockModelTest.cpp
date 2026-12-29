#include "DockModel.h"
#include "WindowModel.h"

#include <KSycoca>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

class DockModelTest final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void snapshotsExposeStableIdentityAndBaseData();
    void pinnedAndRunningRepresentationsShareOneIdentity();
    void freeEntriesUseCanonicalIdentity();
    void legacyCustomGlyphRemainsExplicitBaseData();
    void activationOutcomeSeparatesVerifiedLaunchFromRequest();
    void applicationEntryAndDesktopFileAreAvailableRegardlessOfPinning();
    void groupedPreviewsFollowWindowChangesAndSelectById();
    void individualActionsRevalidateMembershipAndCapability();
    void desktopActionsUseNativeValidationAndLaunch();
    void openingAnApplicationsFileStartsIt();
    void folderSnapshotsUseTheBoundedProvider();
    void onlyEntryRelevantWindowChangesRebuildTheDock();
    void windowsKeptOffTheTaskbarAreNoApplications();
    void desktopEntriesAreReadWithDesktopEntryRules();
    void capitalLettersInADesktopFileNameKeepTheApplication();
    void windowClassFindsTheDesktopFileAnUnknownAppIdHides();
    void aPinnedApplicationTakesTheWindowsOfItsClass();
    void windowIdsNeverLookLikeReadings();
    void openApplicationsStandInTheOrderTheyWereOpened();
    void aFolderIsNoApplicationsDesktopFile();
    void pinnedIconsFollowTheirDesktopFiles();
    void aPinnedApplicationShowsWhatTheMenuEditorChanged();
    void aLinkOnTheDesktopIsPinnedAsAFile();

private:
    QString writeDesktopEntry(const QString &fileName,
                              const QString &name,
                              const QString &iconName,
                              const QString &execCommand = QStringLiteral("/bin/true"));

    QTemporaryDir m_settingsDirectory;
    QTemporaryDir m_desktopDirectory;
};

void DockModelTest::initTestCase()
{
    QVERIFY(m_settingsDirectory.isValid());
    QVERIFY(m_desktopDirectory.isValid());
    QSettings::setPath(
        QSettings::NativeFormat,
        QSettings::UserScope,
        m_settingsDirectory.path());
}

void DockModelTest::cleanup()
{
    QSettings settings;
    settings.clear();
    settings.sync();
}

void DockModelTest::snapshotsExposeStableIdentityAndBaseData()
{
    WindowModel windowModel;
    WindowItem window;
    window.internalId = QStringLiteral("window-one");
    window.desktopFileName = QStringLiteral("org.example.editor.desktop");
    window.resourceClass = QStringLiteral("transient-editor");
    window.iconName = QStringLiteral("applications-development");
    window.caption = QStringLiteral("Editor");
    windowModel.setWindows({window});
    DockModel model(windowModel);

    const QVariantList entries = model.panelEntries(QStringLiteral("tasks"));
    QCOMPARE(entries.size(), 1);
    const QVariantMap entry = entries.constFirst().toMap();
    QCOMPARE(entry.value(QStringLiteral("stableIdentity")).toString(),
             QStringLiteral("desktop.org.example.editor.desktop"));
    QCOMPARE(entry.value(QStringLiteral("baseIconName")).toString(),
             entry.value(QStringLiteral("iconName")).toString());
    QCOMPARE(entry.value(QStringLiteral("baseDisplayName")).toString(),
             entry.value(QStringLiteral("displayName")).toString());
}

void DockModelTest::pinnedAndRunningRepresentationsShareOneIdentity()
{
    const QString desktopPath = writeDesktopEntry(
        QStringLiteral("org.example.shared.desktop"),
        QStringLiteral("Shared app"),
        QStringLiteral("applications-system"));
    QVERIFY(!desktopPath.isEmpty());

    WindowModel windowModel;
    DockModel model(windowModel);
    QVERIFY(model.pinUrl(QUrl::fromLocalFile(desktopPath)));
    QVariantList entries = model.panelEntries(QStringLiteral("launcher"));
    QCOMPARE(entries.size(), 1);
    const QString pinnedIdentity = entries.constFirst().toMap()
        .value(QStringLiteral("stableIdentity")).toString();

    WindowItem window;
    window.internalId = QStringLiteral("shared-window");
    window.desktopFileName = desktopPath;
    window.resourceClass = QStringLiteral("different-runtime-class");
    window.iconName = QStringLiteral("runtime-icon");
    window.caption = QStringLiteral("Running shared app");
    windowModel.setWindows({window});

    entries = model.panelEntries(QStringLiteral("hybrid"));
    QCOMPARE(entries.size(), 1);
    const QVariantMap merged = entries.constFirst().toMap();
    QCOMPARE(merged.value(QStringLiteral("stableIdentity")).toString(),
             pinnedIdentity);
    QVERIFY(merged.value(QStringLiteral("pinned")).toBool());
    QVERIFY(merged.value(QStringLiteral("running")).toBool());
}

// A free panel pins an application as its desktop entry,
// so the model must hand out one snapshot and one desktop file for any
// application it knows, whether that application is pinned globally or only
// running.
void DockModelTest::applicationEntryAndDesktopFileAreAvailableRegardlessOfPinning()
{
    const QString desktopPath = writeDesktopEntry(
        QStringLiteral("org.example.runner.desktop"),
        QStringLiteral("Runner"),
        QStringLiteral("applications-games"));
    QVERIFY(!desktopPath.isEmpty());

    WindowModel windowModel;
    DockModel model(windowModel);
    QVERIFY(model.applicationEntry(QStringLiteral("org.example.runner.desktop")).isEmpty());
    QVERIFY(model.desktopFileForApplication(QStringLiteral("org.example.runner.desktop")).isEmpty());

    WindowItem window;
    window.internalId = QStringLiteral("runner-window");
    window.desktopFileName = desktopPath;
    window.resourceClass = QStringLiteral("runner");
    window.caption = QStringLiteral("Running");
    windowModel.setWindows({window});

    const QVariantList running = model.panelEntries(QStringLiteral("tasks"));
    QCOMPARE(running.size(), 1);
    const QString appId = running.constFirst().toMap().value(QStringLiteral("appId")).toString();
    QVERIFY(!appId.isEmpty());

    const QVariantMap entry = model.applicationEntry(appId);
    QCOMPARE(entry.value(QStringLiteral("appId")).toString(), appId);
    QVERIFY(entry.value(QStringLiteral("running")).toBool());
    QVERIFY(!entry.value(QStringLiteral("pinned")).toBool());
    QCOMPARE(entry.value(QStringLiteral("stableIdentity")),
             running.constFirst().toMap().value(QStringLiteral("stableIdentity")));
    QCOMPARE(model.desktopFileForApplication(appId),
             QFileInfo(desktopPath).absoluteFilePath());
}

void DockModelTest::groupedPreviewsFollowWindowChangesAndSelectById()
{
    WindowModel source;
    DockModel model(source);
    QSignalSpy actions(&model, &DockModel::windowActionRequested);
    WindowItem first;
    first.internalId = QStringLiteral("first-window");
    first.desktopFileName = QStringLiteral("org.example.group.desktop");
    first.caption = QStringLiteral("First document");
    first.canActivate = true;
    WindowItem second = first;
    second.internalId = QStringLiteral("second-window");
    second.caption = QStringLiteral("Second document");
    second.minimized = true;
    source.setWindows({first, second});
    QCOMPARE(model.rowCount(), 1);
    const QString appId = model.data(model.index(0), DockModel::AppIdRole).toString();
    auto previews = [&model, &appId] {
        return model.applicationEntry(appId).value("windowPreviews").toList();
    };
    QCOMPARE(previews().size(), 2);
    QCOMPARE(model.data(model.index(0), DockModel::WindowPreviewsRole).toList(), previews());
    QVERIFY(previews().at(1).toMap().value("minimized").toBool());
    QVERIFY(model.activateApplicationWindow(appId, second.internalId));
    QCOMPARE(actions.size(), 1);
    QCOMPARE(actions.at(0).at(0).toString(), second.internalId);
    QCOMPARE(actions.at(0).at(1).toString(), QStringLiteral("activate"));
    second.caption = QStringLiteral("Renamed document");
    QVERIFY(source.updateWindow(second));
    QCOMPARE(previews().at(1).toMap().value("title").toString(), second.caption);
    QVERIFY(source.removeWindow(first.internalId));
    QCOMPARE(previews().size(), 1);
    QCOMPARE(previews().first().toMap().value("windowId").toString(), second.internalId);
    QVERIFY(!model.activateApplicationWindow(appId, first.internalId));
    QCOMPARE(actions.size(), 1);
    QVERIFY(source.removeWindow(second.internalId));
    QVERIFY(previews().isEmpty());
    QVERIFY(!model.activateApplicationWindow(appId, second.internalId));
    QCOMPARE(actions.size(), 1);
}

void DockModelTest::individualActionsRevalidateMembershipAndCapability()
{
    WindowModel source;
    DockModel model(source);
    QSignalSpy actions(&model, &DockModel::windowActionRequested);
    WindowItem first;
    first.internalId = QStringLiteral("first");
    first.desktopFileName = QStringLiteral("org.example.group.desktop");
    first.canActivate = first.canMinimize = first.canClose = true;
    WindowItem second = first;
    second.internalId = QStringLiteral("second");
    WindowItem other = first;
    other.internalId = QStringLiteral("other");
    other.desktopFileName = QStringLiteral("org.example.other.desktop");
    source.setWindows({first, second, other});
    QString appId;
    for (const auto &value : model.panelEntries(QStringLiteral("tasks")))
        if (value.toMap().value("windowIds").toStringList().contains(first.internalId))
            appId = value.toMap().value("appId").toString();
    QVERIFY(!appId.isEmpty());
    for (const auto &action : {QStringLiteral("activate"), QStringLiteral("minimize"), QStringLiteral("close")})
    {
        QVERIFY(model.requestApplicationWindowAction(appId, second.internalId, action));
        QCOMPARE(actions.last().at(0).toString(), second.internalId);
        QCOMPARE(actions.last().at(1).toString(), action);
    }
    QVERIFY(!model.requestApplicationWindowAction(appId, second.internalId, QStringLiteral("restore")));
    second.minimized = true;
    QVERIFY(source.updateWindow(second));
    QVERIFY(model.requestApplicationWindowAction(appId, second.internalId, QStringLiteral("restore")));
    QCOMPARE(actions.last().at(0).toString(), second.internalId);
    QCOMPARE(actions.last().at(1).toString(), QStringLiteral("restore"));
    const auto dispatched = actions.size();
    QVERIFY(!model.requestApplicationWindowAction(appId, second.internalId, QStringLiteral("minimize")));
    QVERIFY(!model.requestApplicationWindowAction(appId, other.internalId, QStringLiteral("close")));
    QVERIFY(!model.requestApplicationWindowAction(appId, second.internalId, QStringLiteral("unknown")));
    second.canActivate = second.canMinimize = second.canClose = false;
    QVERIFY(source.updateWindow(second));
    for (const auto &action : {QStringLiteral("activate"), QStringLiteral("minimize"),
                              QStringLiteral("restore"), QStringLiteral("close")})
        QVERIFY(!model.requestApplicationWindowAction(appId, second.internalId, action));
    QVERIFY(source.removeWindow(second.internalId));
    QVERIFY(!model.requestApplicationWindowAction(appId, second.internalId, QStringLiteral("close")));
    QVERIFY(!model.requestApplicationWindowAction(QStringLiteral("missing"), first.internalId, QStringLiteral("activate")));
    QCOMPARE(actions.size(), dispatched);
    const auto transient = model.applicationEntry(appId);
    QVERIFY(!transient.value("canNewInstance").toBool());
    QVERIFY(!transient.value("canPin").toBool());
    QVERIFY(transient.value("desktopActions").toList().isEmpty());
    QVERIFY(!transient.value("canOpenWith").toBool());
}

void DockModelTest::desktopActionsUseNativeValidationAndLaunch()
{
    const QString mainMarker = m_desktopDirectory.filePath(QStringLiteral("main-launched"));
    const QString actionMarker = m_desktopDirectory.filePath(QStringLiteral("action-launched"));
    const QString path = writeDesktopEntry(QStringLiteral("org.example.actions.desktop"),
        QStringLiteral("Actions"), QStringLiteral("applications-system"),
        QStringLiteral("/usr/bin/touch \"%1\"").arg(mainMarker));
    QVERIFY(!path.isEmpty());
    QFile file(path);
    QVERIFY(file.open(QIODevice::Append));
    file.write(QStringLiteral(
        "Actions=WriteNote;Hidden;Empty;\n"
        "[Desktop Action WriteNote]\nName=Write note\nExec=/usr/bin/touch \"%1\"\n"
        "[Desktop Action Hidden]\nName=Hidden\nExec=/bin/true\nNoDisplay=true\n"
        "[Desktop Action Empty]\nName=Empty\n").arg(actionMarker).toUtf8());
    file.close();
    WindowModel source;
    DockModel model(source);
    QVERIFY(!DockModel::desktopEntryActions(path).value("canNewInstance").toBool());
    QVERIFY(!model.launchDesktopEntry(path, QString{}));
    QVERIFY(file.setPermissions(file.permissions() | QFileDevice::ExeOwner));
    const auto metadata = DockModel::desktopEntryActions(path);
    QVERIFY(metadata.value("canNewInstance").toBool());
    const auto actions = metadata.value("desktopActions").toList();
    QCOMPARE(actions.size(), 1);
    QCOMPARE(actions.first().toMap().value("id").toString(), QStringLiteral("WriteNote"));
    QVERIFY(!actions.first().toMap().contains("exec"));
    QVERIFY(!model.launchDesktopEntry(path, QStringLiteral("Hidden")));
    QVERIFY(!model.launchDesktopEntry(path, QStringLiteral("Empty")));
    QVERIFY(!model.launchDesktopEntry(path, QStringLiteral("unknown")));
    QVERIFY(model.launchDesktopEntry(path, QString{}));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(mainMarker), 5000);
    QVERIFY(model.launchDesktopEntry(path, QStringLiteral("WriteNote")));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(actionMarker), 5000);
    // Resolve again at dispatch: a removed desktop action must not run.
    QCOMPARE(writeDesktopEntry(QStringLiteral("org.example.actions.desktop"),
        QStringLiteral("Actions"), QStringLiteral("applications-system")), path);
    QVERIFY(DockModel::desktopEntryActions(path).value("desktopActions").toList().isEmpty());
    QVERIFY(!model.launchDesktopEntry(path, QStringLiteral("WriteNote")));
}

// An icon a panel holds itself is the address of its desktop file. A click on
// it starts the application; asking which application opens the file is a
// choice of its own, offered wherever there is a file to open.
void DockModelTest::openingAnApplicationsFileStartsIt()
{
    const QString marker = m_desktopDirectory.filePath(QStringLiteral("opened"));
    const QString path = writeDesktopEntry(QStringLiteral("org.example.opened.desktop"),
        QStringLiteral("Opened"), QStringLiteral("applications-system"),
        QStringLiteral("/usr/bin/touch \"%1\"").arg(marker));
    QVERIFY(!path.isEmpty());
    QFile file(path);
    QVERIFY(file.setPermissions(file.permissions() | QFileDevice::ExeOwner));
    WindowModel source;
    DockModel model(source);
    QVERIFY(model.openUrl(QUrl::fromLocalFile(path)));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(marker), 5000);
    QVERIFY(!model.openUrl(QUrl{}));
    QVERIFY(!model.openUrlWith(QUrl{}));

    QVERIFY(model.pinUrl(QUrl::fromLocalFile(m_desktopDirectory.path())));
    const auto folder = model.panelEntries(QStringLiteral("launcher")).constLast().toMap();
    QVERIFY(folder.value(QStringLiteral("isFolder")).toBool());
    QVERIFY(folder.value(QStringLiteral("canOpenWith")).toBool());
}

void DockModelTest::folderSnapshotsUseTheBoundedProvider()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    for (int index = 0; index < 52; ++index)
    {
        QFile file(folder.filePath(QString::number(index) + QStringLiteral(".txt")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("document\n");
    }
    WindowModel windows;
    DockModel model(windows);
    QVERIFY(model.pinUrl(QUrl::fromLocalFile(folder.path())));
    const auto entry = model.panelEntries(QStringLiteral("launcher")).first().toMap();
    QVERIFY(entry.value(QStringLiteral("isFolder")).toBool());
    const auto children = model.folderEntriesForApplication(entry.value(QStringLiteral("appId")).toString());
    QCOMPARE(children.size(), 48);
    for (const auto &value : children)
    {
        const auto child = value.toMap();
        QVERIFY(child.value(QStringLiteral("id")).toString().startsWith(QStringLiteral("folder-child:file:")));
        QVERIFY(child.value(QStringLiteral("url")).toUrl().isLocalFile());
        QVERIFY(child.value(QStringLiteral("selectable")).toBool());
    }
    QVERIFY(model.folderEntriesForApplication(QStringLiteral("unknown")).isEmpty());
}

// The Trash, Home or a "Link to Location" on the desktop is a desktop file that
// starts no application: pinned, it is opened as the file it is.
void DockModelTest::aLinkOnTheDesktopIsPinnedAsAFile()
{
    const auto write = [this](const QString &name, const QByteArray &text)
    {
        QFile file(m_desktopDirectory.filePath(name));
        return file.open(QIODevice::WriteOnly) && file.write(text) == text.size() ? QUrl::fromLocalFile(file.fileName()) : QUrl{};
    };
    const QUrl link = write(QStringLiteral("trash.desktop"),
                            "[Desktop Entry]\nType=Link\nName=Rubbish\nIcon=user-trash-full\nURL=trash:/\n");
    const QUrl unnamed = write(QStringLiteral("Somewhere.desktop"), "[Desktop Entry]\nType=Link\nURL=file:///tmp\n");
    const QUrl nothing = write(QStringLiteral("nothing.desktop"), "[Desktop Entry]\nType=Application\nName=Nothing\n");
    QVERIFY(link.isValid() && unnamed.isValid() && nothing.isValid());
    WindowModel windows;
    DockModel model(windows);
    QVERIFY(model.hasRoomToPin({link, unnamed}));
    QVERIFY(model.pinUrl(link));
    QVERIFY(model.pinUrl(link));
    QVERIFY(model.pinUrl(unnamed));
    QVERIFY(!model.pinUrl(nothing));
    const QVariantList entries = model.panelEntries(QStringLiteral("launcher"));
    QCOMPARE(entries.size(), 2);
    const QVariantMap entry = entries.first().toMap();
    QCOMPARE(entry.value(QStringLiteral("appId")).toString(), model.applicationIdForUrl(link));
    QCOMPARE(entry.value(QStringLiteral("displayName")).toString(), QStringLiteral("Rubbish"));
    QCOMPARE(entry.value(QStringLiteral("iconName")).toString(), QStringLiteral("user-trash-full"));
    QVERIFY(!entry.value(QStringLiteral("isFolder")).toBool());
    QCOMPARE(model.urlForApplicationId(model.applicationIdForUrl(link)), link);
    QCOMPARE(entries.last().toMap().value(QStringLiteral("displayName")).toString(), QStringLiteral("Somewhere"));

    // An application whose file is called the same is another thing.
    const QByteArray dataHome = qgetenv("XDG_DATA_HOME");
    const auto restore = qScopeGuard([&]
    {
        if (dataHome.isNull())
            qunsetenv("XDG_DATA_HOME");
        else
            qputenv("XDG_DATA_HOME", dataHome);
    });
    const QDir own(m_desktopDirectory.filePath(QStringLiteral("own-data")));
    QVERIFY(own.mkpath(QStringLiteral("applications")));
    qputenv("XDG_DATA_HOME", own.path().toUtf8());
    QFile application(own.filePath(QStringLiteral("applications/trash.desktop")));
    QVERIFY(application.open(QIODevice::WriteOnly));
    application.write("[Desktop Entry]\nType=Application\nName=Bin emptier\nIcon=edit-clear\nExec=/bin/true\n");
    application.close();
    DockModel restarted(windows);
    const QVariantMap kept = restarted.panelEntries(QStringLiteral("launcher")).first().toMap();
    QCOMPARE(kept.value(QStringLiteral("displayName")).toString(), QStringLiteral("Rubbish"));
    QCOMPARE(kept.value(QStringLiteral("iconName")).toString(), QStringLiteral("user-trash-full"));
    QCOMPARE(kept.value(QStringLiteral("desktopFileName")).toString(), QString{});
    QVERIFY(kept.value(QStringLiteral("stableIdentity")).toString().startsWith(QStringLiteral("free.")));
}

void DockModelTest::freeEntriesUseCanonicalIdentity()
{
    const QString folderPath = m_desktopDirectory.filePath(
        QStringLiteral("folder"));
    QVERIFY(QDir().mkpath(folderPath));
    QFile metadata(folderPath + QStringLiteral("/.directory"));
    QVERIFY(metadata.open(QIODevice::WriteOnly));
    metadata.write("[Desktop Entry]\nIcon=folder-documents\n");
    metadata.close();
    WindowModel windowModel;
    DockModel model(windowModel);
    QVERIFY(model.pinUrl(QUrl::fromLocalFile(folderPath)));

    const QVariantList entries = model.panelEntries(QStringLiteral("launcher"));
    QCOMPARE(entries.size(), 1);
    QCOMPARE(entries.constFirst().toMap().value(QStringLiteral("iconName")).toString(),
             QStringLiteral("folder-documents"));
    QVERIFY(entries.constFirst().toMap()
        .value(QStringLiteral("stableIdentity")).toString()
        .startsWith(QStringLiteral("free.sha256-")));
}

void DockModelTest::legacyCustomGlyphRemainsExplicitBaseData()
{
    const QByteArray legacyBytes = QJsonDocument(QJsonObject{
        {QStringLiteral("legacy-custom-glyph"),
         QStringLiteral("utilities-terminal")},
    }).toJson(QJsonDocument::Compact);
    QSettings settings;
    settings.setValue(QStringLiteral("dock/customIcons"), legacyBytes);
    settings.sync();

    WindowModel windowModel;
    WindowItem window;
    window.internalId = QStringLiteral("legacy-window");
    window.resourceClass = QStringLiteral("legacy-custom-glyph");
    window.iconName = QStringLiteral("applications-system");
    window.caption = QStringLiteral("Legacy custom glyph");
    windowModel.setWindows({window});
    DockModel model(windowModel);

    const QVariantMap entry = model.panelEntries(
        QStringLiteral("tasks")).constFirst().toMap();
    QCOMPARE(entry.value(QStringLiteral("baseIconName")).toString(),
             QStringLiteral("utilities-terminal"));
    QCOMPARE(entry.value(QStringLiteral("iconName")).toString(),
             QStringLiteral("utilities-terminal"));

    model.pin(0);
    settings.sync();
    QCOMPARE(settings.value(QStringLiteral("dock/customIcons")).toByteArray(),
             legacyBytes);
}

// A click asks for an activation. Only a started process is a
// verified success; raising a window is a request the compositor never answers,
// and it may never be reported as a launch that succeeded.
void DockModelTest::activationOutcomeSeparatesVerifiedLaunchFromRequest()
{
    // Pinned applications start through KDE's launcher, like Plasma's own
    // launchers: it honours Terminal=, Path= and D-Bus activation, gives the
    // application its own systemd scope (so it outlives Arch Dock) and only
    // runs desktop files KDE trusts. Files outside the application folders
    // must be executable to be trusted.
    const QString marker = m_desktopDirectory.filePath(QStringLiteral("launched-marker"));
    const QString launchable = writeDesktopEntry(
        QStringLiteral("org.example.launchable.desktop"),
        QStringLiteral("Launchable"),
        QStringLiteral("applications-system"),
        QStringLiteral("/usr/bin/touch \"%1\"").arg(marker));
    QVERIFY(!launchable.isEmpty());
    const QString broken = writeDesktopEntry(
        QStringLiteral("org.example.broken.desktop"),
        QStringLiteral("Broken"),
        QStringLiteral("applications-system"),
        QStringLiteral("/nonexistent/arch-dock-should-not-exist"));
    QVERIFY(!broken.isEmpty());
    const QString untrusted = writeDesktopEntry(
        QStringLiteral("org.example.untrusted.desktop"),
        QStringLiteral("Untrusted"),
        QStringLiteral("applications-system"),
        QStringLiteral("/usr/bin/touch \"%1-untrusted\"").arg(marker));
    QVERIFY(!untrusted.isEmpty());
    for (const QString &path : {launchable, broken})
    {
        QFile file(path);
        QVERIFY(file.setPermissions(file.permissions() | QFileDevice::ExeOwner));
    }

    WindowModel windowModel;
    DockModel model(windowModel);
    QVERIFY(model.pinUrl(QUrl::fromLocalFile(launchable)));
    QVERIFY(model.pinUrl(QUrl::fromLocalFile(broken)));
    QVERIFY(model.pinUrl(QUrl::fromLocalFile(untrusted)));

    QHash<QString, QString> ids;
    for (const QVariant &value : model.panelEntries(QStringLiteral("launcher")))
    {
        const QVariantMap entry = value.toMap();
        ids.insert(entry.value(QStringLiteral("displayName")).toString(),
                   entry.value(QStringLiteral("appId")).toString());
    }
    QCOMPARE(ids.size(), 3);
    const QString launchableId = ids.value(QStringLiteral("Launchable"));
    const QString brokenId = ids.value(QStringLiteral("Broken"));
    const QString untrustedId = ids.value(QStringLiteral("Untrusted"));

    // KDE's launcher starts the program asynchronously: the click is a
    // request, and the program really runs.
    QSignalSpy finished(&model, &DockModel::launchFinished);
    QCOMPARE(model.activateApplicationOutcome(launchableId),
             DockModel::ActivationOutcome::LaunchRequested);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(marker), 5000);
    // The launcher confirms the start; that confirmation is what the applet
    // waits for before it plays a launch animation.
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.constFirst().at(0).toString(), launchableId);
    QVERIFY(finished.constFirst().at(1).toBool());
    // A program that is not there is a verified failure, reported at once.
    QCOMPARE(model.activateApplicationOutcome(brokenId),
             DockModel::ActivationOutcome::Failed);
    // A desktop file KDE does not trust is never run.
    QCOMPARE(model.activateApplicationOutcome(untrustedId),
             DockModel::ActivationOutcome::Failed);
    QTest::qWait(300);
    QVERIFY(!QFileInfo::exists(marker + QStringLiteral("-untrusted")));
    // An entry that does not exist cannot have been launched.
    QCOMPARE(model.activateApplicationOutcome(QStringLiteral("org.example.absent")),
             DockModel::ActivationOutcome::UnknownEntry);

    // With a window present the call raises it, which the compositor never
    // confirms, so the outcome stays an explicit request.
    WindowItem window;
    window.internalId = QStringLiteral("launchable-window");
    window.desktopFileName = launchable;
    window.resourceClass = QStringLiteral("launchable");
    window.iconName = QStringLiteral("applications-system");
    window.caption = QStringLiteral("Launchable");
    windowModel.setWindows({window});
    QCOMPARE(model.activateApplicationOutcome(launchableId),
             DockModel::ActivationOutcome::ActivationRequested);

    // The historical bool contract is unchanged in every case.
    QVERIFY(model.activateApplication(launchableId));
    QVERIFY(!model.activateApplication(brokenId));
    QVERIFY(!model.activateApplication(untrustedId));
    QVERIFY(!model.activateApplication(QStringLiteral("org.example.absent")));
}

// A dragged window reports a new geometry on every frame and a terminal can
// retitle itself many times a second. The dock shows names, titles, icons and
// state, not geometry: a geometry, screen, maximized or fullscreen change must
// not rebuild every entry (and, through the backend, refresh every panel);
// a title change still must.
void DockModelTest::onlyEntryRelevantWindowChangesRebuildTheDock()
{
    WindowModel windowModel;
    WindowItem window;
    window.internalId = QStringLiteral("window-one");
    window.desktopFileName = QStringLiteral("org.example.editor.desktop");
    window.resourceClass = QStringLiteral("transient-editor");
    window.iconName = QStringLiteral("applications-development");
    window.caption = QStringLiteral("Editor");
    window.frameGeometry = QRect(10, 10, 400, 300);
    windowModel.setWindows({window});
    DockModel model(windowModel);
    QSignalSpy roles(&windowModel, &QAbstractItemModel::dataChanged);
    QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
    QSignalSpy counts(&model, &DockModel::countChanged);

    for (int step = 1; step <= 30; ++step)
    {
        window.frameGeometry.moveTo(10 + step, 10 + step);
        QVERIFY(windowModel.updateWindow(window));
    }
    window.maximized = true;
    QVERIFY(windowModel.updateWindow(window));
    window.screenIndex = 1;
    QVERIFY(windowModel.updateWindow(window));
    // Another virtual desktop in use: the dock shows none of that either.
    window.onCurrentDesktop = false;
    QVERIFY(windowModel.updateWindow(window));
    QCOMPARE(resets.count(), 0);
    QCOMPARE(counts.count(), 0);
    // The window model names only the role that changed.
    QCOMPARE(roles.count(), 33);
    QCOMPARE(roles.first().at(2).value<QList<int>>(),
             QList<int>{WindowModel::FrameGeometryRole});

    window.caption = QStringLiteral("Editor - changed");
    QVERIFY(windowModel.updateWindow(window));
    QCOMPARE(resets.count(), 1);
    QCOMPARE(model.panelEntries(QStringLiteral("tasks")).constFirst().toMap()
                 .value(QStringLiteral("windowTitles")).toStringList(),
             QStringList{QStringLiteral("Editor - changed")});
}

// What KWin keeps off the taskbar (KRunner, a launcher's or a notification's
// overlay, a tool window) is no application here either, nor one more window
// of an open application; it is as soon as KWin puts it there.
void DockModelTest::windowsKeptOffTheTaskbarAreNoApplications()
{
    WindowModel windowModel;
    WindowItem editor;
    editor.internalId = QStringLiteral("window-one");
    editor.desktopFileName = QStringLiteral("org.example.editor");
    editor.caption = QStringLiteral("Editor");
    WindowItem tool = editor;
    tool.internalId = QStringLiteral("window-tool");
    tool.caption = QStringLiteral("Colours");
    tool.skipTaskbar = true;
    WindowItem runner;
    runner.internalId = QStringLiteral("window-runner");
    runner.desktopFileName = QStringLiteral("org.example.runner");
    runner.caption = QStringLiteral("Runner");
    runner.skipTaskbar = true;
    windowModel.setWindows({editor, tool});
    DockModel model(windowModel);
    windowModel.addWindow(runner);
    const auto entries = [&model] { return model.panelEntries(QStringLiteral("tasks")); };
    QCOMPARE(entries().size(), 1);
    QCOMPARE(entries().constFirst().toMap().value(QStringLiteral("windowCount")).toInt(), 1);
    // The windows themselves stay known: they may lie over a panel.
    QCOMPARE(windowModel.windows().size(), 3);

    tool.skipTaskbar = false;
    QVERIFY(windowModel.updateWindow(tool));
    QCOMPARE(entries().size(), 1);
    QCOMPARE(entries().constFirst().toMap().value(QStringLiteral("windowCount")).toInt(), 2);
    runner.skipTaskbar = false;
    QVERIFY(windowModel.updateWindow(runner));
    QCOMPARE(entries().size(), 2);
}

// Desktop entries follow the Desktop Entry rules, not a generic INI reader's:
// that one returned a name containing a comma as a two-item list (read back
// as an empty name) and cut a value at a semicolon.
void DockModelTest::desktopEntriesAreReadWithDesktopEntryRules()
{
    const QString path = writeDesktopEntry(
        QStringLiteral("org.example.punctuation.desktop"),
        QStringLiteral("Foo, the Bar; and more"),
        QStringLiteral("applications-system"));
    QVERIFY(!path.isEmpty());
    WindowModel windowModel;
    DockModel model(windowModel);
    QVERIFY(model.pinUrl(QUrl::fromLocalFile(path)));
    const QVariantList entries = model.panelEntries(QStringLiteral("launcher"));
    QCOMPARE(entries.size(), 1);
    const QVariantMap entry = entries.constFirst().toMap();
    QCOMPARE(entry.value(QStringLiteral("displayName")).toString(),
             QStringLiteral("Foo, the Bar; and more"));
    QCOMPARE(entry.value(QStringLiteral("iconName")).toString(),
             QStringLiteral("applications-system"));
}

// An application whose desktop file has capital letters in its name is found
// by that name while it runs, pinned or not.
void DockModelTest::capitalLettersInADesktopFileNameKeepTheApplication()
{
    QTemporaryDir data;
    QVERIFY(data.isValid() && QDir(data.path()).mkpath(QStringLiteral("applications")));
    const QByteArray dataHome = qgetenv("XDG_DATA_HOME");
    const auto restore = qScopeGuard([&dataHome]
    {
        if (dataHome.isNull())
            qunsetenv("XDG_DATA_HOME");
        else
            qputenv("XDG_DATA_HOME", dataHome);
    });
    qputenv("XDG_DATA_HOME", data.path().toUtf8());
    // Installed as `fileName`; where it is.
    const auto install = [&](const QString &fileName, const QString &name, const QByteArray &more = {})
    {
        const QString made = writeDesktopEntry(fileName, name, QStringLiteral("applications-system"));
        const QString path = data.filePath(QStringLiteral("applications/") + fileName);
        QFile file(path);
        if (made.isEmpty() || !QFile::rename(made, path) || !file.open(QIODevice::Append))
            return QString{};
        file.write(more);
        file.setPermissions(file.permissions() | QFileDevice::ExeOwner);
        return path;
    };
    const auto windowOf = [](const QString &id, const QString &desktopFileName, const QString &resourceClass)
    {
        WindowItem window;
        window.internalId = id;
        window.desktopFileName = desktopFileName;
        window.resourceClass = resourceClass;
        window.caption = QStringLiteral("Title of ") + id;
        return window;
    };
    const QString capital = install(QStringLiteral("ArchDockTest.Capital.desktop"), QStringLiteral("Capital"));
    const QString small = install(QStringLiteral("archdocktest.small.desktop"), QStringLiteral("Small"));
    const QString classed = install(QStringLiteral("ArchDockTest.Classed.desktop"), QStringLiteral("Classed"),
                                    "StartupWMClass=ArchDockTest-Class\n");
    QVERIFY(!capital.isEmpty() && !small.isEmpty() && !classed.isEmpty());
    // Pinned from a folder that is no applications folder.
    const QString outside = writeDesktopEntry(
        QStringLiteral("ArchDockTest.Outside.desktop"), QStringLiteral("Outside"),
        QStringLiteral("applications-system"));
    QVERIFY(!outside.isEmpty());

    WindowModel windowModel;
    DockModel model(windowModel);
    QVERIFY(model.pinUrl(QUrl::fromLocalFile(outside)));
    windowModel.setWindows({
        windowOf(QStringLiteral("capital"), QStringLiteral("ArchDockTest.Capital"), QStringLiteral("capital")),
        windowOf(QStringLiteral("small"), QStringLiteral("ArchDockTest.Small"), QStringLiteral("small")),
        windowOf(QStringLiteral("classed"), QString{}, QStringLiteral("ArchDockTest-Class")),
        windowOf(QStringLiteral("outside"), QStringLiteral("ArchDockTest.Outside"), QStringLiteral("outside"))});
    const QList<std::pair<QString, QString>> expected{
        {QStringLiteral("Capital"), capital}, {QStringLiteral("Small"), small},
        {QStringLiteral("Classed"), classed}, {QStringLiteral("Outside"), outside}};
    for (const auto &[name, path] : expected)
    {
        const QString appId = QFileInfo(path).fileName().toLower();
        const QVariantMap entry = model.applicationEntry(appId);
        QVERIFY2(entry.value(QStringLiteral("running")).toBool(), qPrintable(name));
        QCOMPARE(entry.value(QStringLiteral("displayName")).toString(), name);
        QCOMPARE(model.desktopFileForApplication(appId), QFileInfo(path).absoluteFilePath());
        QVERIFY(entry.value(QStringLiteral("canPin")).toBool());
        QCOMPARE(entry.value(QStringLiteral("stableIdentity")).toString(), QStringLiteral("desktop.") + appId);
    }
    const QString capitalId = QStringLiteral("archdocktest.capital.desktop");
    QVERIFY(model.applicationEntry(capitalId).value(QStringLiteral("canNewInstance")).toBool());

    // Pinned from its running icon, it keeps both once it has closed.
    QVERIFY(model.togglePinnedApplication(capitalId));
    for (int running = 1; running >= 0; --running)
    {
        const QVariantMap entry = model.applicationEntry(capitalId);
        QVERIFY(entry.value(QStringLiteral("pinned")).toBool());
        QCOMPARE(entry.value(QStringLiteral("running")).toBool(), running == 1);
        QCOMPARE(entry.value(QStringLiteral("displayName")).toString(), QStringLiteral("Capital"));
        QVERIFY(entry.value(QStringLiteral("canNewInstance")).toBool());
        windowModel.setWindows({});
    }
}

// An application may name its windows differently from its desktop file and
// say so with StartupWMClass; one installed later is found as well.
void DockModelTest::windowClassFindsTheDesktopFileAnUnknownAppIdHides()
{
    QTemporaryDir data;
    QVERIFY(data.isValid() && QDir(data.path()).mkpath(QStringLiteral("applications")));
    const QByteArray dataHome = qgetenv("XDG_DATA_HOME");
    const auto restore = qScopeGuard([&dataHome]
    {
        if (dataHome.isNull())
            qunsetenv("XDG_DATA_HOME");
        else
            qputenv("XDG_DATA_HOME", dataHome);
    });
    qputenv("XDG_DATA_HOME", data.path().toUtf8());
    const auto install = [&](const QString &fileName, const QString &name, const QByteArray &windowClass)
    {
        const QString made = writeDesktopEntry(fileName, name, QStringLiteral("applications-system"));
        const QString path = data.filePath(QStringLiteral("applications/") + fileName);
        QFile file(path);
        if (made.isEmpty() || !QFile::rename(made, path) || !file.open(QIODevice::Append))
            return QString{};
        if (!windowClass.isEmpty())
            file.write("StartupWMClass=" + windowClass + "\n");
        return path;
    };
    const auto windowOf = [](const QString &appId)
    {
        WindowItem window;
        window.internalId = appId;
        window.desktopFileName = appId;
        window.resourceClass = appId;
        window.caption = QStringLiteral("Title of ") + appId;
        return window;
    };
    const QString renamed = install(QStringLiteral("archdocktest-1234.desktop"),
                                    QStringLiteral("Renamed"), "ArchDockTestRenamed");
    // A file with the window's own name comes before one of its class.
    const QString own = install(QStringLiteral("archdocktestown.desktop"),
                                QStringLiteral("Own"), "archdocktestother");
    const QString other = install(QStringLiteral("archdocktest-other.desktop"),
                                  QStringLiteral("Other"), "archdocktestown");
    QVERIFY(!renamed.isEmpty() && !own.isEmpty() && !other.isEmpty());

    WindowModel windowModel;
    DockModel model(windowModel);
    QVERIFY(model.pinUrl(QUrl::fromLocalFile(renamed)));
    windowModel.setWindows({windowOf(QStringLiteral("archdocktestrenamed")),
                            windowOf(QStringLiteral("archdocktestown")),
                            windowOf(QStringLiteral("archdocktestlater"))});
    QCOMPARE(model.panelEntries(QStringLiteral("hybrid")).size(), 3);
    QVariantMap entry = model.applicationEntry(QStringLiteral("archdocktest-1234.desktop"));
    QVERIFY(entry.value(QStringLiteral("pinned")).toBool());
    QVERIFY(entry.value(QStringLiteral("running")).toBool());
    QCOMPARE(entry.value(QStringLiteral("displayName")).toString(), QStringLiteral("Renamed"));
    QCOMPARE(model.applicationEntry(QStringLiteral("archdocktestown.desktop"))
                 .value(QStringLiteral("displayName")).toString(), QStringLiteral("Own"));
    // The same without its launcher.
    model.removePinnedApplications({QStringLiteral("archdocktest-1234.desktop")});
    entry = model.applicationEntry(QStringLiteral("archdocktest-1234.desktop"));
    QVERIFY(entry.value(QStringLiteral("running")).toBool());
    QVERIFY(entry.value(QStringLiteral("canPin")).toBool());
    QCOMPARE(entry.value(QStringLiteral("displayName")).toString(), QStringLiteral("Renamed"));

    QVERIFY(!model.applicationEntry(QStringLiteral("archdocktestlater.desktop"))
                 .value(QStringLiteral("canPin")).toBool());
    const QString later = install(QStringLiteral("archdocktest-5678.desktop"),
                                  QStringLiteral("Later"), "ArchDockTestLater");
    QVERIFY(!later.isEmpty());
    emit KSycoca::self()->databaseChanged();
    windowModel.setWindows({windowOf(QStringLiteral("archdocktestlater"))});
    entry = model.applicationEntry(QStringLiteral("archdocktest-5678.desktop"));
    QVERIFY(entry.value(QStringLiteral("running")).toBool());
    QCOMPARE(entry.value(QStringLiteral("displayName")).toString(), QStringLiteral("Later"));

    // A window that names no file at all, only its class: the file called so is
    // its own, with or without a launcher on the dock, but not before one that
    // names that class.
    const QString plain = install(QStringLiteral("archdocktestplain.desktop"), QStringLiteral("Plain"), {});
    const QString taken = install(QStringLiteral("archdocktestrenamed.desktop"), QStringLiteral("Taken"), {});
    QVERIFY(!plain.isEmpty() && !taken.isEmpty());
    emit KSycoca::self()->databaseChanged();
    WindowItem unnamed = windowOf(QStringLiteral("ArchDockTestPlain")), named = windowOf(QStringLiteral("ArchDockTestRenamed"));
    unnamed.desktopFileName.clear();
    named.desktopFileName.clear();
    windowModel.setWindows({unnamed, named});
    entry = model.applicationEntry(QStringLiteral("archdocktestplain.desktop"));
    QVERIFY(entry.value(QStringLiteral("running")).toBool());
    QVERIFY(entry.value(QStringLiteral("canPin")).toBool());
    QCOMPARE(entry.value(QStringLiteral("displayName")).toString(), QStringLiteral("Plain"));
    QVERIFY(model.applicationEntry(QStringLiteral("archdocktest-1234.desktop")).value(QStringLiteral("running")).toBool());
    QVERIFY(model.pinUrl(QUrl::fromLocalFile(plain)));
    entry = model.applicationEntry(QStringLiteral("archdocktestplain.desktop"));
    QVERIFY(entry.value(QStringLiteral("pinned")).toBool() && entry.value(QStringLiteral("running")).toBool());
    QCOMPARE(model.panelEntries(QStringLiteral("hybrid")).size(), 2);
}

// Several installed files may name one window class: the pinned one is the
// application then, else one the menus show.
void DockModelTest::aPinnedApplicationTakesTheWindowsOfItsClass()
{
    QTemporaryDir own;
    QTemporaryDir shared;
    QVERIFY(own.isValid() && QDir(own.path()).mkpath(QStringLiteral("applications")));
    QVERIFY(shared.isValid() && QDir(shared.path()).mkpath(QStringLiteral("applications")));
    const QByteArray dataHome = qgetenv("XDG_DATA_HOME");
    const QByteArray dataDirs = qgetenv("XDG_DATA_DIRS");
    const auto restore = qScopeGuard([&]
    {
        for (const auto &[name, value] : {std::pair{"XDG_DATA_HOME", dataHome}, std::pair{"XDG_DATA_DIRS", dataDirs}})
        {
            if (value.isNull())
                qunsetenv(name);
            else
                qputenv(name, value);
        }
    });
    qputenv("XDG_DATA_HOME", own.path().toUtf8());
    qputenv("XDG_DATA_DIRS", shared.path().toUtf8() + ':'
                                 + (dataDirs.isEmpty() ? QByteArray("/usr/local/share:/usr/share") : dataDirs));
    const auto install = [&](const QTemporaryDir &data, const QString &fileName, const QByteArray &more)
    {
        const QString made = writeDesktopEntry(fileName, fileName, QStringLiteral("applications-system"));
        const QString path = data.filePath(QStringLiteral("applications/") + fileName);
        QFile file(path);
        if (made.isEmpty() || !QFile::rename(made, path) || !file.open(QIODevice::Append))
            return QString{};
        file.write(more);
        return path;
    };
    const auto windowOf = [](const QString &resourceClass)
    {
        WindowItem window;
        window.internalId = resourceClass;
        window.resourceClass = resourceClass;
        return window;
    };
    const QStringList versions{
        install(own, QStringLiteral("archdocktest-version1.desktop"), "StartupWMClass=ArchDockTestVersions\n"),
        install(own, QStringLiteral("archdocktest-version2.desktop"), "StartupWMClass=ArchDockTestVersions\n")};
    // The user's own folder is searched first.
    const QString handler = install(own, QStringLiteral("archdocktest-handler.desktop"),
                                    "StartupWMClass=ArchDockTestHandled\nNoDisplay=true\n");
    const QString shown = install(shared, QStringLiteral("archdocktest-shown.desktop"),
                                  "StartupWMClass=ArchDockTestHandled\n");
    const QString lone = install(own, QStringLiteral("archdocktest-lone.desktop"),
                                 "StartupWMClass=ArchDockTestLone\nNoDisplay=true\n");
    QVERIFY(!versions.contains(QString{}) && !handler.isEmpty() && !shown.isEmpty() && !lone.isEmpty());

    WindowModel windowModel;
    DockModel model(windowModel);
    windowModel.setWindows({windowOf(QStringLiteral("archdocktestversions")),
                            windowOf(QStringLiteral("archdocktesthandled")),
                            windowOf(QStringLiteral("archdocktestlone"))});
    const auto running = [&model](const QString &path)
    {
        return model.applicationEntry(QFileInfo(path).fileName()).value(QStringLiteral("running")).toBool();
    };
    QVERIFY(running(shown));
    QVERIFY(model.applicationEntry(QFileInfo(handler).fileName()).isEmpty());
    QVERIFY(running(lone));

    // Whichever of the two is found first, the pinned one has the window.
    for (const QString &version : versions)
    {
        QVERIFY(model.pinUrl(QUrl::fromLocalFile(version)));
        QVERIFY2(running(version), qPrintable(version));
        QCOMPARE(model.panelEntries(QStringLiteral("hybrid")).size(), 3);
        model.removePinnedApplications({QFileInfo(version).fileName()});
    }
}

// Ids that begin with "status:" are Arch Dock's own readings; a window that
// calls itself so gets another one.
void DockModelTest::windowIdsNeverLookLikeReadings()
{
    WindowItem named;
    named.internalId = QStringLiteral("named");
    named.desktopFileName = QStringLiteral("status:named");
    WindowItem classed;
    classed.internalId = QStringLiteral("classed");
    classed.resourceClass = QStringLiteral("Status:classed");
    WindowItem resource;
    resource.internalId = QStringLiteral("resource");
    resource.resourceName = QStringLiteral("status:resource");
    WindowModel windowModel;
    windowModel.setWindows({named, classed, resource});
    DockModel model(windowModel);
    const QVariantList entries = model.panelEntries(QStringLiteral("tasks"));
    QCOMPARE(entries.size(), 3);
    for (const QVariant &entry : entries)
    {
        const QString appId = entry.toMap().value(QStringLiteral("appId")).toString();
        QVERIFY2(!appId.startsWith(QStringLiteral("status:")), qPrintable(appId));
        QVERIFY(!model.applicationEntry(appId).isEmpty());
    }
}

// Open applications neither pinned nor moved stand in the order their
// windows came, a new one last.
void DockModelTest::openApplicationsStandInTheOrderTheyWereOpened()
{
    WindowModel windowModel;
    DockModel model(windowModel);
    QStringList opened;
    for (int index = 0; index < 12; ++index)
    {
        WindowItem window;
        window.internalId = QStringLiteral("window-%1").arg(index);
        window.desktopFileName = QStringLiteral("org.example.opened%1.desktop").arg((index * 5) % 12);
        window.caption = window.internalId;
        windowModel.addWindow(window);
        opened.append(window.desktopFileName);

        QStringList shown;
        const QVariantList entries = model.panelEntries(QStringLiteral("tasks"));
        for (const QVariant &entry : entries)
        {
            shown.append(entry.toMap().value(QStringLiteral("appId")).toString());
        }
        QCOMPARE(shown, opened);
    }
}

// A window without a desktop file is no application because a folder in the
// folder Arch Dock runs in (the home folder) has its name.
void DockModelTest::aFolderIsNoApplicationsDesktopFile()
{
    const QString before = QDir::currentPath();
    const auto back = qScopeGuard([&before] { QDir::setCurrent(before); });
    QVERIFY(QDir(m_desktopDirectory.path()).mkpath(QStringLiteral("archdocktest-game")));
    QVERIFY(QDir::setCurrent(m_desktopDirectory.path()));
    WindowModel windowModel;
    DockModel model(windowModel);
    WindowItem window;
    window.internalId = QStringLiteral("game-window");
    window.resourceClass = QStringLiteral("archdocktest-game");
    windowModel.setWindows({window});
    const QVariantList open = model.panelEntries(QStringLiteral("tasks"));
    QCOMPARE(open.size(), 1);
    const QString id = open.first().toMap().value(QStringLiteral("appId")).toString();
    QCOMPARE(model.desktopFileForApplication(id), QString());
}

// A pinned application shows the icon its desktop file names now; the one it
// was pinned with stands in for a file that is gone or names none, and an
// icon chosen by hand stays.
void DockModelTest::pinnedIconsFollowTheirDesktopFiles()
{
    const QStringList names{QStringLiteral("changed"), QStringLiteral("gone"),
                            QStringLiteral("bare"), QStringLiteral("chosen")};
    const auto fileName = [](const QString &name) { return QStringLiteral("org.example.icon-%1.desktop").arg(name); };
    QSettings settings;
    settings.setValue(QStringLiteral("dock/customIcons"),
                      QJsonDocument(QJsonObject{{fileName(QStringLiteral("chosen")), QStringLiteral("by-hand")}})
                          .toJson(QJsonDocument::Compact));
    settings.sync();

    WindowModel windowModel;
    DockModel model(windowModel);
    QHash<QString, QString> paths;
    for (const QString &name : names)
    {
        const QString path = writeDesktopEntry(fileName(name), name, QStringLiteral("icon-one"));
        QVERIFY(!path.isEmpty());
        QVERIFY(model.pinUrl(QUrl::fromLocalFile(path)));
        paths.insert(name, path);
    }
    const auto iconOf = [&](const QString &name)
    { return model.applicationEntry(fileName(name)).value(QStringLiteral("iconName")).toString(); };
    QCOMPARE(iconOf(QStringLiteral("changed")), QStringLiteral("icon-one"));
    QCOMPARE(iconOf(QStringLiteral("chosen")), QStringLiteral("by-hand"));

    // Applications installed that no panel shows are no news to the panels.
    // Those holding their own are told all the same.
    QSignalSpy counts(&model, &DockModel::countChanged);
    QSignalSpy installations(&model, &DockModel::applicationsChanged);
    emit KSycoca::self()->databaseChanged();
    QTest::qWait(500);
    QCOMPARE(counts.count(), 0);
    QCOMPARE(installations.count(), 1);

    for (const QString &name : {QStringLiteral("changed"), QStringLiteral("chosen")})
        QVERIFY(!writeDesktopEntry(fileName(name), name, QStringLiteral("icon-number-two")).isEmpty());
    QVERIFY(!writeDesktopEntry(fileName(QStringLiteral("bare")), QStringLiteral("bare"), QString{}).isEmpty());
    QVERIFY(QFile::remove(paths.value(QStringLiteral("gone"))));
    // One installation can cause several signals.
    for (int sent = 0; sent < 3; ++sent)
        emit KSycoca::self()->databaseChanged();
    QTRY_COMPARE(counts.count(), 1);
    QTest::qWait(500);
    QCOMPARE(counts.count(), 1);
    QCOMPARE(installations.count(), 2);
    QCOMPARE(iconOf(QStringLiteral("changed")), QStringLiteral("icon-number-two"));
    QCOMPARE(iconOf(QStringLiteral("gone")), QStringLiteral("icon-one"));
    QCOMPARE(iconOf(QStringLiteral("bare")), QStringLiteral("icon-one"));
    QCOMPARE(iconOf(QStringLiteral("chosen")), QStringLiteral("by-hand"));

    // Open, it shows the same icon.
    WindowItem window;
    window.internalId = QStringLiteral("changed-window");
    window.desktopFileName = paths.value(QStringLiteral("changed"));
    window.iconName = QStringLiteral("icon-one");
    windowModel.setWindows({window});
    QVERIFY(model.applicationEntry(fileName(QStringLiteral("changed"))).value(QStringLiteral("running")).toBool());
    QCOMPARE(iconOf(QStringLiteral("changed")), QStringLiteral("icon-number-two"));
}

// KDE's menu editor writes a changed copy of an installed desktop file into
// the user's own folder: an application pinned by the installed file shows
// the copy's icon and name, closed and open, and starts the copy. The address
// it is pinned by stays, and a copy that only hides the application in the
// menus stands in for nothing.
void DockModelTest::aPinnedApplicationShowsWhatTheMenuEditorChanged()
{
    QTemporaryDir own;
    QTemporaryDir shared;
    QVERIFY(own.isValid() && QDir(own.path()).mkpath(QStringLiteral("applications")));
    QVERIFY(shared.isValid() && QDir(shared.path()).mkpath(QStringLiteral("applications")));
    const QByteArray dataHome = qgetenv("XDG_DATA_HOME");
    const QByteArray dataDirs = qgetenv("XDG_DATA_DIRS");
    const auto restore = qScopeGuard([&]
    {
        for (const auto &[name, value] : {std::pair{"XDG_DATA_HOME", dataHome}, std::pair{"XDG_DATA_DIRS", dataDirs}})
        {
            if (value.isNull())
                qunsetenv(name);
            else
                qputenv(name, value);
        }
    });
    qputenv("XDG_DATA_HOME", own.path().toUtf8());
    // A user's Flatpaks lie in a folder inside the user's own one.
    const QString flatpaks = own.filePath(QStringLiteral("flatpak/exports/share"));
    qputenv("XDG_DATA_DIRS", shared.path().toUtf8() + ':' + flatpaks.toUtf8() + ':'
                                 + (dataDirs.isEmpty() ? QByteArray("/usr/local/share:/usr/share") : dataDirs));
    const QString fileName = QStringLiteral("archdocktest-edited.desktop");
    const auto install = [&](const QTemporaryDir &data, const QString &name, const QString &icon,
                             const QString &marker)
    {
        const QString made = writeDesktopEntry(fileName, name, icon,
                                               QStringLiteral("/usr/bin/touch \"%1\"").arg(marker));
        const QString path = data.filePath(QStringLiteral("applications/") + fileName);
        return !made.isEmpty() && QFile::rename(made, path) ? path : QString{};
    };
    const QString installedRan = shared.filePath(QStringLiteral("installed-ran"));
    const QString editedRan = own.filePath(QStringLiteral("edited-ran"));
    const QString actionRan = own.filePath(QStringLiteral("action-ran"));
    const QString installed = install(shared, QStringLiteral("Installed"), QStringLiteral("icon-one"), installedRan);
    QVERIFY(!installed.isEmpty());
    QCOMPARE(DockModel::withUsersCopy(installed), installed);

    WindowModel windowModel;
    DockModel model(windowModel);
    QVERIFY(model.pinUrl(QUrl::fromLocalFile(installed)));
    const auto shown = [&](const QString &field)
    { return model.applicationEntry(fileName).value(field).toString(); };
    QCOMPARE(shown(QStringLiteral("iconName")), QStringLiteral("icon-one"));

    const QString edited = install(own, QStringLiteral("Edited"), QStringLiteral("icon-edited"), editedRan);
    QVERIFY(!edited.isEmpty());
    QFile copy(edited);
    QVERIFY(copy.open(QIODevice::Append));
    copy.write(QStringLiteral("Actions=Write;\n[Desktop Action Write]\nName=Write\n"
                              "Exec=/usr/bin/touch \"%1\"\n").arg(actionRan).toUtf8());
    copy.close();
    emit KSycoca::self()->databaseChanged();
    QTRY_COMPARE(shown(QStringLiteral("iconName")), QStringLiteral("icon-edited"));
    QCOMPARE(shown(QStringLiteral("displayName")), QStringLiteral("Edited"));

    QCOMPARE(DockModel::withUsersCopy(installed), edited);
    QCOMPARE(DockModel::withUsersCopy(edited), edited);
    QCOMPARE(DockModel::withUsersCopy(flatpaks + QStringLiteral("/applications/") + fileName), edited);
    const QString elsewhere = shared.filePath(fileName);
    QCOMPARE(DockModel::withUsersCopy(elsewhere), elsewhere);
    QCOMPARE(model.desktopFileForApplication(fileName), installed);
    // Installed from another place instead, its file is found by its name.
    const QString away = shared.filePath(QStringLiteral("away"));
    QVERIFY(QFile::rename(installed, away));
    QCOMPARE(model.desktopFileForApplication(fileName), edited);
    QVERIFY(QFile::rename(away, installed));

    // A click, New Window and the menu's own actions start the copy.
    QCOMPARE(model.activateApplicationOutcome(fileName), DockModel::ActivationOutcome::LaunchRequested);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(editedRan), 5000);
    QVERIFY(QFile::remove(editedRan));
    QVERIFY(model.launchDesktopEntry(installed, QString{}));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(editedRan), 5000);
    const QVariantList actions = model.applicationEntry(fileName).value(QStringLiteral("desktopActions")).toList();
    QCOMPARE(actions.size(), 1);
    QCOMPARE(actions.first().toMap().value(QStringLiteral("id")).toString(), QStringLiteral("Write"));
    QVERIFY(model.launchDesktopEntry(installed, QStringLiteral("Write")));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(actionRan), 5000);
    QVERIFY(!QFileInfo::exists(installedRan));

    WindowItem window;
    window.internalId = QStringLiteral("edited-window");
    window.desktopFileName = QStringLiteral("archdocktest-edited");
    window.iconName = QStringLiteral("icon-edited");
    windowModel.setWindows({window});
    QVERIFY(model.applicationEntry(fileName).value(QStringLiteral("running")).toBool());
    QCOMPARE(shown(QStringLiteral("iconName")), QStringLiteral("icon-edited"));
    windowModel.setWindows({});

    QVERIFY(copy.open(QIODevice::WriteOnly | QIODevice::Truncate));
    copy.write("[Desktop Entry]\nHidden=true\n");
    copy.close();
    emit KSycoca::self()->databaseChanged();
    QTRY_COMPARE(shown(QStringLiteral("displayName")), QStringLiteral("Installed"));
    QCOMPARE(shown(QStringLiteral("iconName")), QStringLiteral("icon-one"));
    QCOMPARE(model.activateApplicationOutcome(fileName), DockModel::ActivationOutcome::LaunchRequested);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(installedRan), 5000);
    // Its window gives the file's name alone: the installed file's name and icon
    // then too, and pinned from there it starts.
    QVERIFY(QFile::remove(installedRan));
    model.removePinnedApplications({fileName});
    window.iconName.clear();
    windowModel.setWindows({window});
    QCOMPARE(shown(QStringLiteral("displayName")), QStringLiteral("Installed"));
    QCOMPARE(shown(QStringLiteral("iconName")), QStringLiteral("icon-one"));
    QCOMPARE(model.rowCount(), 1);
    model.pin(0);
    QVERIFY(model.applicationEntry(fileName).value(QStringLiteral("pinned")).toBool());
    windowModel.setWindows({});
    QCOMPARE(model.activateApplicationOutcome(fileName), DockModel::ActivationOutcome::LaunchRequested);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(installedRan), 5000);

    // So it is with a whole copy that is hidden later: pinned by its own path,
    // or named by the window's class only.
    const auto whole = [&](const QByteArray &last)
    {
        QVERIFY(copy.open(QIODevice::WriteOnly | QIODevice::Truncate));
        copy.write("[Desktop Entry]\nType=Application\nName=Copy\nIcon=icon-copy\nExec=/bin/true\n"
                   "StartupWMClass=ArchDockTestCopy\n" + last);
        copy.close();
        emit KSycoca::self()->databaseChanged();
    };
    window.desktopFileName.clear();
    window.resourceClass = QStringLiteral("ArchDockTestCopy");
    for (const bool pinned : {true, false})
    {
        QVERIFY(QFile::remove(installedRan));
        model.removePinnedApplications({fileName});
        whole({});
        if (pinned)
            QVERIFY(model.pinUrl(QUrl::fromLocalFile(edited)));
        else
            windowModel.setWindows({window});
        QTRY_COMPARE(shown(QStringLiteral("displayName")), QStringLiteral("Copy"));
        whole("Hidden=true\n");
        QTRY_COMPARE(shown(QStringLiteral("displayName")), QStringLiteral("Installed"));
        if (!pinned)
            model.pin(0);
        windowModel.setWindows({});
        QCOMPARE(model.activateApplicationOutcome(fileName), DockModel::ActivationOutcome::LaunchRequested);
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(installedRan), 5000);
    }

    // A command that needs a shell starts by a click as well; one whose
    // program is not there does not.
    const auto runs = [&](const QString &exec)
    {
        QSaveFile command(installed);
        QVERIFY(command.open(QIODevice::WriteOnly));
        command.write(QStringLiteral("[Desktop Entry]\nType=Application\nName=Command\nExec=%1\n").arg(exec).toUtf8());
        QVERIFY(command.commit());
        emit KSycoca::self()->databaseChanged();
        QTRY_COMPARE(shown(QStringLiteral("displayName")), QStringLiteral("Command"));
    };
    QVERIFY(QFile::remove(installedRan));
    runs(QStringLiteral("cd / && /usr/bin/touch \"%1\"").arg(installedRan));
    QCOMPARE(model.activateApplicationOutcome(fileName), DockModel::ActivationOutcome::LaunchRequested);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(installedRan), 5000);
    runs(QStringLiteral("/no/such/program --now"));
    QCOMPARE(model.activateApplicationOutcome(fileName), DockModel::ActivationOutcome::Failed);
}

QString DockModelTest::writeDesktopEntry(const QString &fileName,
                                         const QString &name,
                                         const QString &iconName,
                                         const QString &execCommand)
{
    const QString path = m_desktopDirectory.filePath(fileName);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        return {};
    }
    file.write("[Desktop Entry]\nType=Application\nName=");
    file.write(name.toUtf8());
    file.write("\nIcon=");
    file.write(iconName.toUtf8());
    file.write("\nExec=");
    file.write(execCommand.toUtf8());
    file.write("\n");
    file.close();
    return path;
}

QTEST_MAIN(DockModelTest)

#include "DockModelTest.moc"
