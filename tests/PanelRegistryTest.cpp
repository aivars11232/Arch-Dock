#include "PanelRegistry.h"
#include "RendererBuildConfig.h"
#include "NativeContainmentLifecycle.h"
#include "panel/FreePanelController.h"
#include "PanelPlacement.h"
#include "ScreenIdentity.h"
#include "PanelVisibility.h"
#include "DockSettings.h"
#include "DockModel.h"
#include "WindowModel.h"
#include "panel/IconOverrideTransaction.h"
#include "panel/ProfileApplyTransaction.h"
#include "model/IconEntryIdentity.h"
#include "model/PanelNaming.h"
#include "model/SettingsMigration.h"
#include "persistence/ConfigurationBackup.h"
#include "persistence/MovedData.h"
#include "persistence/PanelNumberStore.h"
#include "persistence/ProfileStore.h"
#include "persistence/RemovedPanelStore.h"
#include "presets/PresetCapabilityResolver.h"
#include "themes/ThemePackage.h"
#include "PresetTestSupport.h"

#include <QColor>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QImageIOHandler>
#include <QImageReader>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QRegularExpression>
#include <QSettings>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QtGlobal>

#include <array>
#include <functional>
#include <optional>
#include <utility>

#include <cstdio>
#include <fcntl.h>
#include <sys/stat.h>

namespace
{
class ScopedEnvironmentVariable final
{
public:
    ScopedEnvironmentVariable(QByteArray name, QByteArray value)
        : m_name(std::move(name)), m_wasSet(qEnvironmentVariableIsSet(m_name.constData())),
          m_previousValue(qgetenv(m_name.constData()))
    {
        qputenv(m_name.constData(), value);
    }

    ~ScopedEnvironmentVariable()
    {
        if (m_wasSet)
        {
            qputenv(m_name.constData(), m_previousValue);
        }
        else
        {
            qunsetenv(m_name.constData());
        }
    }

private:
    QByteArray m_name;
    bool m_wasSet;
    QByteArray m_previousValue;
};

class ScopedNativeSettingsPath final
{
public:
    ScopedNativeSettingsPath(QString path, QString restorePath)
        : m_restorePath(std::move(restorePath))
    {
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, path);
    }

    ~ScopedNativeSettingsPath()
    {
        QSettings::setPath(
            QSettings::NativeFormat,
            QSettings::UserScope,
            m_restorePath);
    }

private:
    QString m_restorePath;
};

struct FreePanelHostHarness
{
    std::optional<int> bridgeScreen = 1;
    std::optional<int> matchingCount = 0;
    std::optional<int> panelCount = 0;
    ArchDock::FreePanelHostDiscoveryResult discoveryResult{
        ArchDock::FreePanelHostDiscoveryOutcome::Unique,
        {42, 73},
        1};
    ArchDock::FreePanelHostMutationResult createResult{
        ArchDock::FreePanelHostMutationOutcome::Verified,
        {42, 73},
        1};
    ArchDock::FreePanelHostMutationResult adoptResult{
        ArchDock::FreePanelHostMutationOutcome::Verified,
        {42, 73},
        1};
    QList<ArchDock::FreePanelHostVerificationOutcome> verificationResults{
        ArchDock::FreePanelHostVerificationOutcome::Owned,
        ArchDock::FreePanelHostVerificationOutcome::Owned};
    ArchDock::FreePanelRemovalOutcome exactRemoval =
        ArchDock::FreePanelRemovalOutcome::Removed;
    ArchDock::FreePanelRemovalOutcome identityRemoval =
        ArchDock::FreePanelRemovalOutcome::AlreadyAbsent;
    ArchDock::FreePanelRemovalOutcome bridgeRemoval =
        ArchDock::FreePanelRemovalOutcome::Removed;
    std::function<void(int)> onVerify;
    std::function<void()> onDiscover;
    std::function<void()> onExactRemoval;
    std::function<void()> onCreate;
    int bridgeScreenCalls = 0;
    int matchingCountCalls = 0;
    int panelCountCalls = 0;
    int discoverCalls = 0;
    int createCalls = 0;
    int adoptCalls = 0;
    int verifyCalls = 0;
    int exactRemovalCalls = 0;
    int identityRemovalCalls = 0;
    int bridgeRemovalCalls = 0;
    ArchDock::FreePanelHost removedHost;
    QString discoveredPanelId;
    QString discoveredToken;
    QString removedPanelId;
    QString removedToken;

    ArchDock::FreePanelController::HostOperations operations()
    {
        ArchDock::FreePanelController::HostOperations result;
        result.verifiedBridgeScreen = [this](int, const QString &)
        {
            ++bridgeScreenCalls;
            return bridgeScreen;
        };
        result.matchingHostCount = [this](const QString &, const QString &)
        {
            ++matchingCountCalls;
            return matchingCount;
        };
        result.panelHostCount = [this](const QString &)
        {
            ++panelCountCalls;
            return panelCount;
        };
        result.discoverOwnedHost = [this](const QString &panelId, const QString &token)
        {
            ++discoverCalls;
            discoveredPanelId = panelId;
            discoveredToken = token;
            if (onDiscover)
            {
                onDiscover();
            }
            return discoveryResult;
        };
        result.createConfiguredHost = [this](int, const QString &, const QString &)
        {
            ++createCalls;
            if (onCreate)
            {
                onCreate();
            }
            return createResult;
        };
        result.configureAdoptedHost = [this](
            int,
            int,
            const QString &,
            const QString &)
        {
            ++adoptCalls;
            return adoptResult;
        };
        result.verifyHost = [this](
            int,
            int,
            const QString &,
            const QString &)
        {
            const int callIndex = verifyCalls++;
            if (onVerify)
            {
                onVerify(callIndex);
            }
            if (verificationResults.isEmpty())
            {
                return ArchDock::FreePanelHostVerificationOutcome::Owned;
            }
            return verificationResults.at(qMin(callIndex, verificationResults.size() - 1));
        };
        result.removeOwnedHost = [this](
            int containmentId,
            int appletId,
            const QString &panelId,
            const QString &token)
        {
            ++exactRemovalCalls;
            removedHost = {containmentId, appletId};
            removedPanelId = panelId;
            removedToken = token;
            if (onExactRemoval)
            {
                onExactRemoval();
            }
            return exactRemoval;
        };
        result.removeOwnedHostByIdentity = [this](
            const QString &panelId,
            const QString &token)
        {
            ++identityRemovalCalls;
            removedPanelId = panelId;
            removedToken = token;
            return identityRemoval;
        };
        result.removeVerifiedBridge = [this](int, const QString &)
        {
            ++bridgeRemovalCalls;
            return bridgeRemoval;
        };
        result.screenIdForIndex = [](int screenIndex)
        {
            return QStringLiteral("output:%1").arg(screenIndex);
        };
        return result;
    }
};

struct FreePanelControllerRun
{
    ArchDock::FreePanelCreationResult result;
    QStringList panelIdsBefore;
    QStringList panelIdsAfter;
};

FreePanelControllerRun runFreePanelController(
    FreePanelHostHarness &harness,
    const ArchDock::FreePanelCreationRequest &request)
{
    PanelRegistry registry;
    FreePanelControllerRun run;
    run.panelIdsBefore = registry.panelIds();
    ArchDock::FreePanelController controller(registry, harness.operations());
    run.result = controller.create(request);
    run.panelIdsAfter = registry.panelIds();
    return run;
}

ArchDock::FreePanelCreationRequest studioFreePanelRequest()
{
    ArchDock::FreePanelCreationRequest request;
    request.origin = ArchDock::FreePanelCreationOrigin::Studio;
    request.screenIndex = 1;
    return request;
}

QString createOwnedFreePanelRecord(
    PanelRegistry &registry,
    const QString &ownershipToken,
    int desktopContainmentId = 42,
    int dockAppletId = 73,
    int screenIndex = 1)
{
    const QString panelId = registry.beginFreePanelCreation(ownershipToken);
    if (panelId.isEmpty() ||
        !registry.commitVerifiedFreeHostAssociation(
            panelId,
            desktopContainmentId,
            dockAppletId,
            ownershipToken,
            screenIndex,
            QStringLiteral("output:%1").arg(screenIndex),
            QStringLiteral("desktop")) ||
        !registry.completeFreePanelCreation(panelId, ownershipToken))
    {
        return {};
    }
    return panelId;
}

void clearPanelRegistrySettings()
{
    QSettings settings;
    settings.clear();
    settings.sync();
}

using NumberKind = ArchDock::PanelNumberStore::Kind;

// Test mode is disabled in initTestCase so the registry sees the same
// application data location the service uses. CTest redirects XDG_DATA_HOME
// into the build directory; nothing is deleted when that redirection is
// absent, so running the binary by hand cannot erase a real profile.
bool wipeApplicationData()
{
    const QString dataHome = qEnvironmentVariable("XDG_DATA_HOME");
    const QString applicationData =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dataHome.isEmpty() ||
        !applicationData.startsWith(QDir(dataHome).absolutePath() + QLatin1Char('/')))
    {
        return false;
    }
    QDir(applicationData).removeRecursively();
    return true;
}

bool writeText(const QString &path, const QByteArray &text)
{
    QFile file(path);
    return QDir().mkpath(QFileInfo(path).absolutePath()) &&
        file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(text) == text.size();
}

QVariantList taskThemeDefinitions()
{
    const QString catalogPath = QDir(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath())
        .absoluteFilePath(QStringLiteral("../data/themes/builtin-themes.json"));
    QFile file(catalogPath);
    if (!file.open(QIODevice::ReadOnly))
    {
        return {};
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    const QJsonObject catalog = document.object();
    if (catalog.value(QStringLiteral("format")).toString() !=
            QStringLiteral("org.archdock.theme-catalog") ||
        catalog.value(QStringLiteral("version")).toInt() != 1)
    {
        return {};
    }
    return catalog.value(QStringLiteral("themes")).toArray().toVariantList();
}

// A theme package for the cache tests: the skinned fixture copied into `root`
// with every asset's SHA-256 declared, so the package's own hash check judges
// a changed asset. Returns the manifest path, or an empty string.
QString writeHashedThemePackage(const QString &root)
{
    const QString source = QDir(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath())
        .absoluteFilePath(QStringLiteral("fixtures/theme-v2/valid-skinned2d-states.json"));
    QFile sourceFile(source);
    if (!sourceFile.open(QIODevice::ReadOnly))
        return {};
    QJsonObject manifest = QJsonDocument::fromJson(sourceFile.readAll()).object();
    QJsonArray assets;
    for (const QJsonValue &value : manifest.value(QStringLiteral("assets")).toArray())
    {
        QJsonObject asset = value.toObject();
        const QString relative = asset.value(QStringLiteral("path")).toString();
        QFile input(QFileInfo(source).dir().filePath(relative));
        if (!input.open(QIODevice::ReadOnly))
            return {};
        const QByteArray bytes = input.readAll();
        const QString target = QDir(root).filePath(relative);
        if (!QDir().mkpath(QFileInfo(target).absolutePath()))
            return {};
        QFile output(target);
        if (!output.open(QIODevice::WriteOnly) || output.write(bytes) != bytes.size())
            return {};
        asset.insert(QStringLiteral("sha256"), QString::fromLatin1(
            QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex()));
        assets.append(asset);
    }
    manifest.insert(QStringLiteral("assets"), assets);
    const QString path = QDir(root).filePath(QStringLiteral("archdock-theme.json"));
    QFile output(path);
    if (!output.open(QIODevice::WriteOnly) ||
        output.write(QJsonDocument(manifest).toJson()) <= 0)
        return {};
    return path;
}

// A panel drawn with the theme package at `manifest` rather than a catalog look.
ArchDock::PanelDefinition packageDefinition(const PanelRegistry &registry,
                                            const QString &manifest)
{
    ArchDock::PanelDefinition definition =
        registry.panelDefinition(QStringLiteral("bottom")).value();
    definition.surface.panelThemeId.clear();
    definition.surface.completeThemeId.clear();
    definition.surface.themePackageFormat.clear();
    definition.surface.themePackageVersion = 0;
    definition.surface.themePackageId.clear();
    definition.surface.themePackageManifest = QUrl::fromLocalFile(manifest).toString();
    return definition;
}

// A package only stays cached once its files are older than its last read by
// a margin (a file written while it was read must not be trusted), so the
// cache tests let a freshly written package settle first.
void letThemePackageSettle()
{
    QTest::qWait(1200);
}

// The modification time of `path`, to the nanosecond, and setting it back:
// the cache tests change files without changing their size or this time.
timespec modifiedAt(const QString &path)
{
    struct stat info{};
    ::stat(QFile::encodeName(path).constData(), &info);
    return info.st_mtim;
}

bool setModifiedAt(const QString &path, const timespec &modified)
{
    const timespec times[2] = {{0, UTIME_OMIT}, modified};
    return ::utimensat(AT_FDCWD, QFile::encodeName(path).constData(), times, 0) == 0;
}

// Overwrites the file at `path` in place: same file, same size, same
// modification time, different bytes.
bool rewriteInPlace(const QString &path, const QByteArray &bytes)
{
    const timespec modified = modifiedAt(path);
    QFile file(path);
    if (!file.open(QIODevice::ReadWrite) || file.size() != bytes.size() ||
        file.write(bytes) != bytes.size())
        return false;
    file.close();
    return setModifiedAt(path, modified);
}

// Puts a new file at `path` (a new inode, renamed into place) holding `bytes`
// and dated `modified`.
bool replaceFile(const QString &path, const QByteArray &bytes, const timespec &modified)
{
    const QString temporary = path + QStringLiteral(".new");
    QFile file(temporary);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size())
        return false;
    file.close();
    return setModifiedAt(temporary, modified) &&
        ::rename(QFile::encodeName(temporary).constData(),
                 QFile::encodeName(path).constData()) == 0;
}

// The fixture's surface with one colour digit changed: still a valid SVG of
// the same size, but no longer the bytes the manifest's digest names.
QByteArray alteredSurface(QByteArray bytes)
{
    const qsizetype index = bytes.indexOf("#182433");
    if (index >= 0)
        bytes[index + 1] = '2';
    return bytes;
}
}

class PanelRegistryTest final : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void provisionsPanelFamiliesAndNativeBridgeState();
    void aPanelIsListedBeforeAnother();
    void migratesLegacyBottomPanelSettings();
    void aNewInstallationsFirstPanelTakesAFreeEdge_data();
    void aNewInstallationsFirstPanelTakesAFreeEdge();
    void onlyAFirstPanelNobodyPlacedIsMoved();
    void preservesFreePanelForFreeSurface();
    void lightensOld3DDefaultsOnce();
    void namesPanelsByWhatTheyAre();
    void whatIsRemovedStaysRemoved();
    void normalizesFreeHostAssociationStates();
    void migratesLegacyFreeHostAssociationWithoutDataLoss();
    void backsUpFlatRecordsBeforeStableMigration();
    void rejectsCorruptAndUnsupportedStoredRecords();
    void refusesMigrationWhenLegacyBackupConflicts();
    void saysWhyWhenNoBackupCanBeTaken();
    void roundTripsFreeHostAssociation();
    void migratesLegacyThemeSource();
    void batchesNormalizedPanelUpdates();
    void checksBatchPersistenceBeforeRevision();
    void persistsAndRollsBackSettingsTransactionsAtomically();
    void persistsCompleteProfilePanelSet();
    void profileSetRefusesUnwritableDestinationWithoutPendingChanges();
    void refusedSettingsTransactionLeavesNothingToWriteLater();
    void rejectsProfileSetRevisionAndDiskConflicts();
    void rejectsInvalidProfileSetsWithoutPublication();
    void segmentPersistenceIsAtomicAndReversible();
    void rejectsPreparedTransactionAfterInterveningUpdate();
    void persistsAndResolvesIconOverridesAtomically();
    void persistsNativePanelRecoveryOutcomes();
    void persistsNativePanelRediscoveryOutcomes();
    void emptyEdgePanelsCarryTheDock();
    void reconcilesNativeContainmentLifecycle();
    void classifiesNativeContainmentMatches();
    void selectsNativeContainmentLifecycleIntent();
    void selectsFreePanelCreationIntent();
    void persistsFreePanelCreationTransactionState();
    void rollsBackFreePanelCreationFailures();
    void reportsFreePanelRollbackFailures();
    void recoversFreePanelHostLifecycle();
    void removesFreePanelHostLifecycleSafely();
    void removesFreePanelItsOwnerRemoved();
    void theActivePanelIsOneThatIsThere();
    void neverGivesAPanelNumberOutAgain();
    void edgePanelsAndBarsShareOneCount();
    void everySavedPlaceKeepsItsNumberUsed();
    void takesTheHighestOfTheSavedNumberAndTheSavedPanels();
    void idsWithoutANumberNeverMoveIt();
    void refusesANewPanelPastTheHighestNumber();
    void givesNoNumberWhileTheSavedPanelsCannotBeRead();
    void profilesKeepTheirNumbersUsed();
    void takesTheNumbersPlasmaShows();
    void aRestoreCannotLowerTheNumber();
    void restoresFreePanelPlasmaLost();
    void resolvesStableScreenIdentityBeforeFallbackIndex();
    void aMonitorAtAnotherConnectorIsStillThePanels();
    void reservesAndOffsetsOnlySameScreenPanels();
    void concealsOnlyForRelevantActiveWindows();
    void persistsReducedMotionPreference();
    void persistsStudioThemeChoice();
    void importsPicturesIntoArchDocksOwnFolder();
    void smallDrawingsAreImportedSharp();
    void keepsPicturesAsLocalFiles();
    void importsTurnedPhotosUpright();
    void importsGreyPicturesInColour();
    void normalizesLayoutAndMotionValues();
    void separatesVisualChangesFromPanelTopology();
    void filtersEntriesByPanelContentType();
    void exposesStablePanelEntrySnapshots();
    void targetsStableApplicationWindowIds();
    void supportsPinnedFolderSnapshotsAndReordering();
    void validatesBuiltInCapabilityCatalog();
    void resolvesIconStylesIndependentlyFromPanelThemes();
    void persistsPresetIconOverridesForPanelAndEntries();
    void adoptsExactlyOneVerifiedPreviewPanel();
    void adoptsAPreviewBarWithNothingInPlasma();
    void resolvesBuiltInChassisPackagesAndImportPrecedence();
    void resolvesThemeCandidatesWithoutMutation();
    void completeThemeAdoptsItsOwnRendererTier();
    void genericSceneAdaptsRadialLooksWithoutAScene();
    void rejectsIncompatibleThemeWithoutRecordMutation();
    void mapsVersionOneArtworkToProceduralFallback();
    void importsVersionedThemePackage();
    void artworkIsFoundInAMovedHomeFolder();
    void themePackageCacheReusesAnUnchangedPackage();
    void themePackageCacheWaitsForAPackageToSettle();
    void themePackageCacheRevalidatesAChangedAsset();
    void themePackageCacheRevalidatesAChangedManagedAsset();
    void themePackageCacheForgetsAMissingOrReplacedAsset();
    void themePackageCacheKeepsThePackageSafetyRules();
    void importsVersionTwoThemePackageWithSafeFallback();
    void artworkImportPersistenceFailure_data();
    void artworkImportPersistenceFailure();
    void damagedArtworkKeepsTheTheme_data();
    void damagedArtworkKeepsTheTheme();
    void artworkClearPersistenceFailure();
    void usesManagedVersionTwoCapabilitiesAndRendererFallback();
    void analyzesAdaptive2DThemeArtwork();
    void importsPicturesWhateverTheirNames();
    void importsPicturesThroughALinkedFolder();
    void retainsSceneSourcesWithoutExternalConversion();
    void rendersResponsivePanelSkins();
    void generatedRenderHistoryIsBoundedAndProtectsReferences_data();
    void generatedRenderHistoryIsBoundedAndProtectsReferences();
    void doesNotExecuteExternalRenderers();

private:
    QTemporaryDir m_settingsDirectory;
};

void PanelRegistryTest::initTestCase()
{
    QVERIFY(m_settingsDirectory.isValid());
    QStandardPaths::setTestModeEnabled(false);
    QSettings::setPath(
        QSettings::NativeFormat,
        QSettings::UserScope,
        m_settingsDirectory.path());
    // Also before the first test, so a run that crashed leaves no panel
    // numbers behind.
    QVERIFY2(wipeApplicationData(),
             "refusing to delete application data outside the CTest-provided "
             "XDG_DATA_HOME");
}

void PanelRegistryTest::cleanup()
{
    QSettings settings;
    settings.clear();
    settings.sync();
    QVERIFY2(wipeApplicationData(),
             "refusing to delete application data outside the CTest-provided "
             "XDG_DATA_HOME");
}

void PanelRegistryTest::provisionsPanelFamiliesAndNativeBridgeState()
{
    PanelRegistry registry;

    QCOMPARE(registry.panelIds(),
             QStringList({QStringLiteral("bottom"),
                          QStringLiteral("top"),
                          QStringLiteral("side")}));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativePanelId")).toInt(), -1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeControlAppletId")).toInt(), -1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeDockAppletId")).toInt(), -1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeOwnershipToken")).toString(), QString{});
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryState")).toString(),
             QStringLiteral("idle"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryError")).toString(),
             QString{});
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("screen")).toInt(), 0);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("screenId")).toString(), QString{});
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("visibilityMode")).toString(),
             QStringLiteral("always"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("pathSides")).toInt(), 6);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("pathOrientation")).toString(),
             QStringLiteral("upright"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("pathAnchor")).toString(),
             QStringLiteral("center"));
    QCOMPARE(registry.panelValue(QStringLiteral("top"), QStringLiteral("edge")).toString(),
             QStringLiteral("top"));
    QCOMPARE(registry.panelValue(QStringLiteral("side"), QStringLiteral("edge")).toString(),
             QStringLiteral("right"));
}

void PanelRegistryTest::profileSetRefusesUnwritableDestinationWithoutPendingChanges()
{
    PanelRegistry registry;
    const auto before = registry.panelDefinitions();
    auto candidate = before;
    for (auto &panel : candidate) ++panel.settingsRevision;
    candidate.first().iconStyle.size = 68;
    const QString path = QSettings().fileName();
    const QFileDevice::Permissions permissions = QFile::permissions(path);
    const auto restore = qScopeGuard([&] { QFile::setPermissions(path, permissions); });
    QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner));
    QVERIFY(!QFileInfo(path).isWritable());
    QString error;
    QVERIFY(!registry.persistPanelSetTransaction(before, candidate, &error));
    QCOMPARE(error, QStringLiteral("profile-registry-unwritable"));
    QCOMPARE(registry.panelDefinitions(), before);
    QVERIFY(QFile::setPermissions(path, permissions));
    QVERIFY(registry.panelSetMatches(before, &error));
    QCOMPARE(PanelRegistry().panelDefinitions(), before);
}

// A transaction the settings file did not take is not written by the next
// one that reaches the file: neither the panel nor the shared settings.
void PanelRegistryTest::refusedSettingsTransactionLeavesNothingToWriteLater()
{
    PanelRegistry registry;
    DockSettings dockSettings;
    const auto before = registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(before.has_value());
    const QVariantMap globals = dockSettings.transactionSnapshot();
    const QVariantMap changed{{QStringLiteral("magnification"), 2.1}};
    QVariantMap candidateGlobals;
    QString error;
    QVERIFY(dockSettings.stageTransaction(changed, &candidateGlobals, &error));
    ArchDock::PanelSettingsTransactionOutcome outcome;
    const auto draft = ArchDock::PanelSettingsTransaction::prepare(*before, globals, candidateGlobals,
        {before->identity.id, before->settingsRevision, {{QStringLiteral("opacity"), 0.51}}, changed}, &outcome);
    QVERIFY(draft.has_value());
    // One shared setting saved already, the others not.
    QSettings().setValue(QStringLiteral("dock/magnification"), 1.3);
    const auto saved = [&candidateGlobals]
    {
        const QSettings settings;
        QVariantMap values;
        for (const QString &key : candidateGlobals.keys())
        {
            if (settings.contains(QStringLiteral("dock/") + key))
            {
                values.insert(key, settings.value(QStringLiteral("dock/") + key).toString());
            }
        }
        return values;
    };
    const QVariantMap savedBefore = saved();
    QCOMPARE(savedBefore.value(QStringLiteral("magnification")).toReal(), 1.3);

    const QString path = QSettings().fileName();
    const QFileDevice::Permissions permissions = QFile::permissions(path);
    const auto restore = qScopeGuard([&] { QFile::setPermissions(path, permissions); });
    QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner));
    QVERIFY(!QFileInfo(path).isWritable());
    QVERIFY(!registry.persistPanelSettingsTransaction(*draft, &error));
    QCOMPARE(error, QStringLiteral("QSettings could not persist the settings transaction"));
    QCOMPARE(*registry.panelDefinition(QStringLiteral("bottom")), *before);

    QVERIFY(QFile::setPermissions(path, permissions));
    QSettings later;
    later.setValue(QStringLiteral("studio/theme"), QStringLiteral("breeze"));
    later.sync();
    QCOMPARE(later.status(), QSettings::NoError);
    QCOMPARE(saved(), savedBefore);
    QCOMPARE(*PanelRegistry().panelDefinition(QStringLiteral("bottom")), *before);
}

void PanelRegistryTest::persistsCompleteProfilePanelSet()
{
    PanelRegistry registry(taskThemeDefinitions());
    const auto previous = registry.panelDefinitions();
    QCOMPARE(previous.size(), 3);
    QString error;
    QVERIFY2(registry.panelSetMatches(previous, &error), qPrintable(error));
    auto bottom = previous.first();
    bottom.settingsRevision++;
    bottom.iconStyle.size = 64;
    auto free = ArchDock::PanelDefinition::defaults("free-profile", "Profile free", "free", false);
    free.settingsRevision = 1;
    const QList<ArchDock::PanelDefinition> candidate{bottom.normalized(), free.normalized()};
    QSignalSpy published(&registry, &PanelRegistry::panelsChanged);
    QVERIFY2(registry.persistPanelSetTransaction(previous, candidate, &error), qPrintable(error));
    QCOMPARE(published.size(), 0);
    QVERIFY(registry.panelDefinitions() == candidate);
    QVERIFY(!registry.panelDefinition("top"));
    PanelRegistry reloaded(taskThemeDefinitions());
    QVERIFY(reloaded.panelDefinitions() == candidate);
    registry.notifyPanelSettingsTransactionAdopted(true);
    QCOMPARE(published.size(), 1);
}

void PanelRegistryTest::rejectsProfileSetRevisionAndDiskConflicts()
{
    PanelRegistry registry(taskThemeDefinitions());
    auto previous = registry.panelDefinitions();
    auto candidate = previous;
    for (auto &panel : candidate) panel.settingsRevision++;
    QVERIFY(registry.updatePanelChecked("bottom", {{"iconSize", 68}}));
    QString error;
    QVERIFY(!registry.persistPanelSetTransaction(previous, candidate, &error));
    QCOMPARE(error, QString("profile-registry-revision-conflict"));
    previous = registry.panelDefinitions();
    auto foreign = previous;
    foreign.first().settingsRevision++;
    foreign.first().iconStyle.size = 72;
    QSettings settings;
    settings.setValue("dock/panels", ArchDock::SettingsMigration::serializeVersionTwo(foreign));
    settings.sync();
    QVERIFY(!registry.panelSetMatches(previous, &error));
    QCOMPARE(error, QString("profile-registry-disk-conflict"));
    QVERIFY(registry.panelDefinitions() == previous);
    PanelRegistry observer(taskThemeDefinitions());
    QVERIFY(observer.panelDefinitions() == foreign);
}

void PanelRegistryTest::rejectsInvalidProfileSetsWithoutPublication()
{
    PanelRegistry registry(taskThemeDefinitions());
    const auto previous = registry.panelDefinitions();
    QSignalSpy published(&registry, &PanelRegistry::panelsChanged);
    QString error;
    QVERIFY(!registry.persistPanelSetTransaction(previous, {}, &error));
    auto candidate = previous;
    QVERIFY(!registry.persistPanelSetTransaction(previous, candidate, &error));
    for (auto &panel : candidate) panel.settingsRevision++;
    candidate.append(candidate.first());
    QVERIFY(!registry.persistPanelSetTransaction(previous, candidate, &error));
    auto invented = ArchDock::PanelDefinition::defaults("invented", "Invented", "bottom", true);
    invented.settingsRevision = 1;
    QVERIFY(!registry.persistPanelSetTransaction(previous, {invented.normalized()}, &error));
    auto free = ArchDock::PanelDefinition::defaults("free-new", "New", "free", false);
    QVERIFY(!registry.persistPanelSetTransaction(previous, {free.normalized()}, &error));
    QVERIFY(registry.panelDefinitions() == previous);
    QCOMPARE(published.size(), 0);
    PanelRegistry reloaded(taskThemeDefinitions());
    QVERIFY(reloaded.panelDefinitions() == previous);
}

// Bars on one edge stand in the order the panels are listed in: one brought
// back is listed where it was, and stays there.
void PanelRegistryTest::aPanelIsListedBeforeAnother()
{
    PanelRegistry registry;
    const QString first = registry.addPanel(QStringLiteral("top"), QStringLiteral("empty"));
    const QString second = registry.addPanel(QStringLiteral("top"), QStringLiteral("empty"));
    const QString third = registry.addPanel(QStringLiteral("top"), QStringLiteral("empty"));
    QVERIFY(!first.isEmpty() && !second.isEmpty() && !third.isEmpty());
    const auto order = [&](const PanelRegistry &listed)
    {
        QStringList ids = listed.panelIds();
        ids.removeIf([&](const QString &id) { return id != first && id != second && id != third; });
        return ids;
    };
    const QVariantMap record = registry.panelSnapshot(third);
    QVERIFY(registry.listPanelBefore(third, first));
    QCOMPARE(order(registry), (QStringList{third, first, second}));
    QCOMPARE(registry.panelSnapshot(third), record);
    QCOMPARE(order(PanelRegistry()), (QStringList{third, first, second}));
    QVERIFY(registry.listPanelBefore(third, second));
    QCOMPARE(order(registry), (QStringList{first, third, second}));
    QVERIFY(registry.listPanelBefore(third, second));
    QVERIFY(!registry.listPanelBefore(third, third));
    QVERIFY(!registry.listPanelBefore(third, QStringLiteral("panel-none")));
    QVERIFY(!registry.listPanelBefore(QStringLiteral("panel-none"), third));
    QCOMPARE(order(registry), (QStringList{first, third, second}));
}

void PanelRegistryTest::migratesLegacyBottomPanelSettings()
{
    QSettings settings;
    settings.setValue(QStringLiteral("dock/position"), QStringLiteral("right"));
    settings.setValue(QStringLiteral("dock/alignment"), QStringLiteral("end"));
    settings.setValue(QStringLiteral("dock/monitorIndex"), 2);
    settings.setValue(QStringLiteral("dock/iconSize"), 68);
    settings.setValue(QStringLiteral("dock/spacing"), 14.0);
    settings.setValue(QStringLiteral("dock/appearancePreset"), QStringLiteral("neon"));
    settings.setValue(QStringLiteral("dock/panelOpacity"), 0.72);
    settings.setValue(QStringLiteral("dock/bottomPanelType"), QStringLiteral("tasks"));
    settings.setValue(QStringLiteral("dock/autoHide"), true);
    settings.sync();

    PanelRegistry registry;

    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("edge")).toString(),
             QStringLiteral("right"));
    // Put on a side edge by the old settings, the panel keeps a bottom
    // panel's thickness and length (src/model/PanelEdgeSize.h).
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("width")).toInt(), 76);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("height")).toInt(), 720);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("alignment")).toString(),
             QStringLiteral("end"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("screen")).toInt(), 2);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("iconSize")).toInt(), 68);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("spacing")).toReal(), 14.0);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("appearance")).toString(),
             QStringLiteral("neon"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("opacity")).toReal(), 0.72);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("type")).toString(),
             QStringLiteral("tasks"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("visibilityMode")).toString(),
             QStringLiteral("auto-hide"));
    QCOMPARE(registry.panelValue(QStringLiteral("top"), QStringLiteral("screen")).toInt(), 2);
    QCOMPARE(registry.panelValue(QStringLiteral("side"), QStringLiteral("screen")).toInt(), 2);
}

// A new installation's first panel stands on the bottom edge, or, where a
// panel of Plasma's own stands there, on the next edge without one: the
// built-in panel of that edge, with all the bottom panel was given.
void PanelRegistryTest::aNewInstallationsFirstPanelTakesAFreeEdge_data()
{
    QTest::addColumn<QStringList>("plasmas");
    QTest::addColumn<QString>("shown");
    QTest::addColumn<QString>("edge");
    QTest::newRow("no panel of Plasma's") << QStringList{} << "bottom" << "bottom";
    QTest::newRow("on another edge") << QStringList{"top", "left"} << "bottom" << "bottom";
    QTest::newRow("bottom") << QStringList{"bottom"} << "top" << "top";
    QTest::newRow("top and bottom") << QStringList{"top", "bottom"} << "side" << "right";
    QTest::newRow("all but the left") << QStringList{"top", "bottom", "right"} << "side" << "left";
    QTest::newRow("every edge") << QStringList{"top", "bottom", "left", "right"} << QString{} << QString{};
}

void PanelRegistryTest::aNewInstallationsFirstPanelTakesAFreeEdge()
{
    QFETCH(QStringList, plasmas);
    QFETCH(QString, shown);
    QFETCH(QString, edge);
    PanelRegistry registry;
    QVERIFY(registry.firstPanelAwaitsEdge());
    const auto bottom = *registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(bottom.visibility.visible);
    QSignalSpy published(&registry, &PanelRegistry::panelsChanged);
    QVERIFY(registry.settleFirstPanel(plasmas));
    QVERIFY(!registry.firstPanelAwaitsEdge());
    QCOMPARE(published.size(), shown == QStringLiteral("bottom") ? 0 : 1);

    // As saved, too.
    PanelRegistry reloaded;
    QVERIFY(!reloaded.firstPanelAwaitsEdge());
    for (const PanelRegistry *read : {&std::as_const(registry), &std::as_const(reloaded)})
    {
        QStringList visible;
        for (const auto &panel : read->panelDefinitions())
        {
            if (panel.visibility.visible)
                visible.append(panel.identity.id);
        }
        QCOMPARE(visible, shown.isEmpty() ? QStringList{} : QStringList{shown});
        if (shown.isEmpty())
            continue;
        QCOMPARE(read->activePanelId(), shown);
        const auto first = *read->panelDefinition(shown);
        QCOMPARE(first.placement.edge, edge);
        // Its length and thickness turn with it, and all else is the same.
        const bool turned = edge == QStringLiteral("right") || edge == QStringLiteral("left");
        QCOMPARE(first.placement.width, turned ? bottom.placement.height : bottom.placement.width);
        QCOMPARE(first.placement.height, turned ? bottom.placement.width : bottom.placement.height);
        auto same = first;
        same.identity = bottom.identity;
        same.placement.edge = bottom.placement.edge;
        same.placement.width = bottom.placement.width;
        same.placement.height = bottom.placement.height;
        same.settingsRevision = bottom.settingsRevision;
        QVERIFY(same == bottom);
    }
}

// Panels saved before, an edge the old settings name and a panel changed
// before Plasma could be asked stay where they are.
void PanelRegistryTest::onlyAFirstPanelNobodyPlacedIsMoved()
{
    const QStringList plasmas{QStringLiteral("bottom")};
    {
        PanelRegistry registry;
        QVERIFY(registry.updatePanelChecked(QStringLiteral("bottom"), {{QStringLiteral("edge"), QStringLiteral("left")}}));
        QVERIFY(registry.settleFirstPanel(plasmas));
        QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("edge")).toString(),
                 QStringLiteral("left"));
        QVERIFY(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("visible")).toBool());
    }
    {
        PanelRegistry again;
        QVERIFY(!again.firstPanelAwaitsEdge());
    }
    QSettings settings;
    settings.clear();
    settings.setValue(QStringLiteral("dock/position"), QStringLiteral("bottom"));
    settings.sync();
    PanelRegistry placed;
    QVERIFY(!placed.firstPanelAwaitsEdge());
}

void PanelRegistryTest::preservesFreePanelForFreeSurface()
{
    QJsonArray panels;
    panels.append(QJsonObject::fromVariantMap(
        {{QStringLiteral("id"), QStringLiteral("free")},
         {QStringLiteral("name"), QStringLiteral("Free panel")},
         {QStringLiteral("builtIn"), true},
         {QStringLiteral("visible"), true},
         {QStringLiteral("edge"), QStringLiteral("free")},
         {QStringLiteral("type"), QStringLiteral("launcher")}}));
    QSettings settings;
    settings.setValue(QStringLiteral("dock/panels"), QJsonDocument(panels).toJson(QJsonDocument::Compact));
    settings.sync();

    PanelRegistry registry;

    QCOMPARE(registry.panelValue(QStringLiteral("free"), QStringLiteral("edge")).toString(),
             QStringLiteral("free"));
    QCOMPARE(registry.panelValue(QStringLiteral("free"), QStringLiteral("type")).toString(),
             QStringLiteral("launcher"));
}

