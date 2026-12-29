#pragma once

#include <QHash>
#include <QObject>
#include <QByteArray>
#include <QStringList>
#include <QUrl>
#include <QVariant>
#include <QVariantMap>
#include <QVector>

#include <optional>

#include "model/PanelDefinition.h"
#include "model/PanelCapabilityResolver.h"
#include "animation/AnimationProfileCatalog.h"
#include "iconstyles/IconStyleStore.h"
#include "panel/PanelSettingsTransaction.h"
#include "persistence/PanelNumberStore.h"
#include "themes/ThemePackage.h"

class QSettings;

// Every panel Arch Dock manages: their saved definitions, revisions and
// migration, the built-in theme catalogue and theme packages, imported
// artwork, and the capability resolution that says what each panel can be
// (renderer, layouts, controls). Settings change only through its
// revision-checked transactions. It is the model behind Panel Studio and
// both panel hosts.
class PanelRegistry final : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QStringList panelIds READ panelIds NOTIFY panelsChanged)
    Q_PROPERTY(QString activePanelId READ activePanelId WRITE setActivePanelId NOTIFY activePanelIdChanged)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
    Q_PROPERTY(QString migrationDiagnostic READ migrationDiagnostic NOTIFY migrationDiagnosticChanged)
    Q_PROPERTY(bool persistenceBlocked READ persistenceBlocked NOTIFY migrationDiagnosticChanged)

