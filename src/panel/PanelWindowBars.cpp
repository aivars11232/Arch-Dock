// PanelWindow: Arch Dock's own bars. An edge panel whose host is "bar" is
// shown by Arch Dock's bar host (arch-dock-bars) instead of Plasma, so that
// bars can stand side by side on one screen edge. Its record is kept, edited
// and checked as any edge panel's; nothing of it is in Plasma. The bar host
// reads the bars from barHostRecordsJson, is told when they change, and is
// kept running while there are bars.

#include "PanelWindow.h"
#include "PanelWindowHelpers.h"
#include "../model/PanelEdgeSize.h"

#include <KPackage/PackageLoader>
#include <KPluginMetaData>

#include <QCollator>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>

#include <algorithm>
#include "updates/UpdateHold.h"

using PanelWindowHelpers::isNativeDockPanelEdge;
using PanelWindowHelpers::isNativeDockPanelType;

namespace
{
QString edgeName(ArchDock::NativePanelEdge edge)
{
    switch (edge)
    {
    case ArchDock::NativePanelEdge::Top:
        return QStringLiteral("top");
    case ArchDock::NativePanelEdge::Left:
        return QStringLiteral("left");
    case ArchDock::NativePanelEdge::Right:
        return QStringLiteral("right");
    case ArchDock::NativePanelEdge::Bottom:
        break;
    }
    return QStringLiteral("bottom");
}

QString alignmentName(ArchDock::NativePanelAlignment alignment)
{
    switch (alignment)
    {
    case ArchDock::NativePanelAlignment::Start:
        return QStringLiteral("start");
    case ArchDock::NativePanelAlignment::End:
        return QStringLiteral("end");
    case ArchDock::NativePanelAlignment::Center:
        break;
    }
    return QStringLiteral("center");
}

QString lengthModeName(ArchDock::NativePanelLengthMode mode)
{
    switch (mode)
    {
    case ArchDock::NativePanelLengthMode::Fit:
        return QStringLiteral("fit");
    case ArchDock::NativePanelLengthMode::Fill:
        return QStringLiteral("fill");
    case ArchDock::NativePanelLengthMode::Fixed:
        break;
    }
    return QStringLiteral("fixed");
}

QString visibilityModeName(ArchDock::NativePanelVisibilityMode mode)
{
    switch (mode)
    {
    case ArchDock::NativePanelVisibilityMode::AutoHide:
        return QStringLiteral("auto-hide");
    case ArchDock::NativePanelVisibilityMode::Dodge:
        return QStringLiteral("dodge");
    case ArchDock::NativePanelVisibilityMode::Cover:
        return QStringLiteral("cover");
    case ArchDock::NativePanelVisibilityMode::Always:
        break;
    }
    return QStringLiteral("always");
}
}

bool PanelWindow::barHosted(const QString &panelId) const
{
    return m_panelRegistry.panelValue(panelId, QStringLiteral("edgeHost")).toString() == QLatin1String("bar")
        && isNativeDockPanelEdge(m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString());
}

QString PanelWindow::createBar(const QString &edge, const QString &type)
{
    return addBar(edge, type, {}, false);
}

QVariantMap PanelWindow::addEmptyPanel(const QString &edge)
{
    QVariantMap answer = refusedPanel();
    if (answer.isEmpty())
    {
        if (edge.trimmed().toLower() != QLatin1String("free"))
            return addEmptyBar(edge, 0);
        answer = createFreePanel();
        if (answer.value(QStringLiteral("success")).toBool())
            return answer;
        answer.insert(QStringLiteral("message"), tr("Plasma did not add the panel to the desktop. Try again."));
    }
    showNewPanelPage(edge, answer.value(QStringLiteral("message")).toString());
    return answer;
}

QVariantMap PanelWindow::refusedPanel() const
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    return profileBusy() ? profileRefusedChange() : QVariantMap{};
}

QVariantMap PanelWindow::refusedTemplate(const QString &ownershipToken, const QString &edge)
{
    const QVariantMap refusal = refusedPanel();
    if (!refusal.isEmpty() && !m_templatesWaiting.contains(ownershipToken))
    {
        m_templatesWaiting.insert(ownershipToken);
        showNewPanelPage(edge, refusal.value(QStringLiteral("message")).toString());
    }
    return refusal;
}

