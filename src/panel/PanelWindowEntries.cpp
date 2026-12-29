// PanelWindow: what a panel shows and what its icons do. Dock entries for
// native and free panels (a panel's own entries merged with running
// applications), icon overrides, activation and window actions, pins, panel
// content transactions and folder entries.

#include "PanelWindow.h"
#include "../model/PanelIconCapacity.h"

#include "../model/IconEntryIdentity.h"
#include "../model/FolderContentModel.h"
#include "../model/NetworkDrives.h"
#include "IconOverrideTransaction.h"

#include <KConfigGroup>
#include <KDesktopFile>
#include <KIO/OpenUrlJob>
#include <KIO/PreviewJob>
#include <KFileItem>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QPixmap>
#include <QSaveFile>
#include <QStandardPaths>
#include <QDebug>
#include <QFileInfo>
#include <QHash>
#include <QMimeDatabase>
#include "updates/UpdateHold.h"

#include <algorithm>

namespace
{
// A desktop entry file, by its name as KDE's launcher takes it.
bool desktopEntryFile(const QFileInfo &info)
{
    return info.suffix().compare(QStringLiteral("desktop"), Qt::CaseInsensitive) == 0;
}

// The file one of a panel's own entries stands for: an application's is the
// desktop file it shows, the user's own copy where there is one.
QString shownFile(const QUrl &url)
{
    const QString path = url.toLocalFile();
    return desktopEntryFile(QFileInfo(path)) ? DockModel::withUsersCopy(path) : path;
}

// Whether that file is there. A hidden copy left of an application no longer
// installed says that it is gone.
bool shownFileThere(const QUrl &url)
{
    const QString file = shownFile(url);
    return ArchDock::NetworkDrives::pathExists(file)
        && !(desktopEntryFile(QFileInfo(file)) && KDesktopFile(file).desktopGroup().readEntry("Hidden", false));
}

// Whether it starts an application: a desktop file that links to a place is
// opened as files are, whatever application has a file of the same name.
bool startsApplication(const QUrl &url)
{
    const QString file = shownFile(url);
    return desktopEntryFile(QFileInfo(file)) && !KDesktopFile(file).hasLinkType();
}

// The address a click on it opens.
QUrl openedUrl(const QString &entryId)
{
    const QUrl url = QUrl::fromEncoded(entryId.mid(9).toUtf8());
    return url.isLocalFile() && desktopEntryFile(QFileInfo(url.toLocalFile())) ? QUrl::fromLocalFile(shownFile(url)) : url;
}

// One panel-specific free entry built from a local URL. An application's also
// records the desktop identity it launches, so a running instance of the same
// application can be merged into this entry on a hybrid panel.
QVariantMap freeUrlEntry(const QUrl &url,
                         const QString &entryId,
                         QMimeDatabase &mimeDatabase,
                         QString *desktopIdentity)
{
    const QFileInfo info(url.toLocalFile());
    const bool application = startsApplication(url);
    QString iconName;
    QString displayName = info.fileName();
    if (info.isDir())
    {
        // Match Dolphin, including .directory artwork and special-folder icons.
        iconName = KFileItem(url).iconName();
    }
    else if (desktopEntryFile(info))
    {
        // KDE's reader follows the Desktop Entry rules; a generic INI reader
        // splits a name at its commas.
        const KDesktopFile desktopEntry(shownFile(url));
        displayName = desktopEntry.readName();
        if (displayName.isEmpty())
            displayName = info.completeBaseName();
        iconName = desktopEntry.readIcon();
        if (iconName.isEmpty())
            iconName = QStringLiteral("application-x-executable");
        if (desktopIdentity && application)
        {
            // The file's name as the application's too: one with a space or a
            // '+' (Wine) is the running application's identity by that alone.
            *desktopIdentity = ArchDock::IconEntryIdentity::forApplication(
                info.fileName(), info.fileName());
        }
    }
    else
    {
        iconName = mimeDatabase.mimeTypeForFile(info).iconName();
    }
    QVariantMap entry{
        {QStringLiteral("appId"), entryId},
        {QStringLiteral("panelEntryId"), entryId},
        {QStringLiteral("desktopFileName"), QString{}},
        {QStringLiteral("baseIconName"), iconName},
        {QStringLiteral("iconName"), iconName},
        {QStringLiteral("baseDisplayName"), displayName},
        {QStringLiteral("displayName"), displayName},
        {QStringLiteral("pinned"), true},
        {QStringLiteral("running"), false},
        {QStringLiteral("active"), false},
        {QStringLiteral("minimized"), false},
        {QStringLiteral("windowCount"), 0},
        {QStringLiteral("windowIds"), QStringList{}},
        {QStringLiteral("windowTitles"), QStringList{}},
        {QStringLiteral("isFolder"), info.isDir()},
        {QStringLiteral("startsApplication"), application}};
    entry.insert(
        QStringLiteral("stableIdentity"),
        ArchDock::IconEntryIdentity::forEntry(entry));
    const QVariantMap launcher = DockModel::desktopEntryActions(info.absoluteFilePath());
    // For a widget that has to open a clicked address without Arch Dock.
    entry.insert(QStringLiteral("openedUrl"), openedUrl(entryId).toString(QUrl::FullyEncoded));
    entry.insert(QStringLiteral("canPin"), true);
    entry.insert(QStringLiteral("canNewInstance"), launcher.value(QStringLiteral("canNewInstance")));
    entry.insert(QStringLiteral("desktopActions"), launcher.value(QStringLiteral("desktopActions")));
    entry.insert(QStringLiteral("canOpenWith"), true);
    return entry;
}
}

QVariantList PanelWindow::dockEntries(const QString &panelType) const
{
    return m_dockModel.panelEntries(panelType);
}

// Whether a panel holding its own entries holds an application among them,
// as freePanelEntries shows them: a desktop entry file of an application
// that is there (not a link or a folder shortcut), or an application the
// model knows by the id an older record kept (not a file or folder kept by
// its path).
bool PanelWindow::holdsOwnApplication(const ArchDock::PanelDefinition &definition) const
{
    for (const QString &entryId : definition.content.canonicalEntryOrder())
    {
        if (!ArchDock::PanelContent::isUrlEntryId(entryId))
        {
            if (!entryId.startsWith(QStringLiteral("file:")) && !m_dockModel.applicationEntry(entryId).isEmpty())
            {
                return true;
            }
            continue;
        }
        const QUrl url = QUrl::fromEncoded(entryId.mid(9).toUtf8());
        if (!url.isLocalFile())
        {
            continue;
        }
        const QFileInfo info(shownFile(url));
        if (desktopEntryFile(info) && ArchDock::NetworkDrives::pathExists(info.filePath()) && info.isFile()
            && KDesktopFile(info.absoluteFilePath()).hasApplicationType())
        {
            return true;
        }
    }
    return false;
}

