// ProfileManager: profile storage, application and shortcuts.
#include "ProfileManager.h"
#include <algorithm>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QUrl>
#include "../updates/UpdateHold.h"

namespace ArchDock
{
ProfileManager::ProfileManager(ProfileApplyTransaction::Operations operations,
    QString root, QString journal, QObject *parent, ProfileShortcutManager::NativeOperations shortcuts)
    : QObject(parent), m_store(std::move(root)), m_operations(operations),
      m_transaction(std::move(operations), journal, this)
{
    connect(&m_transaction, &ProfileApplyTransaction::changed, this, [this] { ++m_revision; emit changed(); });
    m_shortcuts = new ProfileShortcutManager(
        [this](const QString &id) { return m_store.load(id); },
        [this](const QString &id, int revision) { return applyProfile(id, revision); },
        QFileInfo(journal).dir().filePath(QStringLiteral("profile-shortcuts.json")), std::move(shortcuts), this);
    connect(m_shortcuts, &ProfileShortcutManager::changed, this, [this] { ++m_revision; emit changed(); });
    connect(this, &ProfileManager::profilesChanged, m_shortcuts, &ProfileShortcutManager::refreshProfiles);
}
ProfileManager::~ProfileManager()
{
    disconnect(m_shortcuts, nullptr, this, nullptr);
    delete m_shortcuts;
}
bool ProfileManager::lightenSavedProfilesOnce()
{
    const QString mark = QStringLiteral("migrations/lightDefaults3DProfiles");
    QSettings settings;
    if (settings.value(mark, false).toBool()) return true;
    if (active()) return false;
    QStringList lightened;
    QString code;
    const bool done = m_store.lightenLegacy3DDefaults(&lightened, &code);
    if (!done)
        qWarning().noquote() << "Saved profiles keep their old 3D settings (Modelled icons, high quality):" << code;
    else if (!lightened.isEmpty())
        qInfo().noquote() << "Saved profiles go back to the instant 3D icon relief and medium 3D quality:"
                          << lightened.join(QStringLiteral(", "));
    // Rewritten profiles have new revisions: what holds the old ones (the
    // Profiles page, the shortcuts) reads them again.
    if (!lightened.isEmpty())
    {
        ++m_revision;
        emit changed();
        emit profilesChanged();
    }
    settings.setValue(mark, true);
    settings.sync();
    return done;
}
int ProfileManager::revision() const { return m_revision; }
bool ProfileManager::active() const { return m_transaction.active(); }
QVariantMap ProfileManager::status() const { return m_transaction.status(); }
QVariantMap ProfileManager::getStatus() const { return status(); }
QVariantMap ProfileManager::shortcutStatus() const { return m_shortcuts->status(); }
QVariantMap ProfileManager::getShortcutStatus() const { return shortcutStatus(); }
QVariantMap ProfileManager::setShortcutsEnabled(bool enabled)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    return m_shortcuts->setEnabled(enabled);
}
QVariantMap ProfileManager::setProfileShortcut(const QString &id, const QString &sequence)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    return m_shortcuts->setBinding(id, sequence);
}
QVariantMap ProfileManager::clearProfileShortcut(const QString &id)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    return m_shortcuts->clearBinding(id);
}
std::optional<PanelDefinition> ProfileManager::previewDefinition(const QString &id) const
{
    return m_transaction.previewDefinition(id);
}
QString ProfileManager::guard() const
{
    if (active()) return QStringLiteral("profile-recovery-or-apply-active");
    return m_operations.guard ? m_operations.guard() : QString{};
}
QVariantMap ProfileManager::failure(const QString &code) const
{
    return {{QStringLiteral("success"), false}, {QStringLiteral("errorCode"), code}};
}
QVariantMap ProfileManager::finish(const std::optional<ProfileDefinition> &profile, const QString &code)
{
    if (!profile) return failure(code);
    ++m_revision; emit changed(); emit profilesChanged();
    return {{QStringLiteral("success"), true}, {QStringLiteral("errorCode"), QString{}},
        {QStringLiteral("profileId"), profile->id}, {QStringLiteral("revision"), profile->revision}};
}
bool ProfileManager::onTheDesktop(const PanelDefinition &panel)
{
    if (panel.host.kind != PanelHostKind::FreeDesktop) return true;
    // hosted-owned (verified), or hosted-stale (its last check against
    // Plasma failed; the widget is most likely still there), with a
    // complete host link. Detached and unhosted records have none.
    const QString &state = panel.host.freeHostState;
    return (state == QStringLiteral("hosted-owned") || state == QStringLiteral("hosted-stale")) &&
        ProfileApplyTransaction::hosted(panel);
}
QList<PanelDefinition> ProfileManager::panelsOnTheDesktop(const QList<PanelDefinition> &panels)
{
    QList<PanelDefinition> result;
    for (const auto &panel : panels)
        if (onTheDesktop(panel)) result.append(panel);
    return result;
}
QList<PanelDefinition> ProfileManager::withoutLeaving(const QList<PanelDefinition> &panels) const
{
    QList<PanelDefinition> result;
    for (PanelDefinition panel : panels)
    {
        if (m_operations.leaving && m_operations.leaving(panel))
        {
            if (!panel.identity.builtIn) continue;
            panel.visibility.visible = false;
        }
        result.append(panel);
    }
    return result;
}
int ProfileManager::freePanelsToCreate(const ProfileDefinition &profile, const QList<PanelDefinition> &desktop) const
{
    int count = 0;
    for (const auto &panel : profile.panels)
    {
        if (panel.host.kind != PanelHostKind::FreeDesktop || !panel.visibility.visible) continue;
        const auto found = std::find_if(desktop.cbegin(), desktop.cend(),
            [&](const auto &candidate) { return candidate.identity.id == panel.identity.id; });
        // The profile keeps the index its screen had when it was saved.
        const int screen = m_operations.screen ? m_operations.screen(panel) : panel.host.screenIndex;
        const bool kept = found != desktop.cend() && ProfileApplyTransaction::hosted(*found) &&
            found->host.kind == PanelHostKind::FreeDesktop && found->content.type == panel.content.type &&
            found->host.screenIndex == screen;
        if (!kept) ++count;
    }
    return count;
}
QVariantList ProfileManager::listProfiles() const
{
    QVariantList result;
    QString code;
    const auto desktop = m_operations.snapshot ? withoutLeaving(m_operations.snapshot(&code))
                                               : QList<PanelDefinition>{};
    const bool known = m_operations.snapshot && code.isEmpty();
    for (const auto &profile : m_store.profiles())
    {
        int freePanels = 0;
        int shownPanels = 0;
        for (const auto &panel : profile.panels)
        {
            freePanels += panel.host.kind == PanelHostKind::FreeDesktop;
            // The hidden built-in edge panels are kept in every arrangement
            // but are not on the desktop: the page counts what is shown.
            shownPanels += panel.visibility.visible;
        }
        result.append(QVariantMap{{QStringLiteral("id"), profile.id}, {QStringLiteral("name"), profile.name},
            {QStringLiteral("revision"), profile.revision}, {QStringLiteral("panelCount"), profile.panels.size()},
            {QStringLiteral("shownPanelCount"), shownPanels},
            {QStringLiteral("freePanelCount"), freePanels},
            {QStringLiteral("freePanelsToCreate"), known ? freePanelsToCreate(profile, desktop) : -1},
            {QStringLiteral("freePanelLimit"), MaximumFreePanelsCreatedPerApply},
            {QStringLiteral("screenPolicy"), profile.screenPolicy}, {QStringLiteral("metadata"), profile.metadata}});
    }
    return result;
}
QVariantMap ProfileManager::createProfile(const QString &name)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    if (!m_operations.snapshot) return failure(QStringLiteral("profile-host-operations-unavailable"));
    if (m_operations.takePlaces) m_operations.takePlaces();
    QString code;
    const auto panels = withoutLeaving(m_operations.snapshot(&code));
    if (!code.isEmpty()) return failure(code);
    const auto profile = m_store.create(name, panelsOnTheDesktop(panels), &code);
    return finish(profile, code);
}
QVariantMap ProfileManager::saveProfile(const QString &id, int revision)
{
    // While an update runs nothing is changed (UpdateHold), so the restart
    // that ends it cuts off nothing.
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    QString code;
    auto profile = m_store.load(id, &code);
    if (!profile) return failure(code);
    if (profile->revision != revision) return failure(QStringLiteral("stale-profile-revision"));
    if (!m_operations.snapshot) return failure(QStringLiteral("profile-host-operations-unavailable"));
    if (m_operations.takePlaces) m_operations.takePlaces();
    const auto panels = withoutLeaving(m_operations.snapshot(&code));
    if (!code.isEmpty()) return failure(code);
    profile->panels = ProfileDefinition::capture(profile->name, panelsOnTheDesktop(panels)).panels;
    const auto saved = m_store.save(*profile, &code);
    return finish(saved, code);
}
QVariantMap ProfileManager::renameProfile(const QString &id, int revision, const QString &name)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    QString code; const auto profile = m_store.rename(id, revision, name, &code);
    return finish(profile, code);
}
QVariantMap ProfileManager::duplicateProfile(const QString &id, int revision, const QString &name)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    QString code; const auto profile = m_store.duplicate(id, revision, name, &code);
    return finish(profile, code);
}
QVariantMap ProfileManager::deleteProfile(const QString &id, int revision)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    QString code;
    const auto profile = m_store.load(id, &code);
    if (!profile) return failure(code);
    if (profile->revision != revision) return failure(QStringLiteral("stale-profile-revision"));
    const auto cleared = m_shortcuts->clearBinding(id);
    if (!cleared.value(QStringLiteral("success")).toBool()) return cleared;
    if (!m_store.remove(id, revision, &code)) return failure(code);
    ++m_revision; emit profileDeleted(id); emit changed(); emit profilesChanged();
    return {{QStringLiteral("success"), true}, {QStringLiteral("errorCode"), QString{}}, {QStringLiteral("profileId"), id}};
}
QVariantMap ProfileManager::importProfile(const QString &sourceUrl)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    const QUrl url(sourceUrl);
    if (!url.isLocalFile()) return failure(QStringLiteral("profile-import-requires-local-file"));
    QString code; const auto profile = m_store.importProfile(url.toLocalFile(), {}, &code);
    return finish(profile, code);
}
QVariantMap ProfileManager::exportProfile(const QString &id, int revision, const QString &destinationUrl)
{
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    const QUrl url(destinationUrl);
    if (!url.isLocalFile()) return failure(QStringLiteral("profile-export-requires-local-file"));
    QString code;
    const bool exported = m_store.exportProfile(id, revision, url.toLocalFile(), &code);
    return {{QStringLiteral("success"), exported}, {QStringLiteral("errorCode"), code}, {QStringLiteral("profileId"), id}};
}
QVariantMap ProfileManager::applyProfile(const QString &id, int revision)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    QString code; const auto profile = m_store.load(id, &code);
    if (!profile) return failure(code);
    if (profile->revision != revision) return failure(QStringLiteral("stale-profile-revision"));
    if (m_operations.refill) m_operations.refill();
    if (m_operations.snapshot)
    {
        QString snapshotCode;
        const auto desktop = withoutLeaving(m_operations.snapshot(&snapshotCode));
        const int creating = snapshotCode.isEmpty() ? freePanelsToCreate(*profile, desktop) : 0;
        if (creating > MaximumFreePanelsCreatedPerApply)
        {
            auto result = failure(QStringLiteral("profile-creates-too-many-free-panels"));
            result.insert(QStringLiteral("freePanelsToCreate"), creating);
            result.insert(QStringLiteral("freePanelLimit"), MaximumFreePanelsCreatedPerApply);
            return result;
        }
    }
    return m_transaction.apply(*profile);
}
QVariantMap ProfileManager::recoverInterruptedApply() { return m_transaction.recover(); }