QVariantMap PanelWindow::createBarFromTemplate(int containmentId, const QString &ownershipToken, const QString &edge)
{
    if (const QVariantMap refusal = refusedTemplate(ownershipToken, edge); !refusal.isEmpty())
        return refusal;

    const QString made = m_templateBars.value(ownershipToken);
    if (!made.isEmpty() && m_panelRegistry.panelIds().contains(made))
        return {{QStringLiteral("success"), true}, {QStringLiteral("panelId"), made}};
    const auto refused = [](const QString &errorCode)
    {
        qWarning().noquote() << "No bar is added from Plasma's Add Panel menu:" << errorCode;
        return QVariantMap{{QStringLiteral("success"), false}, {QStringLiteral("errorCode"), errorCode}};
    };
    const QString action = QStringLiteral("create-bar-") + edge;
    const std::optional<int> screen = isNativeDockPanelEdge(edge)
        ? verifiedFreeTemplateBridgeScreen(containmentId, ownershipToken, action) : std::nullopt;
    if (!screen)
        return refused(QStringLiteral("bridge-not-verified"));
    // It goes first: while it stands it is a panel of Plasma's own, beside
    // which no bar comes to its edge.
    if (removeVerifiedFreeTemplateBridge(containmentId, ownershipToken, action)
        != ArchDock::FreePanelRemovalOutcome::Removed)
        return refused(QStringLiteral("bridge-not-removed"));
    const QVariantMap added = addEmptyBar(edge, *screen);
    if (added.value(QStringLiteral("success")).toBool())
        m_templateBars.insert(ownershipToken, added.value(QStringLiteral("panelId")).toString());
    return added;
}

QVariantMap PanelWindow::addEmptyBar(const QString &edge, int screenIndex)
{
    QString refusal, panelId;
    // A bar comes to stand on the very edge: over a panel there that Plasma
    // holds for Arch Dock. (Bars make room for each other, but not one that
    // fills the edge.)
    const QList<ArchDock::EdgePanel> panels = edgePanels();
    if (std::any_of(panels.cbegin(), panels.cend(), [&](const ArchDock::EdgePanel &panel) {
            return panel.visible && panel.edge == edge.trimmed().toLower() && panel.screenIndex == screenIndex
                && (panel.fills || !barHosted(panel.id));
        }))
        refusal = tr("Another panel already stands on the screen's %1 edge. Remove it first.").arg(edge);
    else
        panelId = addBar(edge, QStringLiteral("empty"),
                         {{QStringLiteral("screen"), screenIndex},
                          {QStringLiteral("screenId"), screenIdForIndex(screenIndex)}},
                         false, &refusal);
    if (!panelId.isEmpty())
    {
        showPanelSettings(panelId);
        return {{QStringLiteral("success"), true}, {QStringLiteral("panelId"), panelId}};
    }
    if (refusal.isEmpty())
        refusal = tr("The panel could not be added. Try again.");
    showNewPanelPage(edge, refusal);
    return {{QStringLiteral("success"), false},
            {QStringLiteral("errorCode"), QStringLiteral("panel-creation-failed")},
            {QStringLiteral("message"), refusal}};
}

QString PanelWindow::addBar(const QString &edge, const QString &type, const QVariantMap &keptScreen,
                            bool broughtBack, QString *refusal)
{
    // While an update runs nothing is changed (UpdateHold), so the restart
    // that ends it cuts off nothing.
    if (ArchDock::Updates::UpdateHold::held())
        return {};
    if (profileBusy()) return {};

    const QString normalizedEdge = edge.trimmed().toLower();
    const QString normalizedType = type.trimmed().toLower();
    if (!isNativeDockPanelEdge(normalizedEdge) || !isNativeDockPanelType(normalizedType))
    {
        return {};
    }
    // A new panel starts on the first screen.
    if (const auto inTheWay = plasmasPanelRefusal(
            {}, normalizedEdge, keptScreen.value(QStringLiteral("screen"), 0).toInt(), true))
    {
        qWarning().noquote() << "No bar is added:" << *inTheWay;
        if (refusal) *refusal = *inTheWay;
        return {};
    }
    notePlasmaPanelNumbers(ArchDock::PanelNumberStore::Kind::Panel);
    const QString panelId = m_panelRegistry.addPanel(normalizedEdge, normalizedType, QStringLiteral("bar"));
    if (panelId.isEmpty())
    {
        return {};
    }
    if (!keptScreen.isEmpty() && !m_panelRegistry.updatePanelChecked(panelId, keptScreen))
    {
        m_panelRegistry.removePanel(panelId);
        return {};
    }
    QString defaultError;
    if (!broughtBack && !applyPresetDefaultsToNewPanel(panelId, &defaultError))
        qWarning() << "Could not apply preset defaults to the new bar" << panelId << defaultError;
    scheduleBarRecordsUpdate();
    return panelId;
}