// 0.1.1-53 and -54 saved 3D panels with the AI-made "Modelled" icons and
// "high" quality, in the flat look they remember too: once after the update
// all of it goes back to "auto" and "medium", in both saved copies of the
// flat look; chosen again later, it stays. Not while an interrupted profile
// apply waits to be put right, which needs the panels exactly as they were.
void PanelRegistryTest::lightensOld3DDefaultsOnce()
{
    const QVariantMap flatLook{{QStringLiteral("scene3DIconRelief"), QStringLiteral("modelled")},
                               {QStringLiteral("scene3DQuality"), QStringLiteral("high")}};
    const auto seed = [&flatLook]() {
        QJsonArray panels;
        panels.append(QJsonObject::fromVariantMap(
            {{QStringLiteral("id"), QStringLiteral("ring")}, {QStringLiteral("name"), QStringLiteral("Ring")},
             {QStringLiteral("visible"), true}, {QStringLiteral("edge"), QStringLiteral("free")},
             {QStringLiteral("type"), QStringLiteral("launcher")}, {QStringLiteral("layout"), QStringLiteral("ring")},
             {QStringLiteral("scene3DIconRelief"), QStringLiteral("modelled")},
             {QStringLiteral("scene3DQuality"), QStringLiteral("high")},
             {QStringLiteral("previousFlatLook"), flatLook}}));
        // Heavy only in the flat look it remembers.
        panels.append(QJsonObject::fromVariantMap(
            {{QStringLiteral("id"), QStringLiteral("flat")}, {QStringLiteral("name"), QStringLiteral("Flat")},
             {QStringLiteral("visible"), true}, {QStringLiteral("edge"), QStringLiteral("free")},
             {QStringLiteral("type"), QStringLiteral("launcher")}, {QStringLiteral("layout"), QStringLiteral("circular")},
             {QStringLiteral("previousFlatLook"), flatLook}}));
        QSettings settings;
        settings.setValue(QStringLiteral("dock/panels"), QJsonDocument(panels).toJson(QJsonDocument::Compact));
        settings.remove(QStringLiteral("migrations/lightDefaults3D"));
        settings.sync();
    };
    // The records as saved, by id.
    const auto saved = []() {
        QSettings settings;
        QJsonDocument document = QJsonDocument::fromJson(settings.value(QStringLiteral("dock/panels")).toByteArray());
        QJsonArray records = document.isArray() ? document.array()
            : document.object().value(QStringLiteral("panels")).toArray();
        QHash<QString, QVariantMap> result;
        for (const auto &record : records)
            result.insert(record.toObject().value(QStringLiteral("id")).toString(), record.toObject().toVariantMap());
        return result;
    };
    const auto marked = []() {
        QSettings settings;
        return settings.value(QStringLiteral("migrations/lightDefaults3D"), false).toBool();
    };

    // An interrupted profile apply waits: nothing is changed or marked.
    seed();
    const QString journal = ArchDock::ProfileApplyTransaction::defaultJournalPath();
    QVERIFY(QDir().mkpath(QFileInfo(journal).absolutePath()));
    {
        QFile file(journal);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{}");
    }
    {
        PanelRegistry registry;
        QCOMPARE(registry.panelValue(QStringLiteral("ring"), QStringLiteral("scene3DIconRelief")).toString(),
                 QStringLiteral("modelled"));
        QVERIFY(!marked());
    }
    QVERIFY(QFile::remove(journal));

    // Then the panels and both copies of their flat looks go back, once.
    {
        PanelRegistry registry;
        QCOMPARE(registry.panelValue(QStringLiteral("ring"), QStringLiteral("scene3DIconRelief")).toString(),
                 QStringLiteral("auto"));
        QCOMPARE(registry.panelValue(QStringLiteral("ring"), QStringLiteral("scene3DQuality")).toString(),
                 QStringLiteral("medium"));
        QVERIFY(marked());
    }
    const auto records = saved();
    for (const QString &id : {QStringLiteral("ring"), QStringLiteral("flat")})
    {
        const QVariantMap record = records.value(id);
        QVERIFY2(!record.isEmpty(), qPrintable(id));
        QCOMPARE(record.value(QStringLiteral("previousFlatLook")).toMap()
                     .value(QStringLiteral("scene3DIconRelief")).toString(), QStringLiteral("auto"));
        QCOMPARE(record.value(QStringLiteral("previousFlatLook")).toMap()
                     .value(QStringLiteral("scene3DQuality")).toString(), QStringLiteral("medium"));
        QCOMPARE(record.value(QStringLiteral("surface2D")).toMap().value(QStringLiteral("previousFlatLook")).toMap()
                     .value(QStringLiteral("scene3DIconRelief")).toString(), QStringLiteral("auto"));
    }

    // Chosen again, Modelled stays.
    {
        PanelRegistry registry;
        registry.setPanelValue(QStringLiteral("ring"), QStringLiteral("scene3DIconRelief"), QStringLiteral("modelled"));
    }
    PanelRegistry again;
    QCOMPARE(again.panelValue(QStringLiteral("ring"), QStringLiteral("scene3DIconRelief")).toString(),
             QStringLiteral("modelled"));
}

// A free panel nobody named goes by its shape as Panel Studio's Dock layout
// list shows it, an edge panel by its edge, with a number when another has
// that name; what an older version called a new panel ("Free panel 3",
// "Panel 2", "Ring panel") turns into such a name once, and a name its owner
// chose stays. Triangle to octagon are kept as a polygon with that many
// corners.
void PanelRegistryTest::namesPanelsByWhatTheyAre()
{
    QCOMPARE(ArchDock::panelBaseName(QStringLiteral("free"), QStringLiteral("mobius")),
             QStringLiteral("Möbius Strip"));
    QCOMPARE(ArchDock::panelBaseName(QStringLiteral("free"), QStringLiteral("circular")),
             QStringLiteral("Circle"));
    QCOMPARE(ArchDock::panelShapeName(QStringLiteral("horizontal-curve")), QStringLiteral("Horizontal curve"));
    QCOMPARE(ArchDock::panelBaseName(QStringLiteral("left"), QString()), QStringLiteral("Left panel"));
    QVERIFY(ArchDock::panelNameIsAutomatic(QStringLiteral("Ring 2")));
    QVERIFY(ArchDock::panelNameIsAutomatic(QStringLiteral("Free panel 3")));
    QVERIFY(ArchDock::panelNameIsAutomatic(QStringLiteral("Top panel")));
    QVERIFY(ArchDock::panelNameIsOldDefault(QStringLiteral("Panel 2")));
    QVERIFY(ArchDock::panelNameIsOldDefault(QStringLiteral("Ring panel")));
    QVERIFY(ArchDock::panelNameIsOldDefault(QStringLiteral("Möbius strip panel 2")));
    QVERIFY(!ArchDock::panelNameIsOldDefault(QStringLiteral("Ring")));
    QVERIFY(!ArchDock::panelNameIsOldDefault(QStringLiteral("Top panel")));
    QVERIFY(!ArchDock::panelNameIsAutomatic(QStringLiteral("My dock")));
    QCOMPARE(ArchDock::uniquePanelName(QStringLiteral("Ring"),
                 {QStringLiteral("Ring"), QStringLiteral("Ring 2")}),
             QStringLiteral("Ring 3"));
    QCOMPARE(ArchDock::namedPolygonCorners(QStringLiteral("octagon")), 8);
    QCOMPARE(ArchDock::namedPolygonCorners(QStringLiteral("polygon")), 0);
    {
        PanelRegistry registry;
        const QString first = registry.addFreePanel();
        const QString second = registry.addFreePanel();
        QCOMPARE(registry.panelName(first), QStringLiteral("Circle"));
        QCOMPARE(registry.panelName(second), QStringLiteral("Circle 2"));
        QCOMPARE(registry.panelName(registry.addPanel(QStringLiteral("left"), QStringLiteral("launcher"))),
                 QStringLiteral("Left panel"));
    }
    QJsonArray panels;
    const auto stored = [&panels](const QString &id, const QString &name, const QString &edge,
                                  const QString &layout) {
        panels.append(QJsonObject::fromVariantMap(
            {{QStringLiteral("id"), id}, {QStringLiteral("name"), name}, {QStringLiteral("visible"), true},
             {QStringLiteral("edge"), edge}, {QStringLiteral("type"), QStringLiteral("launcher")},
             {QStringLiteral("layout"), layout}}));
    };
    stored(QStringLiteral("free-3"), QStringLiteral("Free panel 3"), QStringLiteral("free"), QStringLiteral("ring"));
    stored(QStringLiteral("free-4"), QStringLiteral("My dock"), QStringLiteral("free"), QStringLiteral("star"));
    stored(QStringLiteral("free-5"), QStringLiteral("Free panel 5"), QStringLiteral("free"), QStringLiteral("ring"));
    stored(QStringLiteral("free-6"), QStringLiteral("Octagon panel"), QStringLiteral("free"), QStringLiteral("octagon"));
    stored(QStringLiteral("panel-2"), QStringLiteral("Panel 2"), QStringLiteral("left"), QStringLiteral("adaptive"));
    QSettings settings;
    settings.setValue(QStringLiteral("dock/panels"), QJsonDocument(panels).toJson(QJsonDocument::Compact));
    settings.remove(QStringLiteral("migrations/panelNames"));
    settings.sync();
    PanelRegistry registry;
    QCOMPARE(registry.panelName(QStringLiteral("free-3")), QStringLiteral("Ring"));
    QCOMPARE(registry.panelName(QStringLiteral("free-4")), QStringLiteral("My dock"));
    QCOMPARE(registry.panelName(QStringLiteral("free-5")), QStringLiteral("Ring 2"));
    QCOMPARE(registry.panelName(QStringLiteral("free-6")), QStringLiteral("Polygon"));
    QCOMPARE(registry.panelDefinition(QStringLiteral("free-6"))->layout.pathType, QStringLiteral("polygon"));
    QCOMPARE(registry.panelDefinition(QStringLiteral("free-6"))->layout.polygonSides, 8);
    QCOMPARE(registry.panelName(QStringLiteral("panel-2")), QStringLiteral("Left panel"));
    // Saved so: a new start finds the polygon and the names as they are.
    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelValue(QStringLiteral("free-6"), QStringLiteral("layout")).toString(),
             QStringLiteral("polygon"));
    QCOMPARE(reloaded.panelName(QStringLiteral("free-3")), QStringLiteral("Ring"));
    // Its owner may give a panel such a name: it stays.
    QVERIFY(reloaded.updatePanelChecked(QStringLiteral("free-3"), {{QStringLiteral("name"), QStringLiteral("Dock panel")}}));
    PanelRegistry again;
    QCOMPARE(again.panelName(QStringLiteral("free-3")), QStringLiteral("Dock panel"));

    // No copy of the settings can be made: the panels load with the names they
    // have, and get the new ones once one can be.
    settings.setValue(QStringLiteral("dock/panels"), [&] {
        QJsonArray records = QJsonDocument::fromJson(QSettings().value(QStringLiteral("dock/panels")).toByteArray()).array();
        QJsonObject record = records.first().toObject();
        record.insert(QStringLiteral("name"), QStringLiteral("Free panel 3"));
        records.replace(0, record);
        return QJsonDocument(records).toJson(QJsonDocument::Compact);
    }());
    settings.remove(QStringLiteral("migrations/panelNames"));
    settings.sync();
    const QString root = ArchDock::ConfigurationBackup::defaultRoot();
    const QString aside = root + QStringLiteral("-aside");
    QVERIFY(QDir().rename(root, aside));
    QTemporaryDir elsewhere;
    QVERIFY(QFile::link(elsewhere.path(), root));
    {
        PanelRegistry unnamed;
        QVERIFY(!unnamed.persistenceBlocked());
        QCOMPARE(unnamed.panelIds().size(), 5);
        QCOMPARE(unnamed.panelName(QStringLiteral("free-3")), QStringLiteral("Free panel 3"));
    }
    QVERIFY(QFile::remove(root));
    QVERIFY(QDir().rename(aside, root));
    PanelRegistry named;
    QCOMPARE(named.panelName(QStringLiteral("free-3")), QStringLiteral("Ring"));
}

// Whoever removed every panel gets none back at the next start, also where the
// settings of a very early version were once copied; and a panel whose removal
// or making cannot be saved is as it was.
void PanelRegistryTest::whatIsRemovedStaysRemoved()
{
    QSettings settings;
    settings.setValue(QStringLiteral("dock/panels"), QByteArrayLiteral("[]"));
    settings.setValue(QStringLiteral("dock/panelsLegacyV1Backup"), QByteArrayLiteral("[{\"id\":\"old\"}]"));
    settings.sync();
    const auto shown = [](const PanelRegistry &registry) {
        QStringList shown;
        for (const QString &id : registry.panelIds())
            if (registry.panelValue(id, QStringLiteral("visible")).toBool())
                shown.append(id);
        return shown;
    };
    {
        PanelRegistry registry;
        QVERIFY2(!registry.persistenceBlocked(), qPrintable(registry.migrationDiagnostic()));
        QCOMPARE(registry.panelIds().size(), 3);
        QCOMPARE(shown(registry), QStringList{});
    }
    settings.sync();
    QCOMPARE(settings.value(QStringLiteral("dock/panelsLegacyV1Backup")).toByteArray(),
             QByteArrayLiteral("[{\"id\":\"old\"}]"));

    PanelRegistry registry;
    const QString panel = registry.addPanel(QStringLiteral("left"), QStringLiteral("empty"));
    QVERIFY(!panel.isEmpty());
    const QStringList before = registry.panelIds();
    const QString path = settings.fileName();
    const auto permissions = QFile::permissions(path);
    const auto restore = qScopeGuard([&] { QFile::setPermissions(path, permissions); });
    QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner));
    QVERIFY(!registry.removePanel(panel));
    QCOMPARE(registry.panelIds(), before);
    QVERIFY(registry.addPanel(QStringLiteral("right"), QStringLiteral("empty")).isEmpty());
    QCOMPARE(registry.panelIds(), before);
    QVERIFY(QFile::setPermissions(path, permissions));
    QVERIFY(registry.removePanel(panel));
    QVERIFY(!PanelRegistry().panelIds().contains(panel));

    // Every panel gone while Arch Dock runs: a profile can still be applied.
    auto own = ArchDock::PanelDefinition::defaults(QStringLiteral("panel-9"), QStringLiteral("Own"),
        QStringLiteral("left"), false);
    own.settingsRevision = 1;
    QString error;
    QVERIFY2(registry.persistPanelSetTransaction(registry.panelDefinitions(), {own.normalized()}, &error),
             qPrintable(error));
    registry.refillEmptyList();
    QCOMPARE(registry.panelIds(), QStringList{QStringLiteral("panel-9")});
    QVERIFY(registry.removePanel(QStringLiteral("panel-9")));
    QCOMPARE(registry.panelIds(), QStringList{});
    registry.refillEmptyList();
    QCOMPARE(registry.panelIds().size(), 3);
    QCOMPARE(shown(registry), QStringList{});
    QCOMPARE(PanelRegistry().panelIds(), registry.panelIds());
}

void PanelRegistryTest::normalizesFreeHostAssociationStates()
{
    PanelRegistry registry;
    const QString panelId = registry.addFreePanel();
    QVERIFY(!panelId.isEmpty());
    QVERIFY(!registry.freeHostAssociation(QStringLiteral("bottom")).has_value());

    const auto unhosted = registry.freeHostAssociation(panelId);
    QVERIFY(unhosted.has_value());
    QCOMPARE(unhosted->desktopContainmentId, -1);
    QCOMPARE(unhosted->dockAppletId, -1);
    QCOMPARE(unhosted->ownershipToken, QString{});
    QCOMPARE(unhosted->screenIndex, 0);
    QCOMPARE(unhosted->screenId, QString{});
    QCOMPARE(unhosted->hostMode, QStringLiteral("desktop"));
    QVERIFY(unhosted->state == PanelRegistry::FreeHostState::Unhosted);

    const QString genericFreePanelId = registry.addPanel(
        QStringLiteral("free"), QStringLiteral("empty"));
    const auto genericUnhosted = registry.freeHostAssociation(genericFreePanelId);
    QVERIFY(genericUnhosted.has_value());
    QCOMPARE(genericUnhosted->hostMode, QStringLiteral("desktop"));
    QVERIFY(genericUnhosted->state == PanelRegistry::FreeHostState::Unhosted);

    const int initialRevision = registry.revision();
    QVERIFY(!registry.commitVerifiedFreeHostAssociation(
        QStringLiteral("missing"), 42, 73, QStringLiteral("token-a"), 1,
        QStringLiteral("output:DP-1"), QStringLiteral("desktop")));
    QVERIFY(!registry.commitVerifiedFreeHostAssociation(
        QStringLiteral("bottom"), 42, 73, QStringLiteral("token-a"), 1,
        QStringLiteral("output:DP-1"), QStringLiteral("desktop")));
    QVERIFY(!registry.commitVerifiedFreeHostAssociation(
        panelId, -1, 73, QStringLiteral("token-a"), 1,
        QStringLiteral("output:DP-1"), QStringLiteral("desktop")));
    QVERIFY(!registry.commitVerifiedFreeHostAssociation(
        panelId, 42, -1, QStringLiteral("token-a"), 1,
        QStringLiteral("output:DP-1"), QStringLiteral("desktop")));
    QVERIFY(!registry.commitVerifiedFreeHostAssociation(
        panelId, 42, 73, QString{}, 1,
        QStringLiteral("output:DP-1"), QStringLiteral("desktop")));
    QVERIFY(!registry.commitVerifiedFreeHostAssociation(
        panelId, 42, 73, QString(97, QLatin1Char('x')), 1,
        QStringLiteral("output:DP-1"), QStringLiteral("desktop")));
    QVERIFY(!registry.commitVerifiedFreeHostAssociation(
        panelId, 42, 73, QStringLiteral("token-a"), -1,
        QStringLiteral("output:DP-1"), QStringLiteral("desktop")));
    QVERIFY(!registry.commitVerifiedFreeHostAssociation(
        panelId, 42, 73, QStringLiteral("token-a"), 1,
        QStringLiteral("output:DP-1"), QStringLiteral("overlay")));
    QCOMPARE(registry.revision(), initialRevision);

    QVERIFY(registry.commitVerifiedFreeHostAssociation(
        panelId, 42, 73, QStringLiteral("  token-a  "), 1,
        QStringLiteral("  output:DP-1  "), QStringLiteral("  DESKTOP  ")));
    const auto owned = registry.freeHostAssociation(panelId);
    QVERIFY(owned.has_value());
    QCOMPARE(owned->desktopContainmentId, 42);
    QCOMPARE(owned->dockAppletId, 73);
    QCOMPARE(owned->ownershipToken, QStringLiteral("token-a"));
    QCOMPARE(owned->screenIndex, 1);
    QCOMPARE(owned->screenId, QStringLiteral("output:DP-1"));
    QCOMPARE(owned->hostMode, QStringLiteral("desktop"));
    QVERIFY(owned->state == PanelRegistry::FreeHostState::HostedOwned);

    registry.updatePanel(
        panelId,
        {{QStringLiteral("freeOwnershipToken"), QString{}},
         {QStringLiteral("freeHostState"), QStringLiteral("hosted-owned")}});
    const auto stale = registry.freeHostAssociation(panelId);
    QVERIFY(stale.has_value());
    QCOMPARE(stale->desktopContainmentId, 42);
    QCOMPARE(stale->dockAppletId, 73);
    QCOMPARE(stale->ownershipToken, QString{});
    QVERIFY(stale->state == PanelRegistry::FreeHostState::HostedStale);

    registry.updatePanel(
        panelId,
        {{QStringLiteral("freeDesktopContainmentId"), -1},
         {QStringLiteral("freeDockAppletId"), -1},
         {QStringLiteral("freeOwnershipToken"), QString{}},
         {QStringLiteral("freeHostMode"), QStringLiteral("desktop")},
         {QStringLiteral("freeHostState"), QStringLiteral("detached")}});
    const auto detached = registry.freeHostAssociation(panelId);
    QVERIFY(detached.has_value());
    QCOMPARE(detached->desktopContainmentId, -1);
    QCOMPARE(detached->dockAppletId, -1);
    QCOMPARE(detached->ownershipToken, QString{});
    QVERIFY(detached->state == PanelRegistry::FreeHostState::Detached);

    registry.updatePanel(
        genericFreePanelId,
        {{QStringLiteral("freeDesktopContainmentId"), 84},
         {QStringLiteral("freeDockAppletId"), 91},
         {QStringLiteral("freeOwnershipToken"), QStringLiteral("token-overlay")},
         {QStringLiteral("freeHostMode"), QStringLiteral("overlay")},
         {QStringLiteral("freeHostState"), QStringLiteral("hosted-owned")}});
    const auto unsupportedMode = registry.freeHostAssociation(genericFreePanelId);
    QVERIFY(unsupportedMode.has_value());
    QCOMPARE(unsupportedMode->hostMode, QStringLiteral("desktop"));
    QVERIFY(unsupportedMode->state == PanelRegistry::FreeHostState::HostedStale);
}

void PanelRegistryTest::migratesLegacyFreeHostAssociationWithoutDataLoss()
{
    QJsonArray panels;
    panels.append(QJsonObject::fromVariantMap(
        {{QStringLiteral("id"), QStringLiteral("legacy-free")},
         {QStringLiteral("name"), QStringLiteral("Legacy free panel")},
         {QStringLiteral("builtIn"), false},
         {QStringLiteral("visible"), true},
         {QStringLiteral("edge"), QStringLiteral("free")},
         {QStringLiteral("type"), QStringLiteral("launcher")},
         {QStringLiteral("contentAppIds"), QStringList{QStringLiteral("org.kde.dolphin")}},
         {QStringLiteral("legacyExtensionData"), QStringLiteral("keep-me")}}));
    QSettings settings;
    settings.setValue(QStringLiteral("dock/monitorIndex"), 2);
    settings.setValue(
        QStringLiteral("dock/panels"),
        QJsonDocument(panels).toJson(QJsonDocument::Compact));
    settings.sync();

    PanelRegistry registry;
    const auto migrated = registry.freeHostAssociation(QStringLiteral("legacy-free"));
    QVERIFY(migrated.has_value());
    QCOMPARE(migrated->desktopContainmentId, -1);
    QCOMPARE(migrated->dockAppletId, -1);
    QCOMPARE(migrated->ownershipToken, QString{});
    QCOMPARE(migrated->screenIndex, 2);
    QCOMPARE(migrated->screenId, QString{});
    QCOMPARE(migrated->hostMode, QStringLiteral("desktop"));
    QVERIFY(migrated->state == PanelRegistry::FreeHostState::Unhosted);
    QCOMPARE(registry.panelName(QStringLiteral("legacy-free")), QStringLiteral("Legacy free panel"));
    QCOMPARE(registry.panelValue(QStringLiteral("legacy-free"), QStringLiteral("type")).toString(),
             QStringLiteral("launcher"));
    QCOMPARE(registry.panelValue(
                 QStringLiteral("legacy-free"), QStringLiteral("contentAppIds")).toStringList(),
             QStringList{QStringLiteral("org.kde.dolphin")});
    QCOMPARE(registry.panelValue(
                 QStringLiteral("legacy-free"), QStringLiteral("legacyExtensionData")).toString(),
             QStringLiteral("keep-me"));

    PanelRegistry reloaded;
    const auto persisted = reloaded.freeHostAssociation(QStringLiteral("legacy-free"));
    QVERIFY(persisted.has_value());
    QVERIFY(persisted->state == PanelRegistry::FreeHostState::Unhosted);
    QCOMPARE(reloaded.panelValue(
                 QStringLiteral("legacy-free"), QStringLiteral("legacyExtensionData")).toString(),
             QStringLiteral("keep-me"));
    QCOMPARE(reloaded.panelValue(
                 QStringLiteral("legacy-free"), QStringLiteral("contentAppIds")).toStringList(),
             QStringList{QStringLiteral("org.kde.dolphin")});
}

void PanelRegistryTest::backsUpFlatRecordsBeforeStableMigration()
{
    const QByteArray legacySource = QByteArray(R"JSON([
  {
    "id": "custom-native",
    "name": "Custom native",
    "builtIn": false,
    "edge": "left",
    "visible": true,
    "screen": 1,
    "visibilityMode": "dodge",
    "legacyExtensionData": "keep-me",
    "hovered": true
  }
])JSON");
    QSettings settings;
    settings.setValue(QStringLiteral("dock/panels"), legacySource);
    settings.sync();

    QFile originalFile(settings.fileName());
    QVERIFY(originalFile.open(QIODevice::ReadOnly));
    const QByteArray originalBytes = originalFile.readAll();
    originalFile.close();
    ArchDock::ConfigurationBackup backup;
    const auto beforeBackups = backup.backups();

    PanelRegistry registry;
    QCOMPARE(registry.migrationDiagnostic(), QString{});
    QCOMPARE(registry.panelValue(
                 QStringLiteral("custom-native"),
                 QStringLiteral("legacyExtensionData")).toString(),
             QStringLiteral("keep-me"));
    QVERIFY(!registry.panelValue(
        QStringLiteral("custom-native"), QStringLiteral("hovered")).isValid());

    settings.sync();
    QCOMPARE(
        settings.value(QStringLiteral("dock/panelsLegacyV1Backup")).toByteArray(),
        legacySource);
    const QByteArray migratedSource =
        settings.value(QStringLiteral("dock/panels")).toByteArray();
    QVERIFY(migratedSource != legacySource);
    const QJsonObject migratedRecord = QJsonDocument::fromJson(migratedSource)
        .array().at(0).toObject();
    QCOMPARE(migratedRecord.value(QStringLiteral("schemaVersion")).toInt(), 2);
    const auto afterBackups = backup.backups();
    QCOMPARE(afterBackups.size(), beforeBackups.size() + 1);
    QFile snapshot(QDir(ArchDock::ConfigurationBackup::defaultRoot()).filePath(
        afterBackups.last() + QStringLiteral("/files/settings/settings.conf")));
    QVERIFY(snapshot.open(QIODevice::ReadOnly));
    QCOMPARE(snapshot.readAll(), originalBytes);
    QVERIFY(!migratedRecord.contains(QStringLiteral("legacyExtensionData")));
    QVERIFY(!migratedRecord.contains(QStringLiteral("hovered")));
    QCOMPARE(
        migratedRecord.value(QStringLiteral("extensions")).toObject()
            .value(QStringLiteral("legacyExtensionData")).toString(),
        QStringLiteral("keep-me"));

    PanelRegistry reloaded;
    QCOMPARE(reloaded.migrationDiagnostic(), QString{});
    QCOMPARE(backup.backups(), afterBackups);
    settings.sync();
    QCOMPARE(settings.value(QStringLiteral("dock/panels")).toByteArray(), migratedSource);
    QCOMPARE(
        settings.value(QStringLiteral("dock/panelsLegacyV1Backup")).toByteArray(),
        legacySource);
    QCOMPARE(reloaded.panelValue(
                 QStringLiteral("custom-native"),
                 QStringLiteral("legacyExtensionData")).toString(),
             QStringLiteral("keep-me"));
}

void PanelRegistryTest::rejectsCorruptAndUnsupportedStoredRecords()
{
    const auto verifyBlockedSource = [](const QByteArray &source,
                                        const QString &diagnosticPrefix)
    {
        QSettings settings;
        settings.clear();
        settings.setValue(QStringLiteral("dock/panels"), source);
        settings.sync();

        PanelRegistry registry;
        QVERIFY(registry.panelIds().isEmpty());
        QVERIFY2(
            registry.migrationDiagnostic().startsWith(diagnosticPrefix),
            qPrintable(registry.migrationDiagnostic()));
        settings.sync();
        QCOMPARE(settings.value(QStringLiteral("dock/panels")).toByteArray(), source);
        QVERIFY(!settings.contains(QStringLiteral("dock/panelsLegacyV1Backup")));
    };

    verifyBlockedSource(
        QByteArrayLiteral("{not-json"),
        QStringLiteral("invalid-json:"));
    verifyBlockedSource(
        QByteArrayLiteral("[{\"name\":\"Missing id\"}]"),
        QStringLiteral("invalid-record:"));
    verifyBlockedSource(
        QByteArrayLiteral("[{\"schemaVersion\":99,\"id\":\"future\"}]"),
        QStringLiteral("unsupported-version:"));
}

void PanelRegistryTest::refusesMigrationWhenLegacyBackupConflicts()
{
    const QByteArray legacySource = QByteArrayLiteral(
        "[{\"id\":\"custom-native\",\"edge\":\"top\"}]");
    const QByteArray conflictingBackup = QByteArrayLiteral("different-source");
    QSettings settings;
    settings.setValue(QStringLiteral("dock/panels"), legacySource);
    settings.setValue(
        QStringLiteral("dock/panelsLegacyV1Backup"),
        conflictingBackup);
    settings.sync();

    // The log says why there are no panels, and so can Panel Studio.
    const QRegularExpression logged(QStringLiteral("^Panel registry load blocked: backup-conflict:"));
    QTest::ignoreMessage(QtWarningMsg, logged);
    PanelRegistry registry;
    QVERIFY(registry.property("persistenceBlocked").toBool());
    QVERIFY(registry.panelIds().isEmpty());
    QVERIFY2(
        registry.migrationDiagnostic().startsWith(QStringLiteral("backup-conflict:")),
        qPrintable(registry.migrationDiagnostic()));
    settings.sync();
    QCOMPARE(settings.value(QStringLiteral("dock/panels")).toByteArray(), legacySource);
    QCOMPARE(
        settings.value(QStringLiteral("dock/panelsLegacyV1Backup")).toByteArray(),
        conflictingBackup);
}

// No copy of the settings can be made before the saved panels are updated:
// they are left as they are, and the log says why.
void PanelRegistryTest::saysWhyWhenNoBackupCanBeTaken()
{
    const QByteArray legacySource = QByteArrayLiteral("[{\"id\":\"custom-native\",\"edge\":\"top\"}]");
    QSettings settings;
    settings.setValue(QStringLiteral("dock/panels"), legacySource);
    settings.sync();
    QTemporaryDir elsewhere;
    const QString root = ArchDock::ConfigurationBackup::defaultRoot();
    QVERIFY(QDir().mkpath(QFileInfo(root).absolutePath()));
    QVERIFY(!QFileInfo::exists(root));
    QVERIFY(QFile::link(elsewhere.path(), root));
    const auto unlink = qScopeGuard([&root] { QFile::remove(root); });

    QTest::ignoreMessage(QtWarningMsg, "Panel registry load blocked: backup-root-unwritable");
    PanelRegistry registry;
    QVERIFY(registry.persistenceBlocked());
    QVERIFY(registry.panelIds().isEmpty());
    QCOMPARE(registry.migrationDiagnostic(), QStringLiteral("backup-root-unwritable"));
    settings.sync();
    QCOMPARE(settings.value(QStringLiteral("dock/panels")).toByteArray(), legacySource);
}

void PanelRegistryTest::roundTripsFreeHostAssociation()
{
    PanelRegistry registry;
    const QString panelId = registry.addFreePanel();
    QVERIFY(!panelId.isEmpty());
    QVERIFY(registry.commitVerifiedFreeHostAssociation(
        panelId, 421, 733, QStringLiteral("archdock-free-owner-7"), 2,
        QStringLiteral("edid:0123456789abcdef"), QStringLiteral("desktop")));

    const auto committed = registry.freeHostAssociation(panelId);
    QVERIFY(committed.has_value());
    QCOMPARE(committed->desktopContainmentId, 421);
    QCOMPARE(committed->dockAppletId, 733);
    QCOMPARE(committed->ownershipToken, QStringLiteral("archdock-free-owner-7"));
    QCOMPARE(committed->screenIndex, 2);
    QCOMPARE(committed->screenId, QStringLiteral("edid:0123456789abcdef"));
    QCOMPARE(committed->hostMode, QStringLiteral("desktop"));
    QVERIFY(committed->state == PanelRegistry::FreeHostState::HostedOwned);

    PanelRegistry reloaded;
    const auto persisted = reloaded.freeHostAssociation(panelId);
    QVERIFY(persisted.has_value());
    QCOMPARE(persisted->desktopContainmentId, committed->desktopContainmentId);
    QCOMPARE(persisted->dockAppletId, committed->dockAppletId);
    QCOMPARE(persisted->ownershipToken, committed->ownershipToken);
    QCOMPARE(persisted->screenIndex, committed->screenIndex);
    QCOMPARE(persisted->screenId, committed->screenId);
    QCOMPARE(persisted->hostMode, committed->hostMode);
    QVERIFY(persisted->state == committed->state);
    QCOMPARE(reloaded.panelValue(panelId, QStringLiteral("freeHostState")).toString(),
             QStringLiteral("hosted-owned"));
}

void PanelRegistryTest::migratesLegacyThemeSource()
{
    const QString legacyDirectory = QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation) + QStringLiteral("/themes/bottom");
    QVERIFY(QDir().mkpath(legacyDirectory));
    const QString legacySource = legacyDirectory + QStringLiteral("/legacy-surface.png");
    QImage image(12, 12, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::magenta);
    QVERIFY(image.save(legacySource));
    QVERIFY(QFile::setPermissions(legacySource, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    QFile legacyFile(legacySource);
    QVERIFY(legacyFile.open(QIODevice::ReadOnly));
    const QByteArray legacyBytes = legacyFile.readAll();
    legacyFile.close();

    QJsonArray panels;
    panels.append(QJsonObject::fromVariantMap(
        {{QStringLiteral("id"), QStringLiteral("bottom")},
         {QStringLiteral("themeSource"), QUrl::fromLocalFile(legacySource).toString()},
         {QStringLiteral("themeFit"), QStringLiteral("tile")}}));
    QSettings settings;
    settings.setValue(QStringLiteral("dock/panels"), QJsonDocument(panels).toJson(QJsonDocument::Compact));
    settings.sync();

    PanelRegistry registry;

    const QUrl managedSource(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSource")).toString());
    QVERIFY(managedSource.isLocalFile());
    QVERIFY(managedSource.toLocalFile() != legacySource);
    QCOMPARE(QImage(managedSource.toLocalFile()), QImage(legacySource));
    QVERIFY(!(QFileInfo(managedSource.toLocalFile()).permissions() & QFile::ExeOwner));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePackageFormat")).toString(),
             QStringLiteral("org.archdock.theme"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePackageVersion")).toInt(), 1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeFit")).toString(),
             QStringLiteral("tile"));
    const QUrl manifest(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePackageManifest")).toString());
    QVERIFY(QFileInfo::exists(manifest.toLocalFile()));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSourceKind")).toString(),
             QStringLiteral("raster"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSourceWidth")).toInt(), 12);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSourceHeight")).toInt(), 12);
    const QUrl preview(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePreview")).toString());
    QVERIFY(QFileInfo::exists(preview.toLocalFile()));
    QVERIFY(manifest.toLocalFile().startsWith(QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation) + QStringLiteral("/themes/migration-")));
    QVERIFY(QDir(legacyDirectory).entryList({QStringLiteral("*.json")}, QDir::Files).isEmpty());

    // A refused commit cannot leave generated migration assets or alter input.
    const QStringList managedBefore = QDir(QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation) + QStringLiteral("/themes")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    settings.setValue(QStringLiteral("dock/panels"), QJsonDocument(panels).toJson(QJsonDocument::Compact));
    settings.setValue(QStringLiteral("dock/panelsLegacyV1Backup"), QByteArray("conflict"));
    settings.sync();
    QFile sourceSettings(settings.fileName());
    QVERIFY(sourceSettings.open(QIODevice::ReadOnly));
    const auto refusedBytes = sourceSettings.readAll(); sourceSettings.close();
    PanelRegistry refused;
    QVERIFY(refused.migrationDiagnostic().startsWith(QStringLiteral("backup-conflict:")));
    QVERIFY(sourceSettings.open(QIODevice::ReadOnly));
    QCOMPARE(sourceSettings.readAll(), refusedBytes);
    QCOMPARE(QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
        QStringLiteral("/themes")).entryList(QDir::Dirs | QDir::NoDotAndDotDot), managedBefore);
    QVERIFY(legacyFile.open(QIODevice::ReadOnly));
    QCOMPARE(legacyFile.readAll(), legacyBytes);
    legacyFile.close();
    QTemporaryDir external;
    const QString unreadable = external.filePath(QStringLiteral("unreadable.png"));
    QVERIFY(image.save(unreadable));
    QVERIFY(QFile::setPermissions(unreadable, {}));
    QVERIFY(!QFileInfo(unreadable).isReadable());
    panels[0] = QJsonObject{{QStringLiteral("id"), QStringLiteral("bottom")},
        {QStringLiteral("themeSource"), QUrl::fromLocalFile(unreadable).toString()}};
    settings.remove(QStringLiteral("dock/panelsLegacyV1Backup"));
    settings.setValue(QStringLiteral("dock/panels"), QJsonDocument(panels).toJson(QJsonDocument::Compact));
    settings.sync(); sourceSettings.close();
    QVERIFY(sourceSettings.open(QIODevice::ReadOnly));
    const auto beforeCopyFailure = sourceSettings.readAll(); sourceSettings.close();
    QTest::ignoreMessage(QtWarningMsg, "Panel registry load blocked: theme-migration-copy-failed");
    PanelRegistry copyFailure;
    QCOMPARE(copyFailure.migrationDiagnostic(), QStringLiteral("theme-migration-copy-failed"));
    QVERIFY(sourceSettings.open(QIODevice::ReadOnly));
    QCOMPARE(sourceSettings.readAll(), beforeCopyFailure);
    QCOMPARE(QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
        QStringLiteral("/themes")).entryList(QDir::Dirs | QDir::NoDotAndDotDot), managedBefore);
    QVERIFY(QDir(external.path()).entryList({QStringLiteral("*.json")}, QDir::Files).isEmpty());
    QVERIFY(QFile::setPermissions(unreadable, QFile::ReadOwner | QFile::WriteOwner));
}

void PanelRegistryTest::batchesNormalizedPanelUpdates()
{
    PanelRegistry registry;
    const int revision = registry.revision();

    registry.updatePanel(
        QStringLiteral("bottom"),
        {{QStringLiteral("edge"), QStringLiteral("invalid")},
         {QStringLiteral("screen"), -1},
         {QStringLiteral("iconSize"), 999},
         {QStringLiteral("spacing"), -10.0},
         {QStringLiteral("visibilityMode"), QStringLiteral("invalid")},
         {QStringLiteral("revealZone"), 999}});

    QCOMPARE(registry.revision(), revision + 1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("edge")).toString(),
             QStringLiteral("bottom"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("screen")).toInt(), 0);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("iconSize")).toInt(), 128);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("spacing")).toReal(), 0.0);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("visibilityMode")).toString(),
             QStringLiteral("always"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("revealZone")).toInt(), 64);
}