bool PanelWindow::holdsOwnDesktopFile(const ArchDock::PanelDefinition &definition)
{
    const QStringList entryIds = definition.content.canonicalEntryOrder();
    return definition.holdsOwnEntries()
        && std::any_of(entryIds.cbegin(), entryIds.cend(), [](const QString &entryId)
        {
            return ArchDock::PanelContent::isUrlEntryId(entryId)
                && desktopEntryFile(QFileInfo(QUrl::fromEncoded(entryId.mid(9).toUtf8()).toLocalFile()));
        });
}

// The content of a panel that holds its own entries (a free panel, or an
// Empty edge panel): `empty` and `launcher` show the panel's own ordered
// entries and never an open application, `tasks` shows running
// applications, and `hybrid` shows the panel's entries with running-only
// applications after them. A running instance of a pinned desktop entry is
// merged into that entry: the entry keeps its own identity, label and glyph,
// gains the running state, and carries the application id under
// `runningAppId` so window actions reach the application model.
QVariantList PanelWindow::freePanelEntries(
    const ArchDock::PanelDefinition &definition) const
{
    QVariantList entries;
    const QString contentType = definition.content.type;

    QHash<QString, int> panelIndexByIdentity;
    if (contentType != QStringLiteral("tasks"))
    {
        QMimeDatabase mimeDatabase;
        for (const QString &entryId : definition.content.canonicalEntryOrder())
        {
            if (ArchDock::PanelContent::isUrlEntryId(entryId))
            {
                const QUrl url = QUrl::fromEncoded(entryId.mid(9).toUtf8());
                if (!url.isLocalFile() || !shownFileThere(url))
                {
                    continue;
                }
                QString desktopIdentity;
                QVariantMap entry = freeUrlEntry(
                    url, entryId, mimeDatabase, &desktopIdentity);
                if (!desktopIdentity.isEmpty())
                {
                    panelIndexByIdentity.insert(desktopIdentity, entries.size());
                }
                entries.append(entry);
                continue;
            }
            QVariantMap entry = m_dockModel.applicationEntry(entryId);
            if (entry.isEmpty())
            {
                continue;
            }
            entry.insert(QStringLiteral("pinned"), true);
            entry.insert(QStringLiteral("panelEntryId"), entryId);
            panelIndexByIdentity.insert(
                entry.value(QStringLiteral("stableIdentity")).toString(),
                entries.size());
            entries.append(entry);
        }
    }

    if (contentType == QStringLiteral("tasks") || contentType == QStringLiteral("hybrid"))
    {
        static const QStringList runningStateKeys{
            QStringLiteral("running"),
            QStringLiteral("active"),
            QStringLiteral("minimized"),
            QStringLiteral("windowCount"),
            QStringLiteral("windowIds"),
            QStringLiteral("windowTitles"),
            QStringLiteral("windowPreviews"),
        };
        for (const QVariant &value : m_dockModel.panelEntries(QStringLiteral("tasks")))
        {
            QVariantMap running = value.toMap();
            const auto merged = panelIndexByIdentity.constFind(
                running.value(QStringLiteral("stableIdentity")).toString());
            if (merged != panelIndexByIdentity.cend())
            {
                QVariantMap target = entries.at(*merged).toMap();
                for (const QString &key : runningStateKeys)
                {
                    target.insert(key, running.value(key));
                }
                target.insert(
                    QStringLiteral("runningAppId"),
                    running.value(QStringLiteral("appId")));
                entries[*merged] = target;
                continue;
            }
            running.insert(QStringLiteral("pinned"), false);
            running.insert(QStringLiteral("panelEntryId"), QString{});
            entries.append(running);
        }
    }
    return entries;
}

QVariantList PanelWindow::contentEntries(const ArchDock::PanelDefinition &definition) const
{
    return definition.holdsOwnEntries() ? freePanelEntries(definition)
                                        : m_dockModel.panelEntries(definition.content.type);
}

QVariantList PanelWindow::dockEntriesForPanel(const QString &panelId,
                                              const QString &panelType) const
{
    QVariantList entries;
    const std::optional<ArchDock::PanelDefinition> definition =
        runtimePanelDefinition(panelId);
    if (definition && definition->holdsOwnEntries())
    {
        // A free host's applet stores `panelType=empty` as an ownership
        // marker; the record's content type is authoritative for what it
        // shows, so the requested type is deliberately ignored here. An
        // Empty edge panel shows its own entries the same way.
        if (!definition.has_value())
        {
            return entries;
        }
        entries = freePanelEntries(*definition);
    }
    else
    {
        // A desktop preview, or Panel Studio's draft, may show other content
        // than the panel's Plasma widget was set up with.
        const bool previewed = (m_presetAudition &&
            m_presetAudition->previewDefinition(panelId).has_value()) ||
            (m_studioDraft && m_studioDraft->panel.identity.id == panelId);
        entries = m_dockModel.panelEntries(previewed && definition ? definition->content.type : panelType);
    }

    if (!definition.has_value())
    {
        return entries;
    }
    // A title change refetches every entry; the panel's icon style is
    // resolved once for all of them.
    PanelRegistry::IconStyleBatchCache styleCache;
    for (QVariant &value : entries)
    {
        QVariantMap entry = value.toMap();
        const auto overlay = entryOverlay(entry);
        for (auto it = overlay.cbegin(); it != overlay.cend(); ++it) entry.insert(it.key(), it.value());
        if (!definition->content.showBadges) entry[QStringLiteral("badgeText")] = QString{};
        if (!definition->content.showProgress) entry[QStringLiteral("progress")] = -1.0;
        if (!definition->content.showTemporaryStatus) entry[QStringLiteral("temporaryStatus")] = QString{};
        const QString identity = ArchDock::IconEntryIdentity::forEntry(entry);
        entry.insert(QStringLiteral("stableIdentity"), identity);
        entry.insert(
            QStringLiteral("iconPropertiesSupported"),
            ArchDock::IconEntryIdentity::isValid(identity) &&
                entry.value(QStringLiteral("pinned")).toBool());
        const QVariantMap resolution =
            m_panelRegistry.resolveIconEntryOverride(*definition, entry, &styleCache);
        // The style definition travels once per entry, as
        // resolvedIconStyleDefinition below (what the renderer reads first).
        // Its copy inside the resolution doubled every entry refresh on the
        // bus, which panels refetch whenever a window changes.
        QVariantMap compactResolution = resolution;
        compactResolution.remove(QStringLiteral("iconStyleDefinition"));
        entry.insert(QStringLiteral("iconOverrideResolution"), compactResolution);
        entry.insert(
            QStringLiteral("iconOverride"),
            resolution.value(QStringLiteral("override")));
        entry.insert(
            QStringLiteral("iconOverrideApplied"),
            resolution.value(QStringLiteral("overrideApplied")));
        // How a folder's opening shows its contents, from the icon's own
        // override (see setPanelFolderView).
        entry.insert(QStringLiteral("folderView"),
            resolution.value(QStringLiteral("override")).toMap()
                .value(QStringLiteral("extensions")).toMap()
                .value(QStringLiteral("folderView")).toMap());
        entry.insert(
            QStringLiteral("resolvedGlyph"),
            resolution.value(QStringLiteral("resolvedGlyph")));
        entry.insert(
            QStringLiteral("resolvedLabel"),
            resolution.value(QStringLiteral("resolvedLabel")));
        entry.insert(
            QStringLiteral("tileEnabled"),
            resolution.value(QStringLiteral("tileEnabled")));
        entry.insert(
            QStringLiteral("animationProfileReference"),
            resolution.value(QStringLiteral("animationProfileReference")));
        entry.insert(
            QStringLiteral("resolvedIconStyleDefinition"),
            resolution.value(QStringLiteral("iconStyleDefinition")));
        entry.insert(
            QStringLiteral("iconName"),
            resolution.value(QStringLiteral("resolvedGlyph")));
        entry.insert(
            QStringLiteral("displayName"),
            resolution.value(QStringLiteral("resolvedLabel")));
        value = entry;
    }
    entries.append(statusEntriesFor(*definition));
    return ArchDock::PanelContentTransaction::segmentEntries(*definition, entries);
}

