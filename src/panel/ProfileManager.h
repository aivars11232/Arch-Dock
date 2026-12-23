#pragma once

#include "ProfileApplyTransaction.h"
#include "integration/ProfileShortcutManager.h"

// Profiles: saved sets of panels the user can create, rename, duplicate,
// import, export, apply and bind to global shortcuts. Served over D-Bus as
// org.archdock.Profiles; applying one runs ProfileApplyTransaction.
namespace ArchDock
{
class ProfileManager final : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.archdock.Profiles")
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(QVariantMap status READ status NOTIFY changed)
    Q_PROPERTY(QVariantMap shortcutStatus READ shortcutStatus NOTIFY changed)
public:
    explicit ProfileManager(ProfileApplyTransaction::Operations operations,
        QString root = ProfileStore::defaultRoot(),
        QString journalPath = ProfileApplyTransaction::defaultJournalPath(), QObject *parent = nullptr,
        ProfileShortcutManager::NativeOperations shortcuts = {});
    ~ProfileManager() override;
    [[nodiscard]] int revision() const;
    [[nodiscard]] bool active() const;
    [[nodiscard]] QVariantMap status() const;
    [[nodiscard]] QVariantMap shortcutStatus() const;
    [[nodiscard]] std::optional<PanelDefinition> previewDefinition(const QString &id) const;
    // A profile holds the panels that are on the desktop: native panels
    // always, a free panel only while it has a complete host link
    // (freeHostState hosted-owned, or hosted-stale after a failed check).
    // A detached free panel keeps its record
    // in the registry for "Put back on the desktop", but it is not part of
    // the arrangement. Once a profile had captured 21 detached records and
    // one Apply created 13 desktop widgets before the backend was stopped;
    // Apply now refuses to create more free panels than
    // MaximumFreePanelsCreatedPerApply at once.
    static constexpr int MaximumFreePanelsCreatedPerApply = 4;
    [[nodiscard]] static bool onTheDesktop(const PanelDefinition &panel);
    [[nodiscard]] static QList<PanelDefinition> panelsOnTheDesktop(const QList<PanelDefinition> &panels);
    // Free panels of the profile that an apply would create as new desktop
    // widgets: visible, and without a hosted record of the same id, kind,
    // content type and screen (the transaction's own rule).
    [[nodiscard]] static int freePanelsToCreate(const ProfileDefinition &profile,
        const QList<PanelDefinition> &desktop);
    // A saved profile's own copy of one of its panels, which Panel Studio
    // edits there; editing a profile changes only the saved profile, the
    // desktop changes when it is applied.
    [[nodiscard]] std::optional<PanelDefinition> profilePanel(const QString &id, const QString &panelId,
        int *revision = nullptr, QString *errorCode = nullptr) const;
    // All its panels, in the order they are listed once it is applied.
    [[nodiscard]] QList<PanelDefinition> profilePanelDefinitions(const QString &id) const;
    // The names of the profile's other panels.
    [[nodiscard]] QStringList profilePanelNames(const QString &id, const QString &exceptPanelId) const;
    QVariantMap replaceProfilePanel(const QString &id, int expectedRevision, const PanelDefinition &panel);
    // Once after the update from 0.1.1-53 or -54, at start: saved profiles
    // get the light 3D defaults, as the panels do when the registry loads.
    // Not while an interrupted apply waits to be put right; tried once
    // otherwise, so a failing save cannot take a backup at every start.
    // True once done.
    bool lightenSavedProfilesOnce();
public slots:
    // The panels a profile holds, for the Profiles page.
    QVariantList profilePanels(const QString &id) const;
    QVariantMap renameProfilePanel(const QString &id, int expectedRevision, const QString &panelId,
        const QString &name);
    // A panel of its own leaves the profile; a built-in edge panel, which
    // every arrangement keeps, is hidden in it instead.
    QVariantMap removeProfilePanel(const QString &id, int expectedRevision, const QString &panelId);
    QVariantList listProfiles() const;
    QVariantMap createProfile(const QString &name);
    QVariantMap saveProfile(const QString &id, int expectedRevision);
    QVariantMap renameProfile(const QString &id, int expectedRevision, const QString &name);
    QVariantMap duplicateProfile(const QString &id, int expectedRevision, const QString &name);
    QVariantMap deleteProfile(const QString &id, int expectedRevision);
    QVariantMap importProfile(const QString &sourceUrl);
    QVariantMap exportProfile(const QString &id, int expectedRevision, const QString &destinationUrl);
    QVariantMap applyProfile(const QString &id, int expectedRevision);
    QVariantMap recoverInterruptedApply();
    QVariantMap getStatus() const;
    QVariantMap getShortcutStatus() const;
    QVariantMap setShortcutsEnabled(bool enabled);
    QVariantMap setProfileShortcut(const QString &id, const QString &sequence);
    QVariantMap clearProfileShortcut(const QString &id);
signals:
    void changed();
    void profilesChanged();
    void profileDeleted(const QString &id);
private:
    [[nodiscard]] QString guard() const;
    [[nodiscard]] QVariantMap finish(const std::optional<ProfileDefinition> &profile,
        const QString &error);
    [[nodiscard]] QVariantMap failure(const QString &error) const;
    // The panels without those being removed (Operations::leaving). A
    // built-in edge panel, which every arrangement keeps, is a hidden one.
    [[nodiscard]] QList<PanelDefinition> withoutLeaving(const QList<PanelDefinition> &panels) const;
    ProfileStore m_store;
    ProfileApplyTransaction::Operations m_operations;
    ProfileApplyTransaction m_transaction;
    ProfileShortcutManager *m_shortcuts = nullptr;
    int m_revision = 0;
};
}