void PanelRegistryTest::checksBatchPersistenceBeforeRevision()
{
    PanelRegistry registry;
    QSignalSpy revisionSpy(&registry, &PanelRegistry::revisionChanged);
    const int initialRevision = registry.revision();

    QVERIFY(registry.updatePanelChecked(
        QStringLiteral("bottom"),
        {{QStringLiteral("edge"), QStringLiteral("TOP")},
         {QStringLiteral("screen"), 2},
         {QStringLiteral("height"), 91}}));
    QCOMPARE(registry.revision(), initialRevision + 1);
    QCOMPARE(revisionSpy.count(), 1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("edge")).toString(),
             QStringLiteral("top"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("screen")).toInt(), 2);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("height")).toInt(), 91);

    const QString blockedSettingsPath = m_settingsDirectory.filePath(
        QStringLiteral("not-a-directory"));
    QFile blocker(blockedSettingsPath);
    QVERIFY(blocker.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(blocker.write("blocked"), qint64(7));
    blocker.close();

    {
        const ScopedNativeSettingsPath blockedPath(
            blockedSettingsPath, m_settingsDirectory.path());
        QVERIFY(!registry.updatePanelChecked(
            QStringLiteral("bottom"),
            {{QStringLiteral("edge"), QStringLiteral("right")},
             {QStringLiteral("screen"), 4},
             {QStringLiteral("height"), 101}}));
    }

    QCOMPARE(registry.revision(), initialRevision + 1);
    QCOMPARE(revisionSpy.count(), 1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("edge")).toString(),
             QStringLiteral("top"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("screen")).toInt(), 2);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("height")).toInt(), 91);
}

void PanelRegistryTest::persistsAndRollsBackSettingsTransactionsAtomically()
{
    PanelRegistry registry;
    DockSettings dockSettings;
    const auto beforePanel = registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(beforePanel.has_value());
    const QVariantMap beforeGlobals = dockSettings.transactionSnapshot();
    QVariantMap candidateGlobals;
    QString errorMessage;
    QVERIFY(dockSettings.stageTransaction(
        {{QStringLiteral("magnification"), 2.1}},
        &candidateGlobals,
        &errorMessage));

    ArchDock::PanelSettingsTransactionRequest request{
        QStringLiteral("bottom"),
        beforePanel->settingsRevision,
        {
            {QStringLiteral("opacity"), 0.51},
            {QStringLiteral("width"), 911},
        },
        {{QStringLiteral("magnification"), 2.1}},
    };
    ArchDock::PanelSettingsTransactionOutcome outcome;
    const auto draft = ArchDock::PanelSettingsTransaction::prepare(
        *beforePanel,
        beforeGlobals,
        candidateGlobals,
        request,
        &outcome);
    QVERIFY(draft.has_value());

    QSignalSpy revisionSpy(&registry, &PanelRegistry::revisionChanged);
    QSignalSpy panelsSpy(&registry, &PanelRegistry::panelsChanged);
    QVERIFY2(registry.persistPanelSettingsTransaction(*draft, &errorMessage),
             qPrintable(errorMessage));
    QCOMPARE(revisionSpy.count(), 0);
    QCOMPARE(panelsSpy.count(), 0);
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("opacity")).toReal(),
             0.51);
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("width")).toInt(),
             911);
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("settingsRevision"))
                 .toULongLong(),
             beforePanel->settingsRevision + 1);
    QSettings persistedCandidate;
    QCOMPARE(persistedCandidate.value(QStringLiteral("dock/magnification")).toReal(),
             2.1);

    quint64 rollbackRevision = 0;
    QVERIFY2(registry.rollbackPanelSettingsTransaction(
                 *draft,
                 draft->candidatePanel.settingsRevision,
                 &rollbackRevision,
                 &errorMessage),
             qPrintable(errorMessage));
    QCOMPARE(rollbackRevision, beforePanel->settingsRevision + 2);
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("opacity")).toReal(),
             beforePanel->surface.opacity);
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("width")).toInt(),
             beforePanel->placement.width);
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("settingsRevision"))
                 .toULongLong(),
             rollbackRevision);
    QSettings persistedRollback;
    QCOMPARE(persistedRollback.value(QStringLiteral("dock/magnification")).toReal(),
             beforeGlobals.value(QStringLiteral("magnification")).toReal());
    QCOMPARE(revisionSpy.count(), 0);
    QCOMPARE(panelsSpy.count(), 0);

    registry.notifyPanelSettingsTransactionAdopted(true);
    QCOMPARE(revisionSpy.count(), 1);
    QCOMPARE(panelsSpy.count(), 1);
}

void PanelRegistryTest::segmentPersistenceIsAtomicAndReversible()
{
    PanelRegistry registry;
    DockSettings settings;
    const auto original = *registry.panelDefinition(QStringLiteral("bottom"));
    auto custom = original.segments.first();
    custom.id = QStringLiteral("custom");
    custom.source = QStringLiteral("custom");
    custom.order = 1;
    custom.background = QStringLiteral("solid");
    const QVariantList segments{original.segments.first().toVariantMap(), custom.toVariantMap()};
    const auto globals = settings.transactionSnapshot();
    ArchDock::PanelSettingsTransactionOutcome outcome;
    const auto draft = ArchDock::PanelSettingsTransaction::prepare(original, globals, globals,
        {original.identity.id, original.settingsRevision, {{QStringLiteral("segments"), segments}}, {}}, &outcome);
    QVERIFY(draft);
    const QString blockedSettingsPath = m_settingsDirectory.filePath(QStringLiteral("segments-blocked"));
    QFile blocker(blockedSettingsPath);
    QVERIFY(blocker.open(QIODevice::WriteOnly));
    blocker.close();
    QString error;
    {
        const ScopedNativeSettingsPath blockedPath(blockedSettingsPath, m_settingsDirectory.path());
        QVERIFY(!registry.persistPanelSettingsTransaction(*draft, &error));
    }
    QCOMPARE(*registry.panelDefinition(original.identity.id), original);
    QVERIFY2(registry.persistPanelSettingsTransaction(*draft, &error), qPrintable(error));
    QCOMPARE(registry.panelDefinition(original.identity.id)->segments.size(), 2);
    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelDefinition(original.identity.id)->segments, draft->candidatePanel.segments);
    QCOMPARE(reloaded.panelDefinition(original.identity.id)->host, original.host);
    QVERIFY(!registry.persistPanelSettingsTransaction(*draft, &error));
    quint64 rollbackRevision = 0;
    QVERIFY2(registry.rollbackPanelSettingsTransaction(*draft,
        draft->candidatePanel.settingsRevision, &rollbackRevision, &error), qPrintable(error));
    QCOMPARE(registry.panelDefinition(original.identity.id)->segments, original.segments);
    QCOMPARE(registry.panelDefinition(original.identity.id)->host, original.host);
    QCOMPARE(rollbackRevision, original.settingsRevision + 2);
    PanelRegistry rolledBack;
    QCOMPARE(rolledBack.panelDefinition(original.identity.id)->segments, original.segments);
}

void PanelRegistryTest::rejectsPreparedTransactionAfterInterveningUpdate()
{
    PanelRegistry registry;
    DockSettings dockSettings;
    const auto beforePanel = registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(beforePanel.has_value());
    const QVariantMap globals = dockSettings.transactionSnapshot();
    ArchDock::PanelSettingsTransactionRequest request{
        QStringLiteral("bottom"),
        beforePanel->settingsRevision,
        {{QStringLiteral("opacity"), 0.4}},
        {},
    };
    ArchDock::PanelSettingsTransactionOutcome outcome;
    const auto draft = ArchDock::PanelSettingsTransaction::prepare(
        *beforePanel, globals, globals, request, &outcome);
    QVERIFY(draft.has_value());

    QVERIFY(registry.updatePanelChecked(
        QStringLiteral("bottom"),
        {{QStringLiteral("iconSize"), 61}}));
    QString errorMessage;
    QVERIFY(!registry.persistPanelSettingsTransaction(*draft, &errorMessage));
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("opacity")).toReal(),
             beforePanel->surface.opacity);
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("iconSize")).toInt(),
             61);
    QVERIFY(errorMessage.contains(QStringLiteral("changed")));
}

void PanelRegistryTest::persistsAndResolvesIconOverridesAtomically()
{
    PanelRegistry registry;
    DockSettings dockSettings;
    const auto before = registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(before.has_value());
    const QString firstIdentity = QStringLiteral(
        "desktop.org.example.first.desktop");
    const QString secondIdentity = QStringLiteral(
        "desktop.org.example.second.desktop");
    ArchDock::IconOverrideTransactionOutcome outcome;
    const auto draft = ArchDock::IconOverrideTransaction::prepare(
        *before,
        {QStringLiteral("bottom"), before->settingsRevision, firstIdentity,
         {
             {QStringLiteral("customGlyph"),
              QStringLiteral("file:///missing/custom-icon.svg")},
             {QStringLiteral("customLabel"), QStringLiteral("First custom")},
             {QStringLiteral("tileEnabled"), false},
             {QStringLiteral("styleReference"), QStringLiteral("dark-orb")},
             {QStringLiteral("animationProfileReference"),
              QStringLiteral("future-orbit")},
         },
         false},
        &outcome,
        [&registry](const QString &styleId)
        {
            return registry.iconStyleDefinition(styleId)
                    .value(QStringLiteral("selectionStatus")).toString() ==
                QStringLiteral("selected");
        });
    QVERIFY(draft.has_value());

    QString persistenceError;
    QSignalSpy revisionSpy(&registry, &PanelRegistry::revisionChanged);
    QVERIFY2(registry.persistPanelDefinitionTransaction(
                 draft->previousPanel,
                 draft->candidatePanel,
                 dockSettings.transactionSnapshot(),
                 &persistenceError),
             qPrintable(persistenceError));
    QCOMPARE(revisionSpy.count(), 0);
    registry.notifyPanelSettingsTransactionAdopted(false);
    QCOMPARE(revisionSpy.count(), 1);

    const auto persisted = registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(persisted.has_value());
    QCOMPARE(persisted->settingsRevision, before->settingsRevision + 1);
    QVERIFY(persisted->iconStyle.perEntryOverrides.contains(firstIdentity));

    const QVariantMap firstEntry{
        {QStringLiteral("stableIdentity"), firstIdentity},
        {QStringLiteral("baseIconName"), QStringLiteral("applications-system")},
        {QStringLiteral("baseDisplayName"), QStringLiteral("First")},
    };
    const QVariantMap firstResolution = registry.resolveIconEntryOverride(
        *persisted, firstEntry);
    QVERIFY(firstResolution.value(
        QStringLiteral("overrideApplied")).toBool());
    QCOMPARE(firstResolution.value(QStringLiteral("resolvedGlyph")).toString(),
             QStringLiteral("applications-system"));
    QVERIFY(firstResolution.value(
        QStringLiteral("glyphFallbackApplied")).toBool());
    QCOMPARE(firstResolution.value(QStringLiteral("resolvedLabel")).toString(),
             QStringLiteral("First custom"));
    QVERIFY(!firstResolution.value(QStringLiteral("tileEnabled")).toBool());
    QCOMPARE(firstResolution.value(QStringLiteral("styleReference")).toString(),
             QStringLiteral("dark-orb"));
    QCOMPARE(firstResolution.value(QStringLiteral("iconStyleDefinition"))
                 .toMap().value(QStringLiteral("id")).toString(),
             QStringLiteral("dark-orb"));

    const QVariantMap secondEntry{
        {QStringLiteral("stableIdentity"), secondIdentity},
        {QStringLiteral("baseIconName"), QStringLiteral("utilities-terminal")},
        {QStringLiteral("baseDisplayName"), QStringLiteral("Second")},
    };
    const QVariantMap secondResolution = registry.resolveIconEntryOverride(
        *persisted, secondEntry);
    QVERIFY(!secondResolution.value(
        QStringLiteral("overrideApplied")).toBool());
    QCOMPARE(secondResolution.value(QStringLiteral("resolvedGlyph")).toString(),
             QStringLiteral("utilities-terminal"));
    QCOMPARE(secondResolution.value(QStringLiteral("resolvedLabel")).toString(),
             QStringLiteral("Second"));
    QCOMPARE(secondResolution.value(QStringLiteral("styleReference")).toString(),
             QStringLiteral("plain-original"));

    QVERIFY(!registry.persistPanelDefinitionTransaction(
        draft->previousPanel,
        draft->candidatePanel,
        dockSettings.transactionSnapshot(),
        &persistenceError));
    QVERIFY(persistenceError.contains(QStringLiteral("changed")));
}

void PanelRegistryTest::persistsNativePanelRecoveryOutcomes()
{
    PanelRegistry registry;
    const int initialRevision = registry.revision();

    QVERIFY(!registry.commitVerifiedNativePanelAssociation(
        QStringLiteral("missing"), 42, 73, QStringLiteral("token-a")));
    QVERIFY(!registry.commitVerifiedNativePanelAssociation(
        QStringLiteral("bottom"), 42, -1, QStringLiteral("token-a")));
    QVERIFY(!registry.commitVerifiedNativePanelAssociation(
        QStringLiteral("bottom"), 42, 73, QString{}));
    QVERIFY(!registry.recordNativePanelRecoveryFailure(QStringLiteral("bottom"), QString{}));
    QCOMPARE(registry.revision(), initialRevision);

    QVERIFY(registry.commitVerifiedNativePanelAssociation(
        QStringLiteral("bottom"), 42, 73, QStringLiteral("token-a")));
    QCOMPARE(registry.revision(), initialRevision + 1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativePanelId")).toInt(), 42);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeControlAppletId")).toInt(), -1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeDockAppletId")).toInt(), 73);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeOwnershipToken")).toString(),
             QStringLiteral("token-a"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryState")).toString(),
             QStringLiteral("ready"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryError")).toString(),
             QString{});

    PanelRegistry persistedSuccess;
    QCOMPARE(persistedSuccess.panelValue(QStringLiteral("bottom"), QStringLiteral("nativePanelId")).toInt(), 42);
    QCOMPARE(persistedSuccess.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeDockAppletId")).toInt(), 73);
    QCOMPARE(persistedSuccess.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeOwnershipToken")).toString(),
             QStringLiteral("token-a"));

    const int failureRevision = persistedSuccess.revision();
    QVERIFY(persistedSuccess.recordNativePanelRecoveryFailure(
        QStringLiteral("bottom"), QStringLiteral("renderer-verification-failed")));
    QCOMPARE(persistedSuccess.revision(), failureRevision + 1);
    QCOMPARE(persistedSuccess.panelValue(QStringLiteral("bottom"), QStringLiteral("nativePanelId")).toInt(), -1);
    QCOMPARE(persistedSuccess.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeControlAppletId")).toInt(), -1);
    QCOMPARE(persistedSuccess.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeDockAppletId")).toInt(), -1);
    QCOMPARE(persistedSuccess.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeOwnershipToken")).toString(),
             QString{});
    QCOMPARE(persistedSuccess.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryState")).toString(),
             QStringLiteral("recoverable-error"));
    QCOMPARE(persistedSuccess.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryError")).toString(),
             QStringLiteral("renderer-verification-failed"));

    // A Plasma panel that may be left over is found again by its token; the
    // next failure without one lets go of it.
    QVERIFY(persistedSuccess.recordNativePanelRecoveryFailure(
        QStringLiteral("bottom"), QStringLiteral("candidate-rollback-failed"), QStringLiteral("token-left")));
    QCOMPARE(persistedSuccess.panelValue(QStringLiteral("bottom"), QStringLiteral("nativePanelId")).toInt(), -1);
    QCOMPARE(persistedSuccess.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeOwnershipToken")).toString(),
             QStringLiteral("token-left"));
    QVERIFY(persistedSuccess.recordNativePanelRecoveryFailure(
        QStringLiteral("bottom"), QStringLiteral("renderer-verification-failed")));
    QCOMPARE(persistedSuccess.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeOwnershipToken")).toString(),
             QString{});

    PanelRegistry persistedFailure;
    QCOMPARE(persistedFailure.panelValue(QStringLiteral("bottom"), QStringLiteral("nativePanelId")).toInt(), -1);
    QCOMPARE(persistedFailure.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryState")).toString(),
             QStringLiteral("recoverable-error"));
    QCOMPARE(persistedFailure.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryError")).toString(),
             QStringLiteral("renderer-verification-failed"));

    const int recoveryRevision = persistedFailure.revision();
    QVERIFY(persistedFailure.commitVerifiedNativePanelAssociation(
        QStringLiteral("bottom"), 84, 91, QStringLiteral("token-b")));
    QCOMPARE(persistedFailure.revision(), recoveryRevision + 1);
    QCOMPARE(persistedFailure.panelValue(QStringLiteral("bottom"), QStringLiteral("nativePanelId")).toInt(), 84);
    QCOMPARE(persistedFailure.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeDockAppletId")).toInt(), 91);
    QCOMPARE(persistedFailure.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeOwnershipToken")).toString(),
             QStringLiteral("token-b"));
    QCOMPARE(persistedFailure.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryState")).toString(),
             QStringLiteral("ready"));
    QCOMPARE(persistedFailure.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryError")).toString(),
             QString{});
}

void PanelRegistryTest::persistsNativePanelRediscoveryOutcomes()
{
    PanelRegistry registry;
    QVERIFY(registry.commitVerifiedNativePanelAssociation(
        QStringLiteral("bottom"), 42, 73, QStringLiteral("token-a")));

    const int initialRevision = registry.revision();
    QVERIFY(!registry.rebindRecoveredNativePanelAssociation(
        QStringLiteral("bottom"), 84, -1, QStringLiteral("wrong-token")));
    QVERIFY(!registry.recordNativePanelRecoveryConflict(
        QStringLiteral("bottom"), QStringLiteral("wrong-token"),
        QStringLiteral("multiple-owned-hosts")));
    QCOMPARE(registry.revision(), initialRevision);

    QVERIFY(registry.rebindRecoveredNativePanelAssociation(
        QStringLiteral("bottom"), 84, -1, QStringLiteral("token-a")));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativePanelId")).toInt(), 84);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeDockAppletId")).toInt(), -1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeOwnershipToken")).toString(),
             QStringLiteral("token-a"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryState")).toString(),
             QStringLiteral("recovering"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryError")).toString(),
             QString{});

    QVERIFY(registry.recordNativePanelRecoveryConflict(
        QStringLiteral("bottom"), QStringLiteral("token-a"),
        QStringLiteral("multiple-owned-hosts")));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativePanelId")).toInt(), 84);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeDockAppletId")).toInt(), -1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeOwnershipToken")).toString(),
             QStringLiteral("token-a"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryState")).toString(),
             QStringLiteral("conflict"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryError")).toString(),
             QStringLiteral("multiple-owned-hosts"));

    PanelRegistry persistedConflict;
    QCOMPARE(persistedConflict.panelValue(QStringLiteral("bottom"), QStringLiteral("nativePanelId")).toInt(), 84);
    QCOMPARE(persistedConflict.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeOwnershipToken")).toString(),
             QStringLiteral("token-a"));
    QCOMPARE(persistedConflict.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryState")).toString(),
             QStringLiteral("conflict"));

    QVERIFY(persistedConflict.detachMissingNativePanelAssociation(
        QStringLiteral("bottom"), QStringLiteral("token-a"), true));
    QCOMPARE(persistedConflict.panelValue(QStringLiteral("bottom"), QStringLiteral("nativePanelId")).toInt(), -1);
    QCOMPARE(persistedConflict.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeDockAppletId")).toInt(), -1);
    QCOMPARE(persistedConflict.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeOwnershipToken")).toString(),
             QString{});
    QCOMPARE(persistedConflict.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryState")).toString(),
             QStringLiteral("recovering"));
    QCOMPARE(persistedConflict.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryError")).toString(),
             QStringLiteral("owned-host-not-found"));

    QVERIFY(persistedConflict.commitVerifiedNativePanelAssociation(
        QStringLiteral("bottom"), 91, 102, QStringLiteral("token-hidden")));
    persistedConflict.setPanelValue(QStringLiteral("bottom"), QStringLiteral("visible"), false);
    QVERIFY(persistedConflict.detachMissingNativePanelAssociation(
        QStringLiteral("bottom"), QStringLiteral("token-hidden"), false));
    QCOMPARE(persistedConflict.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryState")).toString(),
             QStringLiteral("detached"));
    QCOMPARE(persistedConflict.panelValue(QStringLiteral("bottom"), QStringLiteral("nativeRecoveryError")).toString(),
             QStringLiteral("owned-host-not-found"));
}

// An Empty edge panel carries the dock applet like every other edge panel,
// for the folders, files and applications added to it: its association
// needs the applet, and one found again without it is recovering until the
// applet is attached.
void PanelRegistryTest::emptyEdgePanelsCarryTheDock()
{
    PanelRegistry registry;
    const QString panel = registry.addPanel(QStringLiteral("top"), QStringLiteral("empty"));
    QVERIFY(!panel.isEmpty());
    QVERIFY(!registry.commitVerifiedNativePanelAssociation(panel, 42, -1, QStringLiteral("token-e")));
    QVERIFY(registry.commitVerifiedNativePanelAssociation(panel, 42, 73, QStringLiteral("token-e")));
    QCOMPARE(registry.panelValue(panel, QStringLiteral("nativeDockAppletId")).toInt(), 73);
    QCOMPARE(registry.panelValue(panel, QStringLiteral("nativeRecoveryState")).toString(),
             QStringLiteral("ready"));
    QVERIFY(registry.rebindRecoveredNativePanelAssociation(panel, 84, -1, QStringLiteral("token-e")));
    QCOMPARE(registry.panelValue(panel, QStringLiteral("nativeRecoveryState")).toString(),
             QStringLiteral("recovering"));
}

void PanelRegistryTest::reconcilesNativeContainmentLifecycle()
{
    const ArchDock::NativeContainmentAssociation active =
        ArchDock::reconciledNativeContainmentAssociation(42, 73, true, true);
    QCOMPARE(active.containmentId, 42);
    QCOMPARE(active.controlAppletId, 73);

    const ArchDock::NativeContainmentAssociation missing =
        ArchDock::reconciledNativeContainmentAssociation(42, 73, false, false);
    QCOMPARE(missing.containmentId, -1);
    QCOMPARE(missing.controlAppletId, -1);

    const ArchDock::NativeContainmentAssociation invalid =
        ArchDock::reconciledNativeContainmentAssociation(-1, 73, true, true);
    QCOMPARE(invalid.containmentId, -1);
    QCOMPARE(invalid.controlAppletId, -1);

    const ArchDock::NativeContainmentAssociation noControl =
        ArchDock::reconciledNativeContainmentAssociation(42, -5, true, true);
    QCOMPARE(noControl.containmentId, 42);
    QCOMPARE(noControl.controlAppletId, -1);

    const ArchDock::NativeContainmentAssociation unowned =
        ArchDock::reconciledNativeContainmentAssociation(42, 73, true, false);
    QCOMPARE(unowned.containmentId, -1);
    QCOMPARE(unowned.controlAppletId, -1);
}

void PanelRegistryTest::classifiesNativeContainmentMatches()
{
    using MatchStatus = ArchDock::NativeContainmentMatchStatus;

    const ArchDock::NativeContainmentMatch queryFailed =
        ArchDock::classifyNativeContainmentMatch(std::nullopt);
    QCOMPARE(queryFailed.status, MatchStatus::QueryFailed);
    QCOMPARE(queryFailed.containmentId, -1);

    const ArchDock::NativeContainmentMatch missing =
        ArchDock::classifyNativeContainmentMatch(-1);
    QCOMPARE(missing.status, MatchStatus::Missing);
    QCOMPARE(missing.containmentId, -1);

    const ArchDock::NativeContainmentMatch unique =
        ArchDock::classifyNativeContainmentMatch(42);
    QCOMPARE(unique.status, MatchStatus::Unique);
    QCOMPARE(unique.containmentId, 42);

    const ArchDock::NativeContainmentMatch conflict =
        ArchDock::classifyNativeContainmentMatch(-2);
    QCOMPARE(conflict.status, MatchStatus::Conflict);
    QCOMPARE(conflict.containmentId, -1);

    const ArchDock::NativeContainmentMatch malformed =
        ArchDock::classifyNativeContainmentMatch(-3);
    QCOMPARE(malformed.status, MatchStatus::QueryFailed);
    QCOMPARE(malformed.containmentId, -1);
}

void PanelRegistryTest::selectsNativeContainmentLifecycleIntent()
{
    using HostStatus = ArchDock::NativeContainmentHostStatus;
    using Intent = ArchDock::NativeContainmentLifecycleIntent;
    using Presentation = ArchDock::NativeContainmentPresentation;
    using Request = ArchDock::NativeContainmentLifecycleRequest;
    using State = ArchDock::NativeContainmentLifecycleState;

    struct LifecycleCase
    {
        const char *name;
        Request request;
        State state;
        Intent expectedIntent;
    };

    const std::array<LifecycleCase, 18> cases{{
        {"create a new missing host",
         Request::CreateNew,
         {true, HostStatus::Missing, false, Presentation::Hidden},
         Intent::CreateHost},
        {"attach renderer before showing an owned host",
         Request::Synchronize,
         {true, HostStatus::Owned, false, Presentation::Hidden},
         Intent::AttachRenderer},
        {"show an owned renderer host for a visible record",
         Request::Synchronize,
         {true, HostStatus::Owned, true, Presentation::Hidden},
         Intent::ShowHost},
        {"remove the owned host of a panel switched off",
         Request::Synchronize,
         {false, HostStatus::Owned, true, Presentation::Shown},
         Intent::RemoveHostPermanently},
        {"recreate a missing host for a visible record",
         Request::Synchronize,
         {true, HostStatus::Missing, false, Presentation::Hidden},
         Intent::RecreateMissingHost},
        {"permanently remove an owned host",
         Request::RemovePermanently,
         {false, HostStatus::Owned, true, Presentation::Hidden},
         Intent::RemoveHostPermanently},
        {"do not remove an owned host without a verified renderer association",
         Request::RemovePermanently,
         {false, HostStatus::Owned, false, Presentation::Hidden},
         Intent::NoAction},
        {"leave a hidden missing host absent",
         Request::Synchronize,
         {false, HostStatus::Missing, false, Presentation::Hidden},
         Intent::NoAction},
        {"leave a removed missing host absent",
         Request::RemovePermanently,
         {false, HostStatus::Missing, false, Presentation::Hidden},
         Intent::NoAction},
        {"leave a converged visible host unchanged",
         Request::Synchronize,
         {true, HostStatus::Owned, true, Presentation::Shown},
         Intent::NoAction},
        {"remove the host a switched-off panel was only hidden in",
         Request::Synchronize,
         {false, HostStatus::Owned, true, Presentation::Hidden},
         Intent::RemoveHostPermanently},
        {"attach the renderer of a switched-off panel, which its removal checks",
         Request::Synchronize,
         {false, HostStatus::Owned, false, Presentation::Hidden},
         Intent::AttachRenderer},
        {"do not remove a host asked to be made",
         Request::CreateNew,
         {false, HostStatus::Owned, true, Presentation::Shown},
         Intent::NoAction},
        {"do not attach a renderer to an unowned host",
         Request::Synchronize,
         {true, HostStatus::UnownedOrUnverified, false, Presentation::Hidden},
         Intent::NoAction},
        {"do not show an unowned host",
         Request::Synchronize,
         {true, HostStatus::UnownedOrUnverified, true, Presentation::Hidden},
         Intent::NoAction},
        {"do not hide an unowned host",
         Request::Synchronize,
         {false, HostStatus::UnownedOrUnverified, true, Presentation::Shown},
         Intent::NoAction},
        {"do not remove an unowned host",
         Request::RemovePermanently,
         {false, HostStatus::UnownedOrUnverified, true, Presentation::Shown},
         Intent::NoAction},
        {"do not replace an unowned host during creation",
         Request::CreateNew,
         {true, HostStatus::UnownedOrUnverified, false, Presentation::Hidden},
         Intent::NoAction},
    }};

    for (const LifecycleCase &testCase : cases)
    {
        const Intent actualIntent = ArchDock::nativeContainmentLifecycleIntent(
            testCase.request,
            testCase.state);
        QVERIFY2(actualIntent == testCase.expectedIntent, testCase.name);
    }
}

void PanelRegistryTest::selectsFreePanelCreationIntent()
{
    using Intent = ArchDock::FreePanelCreationIntent;
    using Origin = ArchDock::FreePanelCreationOrigin;
    using State = ArchDock::FreePanelCreationDecisionState;

    struct CreationCase
    {
        const char *name;
        State state;
        Intent expectedIntent;
    };

    const std::array<CreationCase, 8> cases{{
        {"create a Studio host",
         {Origin::Studio, true, 0, false},
         Intent::CreateHost},
        {"adopt the requesting desktop applet",
         {Origin::ExistingApplet, true, 0, false},
         Intent::AdoptHost},
        {"create the first host for a template token",
         {Origin::TemplateBridge, true, 0, false},
         Intent::CreateHost},
        {"return the one verified host for a repeated template token",
         {Origin::TemplateBridge, true, 1, true},
         Intent::ReturnExisting},
        {"reject a stale host for a repeated template token",
         {Origin::TemplateBridge, true, 1, false},
         Intent::Reject},
        {"reject conflicting hosts for one template token",
         {Origin::TemplateBridge, true, 2, true},
         Intent::Reject},
        {"reject an invalid template request",
         {Origin::TemplateBridge, false, 0, false},
         Intent::Reject},
        {"reject an invalid existing-applet request",
         {Origin::ExistingApplet, false, 0, false},
         Intent::Reject},
    }};

    for (const CreationCase &testCase : cases)
    {
        const Intent actualIntent = ArchDock::freePanelCreationIntent(testCase.state);
        QVERIFY2(actualIntent == testCase.expectedIntent, testCase.name);
    }
}

void PanelRegistryTest::persistsFreePanelCreationTransactionState()
{
    PanelRegistry registry;
    const QString token = QStringLiteral("archdock-free-test-transaction");
    const QString panelId = registry.beginFreePanelCreation(token);
    QVERIFY(!panelId.isEmpty());

    const auto pending = registry.freeHostAssociation(panelId);
    QVERIFY(pending.has_value());
    QVERIFY(pending->state == PanelRegistry::FreeHostState::HostedStale);
    QCOMPARE(pending->desktopContainmentId, -1);
    QCOMPARE(pending->dockAppletId, -1);
    QCOMPARE(pending->ownershipToken, token);
    QCOMPARE(registry.panelValue(
                 panelId, QStringLiteral("freeCreationState")).toString(),
             QStringLiteral("pending"));

    QVERIFY(registry.commitVerifiedFreeHostAssociation(
        panelId,
        42,
        73,
        token,
        1,
        QStringLiteral("output:1"),
        QStringLiteral("desktop")));
    const auto committed = registry.freeHostAssociation(panelId);
    QVERIFY(committed.has_value());
    QVERIFY(committed->state == PanelRegistry::FreeHostState::HostedOwned);
    QCOMPARE(registry.panelValue(
                 panelId, QStringLiteral("freeCreationState")).toString(),
             QStringLiteral("pending"));

    QVERIFY(registry.completeFreePanelCreation(panelId, token));
    QCOMPARE(registry.panelValue(
                 panelId, QStringLiteral("freeCreationState")).toString(),
             QStringLiteral("complete"));
    QVERIFY(!registry.discardFreePanelCreation(panelId, token));

    PanelRegistry reloaded;
    const auto persisted = reloaded.freeHostAssociation(panelId);
    QVERIFY(persisted.has_value());
    QVERIFY(persisted->state == PanelRegistry::FreeHostState::HostedOwned);
    QCOMPARE(persisted->desktopContainmentId, 42);
    QCOMPARE(persisted->dockAppletId, 73);
    QCOMPARE(persisted->ownershipToken, token);
    QCOMPARE(reloaded.panelValue(
                 panelId, QStringLiteral("freeCreationState")).toString(),
             QStringLiteral("complete"));

    const QString recoveryToken = QStringLiteral("archdock-free-test-recovery");
    const QString recoveryPanelId = registry.beginFreePanelCreation(recoveryToken);
    QVERIFY(!recoveryPanelId.isEmpty());
    QVERIFY(registry.recordRecoverableFreePanelCreation(
        recoveryPanelId,
        84,
        91,
        recoveryToken,
        2,
        QStringLiteral("output:2"),
        QStringLiteral("association-persist-failed"),
        QStringLiteral("host-rollback-query-failed")));
    const auto recoverable = registry.freeHostAssociation(recoveryPanelId);
    QVERIFY(recoverable.has_value());
    QVERIFY(recoverable->state == PanelRegistry::FreeHostState::HostedStale);
    QCOMPARE(recoverable->desktopContainmentId, 84);
    QCOMPARE(recoverable->dockAppletId, 91);
    QCOMPARE(recoverable->ownershipToken, recoveryToken);
    QCOMPARE(registry.panelValue(
                 recoveryPanelId, QStringLiteral("freeCreationState")).toString(),
             QStringLiteral("rollback-pending"));
    QCOMPARE(registry.panelValue(
                 recoveryPanelId, QStringLiteral("freeCreationError")).toString(),
             QStringLiteral("association-persist-failed"));
    QCOMPARE(registry.panelValue(
                 recoveryPanelId, QStringLiteral("freeRollbackError")).toString(),
             QStringLiteral("host-rollback-query-failed"));
    QVERIFY(!registry.discardFreePanelCreation(
        recoveryPanelId, QStringLiteral("wrong-token")));
    QVERIFY(registry.discardFreePanelCreation(recoveryPanelId, recoveryToken));
    QVERIFY(!registry.panelIds().contains(recoveryPanelId));
    // A creation given up keeps its number used up.
    const qint64 discarded = ArchDock::PanelNumberStore::numberOf(recoveryPanelId, NumberKind::Free);
    QVERIFY(discarded > 0);

    QTemporaryDir blockedRoot;
    QVERIFY(blockedRoot.isValid());
    const QString blockedPath = blockedRoot.filePath(QStringLiteral("not-a-directory"));
    QFile blocker(blockedPath);
    QVERIFY(blocker.open(QIODevice::WriteOnly));
    blocker.write("blocked");
    blocker.close();
    const QStringList idsBeforeFailure = registry.panelIds();
    {
        ScopedNativeSettingsPath blockedSettings(
            blockedPath, m_settingsDirectory.path());
        QVERIFY(registry.beginFreePanelCreation(
            QStringLiteral("archdock-free-test-allocation-failure")).isEmpty());
        QCOMPARE(registry.panelIds(), idsBeforeFailure);
    }
    // So does one whose record could not be saved.
    const QString afterFailure = registry.beginFreePanelCreation(
        QStringLiteral("archdock-free-test-after-failure"));
    QCOMPARE(ArchDock::PanelNumberStore::numberOf(afterFailure, NumberKind::Free), discarded + 2);
}

void PanelRegistryTest::rollsBackFreePanelCreationFailures()
{
    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QStringList panelIdsBefore = registry.panelIds();
        QTemporaryDir blockedRoot;
        QVERIFY(blockedRoot.isValid());
        const QString blockedPath = blockedRoot.filePath(QStringLiteral("not-a-directory"));
        QFile blocker(blockedPath);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.write("blocked");
        blocker.close();

        FreePanelHostHarness harness;
        ArchDock::FreePanelCreationResult result;
        {
            ScopedNativeSettingsPath blockedSettings(
                blockedPath, m_settingsDirectory.path());
            ArchDock::FreePanelController controller(registry, harness.operations());
            result = controller.create(studioFreePanelRequest());
        }
        QCOMPARE(result.errorCode, QStringLiteral("record-allocation-failed"));
        QCOMPARE(result.failureStage, QStringLiteral("record-allocation"));
        QVERIFY(!result.rollbackAttempted);
        QCOMPARE(registry.panelIds(), panelIdsBefore);
        QCOMPARE(harness.matchingCountCalls, 0);
        QCOMPARE(harness.createCalls, 0);
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        harness.bridgeScreen = std::nullopt;
        ArchDock::FreePanelCreationRequest request;
        request.origin = ArchDock::FreePanelCreationOrigin::TemplateBridge;
        request.bridgeContainmentId = 17;
        request.ownershipToken = QStringLiteral("archdock-free-template-17:test");
        const FreePanelControllerRun run = runFreePanelController(harness, request);
        QCOMPARE(run.result.errorCode, QStringLiteral("bootstrap-bridge-unverified"));
        QCOMPARE(run.result.failureStage, QStringLiteral("bridge-verification"));
        QVERIFY(!run.result.rollbackAttempted);
        QCOMPARE(run.panelIdsAfter, run.panelIdsBefore);
        QCOMPARE(harness.bridgeScreenCalls, 1);
        QCOMPARE(harness.createCalls, 0);
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        harness.matchingCount = std::nullopt;
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QCOMPARE(run.result.errorCode, QStringLiteral("host-preflight-query-failed"));
        QCOMPARE(run.result.failureStage, QStringLiteral("host-preflight"));
        QVERIFY(run.result.rollbackAttempted);
        QVERIFY(run.result.rollbackSucceeded);
        QCOMPARE(run.panelIdsAfter, run.panelIdsBefore);
        QCOMPARE(harness.matchingCountCalls, 1);
        QCOMPARE(harness.createCalls, 0);
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        harness.createResult.outcome = ArchDock::FreePanelHostMutationOutcome::NoHost;
        harness.createResult.host = {};
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QCOMPARE(run.result.errorCode, QStringLiteral("host-creation-failed"));
        QVERIFY(run.result.rollbackSucceeded);
        QCOMPARE(run.panelIdsAfter, run.panelIdsBefore);
        QCOMPARE(harness.createCalls, 1);
        QCOMPARE(harness.exactRemovalCalls, 0);
        QCOMPARE(harness.identityRemovalCalls, 0);
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        harness.createResult.outcome =
            ArchDock::FreePanelHostMutationOutcome::CandidateUnverified;
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QCOMPARE(run.result.errorCode, QStringLiteral("host-creation-unverified"));
        QVERIFY(run.result.rollbackSucceeded);
        QCOMPARE(run.panelIdsAfter, run.panelIdsBefore);
        QCOMPARE(harness.exactRemovalCalls, 1);
        QCOMPARE(harness.identityRemovalCalls, 0);
        QCOMPARE(harness.removedHost.desktopContainmentId, 42);
        QCOMPARE(harness.removedHost.dockAppletId, 73);
        QVERIFY(harness.removedPanelId.startsWith(QStringLiteral("free-")));
        QVERIFY(harness.removedToken.startsWith(QStringLiteral("archdock-free-")));
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        harness.createResult.outcome =
            ArchDock::FreePanelHostMutationOutcome::Indeterminate;
        harness.createResult.host = {42, -1};
        harness.identityRemoval = ArchDock::FreePanelRemovalOutcome::Removed;
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QCOMPARE(run.result.errorCode, QStringLiteral("host-creation-indeterminate"));
        QVERIFY(run.result.rollbackSucceeded);
        QCOMPARE(run.panelIdsAfter, run.panelIdsBefore);
        QCOMPARE(harness.exactRemovalCalls, 0);
        QCOMPARE(harness.identityRemovalCalls, 1);
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        harness.verificationResults = {
            ArchDock::FreePanelHostVerificationOutcome::Missing};
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QCOMPARE(run.result.errorCode, QStringLiteral("host-verification-missing"));
        QVERIFY(run.result.rollbackSucceeded);
        QCOMPARE(run.panelIdsAfter, run.panelIdsBefore);
        QCOMPARE(harness.verifyCalls, 1);
        QCOMPARE(harness.exactRemovalCalls, 0);
    }

    {
        clearPanelRegistrySettings();
        QTemporaryDir blockedRoot;
        QVERIFY(blockedRoot.isValid());
        const QString blockedPath = blockedRoot.filePath(QStringLiteral("not-a-directory"));
        QFile blocker(blockedPath);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.write("blocked");
        blocker.close();

        FreePanelHostHarness harness;
        harness.onVerify = [blockedPath](int callIndex)
        {
            if (callIndex == 0)
            {
                QSettings::setPath(
                    QSettings::NativeFormat,
                    QSettings::UserScope,
                    blockedPath);
            }
        };
        harness.onExactRemoval = [this]
        {
            QSettings::setPath(
                QSettings::NativeFormat,
                QSettings::UserScope,
                m_settingsDirectory.path());
        };
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QSettings::setPath(
            QSettings::NativeFormat,
            QSettings::UserScope,
            m_settingsDirectory.path());
        QCOMPARE(run.result.errorCode, QStringLiteral("association-persist-failed"));
        QVERIFY(run.result.rollbackSucceeded);
        QCOMPARE(run.panelIdsAfter, run.panelIdsBefore);
        QCOMPARE(harness.exactRemovalCalls, 1);
    }

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QStringList panelIdsBefore = registry.panelIds();
        bool associationCorrupted = false;
        QString corruptedPanelId;
        const QMetaObject::Connection connection = connect(
            &registry,
            &PanelRegistry::revisionChanged,
            &registry,
            [&]
            {
                if (associationCorrupted)
                {
                    return;
                }
                for (const QString &panelId : registry.panelIds())
                {
                    const auto association = registry.freeHostAssociation(panelId);
                    if (!association.has_value() ||
                        association->state != PanelRegistry::FreeHostState::HostedOwned ||
                        registry.panelValue(
                            panelId,
                            QStringLiteral("freeCreationState")).toString() !=
                            QStringLiteral("pending"))
                    {
                        continue;
                    }

                    associationCorrupted = true;
                    corruptedPanelId = panelId;
                    registry.updatePanel(
                        panelId,
                        {{QStringLiteral("screenId"),
                          QStringLiteral("output:readback-mismatch")}});
                    return;
                }
            });

        FreePanelHostHarness harness;
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelCreationResult result = controller.create(
            studioFreePanelRequest());
        disconnect(connection);

        QVERIFY(associationCorrupted);
        QVERIFY(!corruptedPanelId.isEmpty());
        QCOMPARE(result.errorCode, QStringLiteral("association-readback-failed"));
        QCOMPARE(result.failureStage, QStringLiteral("association-readback"));
        QVERIFY(result.rollbackAttempted);
        QVERIFY(result.rollbackSucceeded);
        QCOMPARE(registry.panelIds(), panelIdsBefore);
        QVERIFY(!registry.panelIds().contains(corruptedPanelId));
        QCOMPARE(harness.exactRemovalCalls, 1);
        QCOMPARE(harness.identityRemovalCalls, 0);
        QCOMPARE(harness.removedHost.desktopContainmentId, 42);
        QCOMPARE(harness.removedHost.dockAppletId, 73);
        QCOMPARE(harness.removedPanelId, corruptedPanelId);
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        harness.bridgeRemoval = ArchDock::FreePanelRemovalOutcome::Refused;
        ArchDock::FreePanelCreationRequest request;
        request.origin = ArchDock::FreePanelCreationOrigin::TemplateBridge;
        request.bridgeContainmentId = 19;
        request.ownershipToken = QStringLiteral("archdock-free-template-19:test");
        const FreePanelControllerRun run = runFreePanelController(harness, request);
        QCOMPARE(run.result.errorCode, QStringLiteral("bootstrap-cleanup-refused"));
        QCOMPARE(run.result.failureStage, QStringLiteral("bootstrap-cleanup"));
        QVERIFY(run.result.rollbackSucceeded);
        QCOMPARE(run.panelIdsAfter, run.panelIdsBefore);
        QCOMPARE(harness.bridgeScreenCalls, 1);
        QCOMPARE(harness.bridgeRemovalCalls, 1);
        QCOMPARE(harness.exactRemovalCalls, 1);
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        harness.verificationResults = {
            ArchDock::FreePanelHostVerificationOutcome::Owned,
            ArchDock::FreePanelHostVerificationOutcome::Missing};
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QCOMPARE(run.result.errorCode, QStringLiteral("final-host-readback-missing"));
        QCOMPARE(run.result.failureStage, QStringLiteral("final-readback"));
        QVERIFY(run.result.rollbackSucceeded);
        QCOMPARE(run.panelIdsAfter, run.panelIdsBefore);
        QCOMPARE(harness.verifyCalls, 2);
        QCOMPARE(harness.exactRemovalCalls, 0);
    }

    {
        clearPanelRegistrySettings();
        QTemporaryDir blockedRoot;
        QVERIFY(blockedRoot.isValid());
        const QString blockedPath = blockedRoot.filePath(QStringLiteral("not-a-directory"));
        QFile blocker(blockedPath);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.write("blocked");
        blocker.close();

        FreePanelHostHarness harness;
        harness.onVerify = [blockedPath](int callIndex)
        {
            if (callIndex == 1)
            {
                QSettings::setPath(
                    QSettings::NativeFormat,
                    QSettings::UserScope,
                    blockedPath);
            }
        };
        harness.onExactRemoval = [this]
        {
            QSettings::setPath(
                QSettings::NativeFormat,
                QSettings::UserScope,
                m_settingsDirectory.path());
        };
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QSettings::setPath(
            QSettings::NativeFormat,
            QSettings::UserScope,
            m_settingsDirectory.path());
        QCOMPARE(
            run.result.errorCode,
            QStringLiteral("creation-completion-persist-failed"));
        QVERIFY(run.result.rollbackSucceeded);
        QCOMPARE(run.panelIdsAfter, run.panelIdsBefore);
        QCOMPARE(harness.verifyCalls, 2);
        QCOMPARE(harness.exactRemovalCalls, 1);
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QVERIFY(run.result.success);
        QCOMPARE(run.result.status, QStringLiteral("created"));
        QVERIFY(run.result.ownershipVerified);
        QCOMPARE(run.panelIdsAfter.size(), run.panelIdsBefore.size() + 1);
        QCOMPARE(harness.matchingCountCalls, 1);
        QCOMPARE(harness.createCalls, 1);
        QCOMPARE(harness.verifyCalls, 2);
        QCOMPARE(harness.exactRemovalCalls, 0);
        PanelRegistry reloaded;
        const auto association = reloaded.freeHostAssociation(run.result.panelId);
        QVERIFY(association.has_value());
        QCOMPARE(association->state, PanelRegistry::FreeHostState::HostedOwned);
        QCOMPARE(association->desktopContainmentId, 42);
        QCOMPARE(association->dockAppletId, 73);
        QVERIFY(association->ownershipToken.startsWith(
            QStringLiteral("archdock-free-")));
        QCOMPARE(reloaded.panelValue(
                     run.result.panelId,
                     QStringLiteral("freeCreationState")).toString(),
                 QStringLiteral("complete"));
    }

    {
        clearPanelRegistrySettings();
        ArchDock::FreePanelCreationRequest request;
        request.origin = ArchDock::FreePanelCreationOrigin::TemplateBridge;
        request.bridgeContainmentId = 29;
        request.ownershipToken = QStringLiteral("archdock-free-template-29:test");

        FreePanelHostHarness firstHarness;
        const FreePanelControllerRun firstRun = runFreePanelController(
            firstHarness, request);
        QVERIFY(firstRun.result.success);
        QCOMPARE(firstRun.result.status, QStringLiteral("created"));
        QCOMPARE(firstHarness.bridgeRemovalCalls, 1);
        PanelRegistry afterFirstCreation;
        const auto firstAssociation = afterFirstCreation.freeHostAssociation(
            firstRun.result.panelId);
        QVERIFY(firstAssociation.has_value());
        QCOMPARE(firstAssociation->state, PanelRegistry::FreeHostState::HostedOwned);
        QCOMPARE(firstAssociation->ownershipToken, request.ownershipToken);

        FreePanelHostHarness repeatedHarness;
        repeatedHarness.bridgeRemoval =
            ArchDock::FreePanelRemovalOutcome::AlreadyAbsent;
        const FreePanelControllerRun repeatedRun = runFreePanelController(
            repeatedHarness, request);
        QVERIFY(repeatedRun.result.success);
        QCOMPARE(repeatedRun.result.status, QStringLiteral("existing"));
        QCOMPARE(repeatedRun.result.panelId, firstRun.result.panelId);
        QCOMPARE(repeatedRun.panelIdsAfter, repeatedRun.panelIdsBefore);
        QCOMPARE(repeatedHarness.createCalls, 0);
        QCOMPARE(repeatedHarness.verifyCalls, 1);
        QCOMPARE(repeatedHarness.bridgeRemovalCalls, 1);
        PanelRegistry afterRepeatedCreation;
        QCOMPARE(afterRepeatedCreation.panelIds(), repeatedRun.panelIdsBefore);
        const auto repeatedAssociation = afterRepeatedCreation.freeHostAssociation(
            repeatedRun.result.panelId);
        QVERIFY(repeatedAssociation.has_value());
        QCOMPARE(repeatedAssociation->ownershipToken, request.ownershipToken);
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        harness.adoptResult = {
            ArchDock::FreePanelHostMutationOutcome::Verified,
            {55, 66},
            2};
        ArchDock::FreePanelCreationRequest request;
        request.origin = ArchDock::FreePanelCreationOrigin::ExistingApplet;
        request.existingDesktopContainmentId = 55;
        request.existingDockAppletId = 66;
        const FreePanelControllerRun run = runFreePanelController(harness, request);
        QVERIFY(run.result.success);
        QCOMPARE(run.result.status, QStringLiteral("adopted"));
        QCOMPARE(run.result.desktopContainmentId, 55);
        QCOMPARE(run.result.dockAppletId, 66);
        QCOMPARE(harness.adoptCalls, 1);
        QCOMPARE(harness.verifyCalls, 2);
        PanelRegistry reloaded;
        const auto association = reloaded.freeHostAssociation(run.result.panelId);
        QVERIFY(association.has_value());
        QCOMPARE(association->state, PanelRegistry::FreeHostState::HostedOwned);
        QCOMPARE(association->desktopContainmentId, 55);
        QCOMPARE(association->dockAppletId, 66);
        QCOMPARE(reloaded.panelValue(
                     run.result.panelId,
                     QStringLiteral("freeCreationState")).toString(),
                 QStringLiteral("complete"));
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        harness.adoptResult.outcome = ArchDock::FreePanelHostMutationOutcome::NoHost;
        ArchDock::FreePanelCreationRequest request;
        request.origin = ArchDock::FreePanelCreationOrigin::ExistingApplet;
        request.existingDesktopContainmentId = 900;
        request.existingDockAppletId = 901;
        const FreePanelControllerRun run = runFreePanelController(harness, request);
        QCOMPARE(run.result.errorCode, QStringLiteral("host-adoption-failed"));
        QVERIFY(run.result.rollbackSucceeded);
        QCOMPARE(run.panelIdsAfter, run.panelIdsBefore);
        QCOMPARE(harness.exactRemovalCalls, 0);
        QCOMPARE(harness.identityRemovalCalls, 0);
    }
}

void PanelRegistryTest::reportsFreePanelRollbackFailures()
{
    {
        clearPanelRegistrySettings();
        QTemporaryDir blockedRoot;
        QVERIFY(blockedRoot.isValid());
        const QString blockedPath = blockedRoot.filePath(QStringLiteral("not-a-directory"));
        QFile blocker(blockedPath);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.write("blocked");
        blocker.close();

        FreePanelHostHarness harness;
        harness.exactRemoval = ArchDock::FreePanelRemovalOutcome::Refused;
        harness.onVerify = [blockedPath](int callIndex)
        {
            if (callIndex == 0)
            {
                QSettings::setPath(
                    QSettings::NativeFormat,
                    QSettings::UserScope,
                    blockedPath);
            }
        };
        harness.onExactRemoval = [this]
        {
            QSettings::setPath(
                QSettings::NativeFormat,
                QSettings::UserScope,
                m_settingsDirectory.path());
        };
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QSettings::setPath(
            QSettings::NativeFormat,
            QSettings::UserScope,
            m_settingsDirectory.path());

        QCOMPARE(run.result.errorCode, QStringLiteral("association-persist-failed"));
        QCOMPARE(run.result.failureStage, QStringLiteral("association-persistence"));
        QVERIFY(run.result.rollbackAttempted);
        QVERIFY(!run.result.rollbackSucceeded);
        QCOMPARE(run.result.rollbackErrorCode, QStringLiteral("host-rollback-refused"));
        QCOMPARE(run.result.status, QStringLiteral("rollback-pending"));
        QVERIFY(run.result.recoverable);
        QCOMPARE(harness.exactRemovalCalls, 1);
        QCOMPARE(harness.identityRemovalCalls, 0);
        QCOMPARE(harness.removedPanelId, run.result.panelId);

        PanelRegistry reloaded;
        const auto retained = reloaded.freeHostAssociation(run.result.panelId);
        QVERIFY(retained.has_value());
        QVERIFY(retained->state == PanelRegistry::FreeHostState::HostedStale);
        QCOMPARE(retained->desktopContainmentId, 42);
        QCOMPARE(retained->dockAppletId, 73);
        QCOMPARE(retained->ownershipToken, harness.removedToken);
        QCOMPARE(reloaded.panelValue(
                     run.result.panelId,
                     QStringLiteral("freeCreationError")).toString(),
                 QStringLiteral("association-persist-failed"));
        QCOMPARE(reloaded.panelValue(
                     run.result.panelId,
                     QStringLiteral("freeRollbackError")).toString(),
                 QStringLiteral("host-rollback-refused"));
    }

    {
        clearPanelRegistrySettings();
        QTemporaryDir blockedRoot;
        QVERIFY(blockedRoot.isValid());
        const QString blockedPath = blockedRoot.filePath(QStringLiteral("not-a-directory"));
        QFile blocker(blockedPath);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.write("blocked");
        blocker.close();

        FreePanelHostHarness harness;
        harness.createResult.outcome = ArchDock::FreePanelHostMutationOutcome::NoHost;
        harness.createResult.host = {};
        harness.onCreate = [blockedPath]
        {
            QSettings::setPath(
                QSettings::NativeFormat,
                QSettings::UserScope,
                blockedPath);
        };
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QSettings::setPath(
            QSettings::NativeFormat,
            QSettings::UserScope,
            m_settingsDirectory.path());

        QCOMPARE(run.result.errorCode, QStringLiteral("host-creation-failed"));
        QVERIFY(!run.result.rollbackSucceeded);
        QCOMPARE(
            run.result.rollbackErrorCode,
            QStringLiteral(
                "record-discard-failed+recovery-record-persist-failed"));
        QVERIFY(run.result.recoverable);
        QVERIFY(run.panelIdsAfter.contains(run.result.panelId));
        QCOMPARE(harness.createCalls, 1);
        QCOMPARE(harness.exactRemovalCalls, 0);
        QCOMPARE(harness.identityRemovalCalls, 0);

        PanelRegistry reloaded;
        const auto retained = reloaded.freeHostAssociation(run.result.panelId);
        QVERIFY(retained.has_value());
        QVERIFY(retained->state == PanelRegistry::FreeHostState::HostedStale);
        QVERIFY(retained->ownershipToken.startsWith(QStringLiteral("archdock-free-")));
        QCOMPARE(reloaded.panelValue(
                     run.result.panelId,
                     QStringLiteral("freeCreationState")).toString(),
                 QStringLiteral("pending"));
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        harness.createResult.outcome =
            ArchDock::FreePanelHostMutationOutcome::Indeterminate;
        harness.createResult.host = {42, -1};
        harness.identityRemoval = ArchDock::FreePanelRemovalOutcome::AlreadyAbsent;
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QCOMPARE(run.result.errorCode, QStringLiteral("host-creation-indeterminate"));
        QCOMPARE(
            run.result.rollbackErrorCode,
            QStringLiteral("host-rollback-absence-unverified"));
        QVERIFY(run.result.recoverable);
        QCOMPARE(harness.identityRemovalCalls, 1);
        QCOMPARE(harness.exactRemovalCalls, 0);
    }

    {
        clearPanelRegistrySettings();
        FreePanelHostHarness harness;
        harness.createResult.outcome =
            ArchDock::FreePanelHostMutationOutcome::Indeterminate;
        harness.createResult.host = {42, -1};
        harness.identityRemoval = ArchDock::FreePanelRemovalOutcome::QueryFailed;
        const FreePanelControllerRun run = runFreePanelController(
            harness, studioFreePanelRequest());
        QCOMPARE(run.result.errorCode, QStringLiteral("host-creation-indeterminate"));
        QCOMPARE(
            run.result.rollbackErrorCode,
            QStringLiteral("host-rollback-query-failed"));
        QVERIFY(run.result.recoverable);
        QCOMPARE(harness.identityRemovalCalls, 1);
        QCOMPARE(harness.exactRemovalCalls, 0);
        QCOMPARE(harness.createCalls, 1);
    }
}

void PanelRegistryTest::recoversFreePanelHostLifecycle()
{
    using DiscoveryOutcome = ArchDock::FreePanelHostDiscoveryOutcome;
    using LifecycleOutcome = ArchDock::FreePanelLifecycleOutcome;

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-recovery-unique");
        const QString panelId = createOwnedFreePanelRecord(registry, token, 900, 901, 0);
        QVERIFY(!panelId.isEmpty());
        registry.updatePanel(
            panelId,
            {{QStringLiteral("freeHostState"), QStringLiteral("hosted-stale")}});

        FreePanelHostHarness harness;
        harness.discoveryResult = {DiscoveryOutcome::Unique, {42, 73}, 2};
        QSignalSpy revisionSpy(&registry, &PanelRegistry::revisionChanged);
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult first = controller.synchronize(panelId);
        QVERIFY(first.success);
        QCOMPARE(first.outcome, LifecycleOutcome::Rebound);
        const auto rebound = registry.freeHostAssociation(panelId);
        QVERIFY(rebound.has_value());
        QCOMPARE(rebound->state, PanelRegistry::FreeHostState::HostedOwned);
        QCOMPARE(rebound->desktopContainmentId, 42);
        QCOMPARE(rebound->dockAppletId, 73);
        QCOMPARE(rebound->ownershipToken, token);
        QCOMPARE(rebound->screenIndex, 2);
        QCOMPARE(rebound->screenId, QStringLiteral("output:2"));
        QCOMPARE(registry.panelValue(
                     panelId, QStringLiteral("freeRecoveryError")).toString(),
                 QString{});
        const int revisionCountAfterFirstSync = revisionSpy.count();

        const ArchDock::FreePanelLifecycleResult repeated = controller.synchronize(panelId);
        QVERIFY(repeated.success);
        QCOMPARE(repeated.outcome, LifecycleOutcome::Rebound);
        QCOMPARE(harness.discoverCalls, 2);
        QCOMPARE(harness.verifyCalls, 2);
        QCOMPARE(revisionSpy.count(), revisionCountAfterFirstSync);

        // Its screen unplugged, the panel has a stand-in screen's number and
        // Plasma shows its desktop on no screen: it keeps its own screen's id.
        registry.updatePanel(panelId, {{QStringLiteral("screen"), 0}});
        harness.discoveryResult.screenIndex = -1;
        QVERIFY(controller.synchronize(panelId).success);
        const auto away = registry.freeHostAssociation(panelId);
        QVERIFY(away.has_value());
        QCOMPARE(away->screenIndex, 0);
        QCOMPARE(away->screenId, QStringLiteral("output:2"));

        // A record without an id still gets its number's.
        registry.updatePanel(panelId, {{QStringLiteral("screenId"), QString{}}});
        QVERIFY(controller.synchronize(panelId).success);
        QCOMPARE(registry.freeHostAssociation(panelId)->screenId, QStringLiteral("output:0"));
    }

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-recovery-missing");
        const QString panelId = createOwnedFreePanelRecord(registry, token);
        QVERIFY(!panelId.isEmpty());

        FreePanelHostHarness harness;
        harness.discoveryResult = {DiscoveryOutcome::Missing, {}, -1};
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult missing = controller.synchronize(panelId);
        QVERIFY(missing.success);
        QCOMPARE(missing.outcome, LifecycleOutcome::Detached);
        const auto detached = registry.freeHostAssociation(panelId);
        QVERIFY(detached.has_value());
        QCOMPARE(detached->state, PanelRegistry::FreeHostState::Detached);
        QCOMPARE(detached->desktopContainmentId, -1);
        QCOMPARE(detached->dockAppletId, -1);
        QCOMPARE(detached->ownershipToken, QString{});
        QCOMPARE(registry.panelValue(
                     panelId, QStringLiteral("freeRecoveryError")).toString(),
                 QStringLiteral("owned-host-not-found"));

        const ArchDock::FreePanelLifecycleResult repeated = controller.synchronize(panelId);
        QVERIFY(repeated.success);
        QCOMPARE(repeated.outcome, LifecycleOutcome::Detached);
        QCOMPARE(harness.discoverCalls, 1);
        QCOMPARE(harness.verifyCalls, 0);
    }

    {
        // A widget not found while the backend may not yet see Plasma's
        // restored layout: asked not to detach, the controller defers and
        // leaves the record exactly as it was.
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-recovery-deferred");
        const QString panelId = createOwnedFreePanelRecord(registry, token);
        QVERIFY(!panelId.isEmpty());
        const auto before = registry.freeHostAssociation(panelId);
        QVERIFY(before.has_value());

        FreePanelHostHarness harness;
        harness.discoveryResult = {DiscoveryOutcome::Missing, {}, -1};
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult deferred = controller.synchronize(panelId, false);
        QVERIFY(deferred.success);
        QCOMPARE(deferred.outcome, LifecycleOutcome::Deferred);
        const auto after = registry.freeHostAssociation(panelId);
        QVERIFY(after.has_value());
        QCOMPARE(after->state, before->state);
        QCOMPARE(after->desktopContainmentId, before->desktopContainmentId);
        QCOMPARE(after->dockAppletId, before->dockAppletId);
        QCOMPARE(after->ownershipToken, token);
        QVERIFY(registry.panelValue(panelId, QStringLiteral("freeRecoveryError")).toString().isEmpty());

        // Allowed to detach, the same miss detaches as before.
        const ArchDock::FreePanelLifecycleResult decided = controller.synchronize(panelId);
        QVERIFY(decided.success);
        QCOMPARE(decided.outcome, LifecycleOutcome::Detached);
    }

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-recovery-conflict");
        const QString panelId = createOwnedFreePanelRecord(registry, token);
        QVERIFY(!panelId.isEmpty());
        const auto before = registry.freeHostAssociation(panelId);

        FreePanelHostHarness harness;
        harness.discoveryResult = {DiscoveryOutcome::Conflict, {}, -1};
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult conflict = controller.synchronize(panelId);
        QVERIFY(!conflict.success);
        QCOMPARE(conflict.outcome, LifecycleOutcome::Conflict);
        const auto retained = registry.freeHostAssociation(panelId);
        QVERIFY(before.has_value());
        QVERIFY(retained.has_value());
        QCOMPARE(retained->state, PanelRegistry::FreeHostState::HostedStale);
        QCOMPARE(retained->desktopContainmentId, before->desktopContainmentId);
        QCOMPARE(retained->dockAppletId, before->dockAppletId);
        QCOMPARE(retained->ownershipToken, token);
        QCOMPARE(registry.panelValue(
                     panelId, QStringLiteral("freeRecoveryError")).toString(),
                 QStringLiteral("owned-host-conflict"));
        QCOMPARE(harness.verifyCalls, 0);
        QCOMPARE(harness.exactRemovalCalls, 0);
    }

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-recovery-query");
        const QString panelId = createOwnedFreePanelRecord(registry, token);
        QVERIFY(!panelId.isEmpty());

        FreePanelHostHarness harness;
        harness.discoveryResult = {DiscoveryOutcome::QueryFailed, {}, -1};
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult queryFailed = controller.synchronize(panelId);
        QVERIFY(!queryFailed.success);
        QCOMPARE(queryFailed.outcome, LifecycleOutcome::QueryFailed);
        const auto retained = registry.freeHostAssociation(panelId);
        QVERIFY(retained.has_value());
        QCOMPARE(retained->desktopContainmentId, 42);
        QCOMPARE(retained->dockAppletId, 73);
        QCOMPARE(retained->ownershipToken, token);
        QCOMPARE(registry.panelValue(
                     panelId, QStringLiteral("freeRecoveryError")).toString(),
                 QStringLiteral("owned-host-query-failed"));
        QCOMPARE(harness.verifyCalls, 0);
    }

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-recovery-unowned");
        const QString panelId = createOwnedFreePanelRecord(registry, token);
        QVERIFY(!panelId.isEmpty());

        FreePanelHostHarness harness;
        harness.verificationResults = {
            ArchDock::FreePanelHostVerificationOutcome::UnownedOrUnverified};
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult refused = controller.synchronize(panelId);
        QVERIFY(!refused.success);
        QCOMPARE(refused.outcome, LifecycleOutcome::Refused);
        QVERIFY(registry.panelIds().contains(panelId));
        QCOMPARE(harness.exactRemovalCalls, 0);
    }
}