QString PanelWindow::barHostRecordsJson() const
{
    // Panels that cannot be read are no empty list: a bar host still running
    // keeps its bars as they are.
    if (m_panelRegistry.persistenceBlocked())
        return {};
    // Nor is there one while every screen is off or asleep: Qt then shows a
    // screen without a size, on which no bar can stand. They come back with
    // the screen.
    const QList<QScreen *> screens = QGuiApplication::screens();
    if (std::all_of(screens.cbegin(), screens.cend(), [](const QScreen *screen) { return screen->geometry().isEmpty(); }))
        return {};
    QStringList panelIds = m_panelRegistry.panelIds();
    // A new bar a preset is tried on is shown before it is kept.
    if (m_presetAudition && m_presetAudition->active())
    {
        const QString trial = m_presetAudition->status().value(QStringLiteral("panelId")).toString();
        if (!trial.isEmpty() && !panelIds.contains(trial))
            panelIds.append(trial);
    }
    QJsonArray bars;
    int order = 0;
    for (const QString &panelId : std::as_const(panelIds))
    {
        // As drawn: with Panel Studio's draft or a preview, as the dock in
        // the bar is.
        const auto definition = runtimePanelDefinition(panelId);
        if (!definition || definition->host.kind != ArchDock::PanelHostKind::NativeEdge
            || definition->host.edgeHost != QLatin1String("bar"))
            continue;
        const ArchDock::NativePanelPlacementResult normalized =
            normalizedNativePanelPlacement(*definition, {});
        if (!normalized.placement)
        {
            qWarning() << "Bar" << panelId << "has no placement that can be shown; it is left out.";
            continue;
        }
        const ArchDock::NativePanelPlacement &placement = *normalized.placement;
        // Windows keep clear of a bar that is always shown, unless its settings
        // say otherwise; one that hides keeps no room.
        const bool reserves = placement.reservedSpace == ArchDock::NativePanelReservedSpace::Reserve
            || (placement.reservedSpace == ArchDock::NativePanelReservedSpace::Automatic
                && placement.visibilityMode == ArchDock::NativePanelVisibilityMode::Always);
        // A widget its user removed while a preset is tried on the bar is
        // still in the settings the trial began with.
        const QStringList removed = m_widgetsRemovedInTrials.value(panelId);
        QJsonArray widgets;
        const auto held = ArchDock::Bars::barWidgetsFromEntries(definition->content.barWidgets);
        for (const ArchDock::Bars::BarWidget &widget : held)
        {
            if (removed.contains(widget.key))
                continue;
            if (widget.dock())
            {
                widgets.append(QJsonObject{{QStringLiteral("key"), widget.key}});
                continue;
            }
            QJsonObject listed{{QStringLiteral("key"), widget.key}, {QStringLiteral("plugin"), widget.plugin}};
            const QVariantMap settings = definition->content.barWidgetSettings.value(widget.key).toMap();
            if (!settings.isEmpty())
                listed.insert(QStringLiteral("settings"), QJsonObject::fromVariantMap(settings));
            widgets.append(listed);
        }
        // The dock's groups of icons in the order that is saved, not a
        // draft's or a preview's: the bar host rearranges a bar by it for
        // good, which Cancel could not undo.
        QStringList groups;
        const auto saved = m_panelRegistry.panelDefinition(panelId);
        for (const ArchDock::PanelSegmentDefinition &segment : saved ? saved->segments : definition->segments)
            groups.append(segment.id);
        bars.append(QJsonObject{
            {QStringLiteral("id"), panelId},
            {QStringLiteral("type"), definition->content.type},
            {QStringLiteral("widgets"), widgets},
            {QStringLiteral("groups"), QJsonArray::fromStringList(groups)},
            {QStringLiteral("screen"), definition->host.screenIndex},
            {QStringLiteral("screenId"), definition->host.screenId},
            {QStringLiteral("edge"), edgeName(placement.edge)},
            {QStringLiteral("alignment"), alignmentName(placement.alignment)},
            {QStringLiteral("order"), order++},
            {QStringLiteral("offset"), definition->placement.offset.value_or(0)},
            {QStringLiteral("thickness"), placement.thickness},
            {QStringLiteral("lengthMode"), lengthModeName(placement.lengthMode)},
            {QStringLiteral("fixedLength"), placement.fixedLength},
            {QStringLiteral("minimumLength"), placement.minimumLength},
            {QStringLiteral("maximumLength"), placement.maximumLength},
            {QStringLiteral("floatingMargin"), placement.floatingMargin},
            {QStringLiteral("visibilityMode"), visibilityModeName(placement.visibilityMode)},
            {QStringLiteral("reservesSpace"), reserves},
            {QStringLiteral("visible"), definition->visibility.visible},
            {QStringLiteral("heldShown"), studioHoldsShown(panelId)},
            {QStringLiteral("formerId"), m_formerBarIds.value(panelId)},
        });
    }
    return QString::fromUtf8(QJsonDocument(bars).toJson(QJsonDocument::Compact));
}