public:
    enum class FreeHostState
    {
        Unhosted,
        HostedOwned,
        HostedStale,
        Detached
    };

    struct FreeHostAssociation
    {
        int desktopContainmentId = -1;
        int dockAppletId = -1;
        QString ownershipToken;
        int screenIndex = 0;
        QString screenId;
        QString hostMode = QStringLiteral("desktop");
        FreeHostState state = FreeHostState::Unhosted;
    };

    explicit PanelRegistry(QObject *parent = nullptr);
    explicit PanelRegistry(const QVariantList &themeDefinitions,
                           QObject *parent = nullptr);
    ~PanelRegistry() override;

    [[nodiscard]] QStringList panelIds() const;
    [[nodiscard]] QString activePanelId() const;
    [[nodiscard]] int revision() const;
    [[nodiscard]] QString migrationDiagnostic() const;
    // The saved panels could not be read (a newer version's, or a migration
    // refused): nothing of the configuration is written, there are no panels,
    // and migrationDiagnostic says why.
    [[nodiscard]] bool persistenceBlocked() const { return m_persistenceBlocked; }

    Q_INVOKABLE QVariant panelValue(const QString &panelId, const QString &key) const;
    Q_INVOKABLE QVariantMap panelSnapshot(const QString &panelId) const;
    Q_INVOKABLE QString panelName(const QString &panelId) const;
    Q_INVOKABLE bool isBuiltIn(const QString &panelId) const;
    // The name `panel` goes by until its owner names it (PanelNaming): what
    // it is, with a number when another panel has that name.
    [[nodiscard]] QString automaticPanelName(const ArchDock::PanelDefinition &panel,
                                             const QStringList *taken = nullptr) const;
    // The name a panel goes by after a change (PanelNaming): one nobody
    // chose follows the panel to another shape or edge, an emptied one is
    // the automatic one again, and a name its owner gives stays. A built-in
    // panel keeps its own name.
    // `taken`: the names it must not repeat, the registry's when null.
    void followShapeName(const ArchDock::PanelDefinition &current, ArchDock::PanelDefinition &candidate,
                         const QStringList *taken = nullptr) const;
    void setPanelValue(const QString &panelId, const QString &key, const QVariant &value);
    void updatePanel(const QString &panelId, const QVariantMap &values);
    [[nodiscard]] bool updatePanelChecked(const QString &panelId, const QVariantMap &values);
    [[nodiscard]] std::optional<ArchDock::PanelDefinition> panelDefinition(
        const QString &panelId,
        QString *errorMessage = nullptr) const;
    [[nodiscard]] QList<ArchDock::PanelDefinition> panelDefinitions(
        QString *errorMessage = nullptr) const;
    [[nodiscard]] bool panelSetMatches(const QList<ArchDock::PanelDefinition> &expected,
        QString *errorMessage = nullptr) const;
    // One durable full-set write after the caller verifies every host. The
    // caller publishes adoption through notifyPanelSettingsTransactionAdopted.
    [[nodiscard]] bool persistPanelSetTransaction(
        const QList<ArchDock::PanelDefinition> &expected,
        const QList<ArchDock::PanelDefinition> &candidate,
        QString *errorMessage = nullptr);
    [[nodiscard]] std::optional<ArchDock::ThemeCapabilityProfile>
    themeCapabilityProfile(const ArchDock::PanelDefinition &definition,
                           QString *errorCode = nullptr) const;
    [[nodiscard]] std::optional<QVariantMap> themeRuntimeProjection(
        const ArchDock::PanelDefinition &definition,
        QString *errorCode = nullptr) const;
    // Which of `layouts` the panel's look could draw in 3D: every one, when
    // the look has a 3D scene of its own, or those with a generated platform.
    // The same rule the renderer choice uses (themeCapabilityProfile()).
    [[nodiscard]] QStringList layoutsDrawnIn3D(const ArchDock::PanelDefinition &definition,
                                               const QStringList &layouts) const;
    [[nodiscard]] std::optional<QVariantMap> builtInThemeRuntimeProjection(
        const QString &themeId,
        QString *errorCode = nullptr) const;
    // A free panel whose look ships no 3D scene of its own can still be drawn
    // in 3D when its layout has an exact generated platform (a circle,
    // ellipse, regular polygon, star or the radial arc): the renderer generates the
    // platform along the layout's path, in the look's own colours (sampled
    // from `lookProjection`'s artwork when it has some). Returns {scene3D,
    // scene3DResources}, or nothing when the panel or its look cannot be
    // adapted. The look keeps its id and its own renderer.
    [[nodiscard]] std::optional<QVariantMap> genericScene3D(
        const ArchDock::PanelDefinition &definition,
        const QVariantMap &look,
        const QVariantMap &lookProjection) const;
    // Whether a panel drawn in 3D stands on such a generated platform, one a
    // panel decoration can stand in the place of (not a Möbius strip, whose
    // band turns over).
    [[nodiscard]] bool standsOnGeneratedPlatform(const ArchDock::PanelDefinition &definition) const;
    [[nodiscard]] ArchDock::CapabilityResolution resolvePanelCapabilities(
        const ArchDock::PanelDefinition &definition,
        QString *errorCode = nullptr) const;
    [[nodiscard]] bool persistPanelSettingsTransaction(
        const ArchDock::PanelSettingsTransactionDraft &draft,
        QString *errorMessage = nullptr);
    [[nodiscard]] bool persistPanelDefinitionTransaction(
        const ArchDock::PanelDefinition &previousPanel,
        const ArchDock::PanelDefinition &candidatePanel,
        const QVariantMap &globalSettings,
        QString *errorMessage = nullptr);
    // The caller verifies and converts the preview host before this single
    // durable insertion. No provisional registry record is needed.
    [[nodiscard]] bool adoptPreviewPanel(
        const ArchDock::PanelDefinition &definition,
        QString *errorMessage = nullptr);
    [[nodiscard]] bool rollbackPanelSettingsTransaction(
        const ArchDock::PanelSettingsTransactionDraft &draft,
        quint64 committedRevision,
        quint64 *rollbackRevision,
        QString *errorMessage = nullptr);
    void notifyPanelSettingsTransactionAdopted(bool nativeTopologyChanged);
    [[nodiscard]] std::optional<FreeHostAssociation> freeHostAssociation(const QString &panelId) const;
    [[nodiscard]] QString beginFreePanelCreation(const QString &ownershipToken);
    [[nodiscard]] bool commitVerifiedFreeHostAssociation(
        const QString &panelId,
        int desktopContainmentId,
        int dockAppletId,
        const QString &ownershipToken,
        int screenIndex,
        const QString &screenId,
        const QString &hostMode);
    [[nodiscard]] bool completeFreePanelCreation(
        const QString &panelId,
        const QString &ownershipToken);
    [[nodiscard]] bool recordRecoverableFreePanelCreation(
        const QString &panelId,
        int desktopContainmentId,
        int dockAppletId,
        const QString &ownershipToken,
        int screenIndex,
        const QString &screenId,
        const QString &creationError,
        const QString &rollbackError);
    [[nodiscard]] bool discardFreePanelCreation(
        const QString &panelId,
        const QString &ownershipToken);
    [[nodiscard]] bool rebindRecoveredFreeHostAssociation(
        const QString &panelId,
        int desktopContainmentId,
        int dockAppletId,
        const QString &ownershipToken,
        int screenIndex,
        const QString &screenId);
    [[nodiscard]] bool detachFreeHostAssociation(
        const QString &panelId,
        const QString &ownershipToken,
        const QString &recoveryError);
    [[nodiscard]] bool recordFreeHostRecoveryError(
        const QString &panelId,
        const QString &ownershipToken,
        const QString &errorCode);
    [[nodiscard]] bool removeDetachedFreePanel(const QString &panelId);
    [[nodiscard]] bool commitVerifiedNativePanelAssociation(
        const QString &panelId,
        int containmentId,
        int dockAppletId,
        const QString &ownershipToken);
    [[nodiscard]] bool rebindRecoveredNativePanelAssociation(
        const QString &panelId,
        int containmentId,
        int dockAppletId,
        const QString &ownershipToken);
    [[nodiscard]] bool detachMissingNativePanelAssociation(
        const QString &panelId,
        const QString &ownershipToken,
        bool recordVisible);
    [[nodiscard]] bool recordNativePanelRecoveryConflict(
        const QString &panelId,
        const QString &ownershipToken,
        const QString &errorCode);
    // The panel is held by no Plasma panel. `leftoverToken`: the owner token
    // of a Plasma panel just made for it that could not be proven gone again;
    // kept, so that the next look for the panel's host finds it, or finds
    // that there is none.
    [[nodiscard]] bool recordNativePanelRecoveryFailure(
        const QString &panelId,
        const QString &errorCode,
        const QString &leftoverToken = {});
    Q_INVOKABLE QVariantList themeDefinitions() const;
    Q_INVOKABLE QVariantList iconStyleDefinitions() const;
    Q_INVOKABLE QVariantMap iconStyleDefinition(const QString &styleId) const;
    Q_INVOKABLE QVariantList animationProfileDefinitions() const;
    // Resolves a legacy `iconAnimation` value or a profile id to its validated
    // runtime projection, falling back safely when neither matches.
    Q_INVOKABLE QVariantMap animationProfileResolution(
        const QString &requestedProfileId) const;
    // The validated built-in stores, or nullptr when one was rejected at
    // start-up. Presets resolve their references against these instances.
    [[nodiscard]] const ArchDock::IconStyleStore *iconStyleStore() const;
    [[nodiscard]] const ArchDock::AnimationProfileCatalog *
    animationProfileCatalog() const;
    // Icon styles already resolved while resolving one batch of entries. Every
    // entry of a panel resolves the same panel style, so a caller resolving a
    // panel's entries passes one cache and each style is resolved once, not
    // once per entry. Only valid for that batch: it is never kept.
    using IconStyleBatchCache = QHash<QString, QVariantMap>;
    [[nodiscard]] QVariantMap resolveIconEntryOverride(
        const ArchDock::PanelDefinition &definition,
        const QVariantMap &entry,
        IconStyleBatchCache *styleCache = nullptr) const;
    [[nodiscard]] std::optional<QVariantMap> iconStyleRuntimeProjection(
        const ArchDock::PanelDefinition &definition,
        QString *errorCode = nullptr) const;
    Q_INVOKABLE QVariantMap themeCandidate(const QString &panelId,
                                           const QString &themeId,
                                           const QString &layer) const;
    [[nodiscard]] QVariantMap themeCandidateForDefinition(
        const ArchDock::PanelDefinition &definition, const QString &themeId,
        const QString &layer) const;
    // What one catalogue theme makes of a panel. Theme cards and Load both
    // resolve through here, so a card shows the renderer Load will select.
    // `layer` is already normalised: panel, icon or complete.
    [[nodiscard]] QVariantMap themeCandidateForTheme(
        const ArchDock::PanelDefinition &definition, const QVariantMap &theme,
        const QString &layer) const;
    bool applyTheme(const QString &panelId,
                    const QString &themeId,
                    const QString &layer);
    // A new edge panel, shown by Plasma ("plasma") or by Arch Dock's own bar
    // host ("bar").
    QString addPanel(const QString &edge, const QString &type,
                     const QString &edgeHost = QStringLiteral("plasma"));
    QString addFreePanel();
    // The highest number of this kind that Plasma still shows on an Arch Dock
    // panel or widget. The next new panel of that kind takes a higher one.
    // It only ever rises.
    void notePanelNumbersShown(ArchDock::PanelNumberStore::Kind kind, qint64 highest);
    // False when the change could not be saved: the panel stays.
    Q_INVOKABLE bool removePanel(const QString &panelId);
    // Lists a panel right before another one; bars on one edge stand in the
    // order they are listed in. False when it could not be saved.
    bool listPanelBefore(const QString &panelId, const QString &followingId);
    // Every panel removed: the built-in ones, switched off, as the next start
    // would add them. A list with panels in it stays as it is.
    void refillEmptyList();
    Q_INVOKABLE bool importTheme(const QString &panelId, const QUrl &sourceUrl);
    Q_INVOKABLE bool renderTheme(const QString &panelId,
                                 int width,
                                 int height,
                                 qreal devicePixelRatio = 0,
                                 bool force = false);
    Q_INVOKABLE bool clearTheme(const QString &panelId);
    // Copies a picture the user chose into Arch Dock's own pictures folder,
    // scaled to at most 2048 pixels on its longer side, for a look made of
    // it (a panel's, its stands' or its tiles'). The original is
    // only read. Returns {success, url, width, height} or {success, message}.
    Q_INVOKABLE QVariantMap importPicture(const QUrl &sourceUrl) const;

    // The light 3D defaults put off at load while an interrupted profile
    // apply waited, given once it is put right (in the same run, so that a
    // "modelled" or "high" chosen after it is never taken back). Marked once
    // decided. False when they could not all be written.
    bool applyDeferredLightDefaults();

    // Whether a new installation's first panel, on the bottom edge until
    // then, still waits for Plasma to say where its own panels stand.
    [[nodiscard]] bool firstPanelAwaitsEdge() const;
    // Settles it: with a panel of Plasma's own on the bottom edge, the first
    // panel is the built-in one of a free edge instead - the top, then the
    // right, then the left - with all the bottom panel was given; without a
    // free edge none is shown. Decided once. False when it could not be
    // written, with nothing changed.
    bool settleFirstPanel(const QStringList &plasmasEdges);