void PanelRegistryTest::removesFreePanelHostLifecycleSafely()
{
    using DiscoveryOutcome = ArchDock::FreePanelHostDiscoveryOutcome;
    using LifecycleOutcome = ArchDock::FreePanelLifecycleOutcome;
    using RemovalOutcome = ArchDock::FreePanelRemovalOutcome;

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-removal-owned");
        const QString panelId = createOwnedFreePanelRecord(registry, token, 900, 901, 0);
        QVERIFY(!panelId.isEmpty());

        FreePanelHostHarness harness;
        harness.discoveryResult = {DiscoveryOutcome::Unique, {42, 73}, 2};
        bool recordPresentDuringRemoval = false;
        bool associationReboundBeforeRemoval = false;
        harness.onExactRemoval = [&]
        {
            recordPresentDuringRemoval = registry.panelIds().contains(panelId);
            const auto association = registry.freeHostAssociation(panelId);
            associationReboundBeforeRemoval = association.has_value() &&
                association->state == PanelRegistry::FreeHostState::HostedOwned &&
                association->desktopContainmentId == 42 &&
                association->dockAppletId == 73 &&
                association->ownershipToken == token;
        };

        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult removed = controller.remove(panelId);
        QVERIFY(removed.success);
        QCOMPARE(removed.outcome, LifecycleOutcome::Removed);
        QVERIFY(recordPresentDuringRemoval);
        QVERIFY(associationReboundBeforeRemoval);
        QVERIFY(!registry.panelIds().contains(panelId));
        QCOMPARE(harness.exactRemovalCalls, 1);
        QCOMPARE(harness.removedHost.desktopContainmentId, 42);
        QCOMPARE(harness.removedHost.dockAppletId, 73);
        QCOMPARE(harness.removedPanelId, panelId);
        QCOMPARE(harness.removedToken, token);
    }

    {
        // A panel whose screen is unplugged keeps that screen's id through
        // its removal, and past one Plasma refuses.
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-removal-away");
        const QString panelId = createOwnedFreePanelRecord(registry, token, 900, 901, 0);
        QVERIFY(!panelId.isEmpty());
        registry.updatePanel(panelId, {{QStringLiteral("screenId"), QStringLiteral("output:2")}});

        FreePanelHostHarness harness;
        harness.discoveryResult = {DiscoveryOutcome::Unique, {42, 73}, -1};
        harness.exactRemoval = RemovalOutcome::Refused;
        ArchDock::FreePanelController controller(registry, harness.operations());
        QVERIFY(!controller.remove(panelId).success);
        QCOMPARE(harness.exactRemovalCalls, 1);
        const auto kept = registry.freeHostAssociation(panelId);
        QVERIFY(kept.has_value());
        QCOMPARE(kept->screenId, QStringLiteral("output:2"));
    }

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-removal-missing");
        const QString panelId = createOwnedFreePanelRecord(registry, token);
        QVERIFY(!panelId.isEmpty());

        FreePanelHostHarness harness;
        harness.discoveryResult = {DiscoveryOutcome::Missing, {}, -1};
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult absent = controller.remove(panelId);
        QVERIFY(absent.success);
        QCOMPARE(absent.outcome, LifecycleOutcome::AlreadyAbsent);
        QVERIFY(!registry.panelIds().contains(panelId));
        QCOMPARE(harness.exactRemovalCalls, 0);
    }

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-removal-already-absent");
        const QString panelId = createOwnedFreePanelRecord(registry, token);
        QVERIFY(!panelId.isEmpty());

        FreePanelHostHarness harness;
        harness.exactRemoval = RemovalOutcome::AlreadyAbsent;
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult absent = controller.remove(panelId);
        QVERIFY(absent.success);
        QCOMPARE(absent.outcome, LifecycleOutcome::AlreadyAbsent);
        QVERIFY(!registry.panelIds().contains(panelId));
        QCOMPARE(harness.exactRemovalCalls, 1);
    }

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-removal-conflict");
        const QString panelId = createOwnedFreePanelRecord(registry, token);
        QVERIFY(!panelId.isEmpty());

        FreePanelHostHarness harness;
        harness.discoveryResult = {DiscoveryOutcome::Conflict, {}, -1};
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult conflict = controller.remove(panelId);
        QVERIFY(!conflict.success);
        QCOMPARE(conflict.outcome, LifecycleOutcome::Conflict);
        QVERIFY(registry.panelIds().contains(panelId));
        QCOMPARE(registry.freeHostAssociation(panelId)->ownershipToken, token);
        QCOMPARE(harness.exactRemovalCalls, 0);
    }

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-removal-refused");
        const QString panelId = createOwnedFreePanelRecord(registry, token);
        QVERIFY(!panelId.isEmpty());

        FreePanelHostHarness harness;
        harness.exactRemoval = RemovalOutcome::Refused;
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult refused = controller.remove(panelId);
        QVERIFY(!refused.success);
        QCOMPARE(refused.outcome, LifecycleOutcome::Refused);
        QVERIFY(registry.panelIds().contains(panelId));
        QCOMPARE(registry.freeHostAssociation(panelId)->ownershipToken, token);
        QCOMPARE(registry.panelValue(
                     panelId, QStringLiteral("freeRecoveryError")).toString(),
                 QStringLiteral("owned-host-removal-refused"));
        QCOMPARE(harness.exactRemovalCalls, 1);
    }

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-removal-query");
        const QString panelId = createOwnedFreePanelRecord(registry, token);
        QVERIFY(!panelId.isEmpty());

        FreePanelHostHarness harness;
        harness.exactRemoval = RemovalOutcome::QueryFailed;
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult queryFailed = controller.remove(panelId);
        QVERIFY(!queryFailed.success);
        QCOMPARE(queryFailed.outcome, LifecycleOutcome::QueryFailed);
        QVERIFY(registry.panelIds().contains(panelId));
        QCOMPARE(registry.freeHostAssociation(panelId)->ownershipToken, token);
        QCOMPARE(harness.exactRemovalCalls, 1);
    }

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-removal-unowned");
        const QString panelId = createOwnedFreePanelRecord(registry, token);
        QVERIFY(!panelId.isEmpty());

        FreePanelHostHarness harness;
        harness.verificationResults = {
            ArchDock::FreePanelHostVerificationOutcome::UnownedOrUnverified};
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult refused = controller.remove(panelId);
        QVERIFY(!refused.success);
        QCOMPARE(refused.outcome, LifecycleOutcome::Refused);
        QVERIFY(registry.panelIds().contains(panelId));
        QCOMPARE(harness.exactRemovalCalls, 0);
    }

    {
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-removal-persist-failure");
        const QString panelId = createOwnedFreePanelRecord(registry, token);
        QVERIFY(!panelId.isEmpty());

        QTemporaryDir blockedRoot;
        QVERIFY(blockedRoot.isValid());
        const QString blockedPath = blockedRoot.filePath(QStringLiteral("not-a-directory"));
        QFile blocker(blockedPath);
        QVERIFY(blocker.open(QIODevice::WriteOnly));
        blocker.write("blocked");
        blocker.close();
        FreePanelHostHarness harness;
        harness.onExactRemoval = [&registry, blockedPath]
        {
            connect(
                &registry,
                &PanelRegistry::revisionChanged,
                &registry,
                [blockedPath]
                {
                    QSettings::setPath(
                        QSettings::NativeFormat,
                        QSettings::UserScope,
                        blockedPath);
                },
                Qt::SingleShotConnection);
        };
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelLifecycleResult failed = controller.remove(panelId);
        QSettings::setPath(
            QSettings::NativeFormat,
            QSettings::UserScope,
            m_settingsDirectory.path());

        QVERIFY(!failed.success);
        QCOMPARE(failed.outcome, LifecycleOutcome::PersistenceFailed);
        QCOMPARE(failed.errorCode, QStringLiteral("free-record-removal-persist-failed"));
        QCOMPARE(harness.exactRemovalCalls, 1);
        const auto retained = registry.freeHostAssociation(panelId);
        QVERIFY(retained.has_value());
        QCOMPARE(retained->state, PanelRegistry::FreeHostState::Detached);
        QCOMPARE(retained->desktopContainmentId, -1);
        QCOMPARE(retained->dockAppletId, -1);
        QCOMPARE(retained->ownershipToken, QString{});
    }
}

void PanelRegistryTest::removesFreePanelItsOwnerRemoved()
{
    // A free panel whose desktop widget is not found is kept while nothing
    // is decided: a removal undone in Plasma, or a layout still loading,
    // keeps it.
    clearPanelRegistrySettings();
    PanelRegistry registry;
    FreePanelHostHarness harness;
    ArchDock::FreePanelController controller(registry, harness.operations());
    const ArchDock::FreePanelCreationResult created = controller.create(studioFreePanelRequest());
    QVERIFY2(created.success, qPrintable(created.errorCode));
    const QString panelId = created.panelId;
    harness.discoveryResult = {ArchDock::FreePanelHostDiscoveryOutcome::Missing, {}, -1};
    const ArchDock::FreePanelLifecycleResult unconfirmed = controller.synchronize(panelId, false);
    QVERIFY(unconfirmed.success);
    QCOMPARE(unconfirmed.outcome, ArchDock::FreePanelLifecycleOutcome::Deferred);
    QVERIFY(registry.freeHostAssociation(panelId)->state == PanelRegistry::FreeHostState::HostedOwned);

    // Once its owner's removal is final in Plasma, the panel is detached from
    // the widget that is gone and removed entirely: nothing of it is kept,
    // here or after a restart.
    const ArchDock::FreePanelLifecycleResult confirmed = controller.synchronize(panelId, true);
    QVERIFY(confirmed.success);
    QCOMPARE(confirmed.outcome, ArchDock::FreePanelLifecycleOutcome::Detached);
    QVERIFY(registry.removeDetachedFreePanel(panelId));
    QVERIFY(!registry.panelIds().contains(panelId));
    {
        PanelRegistry reloaded;
        QVERIFY(!reloaded.panelIds().contains(panelId));
        // Nor is its number given out again after a restart.
        const QString next = reloaded.addFreePanel();
        QVERIFY(!next.isEmpty());
        QVERIFY(next != panelId);
        reloaded.removePanel(next);
    }

    // A record an older version left detached is reported as such, so the
    // same check removes it.
    const ArchDock::FreePanelCreationResult older = controller.create(studioFreePanelRequest());
    QVERIFY2(older.success, qPrintable(older.errorCode));
    QVERIFY(older.panelId != panelId);
    QVERIFY(registry.detachFreeHostAssociation(older.panelId,
        registry.freeHostAssociation(older.panelId)->ownershipToken, QStringLiteral("owned-host-not-found")));
    const ArchDock::FreePanelLifecycleResult leftOver = controller.synchronize(older.panelId, false);
    QVERIFY(leftOver.success);
    QCOMPARE(leftOver.outcome, ArchDock::FreePanelLifecycleOutcome::Detached);
    QVERIFY(registry.removeDetachedFreePanel(older.panelId));
    QVERIFY(!registry.panelIds().contains(older.panelId));
}

// A profile can leave Arch Dock without the panel Bottom. When the active
// panel is removed then, the first panel shown is the active one, else the
// first there is, and so it is after a restart.
void PanelRegistryTest::theActivePanelIsOneThatIsThere()
{
    PanelRegistry registry;
    auto hidden = ArchDock::PanelDefinition::defaults(
        QStringLiteral("panel-11"), QStringLiteral("Hidden top"), QStringLiteral("top"), false);
    hidden.visibility.visible = false;
    auto bar = ArchDock::PanelDefinition::defaults(
        QStringLiteral("panel-12"), QStringLiteral("Left bar"), QStringLiteral("left"), false);
    bar.visibility.visible = true;
    bar.host.edgeHost = QStringLiteral("bar");
    auto free = ArchDock::PanelDefinition::defaults(
        QStringLiteral("free-13"), QStringLiteral("Free"), QStringLiteral("free"), false);
    free.host.freeHostState = QStringLiteral("detached");
    QList<ArchDock::PanelDefinition> candidate;
    for (auto &panel : {hidden, bar, free})
    {
        candidate.append(panel.normalized());
        candidate.last().settingsRevision = 1;
    }
    QString error;
    QVERIFY2(registry.persistPanelSetTransaction(registry.panelDefinitions(), candidate, &error), qPrintable(error));
    QVERIFY(!registry.panelIds().contains(QStringLiteral("bottom")));

    // A free panel, its widget gone.
    registry.setActivePanelId(QStringLiteral("free-13"));
    QCOMPARE(PanelRegistry().activePanelId(), QStringLiteral("free-13"));
    QSignalSpy told(&registry, &PanelRegistry::activePanelIdChanged);
    QVERIFY(registry.removeDetachedFreePanel(QStringLiteral("free-13")));
    QCOMPARE(registry.activePanelId(), QStringLiteral("panel-12"));
    QCOMPARE(told.size(), 1);
    QCOMPARE(PanelRegistry().activePanelId(), QStringLiteral("panel-12"));

    // One given up while it was made.
    const QString token = QStringLiteral("archdock-free-test-given-up");
    const QString begun = registry.beginFreePanelCreation(token);
    QVERIFY(!begun.isEmpty());
    QCOMPARE(registry.activePanelId(), begun);
    QVERIFY(registry.discardFreePanelCreation(begun, token));
    QCOMPARE(registry.activePanelId(), QStringLiteral("panel-12"));

    // A bar, the last panel shown.
    registry.removePanel(QStringLiteral("panel-12"));
    QCOMPARE(registry.activePanelId(), QStringLiteral("panel-11"));
    QCOMPARE(PanelRegistry().activePanelId(), QStringLiteral("panel-11"));
}