std::optional<QVariantMap> PanelWindow::iconEntryForIdentity(
    const QString &panelId,
    const QString &entryIdentity) const
{
    const QString identity = entryIdentity.trimmed();
    if (!ArchDock::IconEntryIdentity::isValid(identity))
    {
        return std::nullopt;
    }
    const std::optional<ArchDock::PanelDefinition> definition =
        m_panelRegistry.panelDefinition(panelId);
    if (!definition.has_value())
    {
        return std::nullopt;
    }
    for (const QVariant &value : dockEntriesForPanel(
             panelId, definition->content.type))
    {
        const QVariantMap entry = value.toMap();
        if (entry.value(QStringLiteral("stableIdentity")).toString() == identity)
        {
            return entry;
        }
    }
    return std::nullopt;
}

QVariantMap PanelWindow::iconOverrideSnapshot(
    const QString &panelId,
    const QVariantMap &entry) const
{
    const std::optional<ArchDock::PanelDefinition> definition =
        m_panelRegistry.panelDefinition(panelId);
    const QString identity = ArchDock::IconEntryIdentity::forEntry(entry);
    if (!definition.has_value() ||
        !ArchDock::IconEntryIdentity::isValid(identity))
    {
        return {
            {QStringLiteral("success"), false},
            {QStringLiteral("status"), QStringLiteral("unavailable")},
            {QStringLiteral("panelId"), panelId},
            {QStringLiteral("entryIdentity"), identity},
            {QStringLiteral("errorCode"),
             definition.has_value()
                 ? QStringLiteral("invalid-entry-identity")
                 : QStringLiteral("panel-not-found")},
        };
    }

    const QVariantMap resolution =
        m_panelRegistry.resolveIconEntryOverride(*definition, entry);
    return {
        {QStringLiteral("success"), true},
        {QStringLiteral("status"), QStringLiteral("loaded")},
        {QStringLiteral("panelId"), panelId},
        {QStringLiteral("revision"),
         QVariant::fromValue<qulonglong>(definition->settingsRevision)},
        {QStringLiteral("entryIdentity"), identity},
        {QStringLiteral("baseGlyph"),
         entry.value(QStringLiteral("baseIconName"),
                     entry.value(QStringLiteral("iconName")))},
        {QStringLiteral("baseLabel"),
         entry.value(QStringLiteral("baseDisplayName"),
                     entry.value(QStringLiteral("displayName")))},
        {QStringLiteral("override"),
         resolution.value(QStringLiteral("override"))},
        {QStringLiteral("resolution"), resolution},
        {QStringLiteral("iconStyles"), m_panelRegistry.iconStyleDefinitions()},
        {QStringLiteral("animationProfiles"),
         m_panelRegistry.animationProfileDefinitions()},
    };
}

QVariantMap PanelWindow::iconOverrideSnapshotForIdentity(
    const QString &panelId,
    const QString &entryIdentity) const
{
    const std::optional<ArchDock::PanelDefinition> definition =
        m_panelRegistry.panelDefinition(panelId);
    const QString identity = entryIdentity.trimmed();
    if (!definition.has_value() ||
        !ArchDock::IconEntryIdentity::isValid(identity))
    {
        return {
            {QStringLiteral("success"), false},
            {QStringLiteral("status"), QStringLiteral("unavailable")},
            {QStringLiteral("panelId"), panelId},
            {QStringLiteral("entryIdentity"), identity},
            {QStringLiteral("errorCode"),
             definition.has_value()
                 ? QStringLiteral("invalid-entry-identity")
                 : QStringLiteral("panel-not-found")},
        };
    }

    const std::optional<QVariantMap> entry = iconEntryForIdentity(
        panelId, identity);
    if (!entry.has_value())
    {
        return {
            {QStringLiteral("success"), false},
            {QStringLiteral("status"), QStringLiteral("unavailable")},
            {QStringLiteral("panelId"), panelId},
            {QStringLiteral("entryIdentity"), identity},
            {QStringLiteral("errorCode"), QStringLiteral("entry-not-found")},
        };
    }
    if (!entry->value(QStringLiteral("iconPropertiesSupported")).toBool())
    {
        return {
            {QStringLiteral("success"), false},
            {QStringLiteral("status"), QStringLiteral("unavailable")},
            {QStringLiteral("panelId"), panelId},
            {QStringLiteral("entryIdentity"), identity},
            {QStringLiteral("errorCode"), QStringLiteral("entry-not-supported")},
        };
    }
    return iconOverrideSnapshot(panelId, *entry);
}

QVariantMap PanelWindow::applyIconOverrideTransaction(
    const QString &panelId,
    qulonglong expectedRevision,
    const QString &entryIdentity,
    const QVariantMap &overrideValues)
{
    // While an update runs nothing is changed (UpdateHold), so the restart
    // that ends it cuts off nothing.
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    return commitIconOverrideTransaction(
        panelId,
        expectedRevision,
        entryIdentity,
        overrideValues,
        false);
}

QVariantMap PanelWindow::resetIconOverrideTransaction(
    const QString &panelId,
    qulonglong expectedRevision,
    const QString &entryIdentity)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    return commitIconOverrideTransaction(
        panelId,
        expectedRevision,
        entryIdentity,
        {},
        true);
}

QString PanelWindow::presetTrialRefusal(const QString &panelId) const
{
    // The trial is kept, and taken back, only on the settings it began with.
    return m_presetAudition && m_presetAudition->previewDefinition(panelId)
        ? tr("A preview is running on this panel. Apply or cancel it in Panel Studio before you change the panel's icons.")
        : QString{};
}