bool PanelWindow::showEdgePanelAsBar(const QString &panelId)
{
    // Refused before anything is written while an update holds the settings.
    if (ArchDock::Updates::UpdateHold::held() || profileBusy() || !m_panelRegistry.panelIds().contains(panelId)
        || !isNativeDockPanelEdge(m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString()))
    {
        return false;
    }
    if (const auto refusal = plasmasPanelRefusal(
            panelId, m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString(),
            screenIndexForPanel(panelId), true))
    {
        qWarning().noquote() << "Panel" << panelId << "is not brought back:" << *refusal;
        return false;
    }
    // A panel switched off or removed comes back as it was; only one that
    // has never been a Plasma panel (its recovery never began) becomes a bar.
    QVariantMap changes;
    if (!barHosted(panelId) && nativePanelId(panelId) < 0 && nativeOwnershipToken(panelId).trimmed().isEmpty()
        && m_panelRegistry.panelValue(panelId, QStringLiteral("nativeRecoveryState")).toString() == QLatin1String("idle")
        && !m_panelRegistry.panelValue(panelId, QStringLiteral("visible")).toBool())
    {
        changes.insert(QStringLiteral("edgeHost"), QStringLiteral("bar"));
    }
    // A bar saved with the sizes of the edge it was moved from would come up
    // hundreds of pixels thick.
    const QVariantMap record = m_panelRegistry.panelSnapshot(panelId);
    if ((barHosted(panelId) || !changes.isEmpty()) && ArchDock::sizesNeverTurned(record))
    {
        changes.insert(QStringLiteral("width"), record.value(QStringLiteral("height")));
        changes.insert(QStringLiteral("height"), record.value(QStringLiteral("width")));
    }
    if (!changes.isEmpty() && !m_panelRegistry.updatePanelChecked(panelId, changes))
        return false;
    return setPanelVisible(panelId, true);
}

bool PanelWindow::builtInPanelRemoved(const QString &panelId) const
{
    return m_panelRegistry.isBuiltIn(panelId)
        && !m_panelRegistry.panelValue(panelId, QStringLiteral("visible")).toBool()
        && (barHosted(panelId) || !nativeOwnershipToken(panelId).trimmed().isEmpty()
            || m_panelRegistry.panelValue(panelId, QStringLiteral("nativeRecoveryState")).toString()
                != QLatin1String("idle"));
}

QList<ArchDock::Bars::BarWidget> PanelWindow::barWidgetsOf(const QString &panelId) const
{
    return ArchDock::Bars::barWidgetsFromEntries(
        m_panelRegistry.panelValue(panelId, QStringLiteral("barWidgets")).toStringList());
}

bool PanelWindow::setBarWidgets(const QString &panelId, const QList<ArchDock::Bars::BarWidget> &widgets)
{
    return m_panelRegistry.updatePanelChecked(
        panelId, {{QStringLiteral("barWidgets"), ArchDock::Bars::barWidgetEntries(widgets)}});
}

const QVariantMap &PanelWindow::installedBarWidgets(bool reread) const
{
    if (m_installedBarWidgetsRead && !reread)
        return m_installedBarWidgets;
    m_installedBarWidgetsRead = true;
    m_installedBarWidgets.clear();
    // Plasma's widgets are packages of QML or compiled plugins; Plasma's own
    // widget explorer lists both.
    QList<KPluginMetaData> found = KPackage::PackageLoader::self()->listPackages(QStringLiteral("Plasma/Applet"));
    found += KPluginMetaData::findPlugins(QStringLiteral("plasma/applets"));
    for (const KPluginMetaData &metadata : std::as_const(found))
    {
        const QString plugin = metadata.pluginId();
        // Containments (but the system tray, a widget holding its own),
        // Plasma's private parts, Arch Dock's own and hidden widgets are no
        // widgets to add; nor is one only for the desktop.
        const QString containment = metadata.value(QStringLiteral("X-Plasma-ContainmentType"));
        const QStringList formFactors = metadata.value(QStringLiteral("X-Plasma-FormFactors"), QStringList{});
        const bool panelWidget = formFactors.isEmpty() || formFactors.contains(QLatin1String("panel"))
            || formFactors.contains(QLatin1String("horizontal")) || formFactors.contains(QLatin1String("vertical"));
        // Plasma's widget explorer offers the panel spacer and the margins
        // separator for panels only, though they hide themselves elsewhere.
        const bool panelOnly = plugin == QLatin1String("org.kde.plasma.panelspacer")
            || plugin == QLatin1String("org.kde.plasma.marginsseparator");
        if (!ArchDock::Bars::validWidgetPlugin(plugin) || plugin.startsWith(QLatin1String("org.archdock."))
            || plugin.contains(QLatin1String(".private."))
            || (!containment.isEmpty() && containment != QLatin1String("CustomEmbedded"))
            || (!panelOnly && (metadata.isHidden() || metadata.value(QStringLiteral("NoDisplay"), false))) || !panelWidget
            || m_installedBarWidgets.contains(plugin))
            continue;
        m_installedBarWidgets.insert(plugin, QVariantMap{
            {QStringLiteral("plugin"), plugin},
            {QStringLiteral("name"), metadata.name().isEmpty() ? plugin : metadata.name()},
            {QStringLiteral("icon"), metadata.iconName().isEmpty() ? QStringLiteral("plasma") : metadata.iconName()},
            {QStringLiteral("description"), metadata.description()},
            {QStringLiteral("category"), metadata.category()},
        });
    }
    return m_installedBarWidgets;
}