public slots:
    void setActivePanelId(const QString &panelId);

signals:
    void panelsChanged();
    void nativePanelTopologyChanged();
    void activePanelIdChanged();
    void revisionChanged();
    void migrationDiagnosticChanged();

private:
    struct RenderRequest
    {
        QString panelId;
        QString sourcePath;
        QString outputPath;
        QString fit;
        int width = 0;
        int height = 0;
    };

    [[nodiscard]] QVariantMap *record(const QString &panelId);
    [[nodiscard]] const QVariantMap *record(const QString &panelId) const;
    // The panel to go on to when the active one is gone: Bottom, or where a
    // profile left none, the first panel shown, else the first there is.
    [[nodiscard]] QString fallbackActivePanelId() const;
    [[nodiscard]] QVariantMap makePanel(const QString &id, const QString &name, const QString &edge, bool builtIn) const;
    // The id for a new free panel ("free-N") or edge panel or bar
    // ("panel-N"): one past the highest number of its kind ever given out or
    // still found, so a number is never given out twice. The number is
    // written down before the id is returned; empty when it cannot be.
    [[nodiscard]] QString nextPanelId(ArchDock::PanelNumberStore::Kind kind);
    // Every panel's name but `exceptId`'s.
    [[nodiscard]] QStringList panelNames(const QString &exceptId = {}) const;
    [[nodiscard]] QVariant normalizeValue(const QString &key, const QVariant &value) const;
    [[nodiscard]] RenderRequest makeRenderRequest(const QString &panelId, int width, int height, qreal devicePixelRatio) const;
    [[nodiscard]] bool renderWithQt(RenderRequest *request, QString *errorMessage) const;
    void setPanelValues(const QString &panelId, const QVariantMap &values);
    [[nodiscard]] bool setPanelValuesChecked(const QString &panelId, const QVariantMap &values);
    void startRender(const RenderRequest &request);
    void finishRender(const RenderRequest &request, bool success, const QString &message);
    void pruneGeneratedRenders(const QString &currentPath);
    void load();
    // The three built-in panels, on the very first start as the settings of
    // the first versions want them, otherwise switched off.
    void addBuiltInPanels(const QSettings &settings, bool firstStart);
    void save();
    [[nodiscard]] bool saveChecked(bool migration = false);
    [[nodiscard]] bool ensureLegacyBackupChecked(QSettings &settings);
    [[nodiscard]] QByteArray serializePanels(QString *errorMessage) const;
    [[nodiscard]] QByteArray serializePanels(
        const QList<QVariantMap> &panels,
        QString *errorMessage) const;
    [[nodiscard]] bool persistPanelState(
        const QList<QVariantMap> &panels,
        const QVariantMap &globalSettings,
        QString *errorMessage);
    void setMigrationDiagnostic(const QString &diagnostic);
    void changed(bool nativeTopologyChanged);
    [[nodiscard]] std::optional<ArchDock::ThemeCapabilityProfile> lookCapabilityProfile(
        const ArchDock::PanelDefinition &definition, QString *errorCode) const;
    [[nodiscard]] std::optional<QVariantMap> lookRuntimeProjection(
        const ArchDock::PanelDefinition &definition, QString *errorCode) const;
    [[nodiscard]] QVariantMap catalogTheme(const QString &themeId) const;
    [[nodiscard]] static QString themeIdFor(const ArchDock::PanelDefinition &definition);
    // A theme package, parsed and verified once while its manifest and every
    // asset it was verified from stay the very same files. Reading one hashes
    // every asset, and the settings path asks for the same package for every
    // field of every edit.
    [[nodiscard]] ArchDock::ThemePackageLoadResult loadThemePackage(const QString &manifestPath) const;

    QList<QVariantMap> m_panels;
    QVariantList m_themeDefinitions;
    // Artwork palettes of looks drawn in generated 3D, by package digest.
    mutable QHash<QString, QVariantMap> m_lookPalettes;
    // One file a cached theme package was verified from, as the file system
    // described it then: the path the package names, seen without following
    // a link, and the file that path reaches, with nanosecond times. The
    // change time moves on every write, rename or new link and cannot be set
    // back, so even a rewrite that keeps the size and restores the
    // modification time is seen.
    struct ThemePackageFileStamp
    {
        QString path;
        bool link = false;
        quint64 linkDevice = 0;
        quint64 linkInode = 0;
        qint64 linkChanged = 0;
        bool regular = false;
        quint64 device = 0;
        quint64 inode = 0;
        qint64 size = -1;
        qint64 modified = 0;
        qint64 changed = 0;

        bool operator==(const ThemePackageFileStamp &) const = default;
    };
    [[nodiscard]] static std::optional<ThemePackageFileStamp> stampThemePackageFile(
        const QString &path);
    // Theme packages read successfully, by manifest path, with the stamps of
    // the manifest and every asset they were verified from.
    struct CachedThemePackage
    {
        QVector<ThemePackageFileStamp> files;
        ArchDock::ThemePackageLoadResult result;
    };
    mutable QHash<QString, CachedThemePackage> m_themePackages;
    std::optional<ArchDock::IconStyleStore> m_iconStyleStore;
    QString m_iconStyleStoreError;
    std::optional<ArchDock::AnimationProfileCatalog> m_animationProfileCatalog;
    QString m_animationProfileCatalogError;
    QHash<QString, RenderRequest> m_activeRenders;
    QHash<QString, RenderRequest> m_pendingRenders;
    QString m_activePanelId = QStringLiteral("bottom");
    QString m_migrationDiagnostic;
    QByteArray m_legacySource;
    bool m_legacyRewritePending = false;
    bool m_persistenceBlocked = false;
    qint64 m_shownFreeNumber = 0;
    qint64 m_shownPanelNumber = 0;
    int m_revision = 0;
};