QVariantMap PanelWindow::commitIconOverrideTransaction(
    const QString &panelId,
    qulonglong expectedRevision,
    const QString &entryIdentity,
    const QVariantMap &overrideValues,
    bool reset)
{
    if (profileBusy())
        return profileRefusedChange();
    if (const QString refusal = presetTrialRefusal(panelId); !refusal.isEmpty())
        return {{QStringLiteral("success"), false},
                {QStringLiteral("errorCode"), QStringLiteral("preset-audition-active")},
                {QStringLiteral("errorMessage"), refusal}};

    ArchDock::IconOverrideTransactionOutcome outcome;
    const std::optional<ArchDock::PanelDefinition> current =
        m_panelRegistry.panelDefinition(panelId);
    if (!current.has_value())
    {
        outcome.panelId = panelId;
        outcome.entryIdentity = entryIdentity;
        outcome.expectedRevision = expectedRevision;
        outcome.errorCode = QStringLiteral("panel-not-found");
        outcome.errorMessage = QStringLiteral("the target panel does not exist");
        return outcome.toVariantMap();
    }

    bool currentEntry = false;
    bool iconPropertiesSupported = false;
    QVariantMap entryAfterCommit;
    for (const QVariant &value : dockEntriesForPanel(panelId, current->content.type))
    {
        const QVariantMap entry = value.toMap();
        if (entry.value(QStringLiteral("stableIdentity")).toString() ==
            entryIdentity.trimmed())
        {
            currentEntry = true;
            iconPropertiesSupported = entry.value(
                QStringLiteral("iconPropertiesSupported")).toBool();
            entryAfterCommit = entry;
            break;
        }
    }
    if (!currentEntry)
    {
        outcome.panelId = panelId;
        outcome.entryIdentity = entryIdentity;
        outcome.expectedRevision = expectedRevision;
        outcome.previousRevision = current->settingsRevision;
        outcome.revision = current->settingsRevision;
        outcome.reset = reset;
        outcome.errorCode = QStringLiteral("entry-not-found");
        outcome.errorMessage = QStringLiteral(
            "the target entry is no longer present on this panel");
        return outcome.toVariantMap();
    }
    if (!iconPropertiesSupported)
    {
        outcome.panelId = panelId;
        outcome.entryIdentity = entryIdentity;
        outcome.expectedRevision = expectedRevision;
        outcome.previousRevision = current->settingsRevision;
        outcome.revision = current->settingsRevision;
        outcome.reset = reset;
        outcome.errorCode = QStringLiteral("entry-not-supported");
        outcome.errorMessage = QStringLiteral(
            "running-only or transient entries cannot store icon properties");
        return outcome.toVariantMap();
    }

    const auto draft = ArchDock::IconOverrideTransaction::prepare(
        *current,
        {panelId,
         expectedRevision,
         entryIdentity,
         overrideValues,
         reset,
         ArchDock::IconOverrideTransaction::formerIdentity(*current, entryAfterCommit)},
        &outcome,
        [this](const QString &styleReference)
        {
            const QVariantMap style =
                m_panelRegistry.iconStyleDefinition(styleReference);
            return style.value(QStringLiteral("selectionStatus")).toString() ==
                    QStringLiteral("selected") &&
                style.value(QStringLiteral("resolvedStyleId")).toString() ==
                    styleReference;
        });
    if (!draft.has_value())
    {
        return outcome.toVariantMap();
    }

    QString persistenceError;
    if (!m_panelRegistry.persistPanelDefinitionTransaction(
            draft->previousPanel,
            draft->candidatePanel,
            m_settings.transactionSnapshot(),
            &persistenceError))
    {
        const std::optional<ArchDock::PanelDefinition> latest =
            m_panelRegistry.panelDefinition(panelId);
        const bool conflict = latest.has_value() &&
            latest->settingsRevision != expectedRevision;
        outcome.status = conflict
            ? ArchDock::IconOverrideTransactionStatus::RevisionConflict
            : ArchDock::IconOverrideTransactionStatus::PersistenceFailed;
        outcome.errorCode = conflict
            ? QStringLiteral("stale-revision")
            : QStringLiteral("persistence-failed");
        outcome.errorMessage = persistenceError;
        return outcome.toVariantMap();
    }

    outcome.status = ArchDock::IconOverrideTransactionStatus::Succeeded;
    outcome.revision = draft->candidatePanel.settingsRevision;
    m_panelRegistry.notifyPanelSettingsTransactionAdopted(false);
    QVariantMap result = outcome.toVariantMap();
    for (const QVariant &value : dockEntriesForPanel(
             panelId, draft->candidatePanel.content.type))
    {
        const QVariantMap entry = value.toMap();
        if (entry.value(QStringLiteral("stableIdentity")).toString() ==
            entryIdentity.trimmed())
        {
            entryAfterCommit = entry;
            break;
        }
    }
    result.insert(
        QStringLiteral("resolution"),
        entryAfterCommit.value(QStringLiteral("iconOverrideResolution")));
    return result;
}

bool PanelWindow::activateDockEntry(const QString &appId)
{
    if (appId.startsWith(QStringLiteral("status:"))) return false;
    if (appId.startsWith(QStringLiteral("free-url:")))
    {
        return m_dockModel.openUrl(openedUrl(appId));
    }
    return m_dockModel.activateApplication(appId);
}

// A short launch status on the entry's overlay, keyed by its desktop file.
void PanelWindow::showLaunchStatus(const QString &appId, const QString &text)
{
    for (const auto &value : m_dockModel.panelEntries(QStringLiteral("hybrid")))
    {
        const auto entry = value.toMap();
        if (entry.value(QStringLiteral("appId")).toString() != appId) continue;
        QString desktop = entry.value(QStringLiteral("desktopFileName"), appId).toString();
        if (!desktop.endsWith(QStringLiteral(".desktop"))) desktop += QStringLiteral(".desktop");
        m_overlayModel.setTemporaryStatus(QFileInfo(desktop).fileName(), text);
    }
}