QVariantList PanelWindow::barWidgetList(const QString &panelId) const
{
    if (!barHosted(panelId))
        return {};
    const QVariantMap &installed = installedBarWidgets();
    const QStringList removed = m_widgetsRemovedInTrials.value(panelId);
    QVariantList list;
    for (const ArchDock::Bars::BarWidget &widget : barWidgetsOf(panelId))
    {
        if (removed.contains(widget.key))
            continue;
        if (widget.dock())
        {
            list.append(QVariantMap{{QStringLiteral("key"), widget.key},
                                    {QStringLiteral("plugin"), QStringLiteral("org.archdock.dock")},
                                    {QStringLiteral("name"), tr("Arch Dock icons")},
                                    {QStringLiteral("icon"), QStringLiteral("org.archdock.ArchDock")}});
            continue;
        }
        QVariantMap entry = installed.value(widget.plugin).toMap();
        if (entry.isEmpty())
            entry = {{QStringLiteral("name"), widget.plugin}, {QStringLiteral("icon"), QStringLiteral("plasma")}};
        entry.insert(QStringLiteral("key"), widget.key);
        entry.insert(QStringLiteral("plugin"), widget.plugin);
        list.append(entry);
    }
    return list;
}

QVariantList PanelWindow::availableBarWidgets() const
{
    QVariantList list;
    const QVariantMap &installed = installedBarWidgets(true);
    for (auto it = installed.cbegin(); it != installed.cend(); ++it)
        list.append(it.value());
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(list.begin(), list.end(), [&collator](const QVariant &left, const QVariant &right)
    {
        return collator.compare(left.toMap().value(QStringLiteral("name")).toString(),
                                right.toMap().value(QStringLiteral("name")).toString()) < 0;
    });
    return list;
}

QString PanelWindow::addBarWidget(const QString &panelId, const QString &plugin, const QString &returningKey)
{
    if (ArchDock::Updates::UpdateHold::held())
        return {};
    if (profileBusy() || !barHosted(panelId))
        return {};
    if (!presetTrialRefusal(panelId).isEmpty())
    {
        // Brought back in the trial it was removed in, a widget is still in
        // the bar's record, at its place: only its removal is let go of.
        const auto removed = m_widgetsRemovedInTrials.find(panelId);
        if (removed == m_widgetsRemovedInTrials.end() || !removed->removeOne(returningKey))
            return {};
        scheduleBarRecordsUpdate();
        return returningKey;
    }
    // The widget may have been installed since the list was read.
    if (!installedBarWidgets().contains(plugin) && !installedBarWidgets(true).contains(plugin))
        return {};
    QList<ArchDock::Bars::BarWidget> widgets = barWidgetsOf(panelId);
    const QString key = ArchDock::Bars::newWidgetKey(widgets);
    widgets.append({key, plugin});
    return setBarWidgets(panelId, widgets) ? key : QString();
}

bool PanelWindow::removeBarWidget(const QString &panelId, const QString &key)
{
    return presetTrialRefusal(panelId).isEmpty() && barWidgetRemoved(panelId, key);
}

bool PanelWindow::moveBarWidget(const QString &panelId, const QString &key, int index)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    if (profileBusy() || !barHosted(panelId) || !presetTrialRefusal(panelId).isEmpty())
        return false;
    QList<ArchDock::Bars::BarWidget> widgets = barWidgetsOf(panelId);
    const auto found = std::find_if(widgets.cbegin(), widgets.cend(),
                                    [&key](const ArchDock::Bars::BarWidget &widget) { return widget.key == key; });
    if (found == widgets.cend())
        return false;
    const qsizetype from = std::distance(widgets.cbegin(), found);
    const qsizetype to = std::clamp<qsizetype>(index, 0, widgets.size() - 1);
    if (from == to)
        return true;
    widgets.move(from, to);
    return setBarWidgets(panelId, widgets);
}

bool PanelWindow::barWidgetRemoved(const QString &panelId, const QString &key)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    if (profileBusy() || !barHosted(panelId) || key == ArchDock::Bars::BarWidget::dockKey())
        return false;
    QList<ArchDock::Bars::BarWidget> widgets = barWidgetsOf(panelId);
    const qsizetype removed = widgets.removeIf([&key](const ArchDock::Bars::BarWidget &widget)
                                               { return widget.key == key; });
    if (removed == 0)
        return false;
    if (!presetTrialRefusal(panelId).isEmpty())
    {
        // The trial is kept only on the settings it began with: the bar host
        // is told now, and the record follows once the trial is over.
        QStringList &waiting = m_widgetsRemovedInTrials[panelId];
        if (!waiting.contains(key))
            waiting.append(key);
        scheduleBarRecordsUpdate();
        return true;
    }
    return setBarWidgets(panelId, widgets);
}