// A panel number is never given out again: not after a removal, not after a
// restart, and a fresh start still begins at 1.
void PanelRegistryTest::neverGivesAPanelNumberOutAgain()
{
    {
        PanelRegistry registry;
        QCOMPARE(registry.addFreePanel(), QStringLiteral("free-1"));
        QCOMPARE(registry.addFreePanel(), QStringLiteral("free-2"));
        registry.removePanel(QStringLiteral("free-2"));
        QCOMPARE(registry.addFreePanel(), QStringLiteral("free-3"));
        registry.removePanel(QStringLiteral("free-3"));
        QCOMPARE(registry.panelIds().last(), QStringLiteral("free-1"));
    }
    PanelRegistry reloaded;
    QCOMPARE(reloaded.addFreePanel(), QStringLiteral("free-4"));
    QCOMPARE(ArchDock::PanelNumberStore().saved(NumberKind::Free), qint64(4));
}

// Edge panels and bars share one count; free panels have their own.
void PanelRegistryTest::edgePanelsAndBarsShareOneCount()
{
    PanelRegistry registry;
    const QString edge = registry.addPanel(QStringLiteral("top"), QStringLiteral("empty"));
    const QString bar = registry.addPanel(QStringLiteral("left"), QStringLiteral("empty"), QStringLiteral("bar"));
    QCOMPARE(edge, QStringLiteral("panel-1"));
    QCOMPARE(bar, QStringLiteral("panel-2"));
    registry.removePanel(edge);
    registry.removePanel(bar);
    QCOMPARE(registry.addPanel(QStringLiteral("bottom"), QStringLiteral("empty")), QStringLiteral("panel-3"));
    QCOMPARE(registry.addFreePanel(), QStringLiteral("free-1"));
    QCOMPARE(registry.addPanel(QStringLiteral("right"), QStringLiteral("empty"), QStringLiteral("bar")),
             QStringLiteral("panel-4"));
}

// With the numbers file gone, each place where Arch Dock still keeps a
// panel's number keeps that number used, on its own.
void PanelRegistryTest::everySavedPlaceKeepsItsNumberUsed()
{
    const QDir data(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    const auto numbered = [] {
        auto free = ArchDock::PanelDefinition::defaults(
            QStringLiteral("free-5"), QStringLiteral("Saved free"), QStringLiteral("free"), false);
        auto edge = ArchDock::PanelDefinition::defaults(
            QStringLiteral("panel-7"), QStringLiteral("Saved top"), QStringLiteral("top"), false);
        return QList<ArchDock::PanelDefinition>{free.normalized(), edge.normalized()};
    };
    const QByteArray records = ArchDock::SettingsMigration::serializeVersionTwo(numbered());
    const auto keepPanelsInUse = [&numbered] {
        PanelRegistry registry;
        const auto previous = registry.panelDefinitions();
        auto bottom = previous.first();
        ++bottom.settingsRevision;
        auto candidate = numbered();
        for (auto &panel : candidate) panel.settingsRevision = 1;
        candidate.prepend(bottom);
        QString error;
        return registry.persistPanelSetTransaction(previous, candidate, &error);
    };
    const auto backUp = [] {
        QString error;
        return !ArchDock::ConfigurationBackup().capture(QStringLiteral("panel-number-test"), &error).isEmpty();
    };
    const QList<std::pair<const char *, std::function<bool()>>> places{
        {"the removed panels", [&numbered] {
             ArchDock::RemovedPanelStore removed;
             for (const auto &panel : numbered())
                 if (removed.keep(panel.toLegacyMap(), QStringLiteral("its owner removed it")).isEmpty())
                     return false;
             return removed.trim();
         }},
        {"a saved profile", [&numbered] {
             return ArchDock::ProfileStore().create(QStringLiteral("Evening"), numbered()).has_value();
         }},
        {"a backup's settings", [&] {
             if (!keepPanelsInUse() || !backUp()) return false;
             clearPanelRegistrySettings();
             return true;
         }},
        {"a backup's profile", [&] {
             if (!ArchDock::ProfileStore().create(QStringLiteral("Evening"), numbered()) || !backUp())
                 return false;
             return QDir(ArchDock::ProfileStore::defaultRoot()).removeRecursively();
         }},
        {"the profile apply journal's copy", [&records] {
             return writeText(ArchDock::ProfileApplyTransaction::defaultJournalPath() +
                                  QStringLiteral(".backup.json"),
                              records);
         }},
        {"the theme folders", [&data] {
             return QDir().mkpath(data.filePath(QStringLiteral("themes/free-5"))) &&
                 QDir().mkpath(data.filePath(QStringLiteral("themes/panel-7")));
         }},
        {"the old panel list", [&records] {
             QSettings settings;
             settings.setValue(QStringLiteral("dock/panelsLegacyV1Backup"), records);
             settings.sync();
             return settings.status() == QSettings::NoError;
         }},
        {"the panels in use", [&keepPanelsInUse] { return keepPanelsInUse(); }},
    };
    for (const auto &[name, place] : places)
    {
        clearPanelRegistrySettings();
        QVERIFY2(wipeApplicationData(), name);
        QVERIFY2(place(), name);
        QVERIFY2(!QFileInfo::exists(ArchDock::PanelNumberStore().path()), name);
        PanelRegistry registry;
        QVERIFY2(registry.addFreePanel() == QStringLiteral("free-6"), name);
        QVERIFY2(registry.addPanel(QStringLiteral("top"), QStringLiteral("empty")) == QStringLiteral("panel-8"),
                 name);
    }
}

// A saved number lowered by hand or broken never brings a number back; a
// higher one is used.
void PanelRegistryTest::takesTheHighestOfTheSavedNumberAndTheSavedPanels()
{
    const ArchDock::PanelNumberStore store;
    PanelRegistry registry;
    for (int index = 1; index <= 3; ++index)
        QCOMPARE(registry.addFreePanel(), QStringLiteral("free-%1").arg(index));

    QVERIFY(writeText(store.path(), QByteArrayLiteral(R"({"free": 1})")));
    QCOMPARE(registry.addFreePanel(), QStringLiteral("free-4"));

    QVERIFY(writeText(store.path(), QByteArrayLiteral("{broken")));
    QCOMPARE(registry.addFreePanel(), QStringLiteral("free-5"));
    QString problem;
    QCOMPARE(store.saved(NumberKind::Free, &problem), qint64(5));
    QVERIFY(problem.isEmpty());

    QVERIFY(writeText(store.path(), QByteArrayLiteral(R"({"free": 40, "panel": 2})")));
    QCOMPARE(registry.addFreePanel(), QStringLiteral("free-41"));
    QCOMPARE(registry.addPanel(QStringLiteral("top"), QStringLiteral("empty")), QStringLiteral("panel-3"));
}

// The built-in panels, a preset's trial bar and trial free panel, and an
// imported profile's panel carry no number: new panels still start at 1.
void PanelRegistryTest::idsWithoutANumberNeverMoveIt()
{
    PanelRegistry registry;
    auto trial = ArchDock::PanelDefinition::defaults(QStringLiteral("panel-x12345678"),
        QStringLiteral("Tried bar"), QStringLiteral("bottom"), false);
    trial.settingsRevision = 1;
    trial.visibility.visible = true;
    trial.host.edgeHost = QStringLiteral("bar");
    QString error;
    QVERIFY2(registry.adoptPreviewPanel(trial.normalized(), &error), qPrintable(error));
    auto trialFree = ArchDock::PanelDefinition::defaults(QStringLiteral("free-x87654321"),
        QStringLiteral("Tried free panel"), QStringLiteral("free"), false);
    trialFree.settingsRevision = 1;
    trialFree.visibility.visible = true;
    trialFree.host.freeDesktopContainmentId = 42;
    trialFree.host.freeDockAppletId = 73;
    trialFree.host.freeOwnershipToken = QStringLiteral("archdock-free-tried");
    trialFree.host.freeHostState = QStringLiteral("hosted-owned");
    QVERIFY2(registry.adoptPreviewPanel(trialFree.normalized(), &error), qPrintable(error));
    const auto previous = registry.panelDefinitions();
    auto candidate = previous;
    for (auto &panel : candidate) ++panel.settingsRevision;
    auto imported = ArchDock::PanelDefinition::defaults(
        QStringLiteral("free-p0123456789abcdef0123456789abcdef"), QStringLiteral("Imported"),
        QStringLiteral("free"), false);
    imported.settingsRevision = 1;
    candidate.append(imported.normalized());
    QVERIFY2(registry.persistPanelSetTransaction(previous, candidate, &error), qPrintable(error));
    QVERIFY(registry.panelIds().contains(QStringLiteral("free-p0123456789abcdef0123456789abcdef")));
    QCOMPARE(registry.addFreePanel(), QStringLiteral("free-1"));
    QCOMPARE(registry.addPanel(QStringLiteral("top"), QStringLiteral("empty")), QStringLiteral("panel-1"));
}

// At the highest number nothing more is given out: no record is made and
// the saved number stays as it was.
void PanelRegistryTest::refusesANewPanelPastTheHighestNumber()
{
    const ArchDock::PanelNumberStore store;
    QString error;
    QVERIFY2(store.raise(NumberKind::Free, ArchDock::PanelNumberStore::Highest, &error), qPrintable(error));
    QVERIFY2(store.raise(NumberKind::Panel, ArchDock::PanelNumberStore::Highest - 1, &error),
             qPrintable(error));
    const auto savedBytes = [&store] {
        QFile file(store.path());
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    };
    const QByteArray before = savedBytes();
    PanelRegistry registry;
    const QStringList ids = registry.panelIds();
    QVERIFY(registry.addFreePanel().isEmpty());
    QVERIFY(registry.beginFreePanelCreation(QStringLiteral("archdock-free-test-highest")).isEmpty());
    QCOMPARE(registry.panelIds(), ids);
    QCOMPARE(savedBytes(), before);
    // The other kind's last number is still given out, once.
    QCOMPARE(registry.addPanel(QStringLiteral("top"), QStringLiteral("empty")), QStringLiteral("panel-999999999"));
    QVERIFY(registry.addPanel(QStringLiteral("left"), QStringLiteral("empty")).isEmpty());
    QCOMPARE(registry.panelIds().size(), ids.size() + 1);
}

// While the saved panels cannot be read no panel is made, an edge panel or
// bar no more than a free one, and no number is written.
void PanelRegistryTest::givesNoNumberWhileTheSavedPanelsCannotBeRead()
{
    const QByteArray damaged = QByteArrayLiteral("{not-json");
    QSettings settings;
    settings.setValue(QStringLiteral("dock/panels"), damaged);
    settings.sync();
    PanelRegistry registry;
    QVERIFY(registry.persistenceBlocked());
    QVERIFY(registry.beginFreePanelCreation(QStringLiteral("archdock-free-test-blocked")).isEmpty());
    QVERIFY(registry.addPanel(QStringLiteral("top"), QStringLiteral("empty")).isEmpty());
    QVERIFY(registry.addPanel(QStringLiteral("left"), QStringLiteral("empty"), QStringLiteral("bar")).isEmpty());
    QVERIFY(registry.addFreePanel().isEmpty());
    QVERIFY(registry.panelIds().isEmpty());
    QVERIFY(!QFileInfo::exists(ArchDock::PanelNumberStore().path()));
    settings.sync();
    QCOMPARE(settings.value(QStringLiteral("dock/panels")).toByteArray(), damaged);
}

// A saved profile keeps its panels' numbers: no new panel takes one, a
// profile that puts its own panel back keeps it under its number, and an
// imported profile's panels move no number.
void PanelRegistryTest::profilesKeepTheirNumbersUsed()
{
    auto saved = ArchDock::PanelDefinition::defaults(
        QStringLiteral("free-5"), QStringLiteral("Evening free"), QStringLiteral("free"), false);
    QVERIFY(ArchDock::ProfileStore().create(QStringLiteral("Evening"), {saved.normalized()}).has_value());
    PanelRegistry registry;
    QCOMPARE(registry.addFreePanel(), QStringLiteral("free-6"));

    const auto previous = registry.panelDefinitions();
    auto candidate = previous;
    for (auto &panel : candidate) ++panel.settingsRevision;
    auto own = ArchDock::PanelDefinition::defaults(
        QStringLiteral("free-8"), QStringLiteral("Morning free"), QStringLiteral("free"), false);
    own.settingsRevision = 1;
    candidate.append(own.normalized());
    QString error;
    QVERIFY2(registry.persistPanelSetTransaction(previous, candidate, &error), qPrintable(error));
    QVERIFY(registry.panelIds().contains(QStringLiteral("free-8")));
    QCOMPARE(registry.addFreePanel(), QStringLiteral("free-9"));

    QTemporaryDir elsewhere;
    QVERIFY(elsewhere.isValid());
    const ArchDock::ProfileStore source(elsewhere.filePath(QStringLiteral("profiles")));
    auto far = ArchDock::PanelDefinition::defaults(
        QStringLiteral("free-50"), QStringLiteral("Far free"), QStringLiteral("free"), false);
    const auto exported = source.create(QStringLiteral("Far"), {far.normalized()}, &error);
    QVERIFY2(exported.has_value(), qPrintable(error));
    const QString path = elsewhere.filePath(QStringLiteral("far.json"));
    QVERIFY2(source.exportProfile(exported->id, exported->revision, path, &error), qPrintable(error));
    const auto imported = ArchDock::ProfileStore().importProfile(path, {}, &error);
    QVERIFY2(imported.has_value(), qPrintable(error));
    QCOMPARE(ArchDock::PanelNumberStore::numberOf(imported->panels.first().identity.id, NumberKind::Free),
             qint64(0));
    QCOMPARE(registry.addFreePanel(), QStringLiteral("free-10"));
}

// The numbers Plasma still shows on Arch Dock's widgets are skipped. They
// only ever raise the count, each kind its own.
void PanelRegistryTest::takesTheNumbersPlasmaShows()
{
    PanelRegistry registry;
    registry.notePanelNumbersShown(NumberKind::Free, 12);
    registry.notePanelNumbersShown(NumberKind::Free, 4);
    registry.notePanelNumbersShown(NumberKind::Panel, -3);
    QCOMPARE(registry.addFreePanel(), QStringLiteral("free-13"));
    QCOMPARE(registry.addPanel(QStringLiteral("top"), QStringLiteral("empty")), QStringLiteral("panel-1"));
    registry.notePanelNumbersShown(NumberKind::Panel, 30);
    QCOMPARE(registry.addPanel(QStringLiteral("left"), QStringLiteral("empty"), QStringLiteral("bar")),
             QStringLiteral("panel-31"));
    QCOMPARE(registry.addFreePanel(), QStringLiteral("free-14"));
}

// Restoring a configuration backup made before panels were added cannot
// lower the count: Plasma's widgets do not go back with it.
void PanelRegistryTest::aRestoreCannotLowerTheNumber()
{
    ArchDock::ConfigurationBackup backup;
    QString error;
    QString before;
    {
        PanelRegistry registry;
        before = backup.capture(QStringLiteral("panel-number-test"), &error);
        QVERIFY2(!before.isEmpty(), qPrintable(error));
        QCOMPARE(registry.addFreePanel(), QStringLiteral("free-1"));
        QCOMPARE(registry.addFreePanel(), QStringLiteral("free-2"));
    }
    QVERIFY2(backup.restore(before, &error), qPrintable(error));
    // The restore keeps a backup of what it replaced; without that one too,
    // the numbers file alone keeps the numbers used.
    for (const QString &id : backup.backups())
    {
        if (id != before)
            QVERIFY(QDir(QDir(ArchDock::ConfigurationBackup::defaultRoot()).filePath(id)).removeRecursively());
    }
    PanelRegistry restored;
    QVERIFY(!restored.panelIds().contains(QStringLiteral("free-2")));
    QCOMPARE(restored.addFreePanel(), QStringLiteral("free-3"));
}

void PanelRegistryTest::restoresFreePanelPlasmaLost()
{
    using CreationOutcome = ArchDock::FreePanelHostMutationOutcome;

    {
        // Plasma lost the widget: a new one with the panel's own token, and
        // the record keeps its settings.
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-restore-plain");
        const QString panelId = createOwnedFreePanelRecord(registry, token, 42, 73, 1);
        QVERIFY(!panelId.isEmpty());
        QVERIFY(registry.updatePanelChecked(panelId, {{QStringLiteral("name"), QStringLiteral("Kept name")},
                                                      {QStringLiteral("folderLayout"), QStringLiteral("ring")}}));
        FreePanelHostHarness harness;
        harness.createResult = {CreationOutcome::Verified, {55, 66}, 1};
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelCreationResult restored = controller.restore(panelId, 1);
        QVERIFY2(restored.success, qPrintable(restored.errorCode));
        QCOMPARE(restored.status, QStringLiteral("restored"));
        QCOMPARE(harness.matchingCountCalls, 1);
        QCOMPARE(harness.panelCountCalls, 1);
        QCOMPARE(harness.createCalls, 1);
        const auto association = registry.freeHostAssociation(panelId);
        QVERIFY(association.has_value());
        QCOMPARE(association->state, PanelRegistry::FreeHostState::HostedOwned);
        QCOMPARE(association->desktopContainmentId, 55);
        QCOMPARE(association->dockAppletId, 66);
        QCOMPARE(association->ownershipToken, token);
        QCOMPARE(registry.panelValue(panelId, QStringLiteral("name")).toString(), QStringLiteral("Kept name"));
        QCOMPARE(registry.panelValue(panelId, QStringLiteral("folderLayout")).toString(), QStringLiteral("ring"));
    }

    {
        // A widget still shows the panel under another token: no second one.
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-restore-shown");
        const QString panelId = createOwnedFreePanelRecord(registry, token, 42, 73, 1);
        QVERIFY(!panelId.isEmpty());
        FreePanelHostHarness harness;
        harness.panelCount = 1;
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelCreationResult refused = controller.restore(panelId, 1);
        QVERIFY(!refused.success);
        QCOMPARE(refused.errorCode, QStringLiteral("host-identity-conflict"));
        QCOMPARE(harness.createCalls, 0);
        QCOMPARE(registry.freeHostAssociation(panelId)->dockAppletId, 73);
        QCOMPARE(registry.freeHostAssociation(panelId)->ownershipToken, token);
    }

    {
        // Plasma made a widget it cannot vouch for: that widget is taken away
        // and the record stays exactly as it was, for a later try.
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-restore-unverified");
        const QString panelId = createOwnedFreePanelRecord(registry, token, 42, 73, 1);
        QVERIFY(!panelId.isEmpty());
        FreePanelHostHarness harness;
        harness.createResult = {CreationOutcome::CandidateUnverified, {55, 66}, 1};
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelCreationResult failed = controller.restore(panelId, 1);
        QVERIFY(!failed.success);
        QCOMPARE(failed.errorCode, QStringLiteral("host-creation-unverified"));
        QVERIFY(failed.rollbackAttempted);
        QCOMPARE(harness.exactRemovalCalls, 1);
        QCOMPARE(harness.removedHost.dockAppletId, 66);
        QCOMPARE(harness.removedToken, token);
        const auto association = registry.freeHostAssociation(panelId);
        QCOMPARE(association->state, PanelRegistry::FreeHostState::HostedOwned);
        QCOMPARE(association->dockAppletId, 73);
        QCOMPARE(association->ownershipToken, token);
    }

    {
        // A record an older version left detached is not put back.
        clearPanelRegistrySettings();
        PanelRegistry registry;
        const QString token = QStringLiteral("archdock-free-restore-detached");
        const QString panelId = createOwnedFreePanelRecord(registry, token, 42, 73, 1);
        QVERIFY(!panelId.isEmpty());
        QVERIFY(registry.detachFreeHostAssociation(panelId, token, QStringLiteral("owned-host-not-found")));
        FreePanelHostHarness harness;
        ArchDock::FreePanelController controller(registry, harness.operations());
        const ArchDock::FreePanelCreationResult refused = controller.restore(panelId, 1);
        QVERIFY(!refused.success);
        QCOMPARE(refused.errorCode, QStringLiteral("free-panel-not-hosted"));
        QCOMPARE(harness.createCalls, 0);
    }
}

void PanelRegistryTest::resolvesStableScreenIdentityBeforeFallbackIndex()
{
    using Reason = ArchDock::ScreenResolutionReason;

    const QStringList firstOrder{QStringLiteral("output:DP-1"), QStringLiteral("output:HDMI-A-1")};
    const ArchDock::ScreenResolution firstMatch = ArchDock::resolveScreen(
        firstOrder, QStringLiteral("output:HDMI-A-1"), 0);
    QCOMPARE(firstMatch.index, 1);
    QCOMPARE(firstMatch.reason, Reason::StableIdMatch);
    QVERIFY(!firstMatch.usedFallback);

    const QStringList reordered{QStringLiteral("output:HDMI-A-1"), QStringLiteral("output:DP-1")};
    const ArchDock::ScreenResolution reorderedMatch = ArchDock::resolveScreen(
        reordered, QStringLiteral("output:HDMI-A-1"), 1);
    QCOMPARE(reorderedMatch.index, 0);
    QCOMPARE(reorderedMatch.reason, Reason::StableIdMatch);
    QVERIFY(!reorderedMatch.usedFallback);

    const ArchDock::ScreenResolution storedFallback = ArchDock::resolveScreen(
        reordered, QStringLiteral("output:missing"), 1);
    QCOMPARE(storedFallback.index, 1);
    QCOMPARE(storedFallback.reason, Reason::StoredIndexFallback);
    QVERIFY(storedFallback.usedFallback);

    const ArchDock::ScreenResolution stableMatchAfterBounding = ArchDock::resolveScreen(
        reordered, QStringLiteral("output:DP-1"), 9);
    QCOMPARE(stableMatchAfterBounding.index, 1);
    QCOMPARE(stableMatchAfterBounding.reason, Reason::StableIdMatch);
    QVERIFY(!stableMatchAfterBounding.usedFallback);

    const ArchDock::ScreenResolution boundedFallback = ArchDock::resolveScreen(
        reordered, QStringLiteral("output:missing"), 9);
    QCOMPARE(boundedFallback.index, 1);
    QCOMPARE(boundedFallback.reason, Reason::BoundedIndexFallback);
    QVERIFY(boundedFallback.usedFallback);

    const QStringList duplicated{QStringLiteral("output:DP-1"), QStringLiteral("output:DP-1")};
    QCOMPARE(ArchDock::resolvedScreenIndex(duplicated, QStringLiteral("output:DP-1"), 1), 1);

    const ArchDock::ScreenResolution noScreens = ArchDock::resolveScreen(
        {}, QStringLiteral("output:DP-1"), 0);
    QCOMPARE(noScreens.index, -1);
    QCOMPARE(noScreens.reason, Reason::NoScreens);
    QVERIFY(!noScreens.usedFallback);
}

// A monitor without a serial number is named by its connector: plugged in at
// another one, the only one of its make and model there is still the panel's.
void PanelRegistryTest::aMonitorAtAnotherConnectorIsStillThePanels()
{
    using ArchDock::Monitor;
    const QString laptop = QStringLiteral("AUO\nB160"), dell = QStringLiteral("Dell\nU2720Q");
    const Monitor inside{QStringLiteral("output:eDP-1"), laptop};
    const Monitor five{QStringLiteral("output:DP-5"), dell}, six{QStringLiteral("output:DP-6"), dell};
    const auto now = [](const Monitor &was, const ArchDock::MonitorsSeen &seen, const QList<Monitor> &present,
                        const QStringList &others = {})
    { return ArchDock::monitorsMoved(seen, present, QStringList{was.id} + others).value(was.id); };

    ArchDock::MonitorsSeen seen = ArchDock::withMonitorsSeen({}, {inside, five});
    QCOMPARE(now(five, seen, {inside, five}), QString());
    seen = ArchDock::withMonitorsSeen(seen, {inside});
    QCOMPARE(now(five, seen, {inside}), QString());
    seen = ArchDock::withMonitorsSeen(seen, {inside, six});
    QCOMPARE(now(five, seen, {inside, six}), six.id);
    QCOMPARE(now(inside, seen, {inside, six}), QString());
    // And back at the first one.
    seen = ArchDock::withMonitorsSeen(seen, {inside, five});
    QCOMPARE(now(six, seen, {inside, five}), five.id);
    // Another panel belongs on the one that is there.
    QCOMPARE(now(five, seen, {inside, six}, {six.id}), QString());
    // One of which nothing is known, and another make at the same connector.
    QCOMPARE(now({QStringLiteral("output:HDMI-A-1"), {}}, seen, {inside, six}), QString());
    QCOMPARE(now(five, seen, {inside, {QStringLiteral("output:DP-6"), QStringLiteral("LG\n27GL")}}), QString());
    QCOMPARE(now(five, seen, {inside, {QStringLiteral("output:DP-6"), {}}}), QString());
    // Two alike that were there at once: which one is away cannot be told.
    seen = ArchDock::withMonitorsSeen(seen, {inside, five, six});
    QCOMPARE(seen.twins, QStringList{dell});
    QCOMPARE(now(five, seen, {inside, six}), QString());
    // Two with serial numbers are two, however alike.
    const Monitor first{QStringLiteral("edid:1"), dell}, second{QStringLiteral("edid:2"), dell};
    QCOMPARE(now(first, ArchDock::withMonitorsSeen({}, {first}), {inside, second}), QString());

    // Two whose connectors are the next ones now, or each other's: all go at
    // once, whichever of the two was there first.
    using Moves = QHash<QString, QString>;
    const QString lg = QStringLiteral("LG\n27GL");
    const Monitor lgSix{six.id, lg}, dellSix{six.id, dell}, dellFive{five.id, dell}, lgFive{five.id, lg};
    const Monitor lgSeven{QStringLiteral("output:DP-7"), lg};
    const QStringList both{five.id, six.id};
    const ArchDock::MonitorsSeen two = ArchDock::withMonitorsSeen({}, {inside, dellFive, lgSix});
    QCOMPARE(ArchDock::monitorsMoved(two, {inside, dellSix, lgSeven}, both),
             (Moves{{five.id, six.id}, {six.id, lgSeven.id}}));
    QCOMPARE(ArchDock::monitorsMoved(two, {inside, dellSix, lgFive}, both),
             (Moves{{five.id, six.id}, {six.id, five.id}}));
    QCOMPARE(ArchDock::monitorsMoved(two, {inside, dellSix}, both), Moves());
    // The first is at the other's place alone, which that one's panel keeps
    // while it may still come; what was there is remembered so long.
    QCOMPARE(ArchDock::withAnotherMonitor(two, {inside, dellSix}, both), QStringList{six.id});
    ArchDock::MonitorsSeen waiting = ArchDock::withMonitorsSeen(two, {inside, dellSix}, {six.id});
    QCOMPARE(waiting, two);
    QCOMPARE(ArchDock::monitorsMoved(waiting, {inside, dellSix, lgSeven}, both),
             (Moves{{five.id, six.id}, {six.id, lgSeven.id}}));
    // The other way round one of them goes at once, and then the other.
    QCOMPARE(ArchDock::monitorsMoved(two, {inside, lgSeven}, both), (Moves{{six.id, lgSeven.id}}));
    waiting = ArchDock::withMonitorsSeen(two, {inside, lgSeven}, ArchDock::withAnotherMonitor(two, {inside, lgSeven}, {five.id}));
    QCOMPARE(ArchDock::monitorsMoved(waiting, {inside, dellSix, lgSeven}, {five.id, lgSeven.id}), (Moves{{five.id, six.id}}));
    // Another one there for good is that panel's.
    const ArchDock::MonitorsSeen settled = ArchDock::withMonitorsSeen(two, {inside, dellSix});
    QCOMPARE(ArchDock::monitorsMoved(settled, {inside, dellSix, lgSeven}, both), Moves());
}

// The room across an edge counts every switched-on panel on that edge and
// screen by its thickness; the usual place along it counts those listed
// before a panel at the same corner, by their length.
void PanelRegistryTest::reservesAndOffsetsOnlySameScreenPanels()
{
    using ArchDock::EdgeEnd;
    const QList<ArchDock::EdgePanel> panels{
        {QStringLiteral("first"), QStringLiteral("left"), 0, 40, true, 300, EdgeEnd::First},
        {QStringLiteral("second"), QStringLiteral("left"), 0, 60, true, 200, EdgeEnd::First},
        {QStringLiteral("other-screen"), QStringLiteral("left"), 1, 100, true, 300, EdgeEnd::First},
        {QStringLiteral("hidden"), QStringLiteral("left"), 0, 80, false, 300, EdgeEnd::First},
        {QStringLiteral("top"), QStringLiteral("top"), 0, 36, true, 300, EdgeEnd::First},
        {QStringLiteral("third"), QStringLiteral("left"), 0, 0, false, 100, EdgeEnd::First}};

    QCOMPARE(ArchDock::edgeReserve(panels, QStringLiteral("left"), 0), 124);
    QCOMPARE(ArchDock::edgeReserve(panels, QStringLiteral("left"), 1), 116);
    QCOMPARE(ArchDock::edgeOffset(panels, QStringLiteral("first")), 8);
    QCOMPARE(ArchDock::edgeOffset(panels, QStringLiteral("second")), 316);
    QCOMPARE(ArchDock::edgeOffset(panels, QStringLiteral("other-screen")), 8);
    QCOMPARE(ArchDock::edgeOffset(panels, QStringLiteral("third")), 524);
    QCOMPARE(ArchDock::edgeOffset(panels, QStringLiteral("missing")), 8);

    // Only the panels at the same corner count; a centred panel is at 8 px
    // whatever stands before it.
    const QList<ArchDock::EdgePanel> corners{
        {QStringLiteral("start"), QStringLiteral("bottom"), 0, 48, true, 300, EdgeEnd::First},
        {QStringLiteral("end"), QStringLiteral("bottom"), 0, 48, true, 200, EdgeEnd::Last},
        {QStringLiteral("middle"), QStringLiteral("bottom"), 0, 48, true, 100, EdgeEnd::Middle},
        {QStringLiteral("next-at-start"), QStringLiteral("bottom"), 0, 48, true, 100, EdgeEnd::First},
        {QStringLiteral("next-at-end"), QStringLiteral("bottom"), 0, 48, true, 100, EdgeEnd::Last}};
    QCOMPARE(ArchDock::edgeOffset(corners, QStringLiteral("end")), 8);
    QCOMPARE(ArchDock::edgeOffset(corners, QStringLiteral("middle")), 8);
    QCOMPARE(ArchDock::edgeOffset(corners, QStringLiteral("next-at-start")), 316);
    QCOMPARE(ArchDock::edgeOffset(corners, QStringLiteral("next-at-end")), 216);

    // The corner: a start is the first corner (left, or the top of a side
    // edge) except for a panel Plasma holds on a side edge, which Plasma
    // starts at the bottom; Plasma's own names on a side edge are left for
    // the top and right for the bottom.
    QCOMPARE(ArchDock::edgeEnd(QStringLiteral("bottom"), QStringLiteral("start"), false), EdgeEnd::First);
    QCOMPARE(ArchDock::edgeEnd(QStringLiteral("top"), QStringLiteral("end"), false), EdgeEnd::Last);
    QCOMPARE(ArchDock::edgeEnd(QStringLiteral("left"), QStringLiteral("start"), false), EdgeEnd::Last);
    QCOMPARE(ArchDock::edgeEnd(QStringLiteral("right"), QStringLiteral("end"), false), EdgeEnd::First);
    QCOMPARE(ArchDock::edgeEnd(QStringLiteral("left"), QStringLiteral("start"), true), EdgeEnd::First);
    QCOMPARE(ArchDock::edgeEnd(QStringLiteral("right"), QStringLiteral("end"), true), EdgeEnd::Last);
    QCOMPARE(ArchDock::edgeEnd(QStringLiteral("right"), QStringLiteral("left"), false), EdgeEnd::First);
    QCOMPARE(ArchDock::edgeEnd(QStringLiteral("bottom"), QStringLiteral("right"), false), EdgeEnd::Last);
    QCOMPARE(ArchDock::edgeEnd(QStringLiteral("bottom"), QStringLiteral("center"), false), EdgeEnd::Middle);
    QCOMPARE(ArchDock::edgeEnd(QStringLiteral("bottom"), QString(), false), EdgeEnd::Middle);
    QCOMPARE(ArchDock::edgeEnd(QStringLiteral("bottom"), QStringLiteral("sideways"), false), EdgeEnd::Middle);
    QCOMPARE(ArchDock::edgeEnd(QStringLiteral("free"), QStringLiteral("start"), false), EdgeEnd::Middle);
}

void PanelRegistryTest::concealsOnlyForRelevantActiveWindows()
{
    const QRect panelGeometry(0, 1040, 1920, 40);
    const QList<ArchDock::WindowOcclusion> windows{
        {QRect(0, 0, 1920, 1080), 0, true, false, false, false},
        {QRect(0, 0, 1920, 1080), 0, true, false, true, false},
        {QRect(0, 0, 1920, 1080), 1, true, false, true, false},
        {QRect(0, 1040, 1920, 40), 0, false, false, true, false},
        {QRect(0, 1040, 1920, 40), 0, true, true, true, false}};

    QVERIFY(ArchDock::shouldConcealForWindows(QStringLiteral("dodge"), panelGeometry, 0, windows));
    QVERIFY(ArchDock::shouldConcealForWindows(QStringLiteral("cover"), panelGeometry, 0, windows));
    QVERIFY(!ArchDock::shouldConcealForWindows(QStringLiteral("always"), panelGeometry, 0, windows));
    QVERIFY(ArchDock::shouldConcealForWindows(QStringLiteral("auto-hide"), panelGeometry, 0, windows));
    QVERIFY(!ArchDock::shouldConcealForWindows(
        QStringLiteral("cover"),
        panelGeometry,
        0,
        {{QRect(0, 0, 1920, 1080), 0, true, false, false, false}}));
    QVERIFY(!ArchDock::shouldConcealForWindows(
        QStringLiteral("dodge"),
        panelGeometry,
        1,
        {{QRect(0, 1040, 1920, 40), 0, true, false, true, false}}));
    QVERIFY(!ArchDock::shouldConcealForWindows(
        QStringLiteral("cover"),
        panelGeometry,
        0,
        {{QRect(0, 1040, 1920, 10), 0, true, false, false, false}}));
}

void PanelRegistryTest::persistsReducedMotionPreference()
{
    DockSettings settings;
    QVERIFY(!settings.reducedMotion());

    settings.setReducedMotion(true);
    QVERIFY(settings.reducedMotion());

    DockSettings restored;
    QVERIFY(restored.reducedMotion());
}

void PanelRegistryTest::persistsStudioThemeChoice()
{
    DockSettings settings;
    QCOMPARE(settings.studioTheme(), QStringLiteral("classic"));
    QSignalSpy changed(&settings, &DockSettings::studioThemeChanged);

    settings.setStudioTheme(QStringLiteral(" Alien-Green "));
    QCOMPARE(settings.studioTheme(), QStringLiteral("alien-green"));
    QCOMPARE(changed.count(), 1);
    settings.setStudioTheme(QStringLiteral("alien-green"));
    QCOMPARE(changed.count(), 1);

    // Anything that is no theme id is refused, and the choice stays.
    for (const QString &refused : {QString{}, QStringLiteral("../teal"), QStringLiteral("Teal HUD"),
                                   QStringLiteral("teal--hud"), QString(41, QLatin1Char('a'))}) {
        settings.setStudioTheme(refused);
        QCOMPARE(settings.studioTheme(), QStringLiteral("alien-green"));
    }
    QCOMPARE(changed.count(), 1);

    DockSettings restored;
    QCOMPARE(restored.studioTheme(), QStringLiteral("alien-green"));

    // A stored value that is no theme id reads as Classic.
    QSettings().setValue(QStringLiteral("studio/theme"), QStringLiteral("../../etc"));
    DockSettings garbled;
    QCOMPARE(garbled.studioTheme(), QStringLiteral("classic"));
}

void PanelRegistryTest::importsPicturesIntoArchDocksOwnFolder()
{
    PanelRegistry registry;
    QTemporaryDir source;
    QVERIFY(source.isValid());
    // A wide picture keeps its shape, its longer side brought to 2048.
    QImage wide(4096, 1024, QImage::Format_RGB32);
    wide.fill(QColor(QStringLiteral("#3366cc")));
    const QString widePath = source.filePath(QStringLiteral("wide.png"));
    QVERIFY(wide.save(widePath));
    QFile wideFile(widePath);
    QVERIFY(wideFile.open(QIODevice::ReadOnly));
    const QByteArray originalBytes = wideFile.readAll();
    wideFile.close();
    const QVariantMap imported = registry.importPicture(QUrl::fromLocalFile(widePath));
    QVERIFY2(imported.value(QStringLiteral("success")).toBool(),
             qPrintable(imported.value(QStringLiteral("message")).toString()));
    const QUrl copy(imported.value(QStringLiteral("url")).toString());
    QVERIFY(copy.isLocalFile());
    const QString picturesRoot = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/pictures/");
    QVERIFY2(copy.toLocalFile().startsWith(picturesRoot), qPrintable(copy.toLocalFile()));
    QCOMPARE(QImage(copy.toLocalFile()).size(), QSize(2048, 512));
    QCOMPARE(imported.value(QStringLiteral("width")).toInt(), 2048);
    QCOMPARE(imported.value(QStringLiteral("height")).toInt(), 512);
    // The original is only read.
    QVERIFY(wideFile.open(QIODevice::ReadOnly));
    QCOMPARE(wideFile.readAll(), originalBytes);
    // The same picture again is the same copy.
    QCOMPARE(registry.importPicture(QUrl::fromLocalFile(widePath)).value(QStringLiteral("url")).toString(),
             copy.toString());
    // A small picture keeps its size.
    QImage small(40, 30, QImage::Format_ARGB32);
    small.fill(Qt::red);
    const QString smallPath = source.filePath(QStringLiteral("small.png"));
    QVERIFY(small.save(smallPath));
    const QVariantMap kept = registry.importPicture(QUrl::fromLocalFile(smallPath));
    QVERIFY(kept.value(QStringLiteral("success")).toBool());
    QCOMPARE(QImage(QUrl(kept.value(QStringLiteral("url")).toString()).toLocalFile()).size(), QSize(40, 30));
    // Anything else is refused, with a reason.
    QFile text(source.filePath(QStringLiteral("notes.png")));
    QVERIFY(text.open(QIODevice::WriteOnly));
    text.write("not a picture");
    text.close();
    for (const QUrl &refused : {QUrl::fromLocalFile(text.fileName()),
                                QUrl::fromLocalFile(source.filePath(QStringLiteral("missing.png"))),
                                QUrl(QStringLiteral("https://example.invalid/picture.png"))}) {
        const QVariantMap result = registry.importPicture(refused);
        QVERIFY2(!result.value(QStringLiteral("success")).toBool(), qPrintable(refused.toString()));
        QVERIFY(!result.value(QStringLiteral("message")).toString().isEmpty());
    }
}

// A drawing has no size of its own: a small one is drawn large enough to
// cover a panel, not blown up from an icon's few pixels.
void PanelRegistryTest::smallDrawingsAreImportedSharp()
{
    PanelRegistry registry;
    QTemporaryDir source;
    QVERIFY(source.isValid());
    struct Drawing { const char *name; QSize size; QSize copy; };
    for (const Drawing &drawing : {Drawing{"small", {48, 48}, {1024, 1024}}, Drawing{"flat", {60, 20}, {1024, 341}},
                                   Drawing{"middle", {1500, 300}, {1500, 300}}, Drawing{"large", {4096, 1024}, {2048, 512}}})
    {
        const QString path = source.filePath(QString::fromLatin1(drawing.name) + QStringLiteral(".svg"));
        QVERIFY(writeText(path, QStringLiteral("<svg xmlns='http://www.w3.org/2000/svg' width='%1' height='%2'>"
            "<rect width='%1' height='%2' fill='#ffffff'/><rect width='%3' height='%2' fill='#000000'/></svg>")
            .arg(drawing.size.width()).arg(drawing.size.height()).arg(drawing.size.width() * 0.51).toUtf8()));
        const QVariantMap imported = registry.importPicture(QUrl::fromLocalFile(path));
        QVERIFY2(imported.value(QStringLiteral("success")).toBool(),
                 qPrintable(imported.value(QStringLiteral("message")).toString()));
        const QImage copy(QUrl(imported.value(QStringLiteral("url")).toString()).toLocalFile());
        QVERIFY2(copy.size() == drawing.copy, drawing.name);
        int between = 0;
        for (int x = 0; x < copy.width(); ++x)
        {
            const int grey = qGray(copy.pixel(x, copy.height() / 2));
            between += grey > 8 && grey < 247;
        }
        QVERIFY2(between <= 4, qPrintable(QStringLiteral("%1: %2 px between black and white")
            .arg(QLatin1String(drawing.name)).arg(between)));
        QCOMPARE(qGray(copy.pixel(copy.width() / 4, copy.height() / 2)), 0);
        QCOMPARE(qGray(copy.pixel(copy.width() * 3 / 4, copy.height() / 2)), 255);
    }
    // So is a panel's skin drawn from one, which fills the panel. Tiles keep
    // the size the drawing gives itself.
    const QString panel = QStringLiteral("bottom");
    registry.setPanelValue(panel, QStringLiteral("width"), 640);
    registry.setPanelValue(panel, QStringLiteral("height"), 80);
    QVERIFY(registry.importTheme(panel, QUrl::fromLocalFile(source.filePath(QStringLiteral("small.svg")))));
    for (const char *fit : {"cover", "contain", "stretch", "tile"})
    {
        registry.setPanelValue(panel, QStringLiteral("themeFit"), QString::fromLatin1(fit));
        QVERIFY(registry.renderTheme(panel, 640, 80, 1.0, true));
        QTRY_COMPARE(registry.panelValue(panel, QStringLiteral("themeRenderFit")).toString(), QString::fromLatin1(fit));
        QTRY_COMPARE(registry.panelValue(panel, QStringLiteral("themeRenderOutcome")).toString(), QStringLiteral("ready"));
        const QImage skin(QUrl(registry.panelValue(panel, QStringLiteral("themeAsset")).toString()).toLocalFile());
        QCOMPARE(skin.size(), QSize(640, 80));
        int between = 0;
        int edges = 0;
        for (int x = 1; x < skin.width(); ++x)
        {
            const QColor now = skin.pixelColor(x, 20);
            between += now.alpha() == 255 && now.red() > 8 && now.red() < 247;
            edges += now.alpha() == 255 && now.red() >= 128 && skin.pixelColor(x - 1, 20).red() < 128;
        }
        const int repeats = QLatin1String(fit) == QLatin1String("tile") ? 13 : 1;
        QVERIFY2(edges == repeats, qPrintable(QStringLiteral("%1: %2 edges").arg(QLatin1String(fit)).arg(edges)));
        QVERIFY2(between <= 2 * repeats, qPrintable(QStringLiteral("%1: %2 px between black and white")
            .arg(QLatin1String(fit)).arg(between)));
    }
}

void PanelRegistryTest::keepsPicturesAsLocalFiles()
{
    PanelRegistry registry;
    const QString panel = QStringLiteral("bottom");
    registry.setPanelValue(panel, QStringLiteral("panelPicture"), QStringLiteral("file:///tmp/archdock-picture.png"));
    QCOMPARE(registry.panelValue(panel, QStringLiteral("panelPicture")).toString(),
             QStringLiteral("file:///tmp/archdock-picture.png"));
    // A web address is no picture Arch Dock keeps.
    registry.setPanelValue(panel, QStringLiteral("panelPicture"), QStringLiteral("https://example.invalid/picture.png"));
    QCOMPARE(registry.panelValue(panel, QStringLiteral("panelPicture")).toString(), QString());
    registry.setPanelValue(panel, QStringLiteral("pedestalPicture"), QStringLiteral("file:///tmp/stand.png"));
    registry.setPanelValue(panel, QStringLiteral("pedestalTexture"), QStringLiteral("picture"));
    registry.setPanelValue(panel, QStringLiteral("panelPicture"), QStringLiteral("file:///tmp/panel.png"));
    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelValue(panel, QStringLiteral("pedestalPicture")).toString(),
             QStringLiteral("file:///tmp/stand.png"));
    QCOMPARE(reloaded.panelValue(panel, QStringLiteral("pedestalTexture")).toString(), QStringLiteral("picture"));
    QCOMPARE(reloaded.panelValue(panel, QStringLiteral("panelPicture")).toString(), QStringLiteral("file:///tmp/panel.png"));
}