std::optional<PanelDefinition> ProfileManager::profilePanel(const QString &id, const QString &panelId,
    int *revision, QString *errorCode) const
{
    QString code;
    const auto profile = m_store.load(id, &code);
    if (!profile)
    {
        if (errorCode) *errorCode = code;
        return std::nullopt;
    }
    if (revision) *revision = profile->revision;
    for (const auto &panel : profile->panels)
        if (panel.identity.id == panelId) return panel;
    if (errorCode) *errorCode = QStringLiteral("profile-panel-not-found");
    return std::nullopt;
}

QList<PanelDefinition> ProfileManager::profilePanelDefinitions(const QString &id) const
{
    const auto profile = m_store.load(id);
    return profile ? profile->panels : QList<PanelDefinition>{};
}

QStringList ProfileManager::profilePanelNames(const QString &id, const QString &exceptPanelId) const
{
    QStringList names;
    if (const auto profile = m_store.load(id))
        for (const auto &panel : profile->panels)
            if (panel.identity.id != exceptPanelId) names.append(panel.identity.name);
    return names;
}

QVariantMap ProfileManager::replaceProfilePanel(const QString &id, int expectedRevision, const PanelDefinition &panel)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    QString code;
    auto profile = m_store.load(id, &code);
    if (!profile) return failure(code);
    if (profile->revision != expectedRevision) return failure(QStringLiteral("stale-profile-revision"));
    const auto found = std::find_if(profile->panels.begin(), profile->panels.end(),
        [&](const auto &candidate) { return candidate.identity.id == panel.identity.id; });
    if (found == profile->panels.end()) return failure(QStringLiteral("profile-panel-not-found"));
    *found = ProfileDefinition::portablePanel(panel);
    const auto saved = m_store.save(*profile, &code);
    return finish(saved, code);
}