void PanelWindow::takeOutWidgetsRemovedInTrials()
{
    if (ArchDock::Updates::UpdateHold::held() || profileBusy())
        return;
    const QStringList bars = m_widgetsRemovedInTrials.keys();
    for (const QString &panelId : bars)
    {
        if (!presetTrialRefusal(panelId).isEmpty())
            continue;
        const QStringList removed = m_widgetsRemovedInTrials.take(panelId);
        for (const QString &key : removed)
            barWidgetRemoved(panelId, key);
    }
}

QVariantMap PanelWindow::moveEdgePanelIntoBar(const QString &panelId, int appletId)
{
    if (const QVariantMap refused = refusedPanel(); !refused.isEmpty())
        return refused;
    const auto stays = [](const QString &message = {})
    {
        return QVariantMap{{QStringLiteral("success"), false}, {QStringLiteral("message"), message}};
    };
    if (!m_panelRegistry.panelIds().contains(panelId) || barHosted(panelId)
        || !isNativeDockPanelEdge(m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString()))
        return stays();
    // The menu of a copy Plasma's Clone Panel made: the panel it was made
    // from stays as it is.
    if (isWidgetOfPanelCopy(panelId, appletId))
    {
        qInfo().noquote() << QStringLiteral("Widget %1, in a copy of panel %2, asked to make it a bar; "
                                            "the panel stays as it is.").arg(appletId).arg(panelId);
        return stays(tr("This panel is a copy of another one: make that one an Arch Dock bar."));
    }
    const int containmentId = nativePanelId(panelId);
    if (containmentId < 0 || !nativePanelIsOwned(panelId, containmentId))
        return stays();
    // The bar is shown once made, so a switched-off panel is not made one
    // where a panel of Plasma's own stands.
    if (const auto refusal = plasmasPanelRefusal(
            panelId, m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString(),
            screenIndexForPanel(panelId), true))
    {
        qWarning().noquote() << "Panel" << panelId << "is not made a bar:" << *refusal;
        return stays(*refusal + QLatin1Char('.'));
    }

    // What the Plasma panel holds, in its order, each widget with its
    // settings as Plasma keeps them: by group under the widget's own settings
    // ("" for the widget's own, "General", ...).
    const QString script = QStringLiteral(R"(
const read = function(widget, path) {
    widget.currentConfigGroup = path;
    const result = {};
    const values = {};
    for (const key of widget.configKeys) values[key] = widget.readConfig(key, "");
    result[path.join("/")] = values;
    for (const name of widget.configGroups) Object.assign(result, read(widget, path.concat([name])));
    widget.currentConfigGroup = path;
    return result;
};
const panel = panelById(%1);
if (!panel) {
    print("ARCHDOCK_JSON:null");
} else {
    panel.currentConfigGroup = ["General"];
    const order = String(panel.readConfig("AppletOrder", "")).split(";").filter(function(id) { return id.length > 0; });
    const widgets = panel.widgets().map(function(widget) {
        return { id: String(widget.id), plugin: String(widget.type), settings: read(widget, []) };
    });
    print("ARCHDOCK_JSON:" + JSON.stringify({ order: order, widgets: widgets }));
})").arg(containmentId);
    QDBusInterface shell(QStringLiteral("org.kde.plasmashell"), QStringLiteral("/PlasmaShell"),
                         QStringLiteral("org.kde.PlasmaShell"), QDBusConnection::sessionBus());
    if (!shell.isValid())
        return stays();
    const QDBusReply<QString> reply = PanelWindowHelpers::callPlasmaScript(shell, script, false);
    const qsizetype at = reply.isValid() ? reply.value().lastIndexOf(QStringLiteral("ARCHDOCK_JSON:")) : -1;
    if (at < 0)
    {
        qWarning() << "The widgets of the Plasma panel of" << panelId << "could not be read";
        return stays();
    }
    const QJsonObject held = QJsonDocument::fromJson(
        reply.value().mid(at + QStringLiteral("ARCHDOCK_JSON:").size()).trimmed().toUtf8()).object();
    if (held.isEmpty())
        return stays();

    // The panel's order first, then any widget its order does not name.
    QHash<QString, QJsonObject> byId;
    QStringList ids;
    for (const QJsonValue &value : held.value(QStringLiteral("widgets")).toArray())
        byId.insert(value.toObject().value(QStringLiteral("id")).toString(), value.toObject());
    for (const QJsonValue &value : held.value(QStringLiteral("order")).toArray())
        if (byId.contains(value.toString()) && !ids.contains(value.toString()))
            ids.append(value.toString());
    for (const QJsonValue &value : held.value(QStringLiteral("widgets")).toArray())
        if (const QString id = value.toObject().value(QStringLiteral("id")).toString(); !ids.contains(id))
            ids.append(id);

    // Arch Dock's dock stays the dock; its other parts in the panel (an old
    // control widget, a dock added by hand) do not come along.
    const QString dockApplet = QString::number(nativeDockAppletId(panelId));
    QList<ArchDock::Bars::BarWidget> widgets;
    QVariantMap settings;
    for (const QString &id : std::as_const(ids))
    {
        const QJsonObject widget = byId.value(id);
        const QString plugin = widget.value(QStringLiteral("plugin")).toString();
        if (id == dockApplet)
        {
            widgets.append({ArchDock::Bars::BarWidget::dockKey(), {}});
            continue;
        }
        if (plugin.startsWith(QLatin1String("org.archdock.")) || !ArchDock::Bars::validWidgetPlugin(plugin))
            continue;
        const QString key = ArchDock::Bars::newWidgetKey(widgets);
        widgets.append({key, plugin});
        // The system tray keeps its choices in a containment of its own,
        // which the bar's tray makes anew; what Plasma reads back for it is
        // that containment's bookkeeping, not its settings.
        const QVariantMap kept = plugin == QLatin1String("org.kde.plasma.systemtray")
            ? QVariantMap{} : widget.value(QStringLiteral("settings")).toObject().toVariantMap();
        if (!kept.isEmpty())
            settings.insert(key, kept);
    }
    QStringList entries = ArchDock::Bars::barWidgetEntries(ArchDock::Bars::normalizedBarWidgets(widgets));

    // A preset tried on the panel ends first, the panel put back as it was:
    // the trial is taken back only on the settings it began with, and the bar
    // would not show while it runs.
    if (!endPresetTrialOf(panelId))
    {
        qWarning() << "The preset tried on" << panelId << "could not be ended; the panel is not made a bar";
        return stays();
    }

    // The widgets are in the record before the Plasma panel goes: should Arch
    // Dock or Plasma stop on the way, a later try finds them there. Until the
    // panel is a bar nothing else reads them. Under the dock's key, which has
    // no settings of its own, stands which Plasma panel they came from, by
    // its ownership mark.
    const QString dockKey = ArchDock::Bars::BarWidget::dockKey();
    const QString cameFrom = QStringLiteral("nativeOwnershipToken");
    const QString mark = nativeOwnershipToken(panelId);
    settings.insert(dockKey, QVariantMap{{cameFrom, mark}});
    const QVariantMap savedSettings =
        m_panelRegistry.panelValue(panelId, QStringLiteral("barWidgetSettings")).toMap();
    const QString savedMark = savedSettings.value(dockKey).toMap().value(cameFrom).toString();
    // A panel made anew in place of one an earlier try removed holds the dock
    // alone, and what that one held comes along. In the very panel they came
    // from, their user took them out since.
    const bool fromEarlierTry = entries == QStringList{dockKey} && !savedMark.isEmpty() && savedMark != mark;
    if (fromEarlierTry)
    {
        entries = m_panelRegistry.panelValue(panelId, QStringLiteral("barWidgets")).toStringList();
        settings = savedSettings;
    }
    if (!m_panelRegistry.updatePanelChecked(panelId, {{QStringLiteral("barWidgets"), entries},
                                                      {QStringLiteral("barWidgetSettings"), settings}}))
    {
        qWarning() << "The widgets of the Plasma panel of" << panelId << "could not be saved; it stays as it is";
        return stays();
    }

    // A bar has no Plasma panel. Plasma may remove it and then not answer
    // whether it is gone, so that is asked once more.
    if (!removeNativeKdePanel(panelId))
    {
        const std::optional<bool> exists = nativePanelExistence(containmentId);
        if (exists.has_value() && *exists)
        {
            // It stays, with its widgets: what was saved of them goes again,
            // or a later try could bring back one taken out by then.
            if (!fromEarlierTry
                && !m_panelRegistry.updatePanelChecked(panelId, {{QStringLiteral("barWidgets"), QStringList{}},
                                                                 {QStringLiteral("barWidgetSettings"), QVariantMap{}}}))
                qWarning() << "The widgets saved of the Plasma panel of" << panelId << "stay in its settings";
            return stays();
        }
        // Not known, or not found by a Plasma that has yet to load its
        // panels: the widgets stay saved.
        if (!exists.has_value() || !plasmaDesktopsLoaded())
            return stays();
    }
    settings.remove(dockKey);
    if (!m_panelRegistry.updatePanelChecked(panelId, {{QStringLiteral("edgeHost"), QStringLiteral("bar")},
                                                      {QStringLiteral("barWidgetSettings"), settings},
                                                      {QStringLiteral("kdeWidgets"), QStringList{}},
                                                      {QStringLiteral("nativePanelId"), -1},
                                                      {QStringLiteral("nativeControlAppletId"), -1},
                                                      {QStringLiteral("nativeDockAppletId"), -1},
                                                      {QStringLiteral("nativeOwnershipToken"), QString{}}}))
    {
        qWarning() << "The Plasma panel of" << panelId << "was removed but the bar could not be made";
        return stays();
    }
    return {{QStringLiteral("success"), setPanelVisible(panelId, true)}, {QStringLiteral("message"), QString{}}};
}