void PanelRegistryTest::importsTurnedPhotosUpright()
{
    // A camera stores a photo taken upright on its side, with a note that
    // it is to be turned: the copy is upright, in the photo's own shape.
    QTemporaryDir source;
    QVERIFY(source.isValid());
    QImage stored(400, 100, QImage::Format_RGB32);
    stored.fill(QColor(QStringLiteral("#cc3333")));
    const QString path = source.filePath(QStringLiteral("turned.tif"));
    QImageWriter writer(path, "tiff");
    writer.setTransformation(QImageIOHandler::TransformationRotate90);
    QVERIFY2(writer.write(stored), qPrintable(writer.errorString()));
    if (QImageReader(path).transformation() != QImageIOHandler::TransformationRotate90)
        QSKIP("This Qt writes no turned pictures to test with.");
    PanelRegistry registry;
    const QVariantMap imported = registry.importPicture(QUrl::fromLocalFile(path));
    QVERIFY2(imported.value(QStringLiteral("success")).toBool(),
             qPrintable(imported.value(QStringLiteral("message")).toString()));
    QCOMPARE(imported.value(QStringLiteral("width")).toInt(), 100);
    QCOMPARE(imported.value(QStringLiteral("height")).toInt(), 400);
    QCOMPARE(QImage(QUrl(imported.value(QStringLiteral("url")).toString()).toLocalFile()).size(), QSize(100, 400));
    // Anything but a plain file, a folder among others, is refused at once.
    const QVariantMap folder = registry.importPicture(QUrl::fromLocalFile(source.path()));
    QVERIFY(!folder.value(QStringLiteral("success")).toBool());
    QVERIFY(!folder.value(QStringLiteral("message")).toString().isEmpty());
}

void PanelRegistryTest::importsGreyPicturesInColour()
{
    // A black and white picture comes in as a colour one, since a 3D
    // panel's relief reads the picture's three colours from the file.
    QTemporaryDir source;
    QVERIFY(source.isValid());
    QImage grey(64, 32, QImage::Format_Grayscale8);
    grey.fill(128);
    const QString path = source.filePath(QStringLiteral("grey.png"));
    QVERIFY(grey.save(path));
    QCOMPARE(QImageReader(path).imageFormat(), QImage::Format_Grayscale8);
    PanelRegistry registry;
    const QVariantMap imported = registry.importPicture(QUrl::fromLocalFile(path));
    QVERIFY2(imported.value(QStringLiteral("success")).toBool(),
             qPrintable(imported.value(QStringLiteral("message")).toString()));
    const QImage::Format format
        = QImageReader(QUrl(imported.value(QStringLiteral("url")).toString()).toLocalFile()).imageFormat();
    QVERIFY2(format != QImage::Format_Grayscale8 && format != QImage::Format_Grayscale16
                 && format != QImage::Format_Indexed8 && format != QImage::Format_Mono,
             qPrintable(QString::number(int(format))));
}

void PanelRegistryTest::normalizesLayoutAndMotionValues()
{
    PanelRegistry registry;

    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("layout")).toString(),
             QStringLiteral("adaptive"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("iconAnimation")).toString(),
             QStringLiteral("scale"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("folderLayout")).toString(),
             QStringLiteral("fan"));

    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("layout"), QStringLiteral("circular"));
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("layoutScale"), 9.0);
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("layoutRows"), -2);
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("iconAnimation"), QStringLiteral("orbit"));
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("animationTrigger"), QStringLiteral("idle"));
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("folderLayout"), QStringLiteral("spiral"));
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("folderSpeed"), 20);
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("appearance"), QStringLiteral("floating-glass"));
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("type"), QStringLiteral("empty"));
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("opacity"), 0.0);

    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("layout")).toString(),
             QStringLiteral("circular"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("layoutScale")).toReal(), 2.5);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("layoutRows")).toInt(), 1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("iconAnimation")).toString(),
             QStringLiteral("orbit"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("animationTrigger")).toString(),
             QStringLiteral("idle"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("folderLayout")).toString(),
             QStringLiteral("spiral"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("folderSpeed")).toInt(), 80);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("appearance")).toString(),
             QStringLiteral("floating-glass"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("type")).toString(),
             QStringLiteral("empty"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("opacity")).toReal(), 0.0);

    const QString emptyPanelId = registry.addPanel(QStringLiteral("top"), QStringLiteral("empty"));
    QCOMPARE(registry.panelValue(emptyPanelId, QStringLiteral("type")).toString(),
             QStringLiteral("empty"));
    QVERIFY(!registry.panelValue(emptyPanelId, QStringLiteral("dynamic")).toBool());
    const QString freePanelId = registry.addPanel(QStringLiteral("free"), QStringLiteral("empty"));
    QVERIFY(!freePanelId.isEmpty());
    QCOMPARE(registry.panelValue(freePanelId, QStringLiteral("edge")).toString(),
             QStringLiteral("free"));

    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("layout"), QStringLiteral("polygon"));
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("pathSides"), 99);
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("pathOrientation"), QStringLiteral("invalid"));
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("pathAnchor"), QStringLiteral("bottom-right"));

    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("layout")).toString(),
             QStringLiteral("polygon"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("pathSides")).toInt(), 12);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("pathOrientation")).toString(),
             QStringLiteral("upright"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("pathAnchor")).toString(),
             QStringLiteral("bottom-right"));
}

void PanelRegistryTest::separatesVisualChangesFromPanelTopology()
{
    PanelRegistry registry;
    const QString panelId = registry.addFreePanel();
    QSignalSpy topologySpy(&registry, &PanelRegistry::nativePanelTopologyChanged);
    QSignalSpy revisionSpy(&registry, &PanelRegistry::revisionChanged);

    registry.setPanelValue(panelId, QStringLiteral("layout"), QStringLiteral("hexagon"));
    registry.setPanelValue(panelId, QStringLiteral("shape"), QStringLiteral("hexagon"));
    registry.setPanelValue(panelId, QStringLiteral("appearance"), QStringLiteral("futuristic"));

    QCOMPARE(topologySpy.count(), 0);
    QCOMPARE(revisionSpy.count(), 3);

    registry.setPanelValue(panelId, QStringLiteral("screen"), 1);
    QCOMPARE(topologySpy.count(), 0);
    QCOMPARE(revisionSpy.count(), 4);

    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("screen"), 1);
    QCOMPARE(topologySpy.count(), 1);
    QCOMPARE(revisionSpy.count(), 5);
}

void PanelRegistryTest::filtersEntriesByPanelContentType()
{
    WindowModel windowModel;
    DockModel dockModel(windowModel);

    WindowItem window;
    window.internalId = QStringLiteral("window-1");
    window.resourceClass = QStringLiteral("archdock-test");
    window.resourceName = QStringLiteral("archdock-test");
    window.caption = QStringLiteral("Arch Dock test window");
    windowModel.setWindows({window});

    QCOMPARE(dockModel.rowCount(), 1);
    QCOMPARE(dockModel.panelEntryCount(QStringLiteral("empty")), 0);
    QCOMPARE(dockModel.panelEntryCount(QStringLiteral("launcher")), 0);
    QCOMPARE(dockModel.panelEntryCount(QStringLiteral("tasks")), 1);
    QCOMPARE(dockModel.panelEntryCount(QStringLiteral("hybrid")), 1);
    QVERIFY(!dockModel.panelEntryMatches(0, QStringLiteral("empty")));
    QVERIFY(dockModel.panelEntryMatches(0, QStringLiteral("tasks")));
}

void PanelRegistryTest::exposesStablePanelEntrySnapshots()
{
    WindowModel windowModel;
    DockModel dockModel(windowModel);

    WindowItem window;
    window.internalId = QStringLiteral("window-stable-id");
    window.resourceClass = QStringLiteral("archdock-snapshot-test");
    window.resourceName = QStringLiteral("archdock-snapshot-test");
    window.caption = QStringLiteral("Snapshot test window");
    window.iconName = QStringLiteral("applications-system");
    window.active = true;
    windowModel.setWindows({window});

    const QVariantList entries = dockModel.panelEntries(QStringLiteral("tasks"));
    QCOMPARE(entries.size(), 1);
    const QVariantMap entry = entries.constFirst().toMap();
    QCOMPARE(entry.value(QStringLiteral("appId")).toString(), QStringLiteral("archdock-snapshot-test"));
    QCOMPARE(entry.value(QStringLiteral("displayName")).toString(), QStringLiteral("Snapshot test window"));
    QCOMPARE(entry.value(QStringLiteral("iconName")).toString(), QStringLiteral("applications-system"));
    QVERIFY(entry.value(QStringLiteral("running")).toBool());
    QVERIFY(entry.value(QStringLiteral("active")).toBool());
    QCOMPARE(entry.value(QStringLiteral("windowIds")).toStringList(), QStringList({QStringLiteral("window-stable-id")}));
}

void PanelRegistryTest::targetsStableApplicationWindowIds()
{
    WindowModel windowModel;
    DockModel dockModel(windowModel);

    WindowItem firstWindow;
    firstWindow.internalId = QStringLiteral("window-first");
    firstWindow.resourceClass = QStringLiteral("archdock-window-actions");
    firstWindow.resourceName = QStringLiteral("archdock-window-actions");
    firstWindow.caption = QStringLiteral("First window");
    firstWindow.canActivate = true;
    firstWindow.canClose = true;

    WindowItem secondWindow = firstWindow;
    secondWindow.internalId = QStringLiteral("window-second");
    secondWindow.caption = QStringLiteral("Second window");
    windowModel.setWindows({firstWindow, secondWindow});

    QList<QPair<QString, QString>> actions;
    connect(&dockModel,
            &DockModel::windowActionRequested,
            this,
            [&actions](const QString &windowId, const QString &action)
            {
                actions.append({windowId, action});
            });

    QVERIFY(dockModel.activateApplicationWindow(
        QStringLiteral("archdock-window-actions"), QStringLiteral("window-second")));
    QCOMPARE(actions.size(), 1);
    QCOMPARE(actions.at(0).first, QStringLiteral("window-second"));
    QCOMPARE(actions.at(0).second, QStringLiteral("activate"));

    QVERIFY(dockModel.closeAllApplication(QStringLiteral("archdock-window-actions")));
    QCOMPARE(actions.size(), 3);
    QCOMPARE(actions.at(1).first, QStringLiteral("window-first"));
    QCOMPARE(actions.at(1).second, QStringLiteral("close"));
    QCOMPARE(actions.at(2).first, QStringLiteral("window-second"));
    QCOMPARE(actions.at(2).second, QStringLiteral("close"));
    QVERIFY(!dockModel.activateApplicationWindow(
        QStringLiteral("archdock-window-actions"), QStringLiteral("missing-window")));
}

void PanelRegistryTest::supportsPinnedFolderSnapshotsAndReordering()
{
    QTemporaryDir folderRoot;
    QVERIFY(folderRoot.isValid());
    QVERIFY(QDir().mkpath(folderRoot.filePath(QStringLiteral("first/nested"))));
    QFile firstFile(folderRoot.filePath(QStringLiteral("first/readme.txt")));
    QVERIFY(firstFile.open(QIODevice::WriteOnly));
    firstFile.write("Arch Dock folder test\n");
    firstFile.close();
    QVERIFY(QDir().mkpath(folderRoot.filePath(QStringLiteral("second"))));
    QVERIFY(QDir().mkpath(folderRoot.filePath(QStringLiteral("third"))));

    WindowModel windowModel;
    DockModel dockModel(windowModel);
    const QUrl firstUrl = QUrl::fromLocalFile(folderRoot.filePath(QStringLiteral("first")));
    const QUrl secondUrl = QUrl::fromLocalFile(folderRoot.filePath(QStringLiteral("second")));
    const QUrl thirdUrl = QUrl::fromLocalFile(folderRoot.filePath(QStringLiteral("third")));
    QVERIFY(dockModel.pinUrl(firstUrl));
    QVERIFY(dockModel.pinUrl(secondUrl));
    QVERIFY(dockModel.pinUrl(thirdUrl));

    const QString firstId = QStringLiteral("file:") + QFileInfo(firstUrl.toLocalFile()).canonicalFilePath();
    const QString secondId = QStringLiteral("file:") + QFileInfo(secondUrl.toLocalFile()).canonicalFilePath();
    const QString thirdId = QStringLiteral("file:") + QFileInfo(thirdUrl.toLocalFile()).canonicalFilePath();
    QVariantList entries = dockModel.panelEntries(QStringLiteral("launcher"));
    QCOMPARE(entries.size(), 3);
    QCOMPARE(entries.at(0).toMap().value(QStringLiteral("appId")).toString(), firstId);
    QVERIFY(entries.at(0).toMap().value(QStringLiteral("isFolder")).toBool());

    const QVariantList folderEntries = dockModel.folderEntriesForApplication(firstId);
    QCOMPARE(folderEntries.size(), 2);
    QCOMPARE(folderEntries.at(0).toMap().value(QStringLiteral("name")).toString(), QStringLiteral("nested"));
    QCOMPARE(folderEntries.at(1).toMap().value(QStringLiteral("name")).toString(), QStringLiteral("readme.txt"));

    QVERIFY(dockModel.moveApplicationBefore(firstId, thirdId));
    entries = dockModel.panelEntries(QStringLiteral("launcher"));
    QCOMPARE(entries.at(0).toMap().value(QStringLiteral("appId")).toString(), secondId);
    QCOMPARE(entries.at(1).toMap().value(QStringLiteral("appId")).toString(), firstId);
    QCOMPARE(entries.at(2).toMap().value(QStringLiteral("appId")).toString(), thirdId);
}

void PanelRegistryTest::validatesBuiltInCapabilityCatalog()
{
    const QVariantList definitions = taskThemeDefinitions();
    QCOMPARE(definitions.size(), 16);
    PanelRegistry registry(definitions);
    QCOMPARE(registry.themeDefinitions().size(), definitions.size());

    int packagedThemeCount = 0;
    int perspectiveThemeCount = 0;
    int meshThemeCount = 0;
    for (const QVariant &candidate : registry.themeDefinitions())
    {
        const QVariantMap theme = candidate.toMap();
        QString errorCode;
        const std::optional<ArchDock::ThemeCapabilityProfile> profile =
            ArchDock::PanelCapabilityResolver::themeProfileFromVariantMap(
                theme, &errorCode);
        QVERIFY2(profile.has_value(), qPrintable(errorCode));
        QVERIFY(profile->rendererTiers.contains(
            ArchDock::RendererTier::Procedural2D));
        const QString id = theme.value(QStringLiteral("id")).toString();
        const bool mesh = id == QStringLiteral("mesh-platform-cyan");
        // The orange arc carries an optional volumetric ring beside its baked
        // artwork, so it declares the mesh tier without preferring it.
        QCOMPARE(profile->rendererTiers.contains(ArchDock::RendererTier::True3D),
                 mesh || id == QStringLiteral("arc-platform-orange"));
        QVERIFY(!profile->capabilities.contains(
            ArchDock::PanelCapability::NonRectangularInput));
        const bool perspective = theme.value(
            QStringLiteral("category")).toString() ==
            QStringLiteral("perspective");
        if (theme.contains(QStringLiteral("packageManifest")))
        {
            ++packagedThemeCount;
            // Each packaged family declares its actual renderer and keeps
            // procedural 2D as its safe fallback, including optional meshes.
            const ArchDock::RendererTier preferred = mesh
                ? ArchDock::RendererTier::True3D : perspective
                ? ArchDock::RendererTier::Baked2_5D
                : ArchDock::RendererTier::Skinned2D;
            QVERIFY(profile->rendererTiers.contains(preferred));
            QCOMPARE(profile->preferredRendererTier,
                     std::optional<ArchDock::RendererTier>(preferred));
            QCOMPARE(profile->fallbackRendererTiers,
                     QVector<ArchDock::RendererTier>{
                         ArchDock::RendererTier::Procedural2D});
            const QVariantMap preview = theme.value(
                QStringLiteral("previewConfiguration")).toMap();
            if (mesh)
            {
                ++meshThemeCount;
                QCOMPARE(theme.value(QStringLiteral("category")).toString(), QStringLiteral("mesh"));
                QCOMPARE(profile->hostKinds,
                         QVector<ArchDock::PanelHostKind>{ArchDock::PanelHostKind::FreeDesktop});
                QCOMPARE(profile->layouts.size(), 4);
                QCOMPARE(profile->presentationMechanisms,
                    (QVector<ArchDock::PanelPresentationMechanism>{
                        ArchDock::PanelPresentationMechanism::Open,
                        ArchDock::PanelPresentationMechanism::CollapseRadial}));
                QCOMPARE(preview.value(QStringLiteral("mode")).toString(), QStringLiteral("free"));
            }
            else if (perspective)
            {
                ++perspectiveThemeCount;
                QCOMPARE(profile->hostKinds,
                         QVector<ArchDock::PanelHostKind>{
                             ArchDock::PanelHostKind::FreeDesktop});
                // The orange arc adds the closed ring its volumetric platform
                // stands on, and the radial collapse that platform performs.
                const bool volumetric = id == QStringLiteral("arc-platform-orange");
                QCOMPARE(profile->layouts.size(), volumetric ? 4 : 2);
                QCOMPARE(profile->presentationMechanisms.size(), volumetric ? 2 : 1);
                QCOMPARE(preview.value(QStringLiteral("mode")).toString(),
                         QStringLiteral("free"));
                // Preset lineage for the built-in catalog owns.
                const QVariantMap intent = theme.value(
                    QStringLiteral("presetIntent")).toMap();
                QVERIFY(!intent.value(
                    QStringLiteral("panelPresetId")).toString().isEmpty());
                QCOMPARE(intent.value(
                             QStringLiteral("fallbackRendererTier")).toString(),
                         QStringLiteral("procedural2d"));
            }
            else
            {
                QVERIFY(!profile->rendererTiers.contains(
                    ArchDock::RendererTier::Baked2_5D));
                QCOMPARE(profile->layouts,
                         QVector<ArchDock::PanelLayoutKind>{
                             ArchDock::PanelLayoutKind::Horizontal});
                QCOMPARE(profile->presentationMechanisms.size(), 3);
                QCOMPARE(preview.value(QStringLiteral("mode")).toString(),
                         QStringLiteral("horizontal"));
            }
            QCOMPARE(preview.value(
                         QStringLiteral("presentationState")).toString(),
                     QStringLiteral("open"));
            if (!mesh)
                QVERIFY(!theme.value(QStringLiteral("iconStyleRef")).toMap().isEmpty());
        }
        else
        {
            QVERIFY(!profile->rendererTiers.contains(
                ArchDock::RendererTier::Skinned2D));
            QVERIFY(!profile->rendererTiers.contains(
                ArchDock::RendererTier::Baked2_5D));
            QVERIFY(profile->presentationMechanisms.isEmpty());
        }
    }
    QCOMPARE(packagedThemeCount, 11);
    QCOMPARE(perspectiveThemeCount, 3);
    QCOMPARE(meshThemeCount, 1);

    const QVariantMap ringTheme = registry.themeDefinitions().at(3).toMap();
    QCOMPARE(ringTheme.value(QStringLiteral("id")).toString(),
             QStringLiteral("holographic-ring"));
    const auto ringProfile =
        ArchDock::PanelCapabilityResolver::themeProfileFromVariantMap(ringTheme);
    QVERIFY(ringProfile.has_value());
    QCOMPARE(ringProfile->hostKinds,
             QVector<ArchDock::PanelHostKind>{ArchDock::PanelHostKind::FreeDesktop});
    QCOMPARE(ringProfile->layouts,
             QVector<ArchDock::PanelLayoutKind>{ArchDock::PanelLayoutKind::Ring});
}

void PanelRegistryTest::resolvesBuiltInChassisPackagesAndImportPrecedence()
{
    PanelRegistry registry(taskThemeDefinitions());
    const QString panelId = QStringLiteral("bottom");

    const QVariantMap candidate = registry.themeCandidate(
        panelId,
        QStringLiteral("sci-fi-chassis-dark"),
        QStringLiteral("complete"));
    QVERIFY(candidate.value(QStringLiteral("success")).toBool());
    const QVariantMap values = candidate.value(QStringLiteral("values")).toMap();
    QCOMPARE(values.value(QStringLiteral("layout")).toString(),
             QStringLiteral("horizontal"));
    QCOMPARE(values.value(QStringLiteral("rendererTier")).toString(),
             QStringLiteral("skinned2d"));
    QCOMPARE(values.value(QStringLiteral("completeThemeId")).toString(),
             QStringLiteral("sci-fi-chassis-dark"));
    QCOMPARE(candidate.value(QStringLiteral("capabilityResolution"))
                 .toMap()
                 .value(QStringLiteral("renderer"))
                 .toMap()
                 .value(QStringLiteral("effectiveTier"))
                 .toString(),
             QStringLiteral("skinned2d"));

    QVERIFY(registry.applyTheme(
        panelId,
        QStringLiteral("sci-fi-chassis-dark"),
        QStringLiteral("complete")));
    const auto builtInDefinition = registry.panelDefinition(panelId);
    QVERIFY(builtInDefinition.has_value());
    QString projectionError;
    const std::optional<QVariantMap> builtInProjection =
        registry.themeRuntimeProjection(*builtInDefinition, &projectionError);
    QVERIFY2(builtInProjection.has_value(), qPrintable(projectionError));
    QCOMPARE(builtInProjection->value(QStringLiteral("id")).toString(),
             QStringLiteral("sci-fi-chassis-dark"));
    QVERIFY(builtInProjection->value(QStringLiteral("valid")).toBool());
    const QVariantMap assetPaths = builtInProjection->value(
        QStringLiteral("assetPaths")).toMap();
    QVERIFY(QFileInfo(assetPaths.value(
        QStringLiteral("surface")).toString()).isAbsolute());
    QVERIFY(QFileInfo(assetPaths.value(
        QStringLiteral("glow")).toString()).isFile());
    QVERIFY(QFileInfo(assetPaths.value(
        QStringLiteral("input-mask")).toString()).isFile());

    const QString importedManifest = QFINDTESTDATA(
        QStringLiteral("fixtures/theme-v2/valid-skinned2d-states.json"));
    QVERIFY(!importedManifest.isEmpty());
    QVERIFY(registry.importTheme(
        panelId, QUrl::fromLocalFile(importedManifest)));
    QCOMPARE(registry.panelValue(
                 panelId, QStringLiteral("panelThemeId")).toString(),
             QString{});
    QCOMPARE(registry.panelValue(
                 panelId, QStringLiteral("completeThemeId")).toString(),
             QString{});
    const auto importedDefinition = registry.panelDefinition(panelId);
    QVERIFY(importedDefinition.has_value());
    const auto importedProjection = registry.themeRuntimeProjection(
        *importedDefinition, &projectionError);
    QVERIFY2(importedProjection.has_value(), qPrintable(projectionError));
    QCOMPARE(importedProjection->value(QStringLiteral("id")).toString(),
             QStringLiteral("fixture-split-skin"));

    QVERIFY(registry.applyTheme(
        panelId,
        QStringLiteral("sci-fi-chassis-blue"),
        QStringLiteral("complete")));
    const auto selectedDefinition = registry.panelDefinition(panelId);
    QVERIFY(selectedDefinition.has_value());
    const auto selectedProjection = registry.themeRuntimeProjection(
        *selectedDefinition, &projectionError);
    QVERIFY2(selectedProjection.has_value(), qPrintable(projectionError));
    QCOMPARE(selectedProjection->value(QStringLiteral("id")).toString(),
             QStringLiteral("sci-fi-chassis-blue"));
}

void PanelRegistryTest::persistsPresetIconOverridesForPanelAndEntries()
{
    PanelRegistry registry(taskThemeDefinitions());
    const auto source = ArchDock::IconPresetDefinition::fromVariantMap(
        PresetTestSupport::iconPresetMap());
    QVERIFY(source.has_value());
    const auto previous = registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(previous.has_value());
    auto candidate = *previous;
    candidate.settingsRevision++;
    candidate.iconStyle.styleReference = source->icon.iconStyleId;
    candidate.iconStyle.globalDefaults.insert(
        QStringLiteral("presetOverrides"), source->icon.toVariantMap());
    QString error;
    QVERIFY2(registry.persistPanelDefinitionTransaction(
        *previous, candidate, {}, &error), qPrintable(error));

    PanelRegistry reloaded(taskThemeDefinitions());
    const auto stored = reloaded.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(stored.has_value());
    QCOMPARE(stored->iconStyle.globalDefaults, candidate.iconStyle.globalDefaults);
    const auto expected = ArchDock::PresetCapabilityResolver::resolveIconStyle(
        *reloaded.iconStyleStore(), *source);
    QVERIFY(expected.valid);
    const auto projection = reloaded.iconStyleRuntimeProjection(*stored);
    QVERIFY(projection.has_value());
    QVERIFY(projection->value(QStringLiteral("presetOverridesApplied")).toBool());
    QCOMPARE(projection->value(QStringLiteral("layers")),
             expected.projection.value(QStringLiteral("layers")));
    QCOMPARE(projection->value(QStringLiteral("states")),
             expected.projection.value(QStringLiteral("states")));

    const QVariantMap entry{{QStringLiteral("type"), QStringLiteral("application")},
        {QStringLiteral("appId"), QStringLiteral("org.kde.konsole.desktop")},
        {QStringLiteral("iconName"), QStringLiteral("utilities-terminal")}};
    const auto resolved = reloaded.resolveIconEntryOverride(*stored, entry);
    QCOMPARE(resolved.value(QStringLiteral("iconStyleDefinition")).toMap()
                 .value(QStringLiteral("layers")),
             expected.projection.value(QStringLiteral("layers")));

    auto explicitStyle = *stored;
    const QString identity = ArchDock::IconEntryIdentity::forEntry(entry);
    QVERIFY(!identity.isEmpty());
    explicitStyle.iconStyle.perEntryOverrides[identity].styleReference =
        QStringLiteral("metallic-red");
    QCOMPARE(reloaded.resolveIconEntryOverride(explicitStyle, entry)
                 .value(QStringLiteral("iconStyleDefinition")).toMap()
                 .value(QStringLiteral("id")).toString(),
             QStringLiteral("metallic-red"));

    // A panel's entries share one style cache: each result is the one resolved
    // without it, and a style already resolved for the batch is reused.
    const QVariantMap other{{QStringLiteral("type"), QStringLiteral("application")},
        {QStringLiteral("appId"), QStringLiteral("org.kde.dolphin.desktop")},
        {QStringLiteral("iconName"), QStringLiteral("system-file-manager")}};
    PanelRegistry::IconStyleBatchCache styleCache;
    QCOMPARE(reloaded.resolveIconEntryOverride(explicitStyle, entry, &styleCache),
             reloaded.resolveIconEntryOverride(explicitStyle, entry));
    QCOMPARE(reloaded.resolveIconEntryOverride(explicitStyle, other, &styleCache),
             reloaded.resolveIconEntryOverride(explicitStyle, other));
    QVERIFY(styleCache.contains(QStringLiteral("metallic-red")));
    QVERIFY(styleCache.contains(explicitStyle.iconStyle.styleReference));
    const auto cachedStyles = styleCache.size();
    QCOMPARE(reloaded.resolveIconEntryOverride(explicitStyle, other, &styleCache),
             reloaded.resolveIconEntryOverride(explicitStyle, other));
    QCOMPARE(styleCache.size(), cachedStyles);

    auto invalid = *stored;
    auto block = source->icon.toVariantMap();
    block.insert(QStringLiteral("visualOverrides"), QVariantMap{
        {QStringLiteral("not-a-layer"), QVariantMap{
            {QStringLiteral("color"), QStringLiteral("#ffffff")}}}});
    invalid.iconStyle.globalDefaults.insert(QStringLiteral("presetOverrides"), block);
    const auto fallback = reloaded.iconStyleRuntimeProjection(invalid);
    QVERIFY(fallback.has_value());
    QVERIFY(!fallback->value(QStringLiteral("presetOverridesApplied")).toBool());
    QCOMPARE(fallback->value(QStringLiteral("presetOverrideError")).toString(),
             QStringLiteral("invalid-preset-overrides"));
    QCOMPARE(fallback->value(QStringLiteral("layers")),
             reloaded.iconStyleDefinition(source->icon.iconStyleId)
                 .value(QStringLiteral("layers")));
}

void PanelRegistryTest::adoptsExactlyOneVerifiedPreviewPanel()
{
    PanelRegistry registry;
    const auto bottom = registry.panelDefinition(QStringLiteral("bottom"));
    const int initialCount = registry.panelIds().size();
    const int initialRevision = registry.revision();
    QSettings settings;
    settings.setValue(QStringLiteral("dock/magnification"), 1.8);
    settings.sync();
    for (const bool free : {false, true})
    {
        auto candidate = ArchDock::PanelDefinition::defaults(
            free ? QStringLiteral("free-x12345678") : QStringLiteral("panel-x12345678"),
            QStringLiteral("Adopted preset"),
            free ? QStringLiteral("free") : QStringLiteral("bottom"), false);
        candidate.settingsRevision = 1;
        candidate.visibility.visible = true;
        if (free)
        {
            candidate.host.freeDesktopContainmentId = 42;
            candidate.host.freeDockAppletId = 73;
            candidate.host.freeOwnershipToken = QStringLiteral("archdock-free-adopted");
            candidate.host.freeHostState = QStringLiteral("hosted-owned");
        }
        else
        {
            candidate.host.nativePanelId = 43;
            candidate.host.nativeDockAppletId = 74;
            candidate.host.nativeOwnershipToken = QStringLiteral("archdock-native-adopted");
            candidate.host.nativeRecoveryState = QStringLiteral("ready");
        }
        candidate = candidate.normalized();
        QString error;
        auto previewToken = candidate;
        if (free) previewToken.host.freeOwnershipToken = QStringLiteral("archdock-preview-test");
        else previewToken.host.nativeOwnershipToken = QStringLiteral("archdock-preview-test");
        QVERIFY(!registry.adoptPreviewPanel(previewToken, &error));
        QVERIFY2(registry.adoptPreviewPanel(candidate, &error), qPrintable(error));
        const auto adopted = registry.panelDefinition(candidate.identity.id);
        QVERIFY(adopted.has_value());
        QVERIFY(*adopted == candidate);
        const int revision = registry.revision();
        QVERIFY(!registry.adoptPreviewPanel(candidate, &error));
        QCOMPARE(registry.revision(), revision);
        PanelRegistry reloaded;
        QVERIFY(reloaded.panelDefinition(candidate.identity.id).has_value());
        QVERIFY(reloaded.panelDefinition(QStringLiteral("bottom")) == bottom);
    }
    QCOMPARE(registry.panelIds().size(), initialCount + 2);
    QCOMPARE(registry.revision(), initialRevision + 2);
    QSettings verify;
    QCOMPARE(verify.value(QStringLiteral("dock/magnification")).toReal(), 1.8);
}