// The same activation as activateDockEntry, but reporting what happened.
//
// `succeeded` means a file or URL entry was handed to its opener, or, for a
// D-Bus caller, that KDE's launcher started the application: that reply waits
// for the launcher. `requested` means the activation was handed on and cannot
// be confirmed: a window raise goes to the compositor, which does not report
// back, and a direct (non-D-Bus) caller's application start, whose later
// failure shows as a "Launch failed" status. The caller must not treat it as
// success. `failed` means the entry could not be launched (unknown entry,
// missing program, untrusted desktop file, or the launcher's error). The
// bool-returning activateDockEntry is unchanged, so existing callers keep
// their exact contract.
QVariantMap PanelWindow::activateDockEntryOutcome(const QString &appId)
{
    QVariantMap result;
    result.insert(QStringLiteral("appId"), appId);
    result.insert(QStringLiteral("reason"), QString{});
    if (appId.startsWith(QStringLiteral("status:")))
        return {{QStringLiteral("outcome"), QStringLiteral("failed")},
                {QStringLiteral("reason"), QStringLiteral("informational-entry")}};

    if (appId.startsWith(QStringLiteral("free-url:")))
    {
        const QUrl url = QUrl::fromEncoded(appId.mid(9).toUtf8());
        const bool opened = m_dockModel.openUrl(openedUrl(appId));
        result.insert(QStringLiteral("outcome"),
                      opened ? QStringLiteral("succeeded")
                             : QStringLiteral("failed"));
        if (!opened)
        {
            result.insert(QStringLiteral("reason"),
                          QStringLiteral("no-url-handler"));
        }
        if (startsApplication(url))
            m_overlayModel.setTemporaryStatus(QFileInfo(url.toLocalFile()).fileName(),
                opened ? tr("Launch request accepted") : tr("Launch request failed"));
        return result;
    }

    QString status;
    switch (m_dockModel.activateApplicationOutcome(appId))
    {
    case DockModel::ActivationOutcome::LaunchRequested:
        // A pinned file or folder is handed to its opener, which reports no
        // start: the caller would wait for one until its call times out.
        if (appId.startsWith(QStringLiteral("file:")))
        {
            result.insert(QStringLiteral("outcome"), QStringLiteral("succeeded"));
            break;
        }
        // KDE's launcher starts the program asynchronously. A D-Bus caller
        // gets its answer when the launcher reports (DockModel::launchFinished,
        // handled in the constructor): "succeeded" only for a start that
        // happened. A direct caller gets "requested" now.
        if (calledFromDBus())
        {
            setDelayedReply(true);
            m_pendingLaunchReplies[appId].append(message());
            return {};
        }
        result.insert(QStringLiteral("outcome"), QStringLiteral("requested"));
        result.insert(QStringLiteral("reason"), QStringLiteral("launch-requested"));
        break;
    case DockModel::ActivationOutcome::ActivationRequested:
        result.insert(QStringLiteral("outcome"), QStringLiteral("requested"));
        result.insert(QStringLiteral("reason"),
                      QStringLiteral("activation-not-verifiable"));
        break;
    case DockModel::ActivationOutcome::Failed:
        result.insert(QStringLiteral("outcome"), QStringLiteral("failed"));
        result.insert(QStringLiteral("reason"),
                      QStringLiteral("launch-failed"));
        status = tr("Launch failed");
        break;
    case DockModel::ActivationOutcome::UnknownEntry:
        result.insert(QStringLiteral("outcome"), QStringLiteral("failed"));
        result.insert(QStringLiteral("reason"),
                      QStringLiteral("unknown-entry"));
        status = tr("Launch failed");
        break;
    }
    if (!status.isEmpty())
    {
        showLaunchStatus(appId, status);
    }
    return result;
}

bool PanelWindow::activateDockWindow(const QString &appId, const QString &windowId)
{
    if (appId.startsWith(QStringLiteral("status:"))) return false;
    return m_dockModel.activateApplicationWindow(appId, windowId);
}

bool PanelWindow::requestDockWindowAction(
    const QString &appId, const QString &windowId, const QString &action)
{
    if (appId.startsWith(QStringLiteral("status:"))) return false;
    return m_dockModel.requestApplicationWindowAction(appId, windowId, action);
}

// The file or address behind an entry the panel holds, empty for any other. A
// panel of Plasma's that Arch Dock has no record of, as earlier Add Panel
// entries left them, holds the applications every panel shares.
QUrl PanelWindow::dockEntryUrl(const QString &panelId, const QString &appId) const
{
    if (appId.startsWith(QStringLiteral("status:"))) return {};
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    const QVariantList entries =
        dockEntriesForPanel(panelId, definition ? definition->content.type : QStringLiteral("hybrid"));
    const bool held = std::any_of(entries.cbegin(), entries.cend(), [&](const QVariant &entry)
        { return entry.toMap().value(QStringLiteral("appId")).toString() == appId; });
    if (!held)
    {
        return {};
    }
    if (ArchDock::PanelContent::isUrlEntryId(appId))
    {
        return openedUrl(appId);
    }
    const QString path = appId.startsWith(QStringLiteral("file:"))
        ? appId.mid(5) : m_dockModel.desktopFileForApplication(appId);
    return path.isEmpty() ? QUrl{} : QUrl::fromLocalFile(path);
}

bool PanelWindow::launchDockEntry(
    const QString &panelId, const QString &appId, const QString &desktopAction)
{
    return m_dockModel.launchDesktopEntry(dockEntryUrl(panelId, appId).toLocalFile(), desktopAction);
}

bool PanelWindow::openDockEntryWith(const QString &panelId, const QString &appId)
{
    return m_dockModel.openUrlWith(dockEntryUrl(panelId, appId));
}

bool PanelWindow::minimizeDockEntry(const QString &appId)
{
    if (appId.startsWith(QStringLiteral("status:"))) return false;
    return m_dockModel.minimizeApplication(appId);
}

bool PanelWindow::closeDockEntry(const QString &appId)
{
    if (appId.startsWith(QStringLiteral("status:"))) return false;
    return m_dockModel.closeApplication(appId);
}

bool PanelWindow::closeAllDockEntry(const QString &appId)
{
    if (appId.startsWith(QStringLiteral("status:"))) return false;
    return m_dockModel.closeAllApplication(appId);
}

bool PanelWindow::togglePinnedDockEntry(const QString &appId)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    return m_dockModel.togglePinnedApplication(appId);
}

bool PanelWindow::moveDockEntryBefore(const QString &appId, const QString &beforeAppId)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    // Free entries are panel-specific and reorder through
    // movePanelEntryBefore; the shared application model cannot order them
    // and must never receive them.
    if (ArchDock::PanelContent::isUrlEntryId(appId) ||
        ArchDock::PanelContent::isUrlEntryId(beforeAppId))
    {
        return false;
    }
    return m_dockModel.moveApplicationBefore(appId, beforeAppId);
}

bool PanelWindow::pinDockUrl(const QString &url)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    return pinDockUrls({url});
}

bool PanelWindow::pinDockUrls(const QStringList &urls)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    QList<QUrl> pinned;
    for (const QString &urlString : urls)
    {
        const QUrl url = QUrl::fromUserInput(ArchDock::PanelContent::trimmedAddress(urlString));
        if (url.isValid() && !url.isEmpty())
        {
            pinned.append(url);
        }
    }
    // All of them or none, as on a panel holding its own icons.
    if (!m_dockModel.hasRoomToPin(pinned))
    {
        qWarning() << "The edge panels hold" << m_dockModel.pinnedCount() << "of the at most"
                   << ArchDock::edgePanelIconLimit << "icons they can: not pinned" << urls;
        return false;
    }
    bool pinnedAny = false;
    for (const QUrl &url : std::as_const(pinned))
    {
        pinnedAny = m_dockModel.pinUrl(url) || pinnedAny;
    }
    return pinnedAny;
}