QString PanelWindow::barHostWindowsJson() const
{
    QJsonArray windows;
    // While the desktop is shown every window is out of sight, though KWin
    // lists it as it was.
    const QList<WindowItem> inSight =
        m_showingDesktop ? QList<WindowItem>{} : m_windowModel.windows() + m_windowWatcher.untrackedWindows();
    for (const WindowItem &window : inSight)
    {
        if (window.minimized || window.hidden || !window.onCurrentDesktop || !window.frameGeometry.isValid())
            continue;
        windows.append(QJsonObject{
            {QStringLiteral("x"), window.frameGeometry.x()},
            {QStringLiteral("y"), window.frameGeometry.y()},
            {QStringLiteral("width"), window.frameGeometry.width()},
            {QStringLiteral("height"), window.frameGeometry.height()},
            {QStringLiteral("active"), window.active},
            {QStringLiteral("maximized"), window.maximized},
            {QStringLiteral("fullScreen"), window.fullScreen},
        });
    }
    // Plasma's own panels and side windows (its widget explorer): a bar keeps
    // out of their way instead of dodging them.
    for (const QRect &side : m_windowWatcher.shownNativePanels())
    {
        windows.append(QJsonObject{
            {QStringLiteral("x"), side.x()},
            {QStringLiteral("y"), side.y()},
            {QStringLiteral("width"), side.width()},
            {QStringLiteral("height"), side.height()},
            {QStringLiteral("plasmaSide"), true},
        });
    }
    return QString::fromUtf8(QJsonDocument(windows).toJson(QJsonDocument::Compact));
}