QVariantList ProfileManager::profilePanels(const QString &id) const
{
    QVariantList result;
    const auto profile = m_store.load(id);
    if (!profile) return result;
    for (const auto &panel : profile->panels)
    {
        const bool free = panel.host.kind == PanelHostKind::FreeDesktop;
        result.append(QVariantMap{{QStringLiteral("id"), panel.identity.id},
            {QStringLiteral("name"), panel.identity.name},
            {QStringLiteral("builtIn"), panel.identity.builtIn},
            {QStringLiteral("edge"), free ? QStringLiteral("free") : panel.placement.edge},
            // Who shows an edge panel: Plasma, or Arch Dock's own bar host.
            {QStringLiteral("edgeHost"), free ? QString{} : panel.host.edgeHost},
            {QStringLiteral("layout"), panel.layout.pathType},
            {QStringLiteral("look"), panel.surface.completeThemeId.isEmpty()
                ? panel.surface.appearance : panel.surface.completeThemeId},
            {QStringLiteral("rendererTier"), panel.surface.rendererTier},
            {QStringLiteral("shown"), panel.visibility.visible},
            {QStringLiteral("panelRevision"), QVariant::fromValue<qulonglong>(panel.settingsRevision)}});
    }
    return result;
}

QVariantMap ProfileManager::renameProfilePanel(const QString &id, int expectedRevision, const QString &panelId,
    const QString &name)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    if (name.trimmed().isEmpty()) return failure(QStringLiteral("panel-name-required"));
    QString code;
    int revision = 0;
    auto panel = profilePanel(id, panelId, &revision, &code);
    if (!panel) return failure(code);
    if (revision != expectedRevision) return failure(QStringLiteral("stale-profile-revision"));
    panel->identity.name = name.trimmed();
    return replaceProfilePanel(id, expectedRevision, *panel);
}

QVariantMap ProfileManager::removeProfilePanel(const QString &id, int expectedRevision, const QString &panelId)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto guarded = guard(); if (!guarded.isEmpty()) return failure(guarded);
    QString code;
    auto profile = m_store.load(id, &code);
    if (!profile) return failure(code);
    if (profile->revision != expectedRevision) return failure(QStringLiteral("stale-profile-revision"));
    const auto found = std::find_if(profile->panels.begin(), profile->panels.end(),
        [&](const auto &candidate) { return candidate.identity.id == panelId; });
    if (found == profile->panels.end()) return failure(QStringLiteral("profile-panel-not-found"));
    if (found->identity.builtIn) found->visibility.visible = false;
    else profile->panels.erase(found);
    const auto saved = m_store.save(*profile, &code);
    return finish(saved, code);
}
}