// What is dropped on a panel holding its own entries is added to that panel
// alone; on the other edge panels it joins the launchers they share.
bool PanelWindow::pinPanelUrls(const QString &panelId, const QStringList &urls)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    if (!definition || !definition->holdsOwnEntries())
    {
        return pinDockUrls(urls);
    }
    return addPanelEntries(panelId, urls);
}

bool PanelWindow::removePanelContent(const QString &panelId, const QString &entryId)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    if (!definition || !definition->holdsOwnEntries())
    {
        return false;
    }
    return removePanelEntry(panelId, entryId);
}

bool PanelWindow::commitPanelContentTransaction(
    const QString &panelId,
    const ArchDock::PanelContentRequest &request)
{
    if (profileBusy() || !presetTrialRefusal(panelId).isEmpty()) return false;

    const std::optional<ArchDock::PanelDefinition> current =
        m_panelRegistry.panelDefinition(panelId);
    if (!current.has_value())
    {
        return false;
    }
    ArchDock::PanelContentOutcome outcome;
    ArchDock::PanelContentRequest drawnRequest = request;
    drawnRequest.seenTrackFactor = seenRoomFactor(*current);
    const std::optional<ArchDock::PanelDefinition> candidate =
        ArchDock::PanelContentTransaction::prepare(*current, drawnRequest, &outcome);
    if (!outcome.success)
    {
        qWarning().noquote() << "Arch Dock panel content"
                             << ArchDock::PanelContentTransaction::operationName(
                                    request.operation)
                             << "refused for" << panelId << outcome.errorCode
                             << outcome.errorMessage;
        return false;
    }
    if (!candidate.has_value())
    {
        // Valid but nothing to change: no revision is spent.
        return true;
    }
    QString persistenceError;
    if (!m_panelRegistry.persistPanelDefinitionTransaction(
            *current, *candidate, m_settings.transactionSnapshot(), &persistenceError))
    {
        qWarning().noquote() << "Arch Dock panel content" << panelId
                             << "could not be persisted:" << persistenceError;
        return false;
    }
    m_panelRegistry.notifyPanelSettingsTransactionAdopted(false);
    return true;
}

QVariantMap PanelWindow::panelIconRoom(const QString &panelId) const
{
    const std::optional<ArchDock::PanelDefinition> definition = m_panelRegistry.panelDefinition(panelId);
    if (!definition)
        return {{QStringLiteral("success"), false}, {QStringLiteral("errorCode"), QStringLiteral("panel-not-found")}};
    const int count = definition->holdsOwnEntries() ? ArchDock::panelIconCount(*definition)
                                                    : m_dockModel.pinnedCount();
    // As it is now, and the size it may change to, as Panel Studio's limits.
    const double seen = seenRoomFactor(*definition);
    const double resized = predictedSeenRoom(*definition);
    const auto capacity = ArchDock::panelIconCapacity(*definition, seen);
    const auto radius = ArchDock::panelMinimumRadius(*definition, resized);
    const auto size = ArchDock::panelMaximumIconSize(*definition, resized);
    return {{QStringLiteral("success"), true},
            {QStringLiteral("capacity"), capacity ? *capacity : -1},
            {QStringLiteral("count"), count},
            {QStringLiteral("seen"), seen},
            {QStringLiteral("minimumRadius"), radius ? *radius : -1},
            {QStringLiteral("maximumIconSize"), size ? *size : -1},
            {QStringLiteral("changeRefusal"), profileBusy() ? profileRefusal() : presetTrialRefusal(panelId)},
            {QStringLiteral("updateRefusal"), ArchDock::Updates::UpdateHold::held()
                 ? ArchDock::Updates::UpdateHold::refusal() : QString{}}};
}

bool PanelWindow::addPanelEntries(const QString &panelId, const QStringList &entries)
{
    return addOwnEntries(panelId, entries, false);
}

bool PanelWindow::addOwnEntries(const QString &panelId, const QStringList &entries, bool forSeat)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    ArchDock::PanelContentRequest request;
    request.operation = ArchDock::PanelContentOperation::Add;
    request.forSeat = forSeat;
    for (const QString &item : entries)
    {
        const QString trimmed = ArchDock::PanelContent::trimmedAddress(item);
        if (trimmed.isEmpty())
        {
            continue;
        }
        QUrl url;
        if (ArchDock::PanelContent::isUrlEntryId(trimmed))
        {
            url = QUrl::fromEncoded(trimmed.mid(9).toUtf8());
        }
        else if (trimmed.contains(QStringLiteral("://")) ||
                 trimmed.startsWith(QLatin1Char('/')))
        {
            url = QUrl::fromUserInput(trimmed);
        }
        else
        {
            // An application id is pinned to the panel as its desktop entry,
            // so the panel owns a plain local file rather than a reference
            // into the shared model.
            const QString desktopFile = m_dockModel.desktopFileForApplication(trimmed);
            if (desktopFile.isEmpty())
            {
                continue;
            }
            url = QUrl::fromLocalFile(desktopFile);
        }
        if (!url.isLocalFile() || !ArchDock::NetworkDrives::pathExists(url.toLocalFile()))
        {
            continue;
        }
        request.urls.append(ArchDock::PanelContent::trimmedAddress(url.toString()));
    }
    if (request.urls.isEmpty())
    {
        return false;
    }
    return commitPanelContentTransaction(panelId, request);
}

bool PanelWindow::setPanelDecorationSeat(const QString &panelId, const QString &entryId)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    if (!definition || !presetTrialRefusal(panelId).isEmpty())
        return false;
    // Only an icon this panel shows can sit there: another's id would leave
    // the seat empty.
    const QString seated = entryId.trimmed();
    if (!seated.isEmpty())
    {
        const QVariantList entries = contentEntries(*definition);
        if (std::none_of(entries.cbegin(), entries.cend(), [&seated](const QVariant &value)
                         { return value.toMap().value(QStringLiteral("appId")).toString() == seated; }))
            return false;
    }
    QVariantMap values{{QStringLiteral("panelDecorationSeat"), seated}};
    // An icon leaving the seat goes back to the row: a full panel grows to
    // hold it there.
    ArchDock::PanelDefinition freed = *definition;
    freed.surface.parameters3D.insert(values);
    const double seen = seenRoomFactor(*definition);
    ArchDock::growPanelToFitIcons(*definition, freed, seen, seen);
    if (freed.layout.radius != definition->layout.radius)
        values.insert(QStringLiteral("layoutRadius"), freed.layout.radius);
    const QVariantMap result =
        applyPanelSettingsTransaction(panelId, definition->settingsRevision, values, {});
    return result.value(QStringLiteral("success")).toBool();
}