void PanelWindow::scheduleBarWindowsUpdate()
{
    if (m_barRecordsJson.isEmpty() || m_barRecordsJson == QLatin1String("[]"))
        return;
    if (!m_barWindowsTimer.isActive())
        m_barWindowsTimer.start();
}

void PanelWindow::scheduleBarRecordsUpdate()
{
    if (!m_barRecordsTimer.isActive())
        m_barRecordsTimer.start();
}

void PanelWindow::publishBarRecords()
{
    if (m_panelRegistry.persistenceBlocked())
        return;
    // Here, a moment after a trial's end, and not in it: a preset tried in
    // another's place ends that trial on its way, already prepared on the
    // record as it stands.
    takeOutWidgetsRemovedInTrials();
    const QString records = barHostRecordsJson();
    // Bars that cannot be told now are still there: the bar host goes on, and
    // so does Arch Dock's start at login for them. A bar host that starts
    // meanwhile gets no answer, so the next list is told whatever it is.
    if (records.isEmpty())
    {
        m_barRecordsJson.clear();
        return;
    }
    m_barHost.setWanted(records != QLatin1String("[]"));
    if (records == m_barRecordsJson)
        return;
    m_barRecordsJson = records;
    m_barHost.barsChanged();
    emit barHostRecordsChanged();
    // The windows are not told while there is no list.
    scheduleBarWindowsUpdate();
}

bool PanelWindow::persistBarVisibility(const QString &panelId,
                                       std::optional<ArchDock::PanelVisibilityMode> requestedMode,
                                       const QVariantMap &persistValues)
{
    const bool saved = persistValues.isEmpty() || m_panelRegistry.updatePanelChecked(panelId, persistValues);
    const QString mode = ArchDock::panelVisibilityModeToString(requestedMode.value_or(
        ArchDock::panelVisibilityModeFromString(
            m_panelRegistry.panelValue(panelId, QStringLiteral("visibilityMode")).toString())));
    recordNativePanelVisibilityResult(panelId, {
        {QStringLiteral("success"), saved},
        {QStringLiteral("verified"), saved},
        {QStringLiteral("status"), saved ? QStringLiteral("applied") : QStringLiteral("failed")},
        {QStringLiteral("errorCode"), saved ? QString{} : QStringLiteral("persistence-failed")},
        {QStringLiteral("requestedMode"), mode},
        {QStringLiteral("effectiveMode"), mode},
        {QStringLiteral("hostMode"), mode},
        {QStringLiteral("supportedModes"),
         ArchDock::supportedNativeVisibilityModes(nativeVisibilityCapabilities(panelId))},
        {QStringLiteral("watcherAvailable"), m_windowWatcher.available()},
        {QStringLiteral("fallbackAttempted"), false},
        {QStringLiteral("fallbackApplied"), false},
        {QStringLiteral("fallbackReason"), QString{}},
        {QStringLiteral("fallbackErrorCode"), QString{}},
        {QStringLiteral("ownershipVerified"), true},
        {QStringLiteral("rollbackAttempted"), false},
        {QStringLiteral("rollbackSucceeded"), false},
        {QStringLiteral("rollbackErrorCode"), QString{}},
    });
    scheduleBarRecordsUpdate();
    return saved;
}