void PanelRegistryTest::adoptsAPreviewBarWithNothingInPlasma()
{
    PanelRegistry registry;
    auto bar = ArchDock::PanelDefinition::defaults(QStringLiteral("panel-xbar1234"),
        QStringLiteral("Adopted bar"), QStringLiteral("bottom"), false);
    bar.settingsRevision = 1;
    bar.visibility.visible = true;
    bar.host.edgeHost = QStringLiteral("bar");
    bar = bar.normalized();
    QString error;
    // A bar that claims a Plasma panel or an ownership mark is not one.
    auto claimed = bar;
    claimed.host.nativeOwnershipToken = QStringLiteral("archdock-managed-test");
    QVERIFY(!registry.adoptPreviewPanel(claimed.normalized(), &error));
    claimed = bar;
    claimed.host.nativePanelId = 43;
    QVERIFY(!registry.adoptPreviewPanel(claimed.normalized(), &error));
    QVERIFY(!registry.panelDefinition(bar.identity.id).has_value());
    error.clear();
    QVERIFY2(registry.adoptPreviewPanel(bar, &error), qPrintable(error));
    QCOMPARE(registry.panelDefinition(bar.identity.id)->host.edgeHost, QStringLiteral("bar"));
}

void PanelRegistryTest::resolvesIconStylesIndependentlyFromPanelThemes()
{
    PanelRegistry registry(taskThemeDefinitions());
    const QVariantList styles = registry.iconStyleDefinitions();
    QCOMPARE(styles.size(), 6);
    QCOMPARE(styles.constFirst().toMap().value(QStringLiteral("id")).toString(),
             QStringLiteral("plain-original"));
    QCOMPARE(styles.constLast().toMap().value(QStringLiteral("id")).toString(),
             QStringLiteral("dark-orb"));

    const auto initial = registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(initial.has_value());
    QCOMPARE(initial->iconStyle.styleReference,
             QStringLiteral("plain-original"));
    QString projectionError;
    const auto projection = registry.iconStyleRuntimeProjection(
        *initial, &projectionError);
    QVERIFY2(projection.has_value(), qPrintable(projectionError));
    QCOMPARE(projection->value(QStringLiteral("id")).toString(),
             QStringLiteral("plain-original"));
    QCOMPARE(projection->value(QStringLiteral("selectionStatus")).toString(),
             QStringLiteral("selected"));

    const QVariantMap unknown = registry.iconStyleDefinition(
        QStringLiteral("not-installed"));
    QVERIFY(unknown.value(QStringLiteral("valid")).toBool());
    QVERIFY(unknown.value(QStringLiteral("fellBack")).toBool());
    QCOMPARE(unknown.value(QStringLiteral("resolvedStyleId")).toString(),
             QStringLiteral("plain-original"));

    registry.setPanelValue(QStringLiteral("bottom"),
                           QStringLiteral("iconStyle"),
                           QStringLiteral("metallic-blue"));
    const auto styled = registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(styled.has_value());
    QCOMPARE(styled->iconStyle.styleReference,
             QStringLiteral("metallic-blue"));
    const auto styledProjection = registry.iconStyleRuntimeProjection(
        *styled, &projectionError);
    QVERIFY2(styledProjection.has_value(), qPrintable(projectionError));
    QCOMPARE(styledProjection->value(QStringLiteral("id")).toString(),
             QStringLiteral("metallic-blue"));
    QCOMPARE(styledProjection->value(QStringLiteral("glyphPolicy")).toMap()
                 .value(QStringLiteral("mode")).toString(),
             QStringLiteral("original"));

    const QVariantMap candidate = registry.themeCandidate(
        QStringLiteral("bottom"),
        QStringLiteral("sci-fi-chassis-dark"),
        QStringLiteral("complete"));
    QVERIFY(candidate.value(QStringLiteral("success")).toBool());
    QCOMPARE(candidate.value(QStringLiteral("recommendedIconStyleId")).toString(),
             QStringLiteral("dark-orb"));
    const QVariantMap values = candidate.value(QStringLiteral("values")).toMap();
    QVERIFY(!values.contains(QStringLiteral("iconStyle")));
    QVERIFY(!values.contains(QStringLiteral("iconThemeId")));

    QVERIFY(registry.applyTheme(
        QStringLiteral("bottom"),
        QStringLiteral("sci-fi-chassis-dark"),
        QStringLiteral("complete")));
    const auto themed = registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(themed.has_value());
    QCOMPARE(themed->iconStyle.styleReference,
             QStringLiteral("metallic-blue"));
    QCOMPARE(themed->iconStyle.themeId,
             QStringLiteral("metallic-blue"));
}

void PanelRegistryTest::resolvesThemeCandidatesWithoutMutation()
{
    PanelRegistry registry(taskThemeDefinitions());
    const QVariantMap before = registry.panelSnapshot(QStringLiteral("bottom"));
    const int revisionBefore = registry.revision();

    const QVariantMap candidate = registry.themeCandidate(
        QStringLiteral("bottom"),
        QStringLiteral("obsidian-glass"),
        QStringLiteral("complete"));

    QVERIFY(candidate.value(QStringLiteral("success")).toBool());
    QCOMPARE(candidate.value(QStringLiteral("status")).toString(),
             QStringLiteral("resolved"));
    const QVariantMap values = candidate.value(QStringLiteral("values")).toMap();
    QCOMPARE(values.value(QStringLiteral("completeThemeId")).toString(),
             QStringLiteral("obsidian-glass"));
    QCOMPARE(values.value(QStringLiteral("appearance")).toString(),
             QStringLiteral("glass"));
    QCOMPARE(values.value(QStringLiteral("opacity")).toReal(), 0.88);
    QVERIFY(!values.contains(QStringLiteral("id")));
    QVERIFY(!values.contains(QStringLiteral("builtIn")));
    QVERIFY(!values.contains(QStringLiteral("screenId")));
    QVERIFY(!values.contains(QStringLiteral("surface3D")));
    QCOMPARE(registry.panelSnapshot(QStringLiteral("bottom")), before);
    QCOMPARE(registry.revision(), revisionBefore);

    const QVariantMap unavailable = registry.themeCandidate(
        QStringLiteral("bottom"),
        QStringLiteral("holographic-ring"),
        QStringLiteral("complete"));
    QVERIFY(!unavailable.value(QStringLiteral("success")).toBool());
    QCOMPARE(unavailable.value(QStringLiteral("status")).toString(),
             QStringLiteral("capability-unavailable"));
    QVERIFY(unavailable.value(QStringLiteral("values")).toMap().isEmpty());
    QCOMPARE(registry.panelSnapshot(QStringLiteral("bottom")), before);
    QCOMPARE(registry.revision(), revisionBefore);

    auto preview = ArchDock::PanelDefinition::defaults(QStringLiteral("free-xpreview"),
        QStringLiteral("Free preview"), QStringLiteral("free"), false).normalized();
    preview.layout.pathType = QStringLiteral("ring");
    QVERIFY(!registry.panelIds().contains(preview.identity.id));
    const auto previewTheme = registry.themeCandidateForDefinition(preview,
        QStringLiteral("holographic-ring"), QStringLiteral("complete"));
    QVERIFY2(previewTheme.value(QStringLiteral("success")).toBool(),
        qPrintable(previewTheme.value(QStringLiteral("errorCode")).toString()));
    QCOMPARE(previewTheme.value(QStringLiteral("values")).toMap()
        .value(QStringLiteral("completeThemeId")).toString(), QStringLiteral("holographic-ring"));
    QCOMPARE(registry.panelSnapshot(QStringLiteral("bottom")), before);
    QCOMPARE(registry.revision(), revisionBefore);
    QVERIFY(!registry.panelIds().contains(preview.identity.id));

    // A flat theme brings back the icons an edge panel had before its 3D,
    // no larger than the panel holds now.
    auto thinner = ArchDock::PanelDefinition::defaults(QStringLiteral("thinner"),
        QStringLiteral("Thinner"), QStringLiteral("bottom"), false);
    thinner.surface.rendererTier = QStringLiteral("true3d");
    thinner.surface.parameters2D.insert(QStringLiteral("previousFlatLook"),
        QVariantMap{{QStringLiteral("iconSize"), 96}});
    const auto iconSizeWithFlatTheme = [&registry](const ArchDock::PanelDefinition &panel) {
        return registry.themeCandidateForDefinition(panel, QStringLiteral("obsidian-glass"),
            QStringLiteral("panel")).value(QStringLiteral("values")).toMap()
            .value(QStringLiteral("iconSize")).toInt();
    };
    thinner.placement.height = 60;
    QCOMPARE(iconSizeWithFlatTheme(thinner), 52);
    thinner.placement.height = 120;
    QCOMPARE(iconSizeWithFlatTheme(thinner), 96);
}

// A free radial panel can be drawn in 3D without changing its
// look. The look keeps its id; the generic scene adds the 3D tier, and turning
// 3D off, or a session without 3D, returns to the look's own renderer.
void PanelRegistryTest::genericSceneAdaptsRadialLooksWithoutAScene()
{
    PanelRegistry registry(taskThemeDefinitions());
    const QString panelId = registry.addFreePanel();
    QVERIFY(!panelId.isEmpty());
    const auto rendererOf = [&registry](const QString &id) {
        return registry.resolvePanelCapabilities(*registry.panelDefinition(id)).renderer;
    };
    const auto tierName = [](const std::optional<ArchDock::RendererTier> &tier) {
        return tier.has_value() ? ArchDock::rendererTierName(*tier) : QString{};
    };

    // The baked blue ring: same look, one more renderer.
    QVERIFY(registry.applyTheme(panelId, QStringLiteral("ring-platform-blue"),
                                QStringLiteral("complete")));
    auto projection = registry.themeRuntimeProjection(*registry.panelDefinition(panelId));
    QVERIFY(projection.has_value());
    QCOMPARE(projection->value("id").toString(), QStringLiteral("ring-platform-blue"));
    QVERIFY(projection->value("genericScene3D").toBool());
    const QVariantMap scene = projection->value("scene3D").toMap();
    QVERIFY(scene.value("generic").toBool());
    QVERIFY(!scene.contains("texture"));
    // The renderer generates the platform from the panel's own
    // layout; no other theme's mesh is borrowed and recoloured.
    const QVariantMap resources = projection->value("scene3DResources").toMap();
    QVERIFY(!resources.contains("mesh"));
    QVERIFY(!resources.contains("iconMesh"));
    QVERIFY(resources.value("parts").toList().isEmpty());
    const QVariantMap material = resources.value("material").toMap();
    QCOMPARE(material.value("format").toString(), QStringLiteral("org.archdock.material"));
    QCOMPARE(material.value("emissiveStrength").toDouble(), 0.0);
    // The platform wears the blue ring's own colours, read from its artwork:
    // a dark teal body (its slab is #123c52 to #08202e), a darker shade, a
    // bright blue rim (its stroke is #2f9fd0), and its own glow colour.
    const QVariantMap palette = scene.value("generated").toMap().value("palette").toMap();
    QCOMPARE(palette.value("source").toString(), QStringLiteral("artwork"));
    const auto colourOf = [&palette](const char *part) {
        const QVariantList value = palette.value(QString::fromLatin1(part)).toList();
        return value.size() >= 3 ? QColor::fromRgbF(value[0].toFloat(), value[1].toFloat(), value[2].toFloat())
                                 : QColor();
    };
    const QColor top = colourOf("top"), wall = colourOf("wall"), rim = colourOf("rim");
    const QColor slab(QStringLiteral("#123c52")), stroke(QStringLiteral("#2f9fd0"));
    QVERIFY2(top.isValid() && std::abs(top.hslHueF() - slab.hslHueF()) < 0.04
             && top.lightnessF() < 0.25, qPrintable(top.name()));
    QVERIFY2(wall.isValid() && wall.lightnessF() < top.lightnessF(), qPrintable(wall.name()));
    QVERIFY2(rim.isValid() && rim.lightnessF() > top.lightnessF() + 0.15
             && std::abs(rim.hslHueF() - stroke.hslHueF()) < 0.06, qPrintable(rim.name()));
    QCOMPARE(colourOf("glow").name(), QStringLiteral("#58c8f0"));
    // The steel octagon reads as its own grey, not the blue's.
    QVERIFY(registry.applyTheme(panelId, QStringLiteral("octagon-platform-steel"),
                                QStringLiteral("complete")));
    registry.setPanelValue(panelId, QStringLiteral("layout"), QStringLiteral("octagon"));
    const auto steel = registry.themeRuntimeProjection(*registry.panelDefinition(panelId));
    QVERIFY(steel.has_value() && steel->value("genericScene3D").toBool());
    const QVariantList steelTop = steel->value("scene3D").toMap().value("generated").toMap()
        .value("palette").toMap().value("top").toList();
    QCOMPARE(steelTop.size(), 4);
    QVERIFY(QColor::fromRgbF(steelTop[0].toFloat(), steelTop[1].toFloat(), steelTop[2].toFloat())
                .hslSaturationF() < 0.25);
    QVERIFY(registry.applyTheme(panelId, QStringLiteral("ring-platform-blue"),
                                QStringLiteral("complete")));
    registry.setPanelValue(panelId, QStringLiteral("layout"), QStringLiteral("ring"));
    projection = registry.themeRuntimeProjection(*registry.panelDefinition(panelId));
    QVERIFY(projection.has_value());
    const QVariantMap capabilities = projection->value("capabilities").toMap();
    QVERIFY(capabilities.value("rendererTiers").toStringList().contains("true3d"));
    QCOMPARE(capabilities.value("fallbackRendererTiers").toStringList().value(0),
             QStringLiteral("baked2.5d"));

    registry.setPanelValue(panelId, QStringLiteral("rendererTier"), QStringLiteral("true3d"));
    auto renderer = rendererOf(panelId);
    QCOMPARE(tierName(renderer.requestedTier), QStringLiteral("true3d"));
    QCOMPARE(tierName(renderer.effectiveTier),
             ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT
                 ? QStringLiteral("true3d") : QStringLiteral("baked2.5d"));
    QCOMPARE(registry.panelValue(panelId, QStringLiteral("completeThemeId")).toString(),
             QStringLiteral("ring-platform-blue"));
    registry.setPanelValue(panelId, QStringLiteral("rendererTier"), QStringLiteral("baked2.5d"));
    QCOMPARE(tierName(rendererOf(panelId).effectiveTier), QStringLiteral("baked2.5d"));

    // A procedural look gets a minimal projection of its own.
    QVERIFY(registry.applyTheme(panelId, QStringLiteral("holographic-ring"),
                                QStringLiteral("complete")));
    projection = registry.themeRuntimeProjection(*registry.panelDefinition(panelId));
    QVERIFY(projection.has_value());
    QCOMPARE(projection->value("format").toString(), QStringLiteral("org.archdock.theme"));
    QCOMPARE(projection->value("version").toInt(), 2);
    QVERIFY(projection->value("valid").toBool());
    QCOMPARE(projection->value("id").toString(), QStringLiteral("holographic-ring"));
    QVERIFY(projection->value("genericScene3D").toBool());
    QCOMPARE(projection->value("capabilities").toMap().value("fallbackRendererTiers")
                 .toStringList().value(0), QStringLiteral("procedural2d"));
    registry.setPanelValue(panelId, QStringLiteral("rendererTier"), QStringLiteral("true3d"));
    QCOMPARE(tierName(rendererOf(panelId).effectiveTier),
             ARCHDOCK_QUICK3D_BUILT && ARCHDOCK_SCENE3D_BUILT
                 ? QStringLiteral("true3d") : QStringLiteral("procedural2d"));
    registry.setPanelValue(panelId, QStringLiteral("rendererTier"), QStringLiteral("procedural2d"));

    // A panel with no theme at all gets the generic scene too, and its
    // projection holds no empty value: D-Bus aborts the service on one.
    QVERIFY(registry.applyTheme(panelId, QStringLiteral("holographic-ring"), QStringLiteral("icon")));
    registry.setPanelValue(panelId, QStringLiteral("panelThemeId"), QString{});
    registry.setPanelValue(panelId, QStringLiteral("completeThemeId"), QString{});
    registry.setPanelValue(panelId, QStringLiteral("layout"), QStringLiteral("circular"));
    projection = registry.themeRuntimeProjection(*registry.panelDefinition(panelId));
    QVERIFY(projection.has_value());
    QVERIFY(projection->value("genericScene3D").toBool());
    std::function<QString(const QVariant &, const QString &)> emptyValue =
        [&emptyValue](const QVariant &value, const QString &path) -> QString {
        if (!value.isValid()) return path;
        // D-Bus has no float type either: the reply would not be sent.
        if (value.metaType() == QMetaType::fromType<float>()) return path + " (float)";
        if (value.metaType() == QMetaType::fromType<QVariantMap>()) {
            const QVariantMap map = value.toMap();
            for (auto it = map.cbegin(); it != map.cend(); ++it)
                if (const QString found = emptyValue(it.value(), path + "/" + it.key()); !found.isEmpty())
                    return found;
        } else if (value.metaType() == QMetaType::fromType<QVariantList>()) {
            const QVariantList list = value.toList();
            for (qsizetype index = 0; index < list.size(); ++index)
                if (const QString found = emptyValue(list.at(index), path + "/" + QString::number(index)); !found.isEmpty())
                    return found;
        }
        return {};
    };
    QCOMPARE(emptyValue(QVariant(*projection), QString{}), QString{});
    // So is a look's sampled artwork palette.
    QVERIFY(registry.applyTheme(panelId, QStringLiteral("ring-platform-blue"),
                                QStringLiteral("complete")));
    registry.setPanelValue(panelId, QStringLiteral("layout"), QStringLiteral("ring"));
    const auto sampled = registry.themeRuntimeProjection(*registry.panelDefinition(panelId));
    QVERIFY(sampled.has_value() && sampled->value("genericScene3D").toBool());
    QCOMPARE(emptyValue(QVariant(*sampled), QString{}), QString{});
    registry.setPanelValue(panelId, QStringLiteral("layout"), QStringLiteral("ring"));

    // Adapted exactly where a platform follows the layout: the
    // 300-degree radial arc and the polygons are generated along their own
    // paths.
    for (const QString &layout : {QStringLiteral("radial"), QStringLiteral("octagon"),
                                  QStringLiteral("triangle"), QStringLiteral("ellipse")})
    {
        registry.setPanelValue(panelId, QStringLiteral("layout"), layout);
        QVERIFY2(registry.genericScene3D(*registry.panelDefinition(panelId), {}, {}).has_value(),
                 qPrintable(layout));
    }
    // Not adapted: an open curve about an off-centre point, a straight skin,
    // and a look that ships its own scene. A native edge panel is: it stands
    // on a straight platform along its edge.
    for (const QString &layout : {QStringLiteral("semicircle"), QStringLiteral("arc"),
                                  QStringLiteral("fan")})
    {
        registry.setPanelValue(panelId, QStringLiteral("layout"), layout);
        QVERIFY2(!registry.genericScene3D(*registry.panelDefinition(panelId), {}, {}).has_value(),
                 qPrintable(layout));
        QVERIFY(!registry.themeCapabilityProfile(*registry.panelDefinition(panelId))
                     ->rendererTiers.contains(ArchDock::RendererTier::True3D));
    }
    QVERIFY(registry.genericScene3D(*registry.panelDefinition(QStringLiteral("bottom")), {}, {}).has_value());
    QVERIFY(registry.applyTheme(panelId, QStringLiteral("mesh-platform-cyan"),
                                QStringLiteral("complete")));
    projection = registry.themeRuntimeProjection(*registry.panelDefinition(panelId));
    QVERIFY(projection.has_value());
    QVERIFY(!projection->value("genericScene3D").toBool());
    QCOMPARE(projection->value("scene3D").toMap().value("texture").toString(), QStringLiteral("surface"));
    QVERIFY(registry.applyTheme(QStringLiteral("bottom"), QStringLiteral("energy-frame-cyan"),
                                QStringLiteral("complete")));
    QVERIFY(!registry.themeRuntimeProjection(*registry.panelDefinition(QStringLiteral("bottom")))
                 ->contains(QStringLiteral("genericScene3D")));
}

void PanelRegistryTest::completeThemeAdoptsItsOwnRendererTier()
{
    PanelRegistry registry(taskThemeDefinitions());
    const QString panelId = registry.addFreePanel();
    QVERIFY(!panelId.isEmpty());

    // The panel wears a baked platform, so its record names that tier.
    QVERIFY(registry.applyTheme(
        panelId, QStringLiteral("ring-platform-blue"), QStringLiteral("complete")));
    QCOMPARE(registry.panelValue(panelId, QStringLiteral("rendererTier")).toString(),
             QStringLiteral("baked2.5d"));

    // A theme whose style names no tier replaces the previous theme's tier
    // with its own; otherwise the panel keeps asking for a renderer the new
    // theme never declared and the theme cannot be loaded at all.
    const QVariantMap ring = registry.themeCandidate(
        panelId, QStringLiteral("holographic-ring"), QStringLiteral("complete"));
    QVERIFY2(ring.value(QStringLiteral("success")).toBool(),
             qPrintable(ring.value(QStringLiteral("errorCode")).toString()));
    QCOMPARE(ring.value(QStringLiteral("values")).toMap()
                 .value(QStringLiteral("rendererTier")).toString(),
             QStringLiteral("procedural2d"));
    const QVariantMap renderer = ring.value(QStringLiteral("capabilityResolution"))
        .toMap().value(QStringLiteral("renderer")).toMap();
    QCOMPARE(renderer.value(QStringLiteral("requestedTier")).toString(),
             QStringLiteral("procedural2d"));
    QCOMPARE(renderer.value(QStringLiteral("effectiveTier")).toString(),
             QStringLiteral("procedural2d"));
    QVERIFY(!renderer.value(QStringLiteral("fallbackApplied")).toBool());
    QVERIFY(registry.applyTheme(
        panelId, QStringLiteral("holographic-ring"), QStringLiteral("complete")));
    QCOMPARE(registry.panelValue(panelId, QStringLiteral("rendererTier")).toString(),
             QStringLiteral("procedural2d"));
    QCOMPARE(registry.panelValue(panelId, QStringLiteral("completeThemeId")).toString(),
             QStringLiteral("holographic-ring"));

    // A packaged theme keeps the tier its own style declares.
    const QVariantMap energy = registry.themeCandidate(
        panelId, QStringLiteral("energy-frame-cyan"), QStringLiteral("complete"));
    QVERIFY2(energy.value(QStringLiteral("success")).toBool(),
             qPrintable(energy.value(QStringLiteral("errorCode")).toString()));
    QCOMPARE(energy.value(QStringLiteral("values")).toMap()
                 .value(QStringLiteral("rendererTier")).toString(),
             QStringLiteral("skinned2d"));
    QCOMPARE(energy.value(QStringLiteral("capabilityResolution")).toMap()
                 .value(QStringLiteral("renderer")).toMap()
                 .value(QStringLiteral("effectiveTier")).toString(),
             QStringLiteral("skinned2d"));

    // The panel-only layer adopts the tier too; the icon layer never does.
    QCOMPARE(registry.themeCandidate(
                 QStringLiteral("bottom"), QStringLiteral("obsidian-glass"),
                 QStringLiteral("panel"))
                 .value(QStringLiteral("values")).toMap()
                 .value(QStringLiteral("rendererTier")).toString(),
             QStringLiteral("procedural2d"));
    QVERIFY(!registry.themeCandidate(
                 panelId, QStringLiteral("holographic-ring"), QStringLiteral("icon"))
                 .value(QStringLiteral("values")).toMap()
                 .contains(QStringLiteral("rendererTier")));

    // A genuine incompatibility is still refused, with its reason.
    const QVariantMap native = registry.themeCandidate(
        QStringLiteral("bottom"), QStringLiteral("ring-platform-blue"),
        QStringLiteral("complete"));
    QVERIFY(!native.value(QStringLiteral("success")).toBool());
    QCOMPARE(native.value(QStringLiteral("status")).toString(),
             QStringLiteral("capability-unavailable"));
    QCOMPARE(native.value(QStringLiteral("errorCode")).toString(),
             QStringLiteral("host-layout-unsupported"));
}

void PanelRegistryTest::rejectsIncompatibleThemeWithoutRecordMutation()
{
    const QVariantList definitions = taskThemeDefinitions();
    QCOMPARE(definitions.size(), 16);
    PanelRegistry registry(definitions);
    const QVariantMap before = registry.panelSnapshot(QStringLiteral("bottom"));
    const int registryRevisionBefore = registry.revision();
    const auto definitionBefore = registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(definitionBefore.has_value());

    QVERIFY(!registry.applyTheme(
        QStringLiteral("bottom"),
        QStringLiteral("holographic-ring"),
        QStringLiteral("complete")));

    QCOMPARE(registry.panelSnapshot(QStringLiteral("bottom")), before);
    QCOMPARE(registry.revision(), registryRevisionBefore);
    QCOMPARE(registry.panelDefinition(QStringLiteral("bottom")), definitionBefore);

    const QString freePanelId = registry.addFreePanel();
    QVERIFY(!freePanelId.isEmpty());
    QVERIFY(registry.applyTheme(
        freePanelId,
        QStringLiteral("holographic-ring"),
        QStringLiteral("complete")));
    QCOMPARE(registry.panelValue(freePanelId, QStringLiteral("layout")).toString(),
             QStringLiteral("ring"));
}

void PanelRegistryTest::mapsVersionOneArtworkToProceduralFallback()
{
    PanelRegistry registry(taskThemeDefinitions());
    ArchDock::PanelDefinition definition = ArchDock::PanelDefinition::defaults(
        QStringLiteral("legacy-artwork"),
        QStringLiteral("Legacy Artwork"),
        QStringLiteral("bottom"),
        false);
    definition.surface.themeSource = QStringLiteral("file:///tmp/example.blend");
    definition.surface.themeSourceFormat = QStringLiteral("blend");
    definition.surface.themePackageFormat = QStringLiteral("org.archdock.theme");
    definition.surface.themePackageVersion = 1;
    definition.surface.themePackageId = QStringLiteral("legacy-scene");

    const auto profile = registry.themeCapabilityProfile(definition);
    QVERIFY(profile.has_value());
    QCOMPARE(profile->preferredRendererTier,
             std::optional<ArchDock::RendererTier>(
                 ArchDock::RendererTier::Procedural2D));
    QVERIFY(profile->fallbackRendererTiers.isEmpty());
    QVERIFY(!profile->rendererTiers.contains(ArchDock::RendererTier::Skinned2D));
    QVERIFY(profile->rendererTiers.contains(ArchDock::RendererTier::Procedural2D));
    QVERIFY(!profile->rendererTiers.contains(ArchDock::RendererTier::Baked2_5D));
    QVERIFY(!profile->rendererTiers.contains(ArchDock::RendererTier::True3D));

    const ArchDock::CapabilityResolution resolution =
        registry.resolvePanelCapabilities(definition);
    QVERIFY(resolution.available);
    QVERIFY(!resolution.renderer.fallbackApplied);
    QCOMPARE(resolution.renderer.effectiveTier,
             std::optional<ArchDock::RendererTier>(
                 ArchDock::RendererTier::Procedural2D));
    QCOMPARE(resolution.renderer.evaluatedTiers.constFirst().reason,
             ArchDock::CapabilityReasonCode::None);
}

void PanelRegistryTest::importsVersionedThemePackage()
{
    QTemporaryDir packageDirectory;
    QVERIFY(packageDirectory.isValid());

    const QString artworkPath = packageDirectory.filePath(QStringLiteral("surface.png"));
    QImage artwork(24, 16, QImage::Format_ARGB32_Premultiplied);
    artwork.fill(Qt::green);
    QVERIFY(artwork.save(artworkPath));

    const QString manifestPath = packageDirectory.filePath(QStringLiteral("archdock-theme.json"));
    QFile manifestFile(manifestPath);
    QVERIFY(manifestFile.open(QIODevice::WriteOnly));
    manifestFile.write(QJsonDocument(QJsonObject{
        {QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
        {QStringLiteral("version"), 1},
        {QStringLiteral("id"), QStringLiteral("test-surface")},
        {QStringLiteral("name"), QStringLiteral("Test surface")},
           {QStringLiteral("surface"), QJsonObject{
               {QStringLiteral("asset"), QStringLiteral("surface.png")},
               {QStringLiteral("fit"), QStringLiteral("contain")}}}}).toJson(QJsonDocument::Compact));
    manifestFile.close();

    PanelRegistry registry;
    QVERIFY(registry.importTheme(QStringLiteral("bottom"), QUrl::fromLocalFile(manifestPath)));

    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePackageFormat")).toString(),
             QStringLiteral("org.archdock.theme"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePackageVersion")).toInt(), 1);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePackageId")).toString(),
             QStringLiteral("test-surface"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePackageName")).toString(),
             QStringLiteral("Test surface"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeFit")).toString(),
             QStringLiteral("contain"));

    const QUrl copiedSource(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSource")).toString());
    const QUrl managedManifest(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePackageManifest")).toString());
    QVERIFY(QFileInfo::exists(copiedSource.toLocalFile()));
    QVERIFY(QFileInfo::exists(managedManifest.toLocalFile()));
    QVERIFY(copiedSource.toLocalFile() != artworkPath);

    QTRY_COMPARE_WITH_TIMEOUT(
        registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeRenderOutcome")).toString(),
        QStringLiteral("ready"),
        10000);
    const QUrl renderedAsset(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeAsset")).toString());
    QVERIFY(QFileInfo::exists(renderedAsset.toLocalFile()));

    const QString activeSource = registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSource")).toString();
    const QString activeAsset = registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeAsset")).toString();
    const QString activePackageId = registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePackageId")).toString();
    const auto writeManifest = [&packageDirectory](const QString &fileName, const QJsonObject &contents)
    {
        QFile file(packageDirectory.filePath(fileName));
        if (!file.open(QIODevice::WriteOnly))
        {
            return QString{};
        }
        file.write(QJsonDocument(contents).toJson(QJsonDocument::Compact));
        return file.fileName();
    };

    const QString unsupportedPath = writeManifest(
        QStringLiteral("future-theme.json"),
        {{QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
         {QStringLiteral("version"), 2},
         {QStringLiteral("surface"), QJsonObject{{QStringLiteral("asset"), QStringLiteral("surface.png")}}}});
    QVERIFY(!unsupportedPath.isEmpty());
    QVERIFY(!registry.importTheme(QStringLiteral("bottom"), QUrl::fromLocalFile(unsupportedPath)));
    QVERIFY(registry.panelValue(
        QStringLiteral("bottom"), QStringLiteral("themeStatus"))
                .toString()
                .contains(QStringLiteral("unknown-field")));

    const QString traversalPath = writeManifest(
        QStringLiteral("traversal-theme.json"),
        {{QStringLiteral("format"), QStringLiteral("org.archdock.theme")},
         {QStringLiteral("version"), 1},
         {QStringLiteral("surface"), QJsonObject{{QStringLiteral("asset"), QStringLiteral("../surface.png")}}}});
    QVERIFY(!traversalPath.isEmpty());
    QVERIFY(!registry.importTheme(QStringLiteral("bottom"), QUrl::fromLocalFile(traversalPath)));
    QVERIFY(registry.panelValue(
        QStringLiteral("bottom"), QStringLiteral("themeStatus"))
                .toString()
                .contains(QStringLiteral("unsafe-path")));

    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSource")).toString(), activeSource);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeAsset")).toString(), activeAsset);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePackageId")).toString(), activePackageId);
}

// A home folder copied to another computer, or restored under another user
// name: the artwork Arch Dock copied for its panels came with it, and is found
// in the data folder of now, by the panels, the profiles and the removed panels.
void PanelRegistryTest::artworkIsFoundInAMovedHomeFolder()
{
    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString below = QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)).relativeFilePath(data);
    const QString before = QStringLiteral("/home/of another name/.local/share/") + below;
    QTemporaryDir source;
    QImage image(40, 30, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::darkCyan);
    const QString drawing = source.filePath(QStringLiteral("own picture.png"));
    QVERIFY(image.save(drawing));
    QVariantMap worn;
    QString picture;
    const auto artwork = [](const PanelRegistry &registry)
    {
        QVariantMap values;
        for (const char *key : {"themePackageManifest", "themeSource", "themeAsset", "themePreview", "themePackageId",
                                "themePackageVersion", "panelPicture"})
            values.insert(QLatin1String(key), registry.panelValue(QStringLiteral("bottom"), QLatin1String(key)));
        return values;
    };
    {
        PanelRegistry registry;
        QVERIFY(registry.importTheme(QStringLiteral("bottom"),
                                     QUrl::fromLocalFile(QFINDTESTDATA("fixtures/theme-v2/valid-skinned2d-states.json"))));
        const QVariantMap imported = registry.importPicture(QUrl::fromLocalFile(drawing));
        QVERIFY(imported.value(QStringLiteral("success")).toBool());
        picture = imported.value(QStringLiteral("url")).toString();
        QVERIFY(registry.updatePanelChecked(QStringLiteral("bottom"), {{QStringLiteral("panelPicture"), picture}}));
        QTRY_VERIFY_WITH_TIMEOUT(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeRenderOutcome")).toString()
                                     != QStringLiteral("pending"), 10000);
        worn = artwork(registry);
        QVERIFY(worn.value(QStringLiteral("themePackageManifest")).toString().contains(data));
        QCOMPARE(worn.value(QStringLiteral("panelPicture")).toString(), picture);
    }
    const auto elsewhere = [&](QByteArray text)
    {
        return text.replace(data.toUtf8(), before.toUtf8());
    };
    QSettings settings;
    settings.sync();
    const QByteArray saved = elsewhere(settings.value(QStringLiteral("dock/panels")).toByteArray());
    QVERIFY(saved.contains(before.toUtf8()) && !saved.contains(data.toUtf8()));
    settings.setValue(QStringLiteral("dock/panels"), saved);
    settings.sync();
    {
        const PanelRegistry registry;
        QCOMPARE(artwork(registry), worn);
    }
    settings.sync();
    QVERIFY(!settings.value(QStringLiteral("dock/panels")).toByteArray().contains(before.toUtf8()));

    // What is gone there too is left as it is recorded, and so is what lies
    // where the record says.
    QVariantMap record{{QStringLiteral("gone"), before + QStringLiteral("/pictures/none.png")},
                       {QStringLiteral("there"), QUrl::fromLocalFile(drawing).toString()},
                       {QStringLiteral("inside"), QVariantList{QVariantMap{
                           {QStringLiteral("panelPicture"), QString(picture).replace(data, before)}}}}};
    QVariantMap put = record;
    QVERIFY(ArchDock::followMovedData(put));
    QCOMPARE(put.value(QStringLiteral("gone")), record.value(QStringLiteral("gone")));
    QCOMPARE(put.value(QStringLiteral("there")), record.value(QStringLiteral("there")));
    QCOMPARE(put.value(QStringLiteral("inside")).toList().first().toMap().value(QStringLiteral("panelPicture")).toString(), picture);
    QVERIFY(!ArchDock::followMovedData(put));

    // A profile and a removed panel.
    const ArchDock::ProfileStore profiles(source.filePath(QStringLiteral("profiles")));
    auto panel = PanelRegistry().panelDefinition(QStringLiteral("bottom"));
    QVERIFY(panel);
    const auto profile = profiles.create(QStringLiteral("Moved"), {*panel});
    QVERIFY(profile);
    ArchDock::RemovedPanelStore removed(source.filePath(QStringLiteral("removed-panels.json")));
    QVERIFY(!removed.keep({{QStringLiteral("id"), QStringLiteral("bottom")}, {QStringLiteral("panelPicture"), picture}},
                          QStringLiteral("its owner removed it")).isEmpty());
    for (const QString &name : {QStringLiteral("profiles/") + profile->id + QStringLiteral(".json"),
                                QStringLiteral("removed-panels.json")})
    {
        QFile file(source.filePath(name));
        QVERIFY(file.open(QIODevice::ReadWrite));
        const QByteArray text = elsewhere(file.readAll());
        QVERIFY(text.contains(before.toUtf8()));
        QVERIFY(file.resize(0) && file.seek(0));
        QCOMPARE(file.write(text), text.size());
    }
    const auto loaded = profiles.load(profile->id);
    QVERIFY(loaded);
    QCOMPARE(loaded->panels, profile->panels);
    QCOMPARE(removed.entries().first().record.value(QStringLiteral("panelPicture")).toString(), picture);
}

void PanelRegistryTest::artworkImportPersistenceFailure_data()
{
    QTest::addColumn<bool>("reused");
    QTest::newRow("new-package") << false;
    QTest::newRow("existing-shared-package") << true;
}

void PanelRegistryTest::artworkImportPersistenceFailure()
{
    QFETCH(bool, reused);
    const QString previousManifest = QFINDTESTDATA("fixtures/theme-v2/valid-procedural.json");
    const QString newManifest = QFINDTESTDATA("fixtures/theme-v2/valid-skinned2d-states.json");
    PanelRegistry registry;
    QVERIFY(registry.importTheme("bottom", QUrl::fromLocalFile(previousManifest)));
    registry.setPanelValue("bottom", "themeStatus", "Previously adopted artwork");
    const auto previous = registry.panelSnapshot("bottom");
    const QString managed = QFileInfo(QUrl(previous.value("themePackageManifest").toString()).toLocalFile()).absolutePath();
    const QString packages = QFileInfo(managed).absolutePath();
    const auto entries = QDir(packages).entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
    const QString path = QSettings().fileName();
    QFile settings(path); QVERIFY(settings.open(QIODevice::ReadOnly));
    const auto bytes = settings.readAll(); settings.close();
    const auto permissions = QFile::permissions(path);
    const auto restore = qScopeGuard([&] { QFile::setPermissions(path, permissions); });
    QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner));
    QVERIFY(!registry.importTheme("bottom", QUrl::fromLocalFile(reused ? previousManifest : newManifest)));
    for (const QString &key : {QString("themePackageManifest"), QString("themePackageId"),
        QString("themeSource"), QString("themeAsset"), QString("settingsRevision")})
        QCOMPARE(registry.panelValue("bottom", key), previous.value(key));
    QVERIFY(registry.panelValue("bottom", "themeStatus").toString().contains("sav", Qt::CaseInsensitive));
    QCOMPARE(QDir(packages).entryList(QDir::AllEntries | QDir::NoDotAndDotDot), entries);
    QVERIFY(settings.open(QIODevice::ReadOnly)); QCOMPARE(settings.readAll(), bytes); settings.close();
    QVERIFY(QFileInfo(QUrl(previous.value("themePackageManifest").toString()).toLocalFile()).isFile());
    QVERIFY(QFile::setPermissions(path, permissions));
    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelValue("bottom", "themePackageManifest"), previous.value("themePackageManifest"));
    QVERIFY(reloaded.importTheme("bottom", QUrl::fromLocalFile(newManifest)));
    QVERIFY(QFileInfo(QUrl(reloaded.panelValue("bottom", "themeSource").toString()).toLocalFile()).isFile());
}