bool PanelWindow::setPanelDecorationHandle(const QString &panelId, const QString &place)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    if (!definition || !presetTrialRefusal(panelId).isEmpty())
        return false;
    const QString wanted = place.trimmed();
    QVariantMap values;
    if (wanted == QStringLiteral("start") || wanted == QStringLiteral("end"))
    {
        values.insert(QStringLiteral("panelDecorationHandleSide"), wanted);
    }
    else
    {
        bool number = false;
        const double along = wanted.toDouble(&number);
        if (!number || !(along > 0.0 && along < 1.0))
            return false;
        values.insert(QStringLiteral("panelDecorationHandlePlace"), along);
    }
    if (!applyPanelSettingsTransaction(panelId, definition->settingsRevision, values, {})
             .value(QStringLiteral("success")).toBool())
        return false;
    emit panelDecorationHandleSet(panelId, values.firstKey());
    return true;
}

bool PanelWindow::seatPanelUrl(const QString &panelId, const QString &url)
{
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    const QUrl parsed = QUrl::fromUserInput(ArchDock::PanelContent::trimmedAddress(url));
    if (!definition || !parsed.isValid() || parsed.isEmpty() || !presetTrialRefusal(panelId).isEmpty())
        return false;
    // A panel of open applications alone has no icons of its own: one that
    // is open can sit there, and nothing is added for anything else.
    if (definition->content.type == QStringLiteral("tasks"))
    {
        const QString openId = m_dockModel.applicationIdForUrl(parsed);
        return !openId.isEmpty() && setPanelDecorationSeat(panelId, openId);
    }
    // On the panel first (already there, it stays as it is), then in the
    // seat, by the id the panel knows it by.
    const QString address = ArchDock::PanelContent::trimmedAddress(parsed.toString());
    const bool added = definition->holdsOwnEntries() ? addOwnEntries(panelId, {address}, true)
                                                     : pinPanelUrls(panelId, {address});
    if (!added)
        return false;
    const QString entryId = definition->holdsOwnEntries()
        ? ArchDock::PanelContent::urlEntryId(address)
        : m_dockModel.applicationIdForUrl(parsed);
    return !entryId.isEmpty() && setPanelDecorationSeat(panelId, entryId);
}

bool PanelWindow::removePanelEntry(const QString &panelId, const QString &entryId)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    ArchDock::PanelContentRequest request;
    request.operation = ArchDock::PanelContentOperation::Remove;
    request.entryId = entryId;
    return commitPanelContentTransaction(panelId, request);
}

bool PanelWindow::movePanelEntryBefore(const QString &panelId,
                                       const QString &entryId,
                                       const QString &beforeEntryId)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    if (!definition)
        return false;
    if (!definition->holdsOwnEntries())
    {
        QHash<QString, QString> owners;
        for (const auto &value : dockEntriesForPanel(panelId, definition->content.type))
        {
            const auto entry = value.toMap();
            owners.insert(entry.value(QStringLiteral("appId")).toString(),
                entry.value(QStringLiteral("segmentId")).toString());
        }
        if (!owners.contains(entryId) || (!beforeEntryId.isEmpty() &&
            (!owners.contains(beforeEntryId) || owners.value(entryId) != owners.value(beforeEntryId))))
            return false;
        return m_dockModel.moveApplicationBefore(entryId, beforeEntryId);
    }
    ArchDock::PanelContentRequest request;
    request.operation = ArchDock::PanelContentOperation::MoveBefore;
    request.entryId = entryId;
    request.beforeEntryId = beforeEntryId;
    return commitPanelContentTransaction(panelId, request);
}

bool PanelWindow::setPanelEntryOrder(const QString &panelId, const QStringList &entryIds)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    ArchDock::PanelContentRequest request;
    request.operation = ArchDock::PanelContentOperation::SetOrder;
    request.order = entryIds;
    return commitPanelContentTransaction(panelId, request);
}

QStringList PanelWindow::panelEntryOrder(const QString &panelId) const
{
    const std::optional<ArchDock::PanelDefinition> definition =
        m_panelRegistry.panelDefinition(panelId);
    return definition.has_value()
        ? definition->content.canonicalEntryOrder()
        : QStringList{};
}

QVariantList PanelWindow::dockFolderEntries(const QString &appId) const
{
    QVariantList entries = m_dockModel.folderEntriesForApplication(appId);
    for (QVariant &entry : entries)
    {
        QVariantMap value = entry.toMap();
        value.insert(QStringLiteral("url"), value.value(QStringLiteral("url")).toUrl().toString());
        entry = value;
    }
    return entries;
}

QUrl PanelWindow::panelFolderUrl(const QString &panelId, const QString &appId) const
{
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    if (!definition)
        return {};
    for (const auto &value : dockEntriesForPanel(panelId, definition->content.type))
    {
        if (value.toMap().value(QStringLiteral("appId")).toString() != appId)
            continue;
        if (ArchDock::PanelContent::isUrlEntryId(appId))
            return QUrl::fromEncoded(ArchDock::PanelContent::urlFromEntryId(appId).toUtf8());
        return m_dockModel.urlForApplicationId(appId);
    }
    return {};
}

namespace
{
QString folderPreviewsFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/folder-previews");
}

// A changed, renamed or deleted file leaves its thumbnail behind, so only
// the newest are kept, many more than one folder shows. One still wanted is
// made again.
void dropOldFolderPreviews()
{
    constexpr qsizetype kept = 1000;
    const QFileInfoList newestFirst = QDir(folderPreviewsFolder())
        .entryInfoList({QStringLiteral("*.png")}, QDir::Files, QDir::Time);
    for (qsizetype index = kept; index < newestFirst.size(); ++index)
        QFile::remove(newestFirst.at(index).absoluteFilePath());
}

// Where a child's thumbnail is kept: by its address, date and size, so a
// changed file gets a new one.
QString folderPreviewPath(const QVariantMap &child)
{
    const QByteArray key = QCryptographicHash::hash(
        (child.value(QStringLiteral("url")).toString() + QLatin1Char('|')
         + QString::number(child.value(QStringLiteral("modified")).toLongLong()) + QLatin1Char('|')
         + QString::number(child.value(QStringLiteral("size")).toLongLong())).toUtf8(),
        QCryptographicHash::Sha1).toHex();
    return folderPreviewsFolder() + QLatin1Char('/') + QString::fromLatin1(key) + QStringLiteral(".png");
}

// Whether the thumbnail is there. An empty file, as a full disk leaves one,
// is none.
bool folderPreviewMade(const QString &path)
{
    return QFileInfo(path).size() > 0;
}

// The order the folder's icon asks for (Icons > Sort By), folders first
// unless told otherwise.
ArchDock::FolderOrder folderOrder(const QVariantMap &view)
{
    return {view.value(QStringLiteral("sort"), QStringLiteral("name")).toString(),
            view.value(QStringLiteral("descending")).toBool(),
            view.value(QStringLiteral("foldersFirst"), true).toBool()};
}
}

QVariantMap PanelWindow::panelFolderEntry(const QString &panelId, const QString &appId) const
{
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    if (!definition)
        return {};
    for (const auto &value : dockEntriesForPanel(panelId, definition->content.type))
        if (value.toMap().value(QStringLiteral("appId")).toString() == appId)
            return value.toMap();
    return {};
}

QVariantMap PanelWindow::panelFolderSnapshot(const QString &panelId, const QString &appId) const
{
    const QUrl folder = panelFolderUrl(panelId, appId);
    // In the order the folder's icon asks for, and with the children's
    // thumbnails for pictures when it asks for previews and they are made
    // already.
    const QVariantMap view = panelFolderEntry(panelId, appId).value(QStringLiteral("folderView")).toMap();
    QVariantMap result = ArchDock::FolderContentModel::snapshot(folder, folderOrder(view));
    if (folder.isEmpty())
        result[QStringLiteral("errorCode")] = QStringLiteral("folder-entry-unavailable");
    const bool previews = view.value(QStringLiteral("previews")).toBool();
    QVariantList entries = result.value(QStringLiteral("entries")).toList();
    int pending = 0;
    if (previews)
        for (QVariant &value : entries)
        {
            QVariantMap child = value.toMap();
            if (child.value(QStringLiteral("isDirectory")).toBool() || !child.value(QStringLiteral("selectable")).toBool())
                continue;
            const QString path = folderPreviewPath(child);
            if (folderPreviewMade(path))
            {
                child.insert(QStringLiteral("iconName"), path);
                child.insert(QStringLiteral("preview"), true);
            }
            else
                ++pending;
            value = child;
        }
    result.insert(QStringLiteral("entries"), entries);
    result.insert(QStringLiteral("previewsPending"), pending);
    result.insert(QStringLiteral("folderView"), view);
    result.insert(QStringLiteral("panelId"), panelId);
    result.insert(QStringLiteral("appId"), appId);
    // Where the other free panels are drawn: the folder's opening keeps
    // clear of them.
    result.insert(QStringLiteral("freePanelAreas"), freePanelAreas(panelId));
    return result;
}

QVariantMap PanelWindow::setPanelFolderView(const QString &panelId, const QString &appId, const QVariantMap &values)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const QVariantMap entry = panelFolderEntry(panelId, appId);
    const QString identity = entry.value(QStringLiteral("stableIdentity")).toString();
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    if (identity.isEmpty() || !definition)
        return {{QStringLiteral("success"), false}, {QStringLiteral("errorCode"), QStringLiteral("entry-not-found")}};
    // Into the icon's own override, beside whatever else it holds.
    QVariantMap override = entry.value(QStringLiteral("iconOverride")).toMap();
    QVariantMap extensions = override.value(QStringLiteral("extensions")).toMap();
    QVariantMap view = extensions.value(QStringLiteral("folderView")).toMap();
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        view.insert(it.key(), it.value());
    extensions.insert(QStringLiteral("folderView"), view);
    override.insert(QStringLiteral("extensions"), extensions);
    return commitIconOverrideTransaction(panelId, definition->settingsRevision, identity, override, false);
}

bool PanelWindow::requestFolderPreviews(const QString &panelId, const QString &appId)
{
    const QUrl folder = panelFolderUrl(panelId, appId);
    if (folder.isEmpty())
        return false;
    QDir().mkpath(folderPreviewsFolder());
    dropOldFolderPreviews();
    // For the children the opening shows.
    const QVariantMap view = panelFolderEntry(panelId, appId).value(QStringLiteral("folderView")).toMap();
    const QVariantList entries = ArchDock::FolderContentModel::snapshot(folder, folderOrder(view))
        .value(QStringLiteral("entries")).toList();
    KFileItemList items;
    QHash<QUrl, QString> paths;
    for (const QVariant &value : entries)
    {
        const QVariantMap child = value.toMap();
        if (child.value(QStringLiteral("isDirectory")).toBool() || !child.value(QStringLiteral("selectable")).toBool())
            continue;
        const QString path = folderPreviewPath(child);
        if (folderPreviewMade(path))
            continue;
        const QUrl url(child.value(QStringLiteral("url")).toString());
        items.append(KFileItem(url));
        paths.insert(url, path);
    }
    if (items.isEmpty())
        return true;
    // KIO makes the thumbnails as Dolphin's previews are made; each is kept
    // as it comes, and the opening asks for its contents again meanwhile.
    KIO::PreviewJob *job = KIO::filePreview(items, QSize(256, 256));
    connect(job, &KIO::PreviewJob::gotPreview, this, [paths](const KFileItem &item, const QPixmap &pixmap)
    {
        const QString path = paths.value(item.url());
        if (path.isEmpty())
            return;
        // Written whole or not at all: a full disk leaves no picture cut
        // short, which would be shown for good.
        QSaveFile file(path);
        if (file.open(QIODevice::WriteOnly) && pixmap.save(&file, "PNG"))
            file.commit();
    });
    job->start();
    return true;
}

QVariantMap PanelWindow::openPanelFolderChild(const QString &panelId, const QString &appId,
                                            const QString &childId)
{
    QVariantMap result{{QStringLiteral("success"), false},
                       {QStringLiteral("status"), QStringLiteral("rejected")},
                       {QStringLiteral("errorCode"), QStringLiteral("folder-entry-unavailable")}};
    const QUrl folder = panelFolderUrl(panelId, appId);
    if (folder.isEmpty())
        return result;
    QString error;
    const QUrl child = ArchDock::FolderContentModel::resolveChild(folder, childId, &error);
    if (child.isEmpty())
    {
        result[QStringLiteral("errorCode")] = error;
        return result;
    }
    auto *job = new KIO::OpenUrlJob(child, this);
    job->setRunExecutables(false);
    job->setShowOpenOrExecuteDialog(false);
    m_dockModel.startWithDialogs(job);
    // Native opening is asynchronous; acceptance is not proof of app startup.
    result[QStringLiteral("success")] = true;
    result[QStringLiteral("status")] = QStringLiteral("accepted");
    result[QStringLiteral("errorCode")] = QString{};
    return result;
}

void PanelWindow::giveActivationToken(const QString &token)
{
    m_dockModel.giveActivationToken(token);
}

bool PanelWindow::openDockUrl(const QString &urlString)
{
    const QUrl url = QUrl::fromUserInput(urlString);
    return url.isValid() && !url.isEmpty() && m_dockModel.openUrl(url);
}