void PanelRegistryTest::damagedArtworkKeepsTheTheme_data()
{
    QTest::addColumn<bool>("builtIn");
    QTest::newRow("a built-in theme") << true;
    QTest::newRow("an imported theme") << false;
}

// A picture that names its size but breaks off after it: nothing of it can
// be drawn, so the panel keeps the look it has.
void PanelRegistryTest::damagedArtworkKeepsTheTheme()
{
    QFETCH(bool, builtIn);
    QTemporaryDir source;
    QVERIFY(source.isValid());
    QImage picture(256, 256, QImage::Format_RGB32);
    for (int y = 0; y < 256; ++y)
        for (int x = 0; x < 256; ++x) picture.setPixel(x, y, qRgb(x * y % 251, x * 7 % 255, y * 13 % 253));
    const QString path = source.filePath(QStringLiteral("broken.png"));
    QVERIFY(picture.save(path));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadWrite));
    QVERIFY(file.resize(file.size() / 3));
    file.close();
    QVERIFY(QImage(path).isNull());

    PanelRegistry registry;
    if (builtIn)
        registry.setPanelValue("bottom", "panelThemeId", "sci-fi-chassis-blue");
    else
        QVERIFY(registry.importTheme("bottom", QUrl::fromLocalFile(QFINDTESTDATA("fixtures/theme-v2/valid-skinned2d-states.json"))));
    QTRY_VERIFY(registry.panelValue("bottom", "themeRenderOutcome").toString() != QStringLiteral("rendering"));
    auto previous = registry.panelSnapshot("bottom");
    const QDir packages(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/themes/bottom/packages");
    const auto entries = packages.entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);

    QVERIFY(!registry.importTheme("bottom", QUrl::fromLocalFile(path)));
    auto now = registry.panelSnapshot("bottom");
    QVERIFY2(now.value("themeStatus").toString().contains("kept"), qPrintable(now.value("themeStatus").toString()));
    for (const QString &key : {QString("themeStatus"), QString("settingsRevision")})
    {
        previous.remove(key);
        now.remove(key);
    }
    QCOMPARE(now, previous);
    QCOMPARE(packages.entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot), entries);
}

void PanelRegistryTest::artworkClearPersistenceFailure()
{
    PanelRegistry registry;
    QVERIFY(registry.importTheme("bottom", QUrl::fromLocalFile(QFINDTESTDATA("fixtures/theme-v2/valid-procedural.json"))));
    const auto previous = registry.panelSnapshot("bottom");
    const QString path = QSettings().fileName();
    QFile settings(path); QVERIFY(settings.open(QIODevice::ReadOnly)); const auto bytes = settings.readAll(); settings.close();
    const auto permissions = QFile::permissions(path);
    const auto restore = qScopeGuard([&] { QFile::setPermissions(path, permissions); });
    QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner));
    bool cleared = true;
    QVERIFY(QMetaObject::invokeMethod(&registry, "clearTheme", Q_RETURN_ARG(bool, cleared), Q_ARG(QString, QString("bottom"))));
    QVERIFY(!cleared);
    QCOMPARE(registry.panelValue("bottom", "themePackageManifest"), previous.value("themePackageManifest"));
    QCOMPARE(registry.panelValue("bottom", "settingsRevision"), previous.value("settingsRevision"));
    QVERIFY(registry.panelValue("bottom", "themeStatus").toString().contains("sav", Qt::CaseInsensitive));
    QVERIFY(settings.open(QIODevice::ReadOnly)); QCOMPARE(settings.readAll(), bytes); settings.close();
    QVERIFY(QFile::setPermissions(path, permissions));
    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelValue("bottom", "themePackageManifest"), previous.value("themePackageManifest"));
    QVERIFY(QMetaObject::invokeMethod(&reloaded, "clearTheme", Q_RETURN_ARG(bool, cleared), Q_ARG(QString, QString("bottom"))));
    QVERIFY(cleared);
    QVERIFY(reloaded.panelValue("bottom", "themePackageManifest").toString().isEmpty());
    QVERIFY(PanelRegistry().panelValue("bottom", "themePackageManifest").toString().isEmpty());
}

// The theme package cache keeps its speed: an unchanged package
// is read and verified once, however often the settings path asks for it.
void PanelRegistryTest::themePackageCacheReusesAnUnchangedPackage()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString manifest = writeHashedThemePackage(root.path());
    QVERIFY(!manifest.isEmpty());
    PanelRegistry registry(taskThemeDefinitions());
    const ArchDock::PanelDefinition definition = packageDefinition(registry, manifest);
    letThemePackageSettle();

    QString error;
    const quint64 before = ArchDock::ThemePackage::loadCount();
    for (int index = 0; index < 5; ++index)
    {
        QVERIFY2(registry.themeRuntimeProjection(definition, &error).has_value(), qPrintable(error));
    }
    QCOMPARE(ArchDock::ThemePackage::loadCount() - before, quint64(1));
}

// A package read moments after it was written may have been read while it
// was still being written: it is read again until its files have settled,
// and kept from then on.
void PanelRegistryTest::themePackageCacheWaitsForAPackageToSettle()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString manifest = writeHashedThemePackage(root.path());
    QVERIFY(!manifest.isEmpty());
    PanelRegistry registry(taskThemeDefinitions());
    const ArchDock::PanelDefinition definition = packageDefinition(registry, manifest);

    QString error;
    quint64 before = ArchDock::ThemePackage::loadCount();
    QVERIFY2(registry.themeRuntimeProjection(definition, &error).has_value(), qPrintable(error));
    QVERIFY(ArchDock::ThemePackage::loadCount() > before);
    before = ArchDock::ThemePackage::loadCount();
    QVERIFY2(registry.themeRuntimeProjection(definition, &error).has_value(), qPrintable(error));
    QVERIFY(ArchDock::ThemePackage::loadCount() > before);

    letThemePackageSettle();
    QVERIFY2(registry.themeRuntimeProjection(definition, &error).has_value(), qPrintable(error));
    before = ArchDock::ThemePackage::loadCount();
    QVERIFY2(registry.themeRuntimeProjection(definition, &error).has_value(), qPrintable(error));
    QCOMPARE(ArchDock::ThemePackage::loadCount(), before);
}

// Only a referenced asset changes - the same file, size and modification
// time, other bytes - while the manifest stays byte for byte the same. The
// cached verification must not be reused: the package is read again and its
// own digest refuses the asset; put back, the asset is accepted again.
void PanelRegistryTest::themePackageCacheRevalidatesAChangedAsset()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString manifest = writeHashedThemePackage(root.path());
    QVERIFY(!manifest.isEmpty());
    PanelRegistry registry(taskThemeDefinitions());
    const ArchDock::PanelDefinition definition = packageDefinition(registry, manifest);
    letThemePackageSettle();
    QString error;
    QVERIFY2(registry.themeRuntimeProjection(definition, &error).has_value(), qPrintable(error));

    const QString surface = QDir(root.path()).filePath(QStringLiteral("assets/surface.svg"));
    QFile surfaceFile(surface);
    QVERIFY(surfaceFile.open(QIODevice::ReadOnly));
    const QByteArray bytes = surfaceFile.readAll();
    surfaceFile.close();
    QFile manifestFile(manifest);
    QVERIFY(manifestFile.open(QIODevice::ReadOnly));
    const QByteArray manifestBytes = manifestFile.readAll();
    manifestFile.close();
    const timespec manifestModified = modifiedAt(manifest);
    const QByteArray altered = alteredSurface(bytes);
    QVERIFY(altered != bytes);
    QVERIFY(rewriteInPlace(surface, altered));
    QVERIFY(manifestFile.open(QIODevice::ReadOnly));
    QCOMPARE(manifestFile.readAll(), manifestBytes);
    manifestFile.close();
    QCOMPARE(modifiedAt(manifest).tv_sec, manifestModified.tv_sec);
    QCOMPARE(modifiedAt(manifest).tv_nsec, manifestModified.tv_nsec);

    quint64 before = ArchDock::ThemePackage::loadCount();
    QVERIFY(!registry.themeRuntimeProjection(definition, &error).has_value());
    QCOMPARE(error, QStringLiteral("asset-hash-mismatch"));
    QVERIFY(ArchDock::ThemePackage::loadCount() > before);

    QVERIFY(rewriteInPlace(surface, bytes));
    before = ArchDock::ThemePackage::loadCount();
    QVERIFY2(registry.themeRuntimeProjection(definition, &error).has_value(), qPrintable(error));
    QVERIFY(ArchDock::ThemePackage::loadCount() > before);
}

// The same for an imported theme: Arch Dock reads the managed,
// content-addressed copy, and a changed file inside that copy is noticed.
void PanelRegistryTest::themePackageCacheRevalidatesAChangedManagedAsset()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString manifest = writeHashedThemePackage(root.path());
    QVERIFY(!manifest.isEmpty());
    PanelRegistry registry(taskThemeDefinitions());
    QVERIFY(registry.importTheme(QStringLiteral("bottom"), QUrl::fromLocalFile(manifest)));
    const auto definition = registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(definition.has_value());
    const QString managed = QUrl(definition->surface.themePackageManifest).toLocalFile();
    QVERIFY(QFileInfo(managed).isFile());
    QVERIFY(QFileInfo(managed).canonicalPath() != QFileInfo(manifest).canonicalPath());
    letThemePackageSettle();

    QString error;
    const auto projection = registry.themeRuntimeProjection(*definition, &error);
    QVERIFY2(projection.has_value(), qPrintable(error));
    const QString surface = projection->value(QStringLiteral("assetPaths")).toMap()
        .value(QStringLiteral("surface")).toString();
    QVERIFY(surface.startsWith(QFileInfo(managed).canonicalPath() + QLatin1Char('/')));
    QFile surfaceFile(surface);
    QVERIFY(surfaceFile.open(QIODevice::ReadOnly));
    const QByteArray bytes = surfaceFile.readAll();
    surfaceFile.close();

    QVERIFY(rewriteInPlace(surface, alteredSurface(bytes)));
    QVERIFY(!registry.themeRuntimeProjection(*definition, &error).has_value());
    QCOMPARE(error, QStringLiteral("asset-hash-mismatch"));
    QVERIFY(rewriteInPlace(surface, bytes));
    QVERIFY2(registry.themeRuntimeProjection(*definition, &error).has_value(), qPrintable(error));
}

// A cached package whose asset disappears, or is replaced by another file, is
// read again: a missing asset is refused, and a replacement - even one with
// the old size and modification time - is judged by the package's digest.
void PanelRegistryTest::themePackageCacheForgetsAMissingOrReplacedAsset()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString manifest = writeHashedThemePackage(root.path());
    QVERIFY(!manifest.isEmpty());
    PanelRegistry registry(taskThemeDefinitions());
    const ArchDock::PanelDefinition definition = packageDefinition(registry, manifest);
    letThemePackageSettle();
    QString error;
    QVERIFY2(registry.themeRuntimeProjection(definition, &error).has_value(), qPrintable(error));

    const QString surface = QDir(root.path()).filePath(QStringLiteral("assets/surface.svg"));
    QFile surfaceFile(surface);
    QVERIFY(surfaceFile.open(QIODevice::ReadOnly));
    const QByteArray bytes = surfaceFile.readAll();
    surfaceFile.close();
    const timespec modified = modifiedAt(surface);

    QVERIFY(QFile::remove(surface));
    QVERIFY(!registry.themeRuntimeProjection(definition, &error).has_value());
    QCOMPARE(error, QStringLiteral("missing-asset"));

    quint64 before = ArchDock::ThemePackage::loadCount();
    QVERIFY(replaceFile(surface, bytes, modified));
    QVERIFY2(registry.themeRuntimeProjection(definition, &error).has_value(), qPrintable(error));
    QVERIFY(ArchDock::ThemePackage::loadCount() > before);

    letThemePackageSettle();
    QVERIFY2(registry.themeRuntimeProjection(definition, &error).has_value(), qPrintable(error));
    QVERIFY(replaceFile(surface, alteredSurface(bytes), modified));
    QVERIFY(!registry.themeRuntimeProjection(definition, &error).has_value());
    QCOMPARE(error, QStringLiteral("asset-hash-mismatch"));
}

// Cached state never bypasses the package's own safety rules: an asset that
// becomes a link out of the package is refused as unsafe even though the
// bytes it reaches are the original ones, and an asset that becomes a
// directory is refused as not a regular file.
void PanelRegistryTest::themePackageCacheKeepsThePackageSafetyRules()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString manifest = writeHashedThemePackage(root.path());
    QVERIFY(!manifest.isEmpty());
    PanelRegistry registry(taskThemeDefinitions());
    const ArchDock::PanelDefinition definition = packageDefinition(registry, manifest);
    letThemePackageSettle();
    QString error;
    QVERIFY2(registry.themeRuntimeProjection(definition, &error).has_value(), qPrintable(error));

    const QString surface = QDir(root.path()).filePath(QStringLiteral("assets/surface.svg"));
    QFile surfaceFile(surface);
    QVERIFY(surfaceFile.open(QIODevice::ReadOnly));
    const QByteArray bytes = surfaceFile.readAll();
    surfaceFile.close();
    QTemporaryDir outside;
    QVERIFY(outside.isValid());
    const QString escaped = QDir(outside.path()).filePath(QStringLiteral("surface.svg"));
    QFile escapedFile(escaped);
    QVERIFY(escapedFile.open(QIODevice::WriteOnly));
    QCOMPARE(escapedFile.write(bytes), bytes.size());
    escapedFile.close();

    QVERIFY(QFile::remove(surface));
    QVERIFY(QFile::link(escaped, surface));
    QVERIFY(!registry.themeRuntimeProjection(definition, &error).has_value());
    QCOMPARE(error, QStringLiteral("unsafe-path"));

    QVERIFY(QFile::remove(surface));
    QVERIFY(replaceFile(surface, bytes, modifiedAt(escaped)));
    letThemePackageSettle();
    QVERIFY2(registry.themeRuntimeProjection(definition, &error).has_value(), qPrintable(error));
    QVERIFY(QFile::remove(surface));
    QVERIFY(QDir().mkpath(surface));
    QVERIFY(!registry.themeRuntimeProjection(definition, &error).has_value());
    QCOMPARE(error, QStringLiteral("asset-not-regular"));
}

void PanelRegistryTest::importsVersionTwoThemePackageWithSafeFallback()
{
    const QString manifestPath = QFINDTESTDATA(
        QStringLiteral("fixtures/theme-v2/valid-procedural.json"));
    QVERIFY(!manifestPath.isEmpty());
    QFile originalFile(manifestPath);
    QVERIFY(originalFile.open(QIODevice::ReadOnly));
    const QByteArray originalBytes = originalFile.readAll();

    PanelRegistry registry;
    QVERIFY(registry.importTheme(
        QStringLiteral("bottom"), QUrl::fromLocalFile(manifestPath)));

    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("themePackageVersion")).toInt(),
             2);
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("themePackageId")).toString(),
             QStringLiteral("fixture-procedural"));
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("themePackageName")).toString(),
             QStringLiteral("Fixture Procedural"));
    QVERIFY(registry.panelValue(
        QStringLiteral("bottom"), QStringLiteral("themeSource")).toString().isEmpty());
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("themeRenderOutcome")).toString(),
             QStringLiteral("fallback"));
    const QUrl managedManifest(registry.panelValue(
        QStringLiteral("bottom"), QStringLiteral("themePackageManifest")).toString());
    QVERIFY(managedManifest.isLocalFile());
    QVERIFY(QFileInfo(managedManifest.toLocalFile()).isFile());
    QVERIFY(managedManifest.toLocalFile() != manifestPath);

    QFile originalAfter(manifestPath);
    QVERIFY(originalAfter.open(QIODevice::ReadOnly));
    QCOMPARE(originalAfter.readAll(), originalBytes);

    PanelRegistry reloaded;
    QCOMPARE(reloaded.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("themePackageVersion")).toInt(),
             2);
    QCOMPARE(reloaded.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("themePackageId")).toString(),
             QStringLiteral("fixture-procedural"));

    QFile corruptManagedManifest(managedManifest.toLocalFile());
    QVERIFY(corruptManagedManifest.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(corruptManagedManifest.write(QByteArrayLiteral("not-json")), qint64{8});
    corruptManagedManifest.close();
    PanelRegistry fallbackReload;
    QCOMPARE(fallbackReload.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("themePackageVersion")).toInt(),
             0);
    QVERIFY(fallbackReload.panelValue(
        QStringLiteral("bottom"), QStringLiteral("themeSource")).toString().isEmpty());
    QCOMPARE(fallbackReload.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("themeRenderOutcome")).toString(),
             QStringLiteral("fallback"));
    QVERIFY(fallbackReload.panelValue(
        QStringLiteral("bottom"), QStringLiteral("themeStatus"))
                .toString()
                .contains(QStringLiteral("invalid-json")));
}

void PanelRegistryTest::usesManagedVersionTwoCapabilitiesAndRendererFallback()
{
    const QString manifestPath = QFINDTESTDATA(
        QStringLiteral("fixtures/theme-v2/valid-skinned2d-states.json"));
    QVERIFY(!manifestPath.isEmpty());

    PanelRegistry registry;
    QVERIFY(registry.importTheme(
        QStringLiteral("bottom"), QUrl::fromLocalFile(manifestPath)));
    const auto definition = registry.panelDefinition(QStringLiteral("bottom"));
    QVERIFY(definition.has_value());
    QString errorCode;
    const auto runtimeProjection = registry.themeRuntimeProjection(
        *definition, &errorCode);
    QVERIFY2(runtimeProjection.has_value(), qPrintable(errorCode));
    QCOMPARE(runtimeProjection->value(QStringLiteral("format")).toString(),
             QStringLiteral("org.archdock.theme"));
    QCOMPARE(runtimeProjection->value(QStringLiteral("version")).toInt(), 2);
    QCOMPARE(runtimeProjection->value(QStringLiteral("id")).toString(),
             QStringLiteral("fixture-split-skin"));
    QVERIFY(runtimeProjection->value(QStringLiteral("valid")).toBool());
    QCOMPARE(runtimeProjection->value(QStringLiteral("manifestPath")).toString(),
             QUrl(definition->surface.themePackageManifest).toLocalFile());
    const QVariantMap assetPaths = runtimeProjection->value(
        QStringLiteral("assetPaths")).toMap();
    QVERIFY(QFileInfo(assetPaths.value(QStringLiteral("surface")).toString())
                .isAbsolute());
    QVERIFY(QFileInfo(assetPaths.value(QStringLiteral("surface")).toString())
                .isFile());
    QVERIFY(QFileInfo(assetPaths.value(QStringLiteral("input-mask")).toString())
                .isFile());

    ArchDock::PanelDefinition mismatchedDefinition = *definition;
    mismatchedDefinition.surface.themePackageId =
        QStringLiteral("forged-package-id");
    QVERIFY(!registry.themeRuntimeProjection(
        mismatchedDefinition, &errorCode).has_value());
    QCOMPARE(errorCode, QStringLiteral("theme-package-identity-mismatch"));
    errorCode.clear();

    const auto profile = registry.themeCapabilityProfile(
        *definition, &errorCode);
    QVERIFY2(profile.has_value(), qPrintable(errorCode));
    QCOMPARE(profile->id, QStringLiteral("fixture-split-skin"));
    const QVector<ArchDock::PanelHostKind> expectedHosts{
        ArchDock::PanelHostKind::NativeEdge,
        ArchDock::PanelHostKind::FreeDesktop,
    };
    QCOMPARE(profile->hostKinds, expectedHosts);
    QCOMPARE(profile->preferredRendererTier,
             std::optional<ArchDock::RendererTier>(
                 ArchDock::RendererTier::Skinned2D));
    QCOMPARE(profile->fallbackRendererTiers,
             QVector<ArchDock::RendererTier>{
                 ArchDock::RendererTier::Procedural2D});
    QVERIFY(profile->layouts.contains(ArchDock::PanelLayoutKind::Adaptive));
    QVERIFY(profile->layouts.contains(ArchDock::PanelLayoutKind::Horizontal));
    QVERIFY(profile->layouts.contains(ArchDock::PanelLayoutKind::Vertical));
    QVERIFY(!profile->layouts.contains(ArchDock::PanelLayoutKind::Ring));
    QVERIFY(profile->presentationMechanisms.contains(
        ArchDock::PanelPresentationMechanism::Split));
    QCOMPARE(profile->rotation.support, ArchDock::RotationSupport::Bounded);
    QCOMPARE(profile->rotation.minimumDegrees, -90.0);
    QCOMPARE(profile->rotation.maximumDegrees, 90.0);

    const ArchDock::CapabilityResolution resolution =
        registry.resolvePanelCapabilities(*definition, &errorCode);
    QVERIFY2(resolution.available, qPrintable(errorCode));
    QCOMPARE(resolution.themeId, QStringLiteral("fixture-split-skin"));
    QVERIFY(!resolution.renderer.fallbackApplied);
    QCOMPARE(resolution.renderer.effectiveTier,
             std::optional<ArchDock::RendererTier>(
                 ArchDock::RendererTier::Skinned2D));
    QCOMPARE(resolution.renderer.reason,
             ArchDock::CapabilityReasonCode::None);
}

void PanelRegistryTest::analyzesAdaptive2DThemeArtwork()
{
    QTemporaryDir sourceDirectory;
    QVERIFY(sourceDirectory.isValid());

    const QString sourcePath = sourceDirectory.filePath(QStringLiteral("adaptive.png"));
    QImage source(80, 40, QImage::Format_ARGB32_Premultiplied);
    source.fill(Qt::transparent);
    QPainter painter(&source);
    painter.fillRect(12, 8, 56, 24, Qt::cyan);
    painter.end();
    QVERIFY(source.save(sourcePath));

    PanelRegistry registry;
    QVERIFY(registry.importTheme(QStringLiteral("bottom"), QUrl::fromLocalFile(sourcePath)));

    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSourceKind")).toString(),
             QStringLiteral("raster"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSourceFormat")).toString(),
             QStringLiteral("png"));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSourceWidth")).toInt(), 80);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSourceHeight")).toInt(), 40);
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSourceHasAlpha")).toBool(), true);
    QVERIFY(registry.panelValue(
        QStringLiteral("bottom"), QStringLiteral("themeAnalysisStatus"))
                .toString()
                .contains(QStringLiteral("transparent pixels detected")));
    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSuggestedFit")).toString(),
             QStringLiteral("contain"));

    const QUrl preview(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePreview")).toString());
    QVERIFY(QFileInfo::exists(preview.toLocalFile()));
    const QImage previewImage(preview.toLocalFile());
    QVERIFY(!previewImage.isNull());
    QCOMPARE(previewImage.size(), QSize(80, 40));

    QTRY_COMPARE_WITH_TIMEOUT(
        registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeRenderOutcome")).toString(),
        QStringLiteral("ready"),
        10000);
}

// A file name may hold what a path inside a theme package may not.
void PanelRegistryTest::importsPicturesWhateverTheirNames()
{
    QTemporaryDir sourceDirectory;
    QVERIFY(sourceDirectory.isValid());
    QImage source(80, 40, QImage::Format_ARGB32_Premultiplied);
    source.fill(Qt::cyan);
    PanelRegistry registry;
    for (const QString &name : {QStringLiteral("50% blue.png"), QStringLiteral("Photo 10:22.PNG"),
                                QStringLiteral("screenshot-2026-12-28T10:22:33.png"),
                                QStringLiteral("back\\slash.png"), QStringLiteral("plain name.png"),
                                // As cameras name them, and one that keeps
                                // no letter of its own.
                                QStringLiteral("_DSC1234.PNG"), QStringLiteral("-1.png"),
                                QStringLiteral("\u0444\u043e\u043d_1.png")})
    {
        const QString path = sourceDirectory.filePath(name);
        QVERIFY(source.save(path, "PNG"));
        const auto value = [&registry](const char *key)
        { return registry.panelValue(QStringLiteral("bottom"), QString::fromLatin1(key)).toString(); };
        QVERIFY2(registry.importTheme(QStringLiteral("bottom"), QUrl::fromLocalFile(path)),
                 qPrintable(name + QStringLiteral(": ") + value("themeStatus")));
        const QString managed = QUrl(value("themeSource")).toLocalFile();
        QCOMPARE(QFileInfo(managed).fileName(),
                 name.contains(QRegularExpression(QStringLiteral("[%:\\\\]"))) ? QStringLiteral("surface.png") : name);
        QCOMPARE(QImage(managed).size(), QSize(80, 40));
        QTRY_COMPARE_WITH_TIMEOUT(value("themeRenderOutcome"), QStringLiteral("ready"), 10000);
    }
}

void PanelRegistryTest::importsPicturesThroughALinkedFolder()
{
    QTemporaryDir sourceDirectory;
    QVERIFY(sourceDirectory.isValid());
    QVERIFY(QDir(sourceDirectory.path()).mkpath(QStringLiteral("real/art")));
    QImage source(80, 40, QImage::Format_ARGB32_Premultiplied);
    source.fill(Qt::cyan);
    QVERIFY(source.save(sourceDirectory.filePath(QStringLiteral("real/art/linked.png"))));
    QVERIFY(QFile::link(sourceDirectory.filePath(QStringLiteral("real")),
                        sourceDirectory.filePath(QStringLiteral("link"))));

    PanelRegistry registry;
    QVERIFY2(registry.importTheme(QStringLiteral("bottom"),
                 QUrl::fromLocalFile(sourceDirectory.filePath(QStringLiteral("link/art/linked.png")))),
             qPrintable(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeStatus")).toString()));
    const QUrl managed(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSource")).toString());
    QCOMPARE(QImage(managed.toLocalFile()).size(), QSize(80, 40));
    QTRY_COMPARE_WITH_TIMEOUT(
        registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeRenderOutcome")).toString(),
        QStringLiteral("ready"),
        10000);
}

void PanelRegistryTest::retainsSceneSourcesWithoutExternalConversion()
{
    QTemporaryDir sourceDirectory;
    QVERIFY(sourceDirectory.isValid());

    const QString sourcePath = sourceDirectory.filePath(QStringLiteral("scene.blend"));
    QFile source(sourcePath);
    QVERIFY(source.open(QIODevice::WriteOnly));
    source.write("Not a Blender scene");
    source.close();

    PanelRegistry registry;
    QVERIFY(registry.importTheme(QStringLiteral("bottom"), QUrl::fromLocalFile(sourcePath)));

    QCOMPARE(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSourceKind")).toString(),
             QStringLiteral("scene"));
    QVERIFY(registry.panelValue(
        QStringLiteral("bottom"), QStringLiteral("themeConversionTool"))
                .toString()
                .isEmpty());
    QVERIFY(!registry.panelValue(
        QStringLiteral("bottom"), QStringLiteral("themeConversionAvailable"))
                 .toBool());
    QVERIFY(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themePreview")).toString().isEmpty());
    QVERIFY(registry.panelValue(
        QStringLiteral("bottom"), QStringLiteral("themeAnalysisStatus"))
                .toString()
                .contains(QStringLiteral("automatic external conversion is disabled")));

    QTRY_COMPARE_WITH_TIMEOUT(
        registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeRenderOutcome")).toString(),
        QStringLiteral("error"),
        10000);
    QVERIFY(registry.panelValue(
        QStringLiteral("bottom"), QStringLiteral("themeStatus"))
                .toString()
                .contains(QStringLiteral("does not execute external scene converters")));
}

void PanelRegistryTest::rendersResponsivePanelSkins()
{
    QTemporaryDir sourceDirectory;
    QVERIFY(sourceDirectory.isValid());

    const QString sourcePath = sourceDirectory.filePath(QStringLiteral("design.png"));
    QImage source(20, 20, QImage::Format_ARGB32_Premultiplied);
    source.fill(Qt::blue);
    QPainter sourcePainter(&source);
    sourcePainter.fillRect(0, 0, 10, 10, Qt::red);
    sourcePainter.end();
    QVERIFY(source.save(sourcePath));

    PanelRegistry registry;
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("width"), 320);
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("height"), 80);
    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("themeFit"), QStringLiteral("contain"));
    QVERIFY(registry.importTheme(QStringLiteral("bottom"), QUrl::fromLocalFile(sourcePath)));
    QVERIFY(registry.renderTheme(QStringLiteral("bottom"), 320, 80, 1.5, true));

    QTRY_COMPARE_WITH_TIMEOUT(
        registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeRenderWidth")).toInt(),
        480,
        10000);
    QTRY_COMPARE_WITH_TIMEOUT(
        registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeRenderOutcome")).toString(),
        QStringLiteral("ready"),
        10000);

    const QUrl copiedSource(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeSource")).toString());
    const QUrl containAsset(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeAsset")).toString());
    QVERIFY(QFileInfo::exists(copiedSource.toLocalFile()));
    QVERIFY(QFileInfo::exists(containAsset.toLocalFile()));
    QVERIFY(copiedSource.toLocalFile() != sourcePath);
    QVERIFY(containAsset.toLocalFile() != copiedSource.toLocalFile());
    QVERIFY(containAsset.toLocalFile().contains(
        QStringLiteral("/processed-renders/")));
    QVERIFY(QFileInfo(QFileInfo(containAsset.toLocalFile()).absolutePath() +
                      QStringLiteral("/processing.json"))
                .isFile());

    const QImage containImage(containAsset.toLocalFile());
    QVERIFY(!containImage.isNull());
    QCOMPARE(containImage.size(), QSize(480, 120));
    QCOMPARE(containImage.pixelColor(0, 0).alpha(), 0);
    QVERIFY(containImage.pixelColor(240, 60).alpha() > 0);

    registry.setPanelValue(QStringLiteral("bottom"), QStringLiteral("themeFit"), QStringLiteral("tile"));
    QVERIFY(registry.renderTheme(QStringLiteral("bottom"), 320, 80, 1.0, true));
    QTRY_COMPARE_WITH_TIMEOUT(
        registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeRenderWidth")).toInt(),
        320,
        10000);
    QTRY_COMPARE_WITH_TIMEOUT(
        registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeRenderOutcome")).toString(),
        QStringLiteral("ready"),
        10000);

    const QUrl tileAsset(registry.panelValue(QStringLiteral("bottom"), QStringLiteral("themeAsset")).toString());
    const QImage tileImage(tileAsset.toLocalFile());
    QVERIFY(!tileImage.isNull());
    QCOMPARE(tileImage.size(), QSize(320, 80));
    QVERIFY(tileImage.pixelColor(3, 3).red() > tileImage.pixelColor(3, 3).blue());
    QVERIFY(tileImage.pixelColor(43, 3).red() > tileImage.pixelColor(43, 3).blue());
}

void PanelRegistryTest::generatedRenderHistoryIsBoundedAndProtectsReferences_data()
{
    QTest::addColumn<bool>("linked");
    QTest::newRow("a data folder") << false;
    QTest::newRow("a data folder that is a link") << true;
}

void PanelRegistryTest::generatedRenderHistoryIsBoundedAndProtectsReferences()
{
    QFETCH(bool, linked);
    QTemporaryDir drive;
    QVERIFY(drive.isValid() && QDir(drive.path()).mkdir("data"));
    QVERIFY(QFile::link(drive.filePath("data"), drive.filePath("linked")));
    const ScopedEnvironmentVariable dataHome(QByteArrayLiteral("XDG_DATA_HOME"),
        linked ? drive.filePath("linked").toUtf8() : qgetenv("XDG_DATA_HOME"));
    QTemporaryDir sourceDirectory;
    QVERIFY(sourceDirectory.isValid());
    const QString sourcePath = sourceDirectory.filePath("design.png");
    QImage source(20, 20, QImage::Format_ARGB32_Premultiplied);
    source.fill(Qt::blue);
    QVERIFY(source.save(sourcePath));
    PanelRegistry registry;
    QVERIFY(registry.importTheme("bottom", QUrl::fromLocalFile(sourcePath)));
    const auto render = [&](int width) {
        QVERIFY(registry.renderTheme("bottom", width, 80, 1, true));
        QTRY_COMPARE_WITH_TIMEOUT(registry.panelValue("bottom", "themeRenderWidth").toInt(), width, 10000);
        QTRY_COMPARE_WITH_TIMEOUT(registry.panelValue("bottom", "themeRenderOutcome").toString(), QString("ready"), 10000);
    };
    const auto asset = [&] { return QUrl(registry.panelValue("bottom", "themeAsset").toString()).toLocalFile(); };
    render(320);
    const QString backedUp = asset();
    ArchDock::ConfigurationBackup backup;
    QString error;
    QVERIFY2(!backup.capture("render-reference-test", &error).isEmpty(), qPrintable(error));
    render(321);
    const QString otherPanel = asset();
    registry.setPanelValue("top", "themeAsset", QUrl::fromLocalFile(otherPanel).toString());
    QCOMPARE(registry.panelValue("top", "themeAsset").toString(), QUrl::fromLocalFile(otherPanel).toString());
    const QDir data(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QStringList protectedFiles{backedUp, otherPanel};
    for (const QString &directory : {QString("profiles"), QString("presets/panel")}) {
        render(directory == "profiles" ? 322 : 323);
        protectedFiles.append(asset());
        QVERIFY(QDir().mkpath(data.filePath(directory)));
        QFile stored(data.filePath(directory + "/retained-reference.json"));
        QVERIFY(stored.open(QIODevice::WriteOnly));
        const auto contents = QJsonDocument(QJsonObject{{"themeAsset", QUrl::fromLocalFile(asset()).toString()}}).toJson();
        QCOMPARE(stored.write(contents), contents.size());
    }
    for (int width = 330; width < 342; ++width) render(width);
    protectedFiles.append(asset());
    for (const QString &path : std::as_const(protectedFiles)) QVERIFY2(QFileInfo::exists(path), qPrintable(path));
    const QDir history(QFileInfo(asset()).dir().absolutePath() + "/..");
    const auto directories = history.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    QVERIFY(directories.size() <= protectedFiles.size() + 4);
    QString disposable;
    for (const auto &directory : directories) {
        bool required = false;
        for (const QString &path : std::as_const(protectedFiles))
            required = required || path.startsWith(directory.absoluteFilePath() + '/');
        if (!required) { disposable = directory.absoluteFilePath(); break; }
    }
    QVERIFY(!disposable.isEmpty());
    QFile oversized(QDir(disposable).filePath("history-extra.bin"));
    QVERIFY(oversized.open(QIODevice::WriteOnly));
    QVERIFY(oversized.resize(65 * 1024 * 1024));
    oversized.close();
    render(350);
    QVERIFY(!QFileInfo::exists(disposable));
    for (const QString &path : std::as_const(protectedFiles)) QVERIFY2(QFileInfo::exists(path), qPrintable(path));
    QVERIFY(QFileInfo::exists(sourcePath));
    QVERIFY(QFileInfo::exists(QUrl(registry.panelValue("bottom", "themeSource").toString()).toLocalFile()));
}

void PanelRegistryTest::doesNotExecuteExternalRenderers()
{
    QTemporaryDir rendererDirectory;
    QVERIFY(rendererDirectory.isValid());

    const QString markerPath = rendererDirectory.filePath(
        QStringLiteral("external-renderer-invoked"));
    for (const QString &name : {QStringLiteral("magick"), QStringLiteral("blender")})
    {
        QFile renderer(rendererDirectory.filePath(name));
        QVERIFY(renderer.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(
            renderer.write(
                "#!/bin/sh\nprintf invoked > \"$ARCHDOCK_RENDER_MARKER\"\nexit 99\n"),
            qint64(61));
        renderer.close();
        QVERIFY(renderer.setPermissions(
            QFileDevice::ReadOwner | QFileDevice::WriteOwner |
            QFileDevice::ExeOwner | QFileDevice::ReadGroup |
            QFileDevice::ExeGroup | QFileDevice::ReadOther |
            QFileDevice::ExeOther));
    }

    const QByteArray originalPath = qgetenv("PATH");
    const ScopedEnvironmentVariable rendererMarker(
        QByteArrayLiteral("ARCHDOCK_RENDER_MARKER"), markerPath.toUtf8());
    const ScopedEnvironmentVariable rendererPath(
        QByteArrayLiteral("PATH"), rendererDirectory.path().toUtf8() + ':' + originalPath);

    const QString sourcePath = rendererDirectory.filePath(QStringLiteral("design.png"));
    QImage source(32, 16, QImage::Format_ARGB32_Premultiplied);
    source.fill(Qt::darkCyan);
    QVERIFY(source.save(sourcePath));

    PanelRegistry registry;
    QVERIFY(registry.importTheme(
        QStringLiteral("bottom"), QUrl::fromLocalFile(sourcePath)));
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("themeRenderOutcome"))
                 .toString(),
             QStringLiteral("ready"));
    QVERIFY(!QFileInfo::exists(markerPath));

    const QString blendPath = rendererDirectory.filePath(
        QStringLiteral("scene.blend"));
    QFile blend(blendPath);
    QVERIFY(blend.open(QIODevice::WriteOnly));
    QCOMPARE(blend.write(QByteArrayLiteral("BLENDER-v300")), qint64(12));
    blend.close();
    QVERIFY(registry.importTheme(
        QStringLiteral("bottom"), QUrl::fromLocalFile(blendPath)));
    QCOMPARE(registry.panelValue(
                 QStringLiteral("bottom"), QStringLiteral("themeRenderOutcome"))
                 .toString(),
             QStringLiteral("error"));
    QVERIFY(!QFileInfo::exists(markerPath));
}

int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true);
    QGuiApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Arch Dock Test"));
    QCoreApplication::setApplicationName(QStringLiteral("Panel Registry Theme Renderer"));

    PanelRegistryTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "PanelRegistryTest.moc"
