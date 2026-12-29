// PanelWindow: native Plasma panels. Arch Dock's edge panels are real Plasma
// panels, carrying its dock applet unless they are empty; this runs the Plasma
// scripts that create, find, adopt and remove them. A panel is changed or
// removed only after its ownership token proves Arch Dock made it.

#include "PanelWindow.h"
#include "PanelWindowHelpers.h"

#include "../NativeContainmentLifecycle.h"
#include "../integration/PlasmaPanelScreenGuard.h"
#include "../model/PanelEdgeSize.h"
#include "../PanelPlacement.h"
#include "../persistence/RemovedPanelStore.h"
#include "../PlasmaScriptResult.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QScreen>
#include <QSet>
#include <QStandardPaths>
#include <QSettings>
#include <QUuid>

#include <algorithm>
#include <array>
#include <utility>
#include "updates/UpdateHold.h"

using PanelWindowHelpers::plasmaScriptStringLiteral;
using PanelWindowHelpers::isNativeDockPanelType;
using PanelWindowHelpers::isNativeDockPanelEdge;
using PanelWindowHelpers::panelTypeNeedsDockApplet;

namespace
{
// What a record holds from before Plasma is asked for its panel until Plasma
// has answered, beside the new panel's token: Plasma may have made the panel.
constexpr QLatin1StringView kCreationUnanswered("host-creation-unanswered");

// For a Plasma script with a `panel`: the Arch Dock widgets in it that name
// this panel, as `docks`. One its user added by hand names none, and does not
// count.
QString docksNamingPanelScript(const QString &panelId)
{
    return QStringLiteral(
               "var docks = panel.widgets('org.archdock.dock').filter(function(dock) {"
               "dock.currentConfigGroup = ['General'];"
               "return String(dock.readConfig('panelId', '')) === %1;"
               "});")
        .arg(plasmaScriptStringLiteral(panelId));
}
}

QString PanelWindow::createNativePanel(const QString &edge, const QString &type)
{
    return addNativePanel(edge, type, {});
}

QString PanelWindow::addNativePanel(const QString &edge, const QString &type, const QVariantMap &keptScreen)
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
    if (const auto refusal = plasmasPanelRefusal(
            {}, normalizedEdge, keptScreen.value(QStringLiteral("screen"), 0).toInt(), true))
    {
        qWarning().noquote() << "No panel is added:" << *refusal;
        return {};
    }

    notePlasmaPanelNumbers(ArchDock::PanelNumberStore::Kind::Panel);
    const QString panelId = m_panelRegistry.addPanel(normalizedEdge, normalizedType);
    if (panelId.isEmpty())
    {
        return {};
    }

    // Plasma makes the panel on the screen its record names.
    const bool made = (keptScreen.isEmpty() || m_panelRegistry.updatePanelChecked(panelId, keptScreen)) &&
        ensureNativePanel(panelId);
    // A token left behind names a panel Plasma may hold: the record stays,
    // and the recovery passes find that panel or make it again.
    if (made || !nativeOwnershipToken(panelId).trimmed().isEmpty())
    {
        QString defaultError;
        if (keptScreen.isEmpty() && !applyPresetDefaultsToNewPanel(panelId, &defaultError))
            qWarning() << "Could not apply preset defaults to the new native panel" << panelId << defaultError;
        return panelId;
    }

    m_panelRegistry.removePanel(panelId);
    return {};
}

bool PanelWindow::setNativePanelType(const QString &panelId, const QString &type)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    if (profileBusy()) return false;

    const QString normalizedType = type.trimmed().toLower();
    if (!m_panelRegistry.panelIds().contains(panelId) ||
        !isNativeDockPanelEdge(m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString()) ||
        !isNativeDockPanelType(normalizedType))
    {
        return false;
    }

    m_panelRegistry.setPanelValue(panelId, QStringLiteral("type"), normalizedType);
    // A bar's dock follows its record in the bar host, and a panel switched
    // off is made with its type once it is switched on.
    if (barHosted(panelId) || switchedOffWithoutHost(panelId))
    {
        return true;
    }
    return ensureNativePanel(panelId);
}

QStringList PanelWindow::availableKdeWidgets() const
{
    QSet<QString> ids;
    const QStringList roots = QStandardPaths::locateAll(
        QStandardPaths::GenericDataLocation,
        QStringLiteral("plasma/plasmoids"),
        QStandardPaths::LocateDirectory);
    for (const QString &root : roots)
    {
        const QDir directory(root);
        const QFileInfoList entries = directory.entryInfoList(
            QDir::Dirs | QDir::NoDotAndDotDot,
            QDir::Name | QDir::IgnoreCase);
        for (const QFileInfo &entry : entries)
        {
            const QString jsonPath = entry.filePath() + QStringLiteral("/metadata.json");
            const QString desktopPath = entry.filePath() + QStringLiteral("/metadata.desktop");
            QString pluginId;
            QFile jsonFile(jsonPath);
            if (jsonFile.open(QIODevice::ReadOnly))
            {
                const QJsonDocument document = QJsonDocument::fromJson(jsonFile.readAll());
                pluginId = document.object().value(QStringLiteral("KPlugin")).toObject()
                    .value(QStringLiteral("Id")).toString();
                if (pluginId.isEmpty())
                {
                    pluginId = document.object().value(QStringLiteral("Id")).toString();
                }
            }
            if (pluginId.isEmpty() && QFileInfo::exists(desktopPath))
            {
                QSettings metadata(desktopPath, QSettings::IniFormat);
                pluginId = metadata.value(QStringLiteral("Desktop Entry/X-KDE-PluginInfo-Name")).toString();
            }
            if (!pluginId.isEmpty())
            {
                ids.insert(pluginId);
            }
        }
    }

    QStringList result = ids.values();
    result.sort(Qt::CaseInsensitive);
    return result;
}

int PanelWindow::nativePanelId(const QString &panelId) const
{
    const QVariant value = m_panelRegistry.panelValue(panelId, QStringLiteral("nativePanelId"));
    return value.isValid() ? value.toInt() : -1;
}

int PanelWindow::nativeControlAppletId(const QString &panelId) const
{
    const QVariant value = m_panelRegistry.panelValue(
        panelId,
        QStringLiteral("nativeControlAppletId"));
    return value.isValid() ? value.toInt() : -1;
}

int PanelWindow::nativeDockAppletId(const QString &panelId) const
{
    const QVariant value = m_panelRegistry.panelValue(
        panelId,
        QStringLiteral("nativeDockAppletId"));
    return value.isValid() ? value.toInt() : -1;
}

bool PanelWindow::isWidgetOfPanelCopy(const QString &panelId, int appletId) const
{
    if (appletId < 0 || !m_panelRegistry.panelIds().contains(panelId) ||
        !isNativeDockPanelEdge(m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString()))
    {
        return false;
    }
    // A bar or a panel switched off has no Plasma panel, so none of the
    // widgets in one that name it is its own. (A bar's own dock sends no
    // number.)
    if (barHosted(panelId) || switchedOffWithoutHost(panelId))
    {
        return true;
    }
    const int ownApplet = nativeDockAppletId(panelId);
    return ownApplet >= 0 && appletId != ownApplet;
}

bool PanelWindow::reportedByPanelCopy(const QString &panelId, const QVariantMap &report) const
{
    // While a profile is applied or a preset tried, the panel may stand in
    // Plasma with a dock that is not saved as its own.
    if (profileBusy() || (m_presetAudition && m_presetAudition->previewDefinition(panelId)))
        return false;
    return isWidgetOfPanelCopy(panelId, report.value(QStringLiteral("appletId"), -1).toInt());
}

QString PanelWindow::nativeOwnershipToken(const QString &panelId) const
{
    return m_panelRegistry.panelValue(panelId, QStringLiteral("nativeOwnershipToken")).toString();
}

int PanelWindow::nativePanelOffset(const QString &panelId) const
{
    // The offset its saved settings place it with, like the rest of the
    // place Arch Dock reports as saved for it: not that of a Panel Studio
    // draft or a preset shown on it meanwhile.
    if (const std::optional<ArchDock::PanelDefinition> saved = m_panelRegistry.panelDefinition(panelId))
    {
        const ArchDock::NativePanelPlacementResult placement = normalizedNativePanelPlacement(*saved, {});
        if (placement.placement)
        {
            return placement.placement->offset;
        }
    }
    return ArchDock::edgeOffset(edgePanels(), panelId);
}

int PanelWindow::evaluatePlasmaScript(const QString &script) const
{
    QDBusInterface shell(
        QStringLiteral("org.kde.plasmashell"),
        QStringLiteral("/PlasmaShell"),
        QStringLiteral("org.kde.PlasmaShell"),
        QDBusConnection::sessionBus());
    if (!shell.isValid())
    {
        return -1;
    }

    const QDBusReply<QString> reply = PanelWindowHelpers::callPlasmaScript(
        shell, script, m_nativePanelRecoveryActive);
    if (!reply.isValid())
    {
        qWarning() << "Plasma panel script failed:" << reply.error().message();
        return -1;
    }

    const QRegularExpressionMatch match = QRegularExpression(QStringLiteral("(-?\\d+)"))
        .match(reply.value());
    return match.hasMatch() ? match.captured(1).toInt() : -1;
}

std::optional<int> PanelWindow::evaluatePlasmaScriptResultOptional(const QString &script) const
{
    return evaluatePlasmaScriptResultOptional(script, true);
}

std::optional<int> PanelWindow::evaluatePlasmaScriptResultOptional(
    const QString &script, bool dispatchRecoveryCalls,
    const std::function<bool()> &stillCurrent, int answerWithinMs) const
{
    QDBusInterface shell(
        QStringLiteral("org.kde.plasmashell"),
        QStringLiteral("/PlasmaShell"),
        QStringLiteral("org.kde.PlasmaShell"),
        QDBusConnection::sessionBus());
    if (!shell.isValid())
    {
        return std::nullopt;
    }
    shell.setTimeout(answerWithinMs);

    const QDBusReply<QString> reply = PanelWindowHelpers::callPlasmaScript(
        shell, script, m_nativePanelRecoveryActive && dispatchRecoveryCalls, stillCurrent);
    if (!reply.isValid())
    {
        qWarning() << "Plasma panel script failed:" << reply.error().message();
        return std::nullopt;
    }

    const std::optional<int> result = ArchDock::parsePlasmaScriptResult(reply.value());
    if (!result.has_value())
    {
        qWarning() << "Plasma panel script returned an unverified result:"
                   << reply.value().trimmed();
        return std::nullopt;
    }
    return result;
}

int PanelWindow::evaluatePlasmaScriptResult(const QString &script) const
{
    return evaluatePlasmaScriptResultOptional(script).value_or(-1);
}

std::optional<bool> PanelWindow::nativePanelExistence(int panelId) const
{
    if (panelId < 0)
    {
        return false;
    }

    // While Plasma still loads its layout it knows no panels and no desktops:
    // whether this one exists is not known then.
    const std::optional<int> result = evaluatePlasmaScriptResultOptional(
        QStringLiteral("print('ARCHDOCK_RESULT:' + "
                       "String(panelById(%1) ? 1 : (desktops().length > 0 ? 0 : -1)));")
            .arg(panelId));
    if (!result.has_value() || (*result != 0 && *result != 1))
    {
        return std::nullopt;
    }
    return *result == 1;
}

bool PanelWindow::nativePanelIsOwned(const QString &panelId, int containmentId) const
{
    return nativePanelIsOwned(panelId, containmentId, nativeOwnershipToken(panelId));
}

bool PanelWindow::nativePanelIsOwned(const QString &panelId,
                                     int containmentId,
                                     const QString &ownershipToken) const
{
    if (containmentId < 0 || ownershipToken.isEmpty())
    {
        return false;
    }

    return evaluatePlasmaScriptResult(
        QStringLiteral(
            "var panel = panelById(%1);"
            "if (!panel) { print('ARCHDOCK_RESULT:0'); }"
            "else {"
            "panel.currentConfigGroup = ['ArchDock'];"
            "var owned = panel.readConfig('ownerToken', '') === %2 && "
            "panel.readConfig('panelId', '') === %3;"
            "print('ARCHDOCK_RESULT:' + String(owned ? 1 : 0));"
            "}")
            .arg(containmentId)
            .arg(plasmaScriptStringLiteral(ownershipToken))
            .arg(plasmaScriptStringLiteral(panelId))) == 1;
}

PanelWindow::NativePanelDiscoveryResult PanelWindow::discoverNativePanel(
    const QString &panelId,
    const QString &ownershipToken,
    const QString &panelType) const
{
    if (panelId.isEmpty() || ownershipToken.isEmpty() || !isNativeDockPanelType(panelType))
    {
        return {};
    }

    const std::optional<int> hostQuery = evaluatePlasmaScriptResultOptional(
        QStringLiteral(
            "var result = (function() {"
            "try {"
            "var candidates = panels();"
            "var matches = 0;"
            "var matchedId = -1;"
            "for (var index = 0; index < candidates.length; ++index) {"
            "var candidate = candidates[index];"
            "candidate.currentConfigGroup = ['ArchDock'];"
            "if (String(candidate.readConfig('ownerToken', '')) === %1 && "
            "String(candidate.readConfig('panelId', '')) === %2) {"
            "++matches; matchedId = candidate.id;"
            "}"
            "}"
            // Without a desktop Plasma is still loading its layout: a panel
            // not found then is not a lost one.
            "if (matches === 0 && desktops().length === 0) { return -3; }"
            "return matches === 0 ? -1 : (matches === 1 ? matchedId : -2);"
            "} catch (error) { return -3; }"
            "})();"
            "print('ARCHDOCK_RESULT:' + String(result));")
            .arg(plasmaScriptStringLiteral(ownershipToken))
            .arg(plasmaScriptStringLiteral(panelId)));
    const ArchDock::NativeContainmentMatch hostMatch =
        ArchDock::classifyNativeContainmentMatch(hostQuery);
    switch (hostMatch.status)
    {
    case ArchDock::NativeContainmentMatchStatus::QueryFailed:
        return {};
    case ArchDock::NativeContainmentMatchStatus::Missing:
        return {NativePanelDiscoveryStatus::Missing, -1, -1};
    case ArchDock::NativeContainmentMatchStatus::Conflict:
        return {NativePanelDiscoveryStatus::HostConflict, -1, -1};
    case ArchDock::NativeContainmentMatchStatus::Unique:
        break;
    }

    // The one dock that names the panel is its dock, whatever content type it
    // shows. One that shows another type answers with its number taken from
    // this, below every other answer.
    constexpr int showsOtherType = -1000000;
    const QString rendererQuery = panelTypeNeedsDockApplet(panelType)
        ? QStringLiteral(
              "var result = (function() {"
              "try {"
              "var panel = panelById(%1);"
              "if (!panel) { return -3; }"
              "%2"
              "if (docks.length === 0) { return -1; }"
              "if (docks.length !== 1) { return -2; }"
              "var dock = docks[0];"
              "dock.currentConfigGroup = ['General'];"
              "return String(dock.readConfig('panelType', '')) === %3 ? dock.id : %4 - dock.id;"
              "} catch (error) { return -3; }"
              "})();"
              "print('ARCHDOCK_RESULT:' + String(result));")
              .arg(QString::number(hostMatch.containmentId),
                   docksNamingPanelScript(panelId),
                   plasmaScriptStringLiteral(panelType),
                   QString::number(showsOtherType))
        : QStringLiteral(
              "var result = (function() {"
              "try {"
              "var panel = panelById(%1);"
              "if (!panel) { return -3; }"
              "return panel.widgets('org.archdock.dock').length === 0 ? -1 : -2;"
              "} catch (error) { return -3; }"
              "})();"
              "print('ARCHDOCK_RESULT:' + String(result));")
              .arg(hostMatch.containmentId);
    std::optional<int> renderer = evaluatePlasmaScriptResultOptional(rendererQuery);
    const bool dockShowsOtherType = renderer.has_value() && *renderer <= showsOtherType;
    if (dockShowsOtherType)
    {
        renderer = showsOtherType - *renderer;
    }
    const ArchDock::NativeContainmentMatch rendererMatch =
        ArchDock::classifyNativeContainmentMatch(renderer);
    switch (rendererMatch.status)
    {
    case ArchDock::NativeContainmentMatchStatus::QueryFailed:
        return {};
    case ArchDock::NativeContainmentMatchStatus::Conflict:
        return {NativePanelDiscoveryStatus::RendererConflict,
                hostMatch.containmentId,
                -1};
    case ArchDock::NativeContainmentMatchStatus::Missing:
        return {NativePanelDiscoveryStatus::Unique, hostMatch.containmentId, -1};
    case ArchDock::NativeContainmentMatchStatus::Unique:
        return {NativePanelDiscoveryStatus::Unique,
                hostMatch.containmentId,
                rendererMatch.containmentId,
                dockShowsOtherType};
    }

    return {};
}

int PanelWindow::createNativePanelCandidate(const QString &panelId,
    const QString &ownershipToken, QString *errorCode) const
{
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    if (!definition)
    {
        if (errorCode) *errorCode = QStringLiteral("invalid-recovery-record");
        return -1;
    }
    return createNativePanelCandidate(*definition, ownershipToken, errorCode);
}

int PanelWindow::createNativePanelCandidate(const ArchDock::PanelDefinition &definition,
                                            const QString &ownershipToken,
                                            QString *errorCode) const
{
    if (errorCode)
    {
        errorCode->clear();
    }
    const auto fail = [errorCode](const QString &code)
    {
        if (errorCode)
        {
            *errorCode = code;
        }
        return -1;
    };

    const QString panelId = definition.identity.id;
    if (panelId.isEmpty() || ownershipToken.isEmpty())
    {
        return fail(QStringLiteral("invalid-recovery-record"));
    }

    const QString edge = definition.placement.edge;
    const QString type = definition.content.type;
    if (!isNativeDockPanelEdge(edge) || !isNativeDockPanelType(type))
    {
        return fail(QStringLiteral("invalid-native-panel-definition"));
    }

    if (definition.host.screenIndex < 0 || definition.host.screenIndex >= QGuiApplication::screens().size())
    {
        return fail(QStringLiteral("screen-unavailable"));
    }

    const bool needsRenderer = panelTypeNeedsDockApplet(type);
    const QString rendererPreflight = needsRenderer
        ? QStringLiteral(
              "if (knownWidgetTypes.indexOf('org.archdock.dock') < 0) { return -2; }")
        : QString{};
    const QString hostSetup = QStringLiteral(
        "panel = new Panel;"
        "if (!panel || panel.id < 0) { return -1; }"
        "panel.currentConfigGroup = ['ArchDock'];"
        "panel.writeConfig('ownerToken', %1);"
        "panel.writeConfig('panelId', %2);"
        "panel.reloadConfig();"
        "if (panel.readConfig('ownerToken', '') !== %1 || "
        "panel.readConfig('panelId', '') !== %2) "
        "{ panel.remove(); panel = null; return -3; }"
        // Its hiding is one of the panel's stored settings: a panel made
        // while its screen is gone is taken away again unchanged
        // (PlasmaPanelScreenGuard.h).
        "if %3 { panel.remove(); panel = null; return -7; }"
        // On its own edge from the start: Plasma shows a new panel on the
        // first free edge, and its placement comes in a call of its own.
        "panel.location = %4;"
        "panel.writeConfig('temporaryHidden', '0');"
        "panel.hiding = 'none';"
        "panel.reloadConfig();"
        "if (panel.readConfig('ownerToken', '') !== %1 || "
        "panel.readConfig('panelId', '') !== %2 || "
        "String(panel.readConfig('temporaryHidden', '0')) !== '0' || "
        "panel.hiding !== 'none') "
        "{ panel.remove(); panel = null; return -6; }")
        .arg(plasmaScriptStringLiteral(ownershipToken))
        .arg(plasmaScriptStringLiteral(panelId))
        .arg(ArchDock::plasmaPanelScreenGone())
        .arg(plasmaScriptStringLiteral(edge));
    const QString rendererAttachment = needsRenderer
        ? QStringLiteral(
              "var dock = panel.addWidget('org.archdock.dock');"
              "if (!dock) { panel.remove(); panel = null; return -4; }"
              "dock.currentConfigGroup = ['General'];"
              "dock.writeConfig('panelId', %1);"
              "dock.writeConfig('panelType', %2);"
              "dock.reloadConfig();"
              "if (dock.id < 0 || dock.type !== 'org.archdock.dock' || "
              "dock.readConfig('panelId', '') !== %1 || "
              "dock.readConfig('panelType', '') !== %2) "
              "{ panel.remove(); panel = null; return -5; }")
              .arg(plasmaScriptStringLiteral(panelId))
              .arg(plasmaScriptStringLiteral(type))
        : QString{};
    const QString script = QStringLiteral(
        "var result = (function() {"
        "var panel = null;"
        "try {"
        "%1"
        "%2"
        "%3"
        "return panel.id;"
        "} catch (error) {"
        "if (panel) { panel.remove(); }"
        "return -1;"
        "}"
        "})();"
        "print('ARCHDOCK_RESULT:' + String(result));")
        .arg(rendererPreflight, hostSetup, rendererAttachment);
    const std::optional<int> answer = evaluatePlasmaScriptResultOptional(script);
    if (!answer.has_value())
    {
        return fail(kCreationUnanswered);
    }
    const int result = *answer;
    if (result >= 0)
    {
        return result;
    }

    switch (result)
    {
    case -2:
        return fail(QStringLiteral("renderer-unavailable"));
    case -3:
        return fail(QStringLiteral("ownership-verification-failed"));
    case -4:
        return fail(QStringLiteral("renderer-attachment-failed"));
    case -5:
        return fail(QStringLiteral("renderer-verification-failed"));
    case -6:
        return fail(QStringLiteral("host-configuration-failed"));
    case -7:
        return fail(QStringLiteral("screen-unavailable"));
    default:
        return fail(QStringLiteral("host-creation-failed"));
    }
}

std::optional<int> PanelWindow::verifiedNativeDockAppletId(
    const QString &panelId,
    int containmentId,
    const QString &panelType) const
{
    if (containmentId < 0 || !isNativeDockPanelType(panelType))
    {
        return std::nullopt;
    }

    if (!panelTypeNeedsDockApplet(panelType))
    {
        const int dockCount = evaluatePlasmaScriptResult(
            QStringLiteral(
                "var panel = panelById(%1);"
                "var count = panel ? panel.widgets('org.archdock.dock').length : -1;"
                "print('ARCHDOCK_RESULT:' + String(count));")
                .arg(containmentId));
        return dockCount == 0 ? std::optional<int>{-1} : std::nullopt;
    }

    const int dockId = evaluatePlasmaScriptResult(
        QStringLiteral(
            "var panel = panelById(%1);"
            "var docks = panel ? panel.widgets('org.archdock.dock') : [];"
            "var matches = 0;"
            "var result = -1;"
            "for (var index = 0; index < docks.length; ++index) {"
            "var dock = docks[index];"
            "dock.currentConfigGroup = ['General'];"
            "if (dock.readConfig('panelId', '') === %2 && "
            "dock.readConfig('panelType', '') === %3) "
            "{ ++matches; result = dock.id; }"
            "}"
            "print('ARCHDOCK_RESULT:' + String(matches === 1 ? result : -1));")
            .arg(containmentId)
            .arg(plasmaScriptStringLiteral(panelId))
            .arg(plasmaScriptStringLiteral(panelType)));
    return dockId >= 0 ? std::optional<int>{dockId} : std::nullopt;
}

bool PanelWindow::rollbackNativePanelCandidate(const QString &panelId,
                                               int containmentId,
                                               const QString &ownershipToken) const
{
    if (containmentId < 0 || ownershipToken.isEmpty())
    {
        return false;
    }

    const int removed = evaluatePlasmaScriptResult(
        QStringLiteral(
            "var panel = panelById(%1);"
            "if (!panel) { print('ARCHDOCK_RESULT:1'); }"
            "else {"
            "panel.currentConfigGroup = ['ArchDock'];"
            "var owned = panel.readConfig('ownerToken', '') === %2 && "
            "panel.readConfig('panelId', '') === %3;"
            "if (!owned) { print('ARCHDOCK_RESULT:0'); }"
            "else { panel.remove(); print('ARCHDOCK_RESULT:1'); }"
            "}")
            .arg(containmentId)
            .arg(plasmaScriptStringLiteral(ownershipToken))
            .arg(plasmaScriptStringLiteral(panelId)));
    const std::optional<bool> containmentExists = nativePanelExistence(containmentId);
    return removed == 1 && containmentExists.has_value() && !*containmentExists;
}

bool PanelWindow::nativeControlAppletIsOwned(const QString &panelId,
                                              int containmentId,
                                              int appletId) const
{
    if (containmentId < 0 || appletId < 0)
    {
        return false;
    }

    return evaluatePlasmaScript(
        QStringLiteral(
            "var panel = panelById(%1);"
            "var control = panel ? panel.widgetById(%2) : null;"
            "if (!control || control.type !== 'org.archdock.control') { print(0); }"
            "else {"
            "control.currentConfigGroup = ['General'];"
            "print(control.readConfig('panelId', '') === %3 ? 1 : 0);"
            "}")
            .arg(containmentId)
            .arg(appletId)
            .arg(plasmaScriptStringLiteral(panelId))) == 1;
}

bool PanelWindow::nativeDockAppletIsOwned(const QString &panelId,
                                           int containmentId,
                                           int appletId) const
{
    if (containmentId < 0 || appletId < 0)
    {
        return false;
    }

    return evaluatePlasmaScript(
        QStringLiteral(
            "var panel = panelById(%1);"
            "var dock = panel ? panel.widgetById(%2) : null;"
            "if (!dock || dock.type !== 'org.archdock.dock') { print(0); }"
            "else {"
            "dock.currentConfigGroup = ['General'];"
            "print(dock.readConfig('panelId', '') === %3 ? 1 : 0);"
            "}")
            .arg(containmentId)
            .arg(appletId)
            .arg(plasmaScriptStringLiteral(panelId))) == 1;
}

std::optional<bool> PanelWindow::nativeDockAppletPresent(const QString &panelId,
                                                         int containmentId,
                                                         int appletId) const
{
    if (containmentId < 0 || appletId < 0)
        return false;
    const std::optional<int> present = evaluatePlasmaScriptResultOptional(
        QStringLiteral(
            "var panel = panelById(%1);"
            "var dock = panel ? panel.widgetById(%2) : null;"
            "var owned = false;"
            "if (dock && dock.type === 'org.archdock.dock') {"
            "dock.currentConfigGroup = ['General'];"
            "owned = dock.readConfig('panelId', '') === %3;"
            "}"
            "print('ARCHDOCK_RESULT:' + (owned ? 1 : 0));")
            .arg(containmentId)
            .arg(appletId)
            .arg(plasmaScriptStringLiteral(panelId)));
    if (!present.has_value() || (*present != 0 && *present != 1))
        return std::nullopt;
    return *present == 1;
}

bool PanelWindow::adoptNativePanelOwnership(const QString &panelId, int containmentId)
{
    if (profileBusy()) return false;

    if (nativePanelIsOwned(panelId, containmentId))
    {
        return true;
    }

    if (containmentId < 0 || !nativeOwnershipToken(panelId).isEmpty() ||
        (!nativeControlAppletIsOwned(panelId, containmentId, nativeControlAppletId(panelId)) &&
         !nativeDockAppletIsOwned(panelId, containmentId, nativeDockAppletId(panelId))))
    {
        return false;
    }

    const QString token = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const int adopted = evaluatePlasmaScript(
        QStringLiteral(
            "var panel = panelById(%1);"
            "if (!panel) { print(0); }"
            "else {"
            "panel.currentConfigGroup = ['ArchDock'];"
            "panel.writeConfig('ownerToken', %2);"
            "panel.writeConfig('panelId', %3);"
            "panel.reloadConfig();"
            "print(panel.readConfig('ownerToken', '') === %2 && "
            "panel.readConfig('panelId', '') === %3 ? 1 : 0);"
            "}")
            .arg(containmentId)
            .arg(plasmaScriptStringLiteral(token))
            .arg(plasmaScriptStringLiteral(panelId)));
    if (adopted != 1)
    {
        return false;
    }

    m_panelRegistry.setPanelValue(panelId, QStringLiteral("nativeOwnershipToken"), token);
    return true;
}

bool PanelWindow::removeLegacyControlApplets(const QString &panelId, int containmentId)
{
    if (!nativePanelIsOwned(panelId, containmentId))
    {
        return false;
    }

    const int removed = evaluatePlasmaScript(
        QStringLiteral(
        "var panel = panelById(%1);"
        "if (!panel) { print(-1); }"
        "else {"
        "var widgets = panel.widgets();"
        "var removed = 0;"
        "for (var index = 0; index < widgets.length; ++index) {"
        "var widget = panel.widgetById(widgets[index].id);"
        "if (widget && widget.type === 'org.archdock.control') {"
        "widget.currentConfigGroup = ['General'];"
        "if (widget.readConfig('panelId', '') === %2) { widget.remove(); ++removed; }"
        "}"
        "}"
        "print(removed);"
        "}")
        .arg(containmentId)
        .arg(plasmaScriptStringLiteral(panelId)));
    if (removed < 0)
    {
        return false;
    }

    if (nativeControlAppletId(panelId) >= 0)
    {
        m_panelRegistry.setPanelValue(panelId, QStringLiteral("nativeControlAppletId"), -1);
    }
    return true;
}

bool PanelWindow::attachNativeDockApplet(const QString &panelId, int containmentId)
{
    if (!nativePanelIsOwned(panelId, containmentId))
    {
        return false;
    }
    if (!removeLegacyControlApplets(panelId, containmentId))
    {
        return false;
    }

    const QString type = m_panelRegistry.panelValue(panelId, QStringLiteral("type")).toString();
    const int storedDockId = nativeDockAppletId(panelId);
    const bool storedDockIsOwned = nativeDockAppletIsOwned(panelId, containmentId, storedDockId);

    if (!panelTypeNeedsDockApplet(type))
    {
        if (storedDockIsOwned)
        {
            const int removed = evaluatePlasmaScript(
                QStringLiteral(
                    "var panel = panelById(%1);"
                    "var dock = panel ? panel.widgetById(%2) : null;"
                    "if (dock) { dock.remove(); }"
                    "print(1);")
                    .arg(containmentId)
                    .arg(storedDockId));
            if (removed != 1)
            {
                return false;
            }
        }
        if (storedDockId >= 0)
        {
            m_panelRegistry.setPanelValue(panelId, QStringLiteral("nativeDockAppletId"), -1);
        }
        return type == QStringLiteral("empty");
    }

    if (!isNativeDockPanelType(type))
    {
        return false;
    }

    if (storedDockIsOwned)
    {
        return evaluatePlasmaScript(
            QStringLiteral(
                "var panel = panelById(%1);"
                "var dock = panel ? panel.widgetById(%2) : null;"
                "if (!dock) { print(0); }"
                "else {"
                "dock.currentConfigGroup = ['General'];"
                "dock.writeConfig('panelType', %3);"
                "dock.reloadConfig();"
                "print(1);"
                "}")
                .arg(containmentId)
                .arg(storedDockId)
                .arg(plasmaScriptStringLiteral(type))) == 1;
    }

    if (storedDockId >= 0)
    {
        m_panelRegistry.setPanelValue(panelId, QStringLiteral("nativeDockAppletId"), -1);
    }

    const int dockId = evaluatePlasmaScript(
        QStringLiteral(
            "var panel = panelById(%1);"
            "if (!panel) { print(-1); }"
            "else {"
            "%4"
            "if (docks.length !== 0) { print(-2); }"
            "else {"
            "var dock = panel.addWidget('org.archdock.dock');"
            "if (!dock) { print(-1); }"
            "else {"
            "dock.currentConfigGroup = ['General'];"
            "dock.writeConfig('panelId', %2);"
            "dock.writeConfig('panelType', %3);"
            "dock.reloadConfig();"
            "print(dock.id);"
            "}"
            "}"
            "}")
            .arg(QString::number(containmentId),
                 plasmaScriptStringLiteral(panelId),
                 plasmaScriptStringLiteral(type),
                 docksNamingPanelScript(panelId)));
    if (dockId < 0)
    {
        qWarning() << (dockId == -2
                           ? "Refusing to attach another Arch Dock visual applet to panel"
                           : "Could not attach the Arch Dock visual applet to panel")
                   << panelId;
        return false;
    }

    m_panelRegistry.setPanelValue(panelId, QStringLiteral("nativeDockAppletId"), dockId);
    return true;
}

bool PanelWindow::attachVerifiedNativeDockApplet(const QString &panelId, int containmentId,
                                                 const QString &type)
{
    if (!attachNativeDockApplet(panelId, containmentId))
    {
        return false;
    }
    const std::optional<int> verifiedDockApplet = verifiedNativeDockAppletId(
        panelId, containmentId, type);
    if (!verifiedDockApplet.has_value() || *verifiedDockApplet < 0 ||
        !m_panelRegistry.commitVerifiedNativePanelAssociation(
            panelId,
            containmentId,
            *verifiedDockApplet,
            nativeOwnershipToken(panelId)))
    {
        qWarning() << "Could not commit the recovered native renderer for" << panelId;
        return false;
    }
    return true;
}

bool PanelWindow::switchedOffWithoutHost(const QString &panelId) const
{
    return !m_panelRegistry.panelValue(panelId, QStringLiteral("visible")).toBool() &&
        nativePanelId(panelId) < 0;
}

bool PanelWindow::createNativeKdePanel(const QString &panelId)
{
    if (switchedOffWithoutHost(panelId))
    {
        qWarning() << "Panel" << panelId << "is switched off; it gets no Plasma panel.";
        return false;
    }
    return ensureNativePanel(panelId);
}

bool PanelWindow::ensureNativePanel(const QString &panelId)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    if (profileBusy()) return false;

    if (!m_panelRegistry.panelIds().contains(panelId))
    {
        return false;
    }

    const QString edge = m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString();
    if (!isNativeDockPanelEdge(edge))
    {
        return false;
    }
    if (barHosted(panelId))
    {
        qWarning() << "Panel" << panelId << "is a bar of Arch Dock's own; it gets no Plasma panel.";
        return false;
    }

    int storedContainmentId = nativePanelId(panelId);
    const QString panelType = m_panelRegistry.panelValue(
        panelId, QStringLiteral("type")).toString();
    const QString storedOwnershipToken = nativeOwnershipToken(panelId).trimmed();
    if (!storedOwnershipToken.isEmpty() &&
        !nativePanelIsOwned(panelId, storedContainmentId, storedOwnershipToken))
    {
        const NativePanelDiscoveryResult discovery = discoverNativePanel(
            panelId, storedOwnershipToken, panelType);
        switch (discovery.status)
        {
        case NativePanelDiscoveryStatus::QueryFailed:
            qWarning() << "Could not query owned native panels before creation for" << panelId;
            return false;
        case NativePanelDiscoveryStatus::HostConflict:
            if (!m_panelRegistry.recordNativePanelRecoveryConflict(
                    panelId, storedOwnershipToken, QStringLiteral("multiple-owned-hosts")))
            {
                qWarning() << "Could not persist native host conflict for" << panelId;
            }
            return false;
        case NativePanelDiscoveryStatus::RendererConflict:
            if (!m_panelRegistry.recordNativePanelRecoveryConflict(
                    panelId,
                    storedOwnershipToken,
                    QStringLiteral("multiple-or-unverified-renderers")))
            {
                qWarning() << "Could not persist native renderer conflict for" << panelId;
            }
            return false;
        case NativePanelDiscoveryStatus::Missing:
        {
            const bool visible = m_panelRegistry.panelValue(
                panelId, QStringLiteral("visible")).toBool();
            if (!m_panelRegistry.detachMissingNativePanelAssociation(
                    panelId, storedOwnershipToken, visible))
            {
                return false;
            }
            if (!visible)
            {
                return true;
            }
            storedContainmentId = -1;
            break;
        }
        case NativePanelDiscoveryStatus::Unique:
            if (!m_panelRegistry.rebindRecoveredNativePanelAssociation(
                    panelId,
                    discovery.containmentId,
                    discovery.dockAppletId,
                    storedOwnershipToken))
            {
                return false;
            }
            storedContainmentId = discovery.containmentId;
            break;
        }
    }

    const std::optional<bool> storedContainmentExists = nativePanelExistence(
        storedContainmentId);
    if (!storedContainmentExists.has_value())
    {
        qWarning() << "Could not query the stored native panel before creation for" << panelId;
        return false;
    }
    if (*storedContainmentExists)
    {
        if (!adoptNativePanelOwnership(panelId, storedContainmentId))
        {
            qWarning() << "Refusing to replace a present but unverified native panel for"
                       << panelId;
            return false;
        }
        return synchronizeNativePanelPlacement(panelId) &&
            attachNativeDockApplet(panelId, storedContainmentId);
    }

    if (m_panelRegistry.panelValue(
            panelId, QStringLiteral("nativeRecoveryError")).toString() ==
        QStringLiteral("candidate-rollback-failed"))
    {
        // A record without the leftover panel's token cannot be looked up as
        // the others are: whether Plasma still holds a panel that names it is
        // asked instead, once Plasma's desktops, and so its panels, are there.
        const std::optional<int> leftovers = plasmaDesktopsLoaded()
            ? evaluatePlasmaScriptResultOptional(
                  QStringLiteral(
                      "var result = (function() {"
                      "try {"
                      "var held = panels();"
                      "var naming = 0;"
                      "for (var index = 0; index < held.length; ++index) {"
                      "held[index].currentConfigGroup = ['ArchDock'];"
                      "if (String(held[index].readConfig('panelId', '')) === %1) { ++naming; }"
                      "}"
                      "return naming;"
                      "} catch (error) { return -1; }"
                      "})();"
                      "print('ARCHDOCK_RESULT:' + String(result));")
                      .arg(plasmaScriptStringLiteral(panelId)))
            : std::nullopt;
        if (leftovers != 0)
        {
            qWarning() << "Refusing another native panel candidate while rollback is unresolved for"
                       << panelId;
            return false;
        }
    }

    // Whatever Plasma may still hold for the record is looked for soon.
    const auto lookAgain = [this]
    {
        if (!m_nativePanelRecoveryActive)
        {
            scheduleNativePanelRecovery();
        }
    };
    const auto recordFailure = [this, &panelId, &lookAgain](const QString &errorCode,
                                                            const QString &leftoverToken = {})
    {
        if (!m_panelRegistry.recordNativePanelRecoveryFailure(panelId, errorCode, leftoverToken))
        {
            qWarning() << "Could not persist native panel recovery failure" << errorCode
                       << "for" << panelId;
        }
        if (!leftoverToken.isEmpty())
        {
            lookAgain();
        }
        return false;
    };
    const auto rollbackAndRecordFailure =
        [this, &panelId, &recordFailure](int containmentId,
                                         const QString &ownershipToken,
                                         const QString &errorCode)
    {
        if (!rollbackNativePanelCandidate(panelId, containmentId, ownershipToken))
        {
            qWarning() << "Could not roll back the verified native panel candidate for"
                       << panelId;
            return recordFailure(QStringLiteral("candidate-rollback-failed"), ownershipToken);
        }
        return recordFailure(errorCode);
    };

    const QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
    if (!bus || !bus->isServiceRegistered(QStringLiteral("org.kde.plasmashell")).value())
    {
        // There is no Plasma to ask, so none makes the panel later either.
        return recordFailure(QStringLiteral("host-creation-failed"));
    }

    // The token is saved before Plasma is asked: a panel Plasma made while
    // Arch Dock stopped, or whose answer came too late, is found by it.
    const QString ownershipToken = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (!m_panelRegistry.recordNativePanelRecoveryFailure(panelId, kCreationUnanswered, ownershipToken))
    {
        qWarning() << "No Plasma panel is asked for" << panelId << ": its ownership token could not be saved";
        return false;
    }
    QString creationError;
    const int createdId = createNativePanelCandidate(panelId, ownershipToken, &creationError);
    if (createdId < 0 && creationError == kCreationUnanswered)
    {
        qWarning() << "Plasma did not say whether it made the panel for" << panelId;
        lookAgain();
        return false;
    }
    if (createdId < 0)
    {
        return recordFailure(creationError.isEmpty()
                ? QStringLiteral("host-creation-failed")
                : creationError);
    }

    if (!nativePanelIsOwned(panelId, createdId, ownershipToken))
    {
        return rollbackAndRecordFailure(
            createdId, ownershipToken, QStringLiteral("ownership-verification-failed"));
    }

    QString placementError;
    if (!applyNativePanelPlacement(
            panelId, createdId, ownershipToken, &placementError))
    {
        return rollbackAndRecordFailure(
            createdId,
            ownershipToken,
            placementError.isEmpty()
                ? QStringLiteral("placement-apply-failed")
                : placementError);
    }

    const std::optional<int> dockAppletId = verifiedNativeDockAppletId(
        panelId, createdId, panelType);
    if (!dockAppletId.has_value())
    {
        return rollbackAndRecordFailure(
            createdId, ownershipToken, QStringLiteral("renderer-verification-failed"));
    }

    if (!m_panelRegistry.commitVerifiedNativePanelAssociation(
            panelId, createdId, *dockAppletId, ownershipToken))
    {
        return rollbackAndRecordFailure(
            createdId, ownershipToken, QStringLiteral("registry-persistence-failed"));
    }

    lookAgain();
    return true;
}

bool PanelWindow::addKdeWidget(const QString &panelId, const QString &appletId)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    if (profileBusy()) return false;

    const QString pluginId = appletId.trimmed();
    if (!m_panelRegistry.panelIds().contains(panelId) || pluginId.isEmpty())
    {
        return false;
    }

    for (const QChar character : pluginId)
    {
        if (!character.isLetterOrNumber() && character != QLatin1Char('.') &&
            character != QLatin1Char('_') && character != QLatin1Char('-'))
        {
            return false;
        }
    }

    if (!createNativeKdePanel(panelId))
    {
        return false;
    }

    const int containmentId = nativePanelId(panelId);
    const QString script = QStringLiteral(
        "var panel = panelById(%1);"
        "if (!panel) { print(-1); }"
        "else { var widget = panel.addWidget('%2'); print(widget ? widget.id : -1); }")
        .arg(containmentId)
        .arg(pluginId);
    const int widgetId = evaluatePlasmaScript(script);
    if (widgetId < 0)
    {
        return false;
    }

    QStringList widgets = m_panelRegistry.panelValue(panelId, QStringLiteral("kdeWidgets")).toStringList();
    if (!widgets.contains(pluginId))
    {
        widgets.append(pluginId);
        m_panelRegistry.setPanelValue(panelId, QStringLiteral("kdeWidgets"), widgets);
    }
    return true;
}

bool PanelWindow::removeNativeKdePanel(const QString &panelId)
{
    return removeNativePanelHost(panelId, {});
}

bool PanelWindow::removeNativePanelHost(const QString &panelId, const QVariantMap &values)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    if (profileBusy()) return false;

    if (!m_panelRegistry.panelIds().contains(panelId))
    {
        return false;
    }
    // A bar of Arch Dock's own has no Plasma panel to remove.
    if (barHosted(panelId))
    {
        return true;
    }

    const QString edge = m_panelRegistry.panelValue(
        panelId, QStringLiteral("edge")).toString();
    const QString panelType = m_panelRegistry.panelValue(
        panelId, QStringLiteral("type")).toString();
    if (!isNativeDockPanelEdge(edge) || !isNativeDockPanelType(panelType))
    {
        return false;
    }

    const auto clearNativeAssociation = [this, &panelId, &values]
    {
        QVariantMap cleared{{QStringLiteral("nativePanelId"), -1},
                            {QStringLiteral("nativeControlAppletId"), -1},
                            {QStringLiteral("nativeDockAppletId"), -1},
                            {QStringLiteral("nativeOwnershipToken"), QString{}}};
        cleared.insert(values);
        m_panelRegistry.updatePanel(panelId, cleared);
    };

    int containmentId = nativePanelId(panelId);
    if (const QString reserved = nativeOwnershipToken(panelId).trimmed(); containmentId < 0 && !reserved.isEmpty())
    {
        // Plasma was asked for the panel and never confirmed it.
        const NativePanelDiscoveryResult found = discoverNativePanel(panelId, reserved, panelType);
        if (found.status == NativePanelDiscoveryStatus::Unique)
        {
            if (!m_panelRegistry.rebindRecoveredNativePanelAssociation(
                    panelId, found.containmentId, found.dockAppletId, reserved))
            {
                return false;
            }
            containmentId = found.containmentId;
        }
        else if (found.status != NativePanelDiscoveryStatus::Missing)
        {
            qWarning() << "Could not tell whether Plasma holds a panel for" << panelId << "before its removal";
            return false;
        }
    }
    if (containmentId < 0)
    {
        clearNativeAssociation();
        return true;
    }

    const std::optional<bool> containmentExists = nativePanelExistence(containmentId);
    if (!containmentExists.has_value())
    {
        qWarning() << "Could not query the native panel before permanent removal for"
                   << panelId;
        return false;
    }
    if (!*containmentExists)
    {
        clearNativeAssociation();
        return true;
    }

    if (!adoptNativePanelOwnership(panelId, containmentId))
    {
        qWarning() << "Refusing to permanently remove an unowned native panel for"
                   << panelId;
        return false;
    }

    const QString ownershipToken = nativeOwnershipToken(panelId).trimmed();
    if (ownershipToken.isEmpty() ||
        !nativePanelIsOwned(panelId, containmentId, ownershipToken))
    {
        qWarning() << "Refusing permanent removal without a verified ownership token for"
                   << panelId;
        return false;
    }

    const int storedDockAppletId = nativeDockAppletId(panelId);
    const std::optional<int> verifiedDockAppletId = verifiedNativeDockAppletId(
        panelId, containmentId, panelType);
    const bool rendererAttached = verifiedDockAppletId.has_value() &&
        (panelTypeNeedsDockApplet(panelType)
             ? storedDockAppletId >= 0 && *verifiedDockAppletId == storedDockAppletId
             : storedDockAppletId == -1 && *verifiedDockAppletId == -1);
    const ArchDock::NativeContainmentLifecycleState state{
        false,
        ArchDock::NativeContainmentHostStatus::Owned,
        rendererAttached,
        ArchDock::NativeContainmentPresentation::Hidden,
    };
    if (ArchDock::nativeContainmentLifecycleIntent(
            ArchDock::NativeContainmentLifecycleRequest::RemovePermanently,
            state) != ArchDock::NativeContainmentLifecycleIntent::RemoveHostPermanently)
    {
        qWarning() << "Refusing permanent removal without the expected native renderer for"
                   << panelId;
        return false;
    }

    const QString rendererVerification = panelTypeNeedsDockApplet(panelType)
        ? QStringLiteral(
              "%4"
              "if (docks.length !== 1) { return 0; }"
              "var dock = panel.widgetById(%1);"
              "if (!dock || dock.id !== %1 || dock.type !== 'org.archdock.dock') "
              "{ return 0; }"
              "dock.currentConfigGroup = ['General'];"
              "if (String(dock.readConfig('panelId', '')) !== %2 || "
              "String(dock.readConfig('panelType', '')) !== %3) { return 0; }")
              .arg(QString::number(storedDockAppletId),
                   plasmaScriptStringLiteral(panelId),
                   plasmaScriptStringLiteral(panelType),
                   docksNamingPanelScript(panelId))
        : QStringLiteral(
              "if (panel.widgets('org.archdock.dock').length !== 0) { return 0; }");
    const int removed = evaluatePlasmaScriptResult(
        QStringLiteral(
            "var result = (function() {"
            "try {"
            "var panel = panelById(%1);"
            "if (!panel) { return 1; }"
            "panel.currentConfigGroup = ['ArchDock'];"
            "if (String(panel.readConfig('ownerToken', '')) !== %2 || "
            "String(panel.readConfig('panelId', '')) !== %3) { return 0; }"
            "%4"
            "panel.remove();"
            "return 1;"
            "} catch (error) { return -1; }"
            "})();"
            "print('ARCHDOCK_RESULT:' + String(result));")
            .arg(containmentId)
            .arg(plasmaScriptStringLiteral(ownershipToken))
            .arg(plasmaScriptStringLiteral(panelId))
            .arg(rendererVerification));
    if (removed != 1)
    {
        qWarning() << "Plasma refused the verified permanent native panel removal for"
                   << panelId;
        return false;
    }

    const std::optional<bool> removedContainmentExists = nativePanelExistence(containmentId);
    if (!removedContainmentExists.has_value() || *removedContainmentExists)
    {
        qWarning() << "Could not verify permanent native panel removal for" << panelId;
        return false;
    }

    clearNativeAssociation();
    return true;
}

QStringList PanelWindow::occupiedScreenEdges() const
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    return occupiedEdgesOfScreen(screens.isEmpty()
        ? -1 : qBound(0, m_settings.monitorIndex(), screens.size() - 1));
}

QStringList PanelWindow::occupiedEdgesOfScreen(int screenIndex) const
{
    QSet<QString> occupied;
    const QList<QScreen *> screens = QGuiApplication::screens();
    // Arch Dock's own edge panels shown there that are Plasma panels; its
    // own bars stand side by side, so another may join them, unless one of
    // them fills the edge.
    for (const ArchDock::EdgePanel &panel : edgePanels())
    {
        if (panel.visible && panel.screenIndex == screenIndex && (panel.fills || !barHosted(panel.id)))
            occupied.insert(panel.edge);
    }
    if (screenIndex >= 0 && screenIndex < screens.size())
    {
        // Plasma knows on which edge each of its panels stands.
        bool told = false;
        QDBusInterface shell(
            QStringLiteral("org.kde.plasmashell"),
            QStringLiteral("/PlasmaShell"),
            QStringLiteral("org.kde.PlasmaShell"),
            QDBusConnection::sessionBus());
        if (shell.isValid())
        {
            const QDBusReply<QString> reply = shell.call(
                QStringLiteral("evaluateScript"),
                QStringLiteral("const out = []; for (const p of panels()) "
                               "if (Number(p.screen) === %1) out.push(String(p.location)); "
                               "print('ARCHDOCK_EDGES:' + out.join(','));").arg(plasmaScreenNumber(screenIndex)));
            const QString text = reply.isValid() ? reply.value().trimmed() : QString{};
            if (text.startsWith(QStringLiteral("ARCHDOCK_EDGES:")))
            {
                told = true;
                for (const QString &edge : text.mid(15).split(QLatin1Char(','), Qt::SkipEmptyParts))
                {
                    if (isNativeDockPanelEdge(edge))
                        occupied.insert(edge);
                }
            }
        }
        // Without its answer, by the windows KWin reports there, each along
        // the side of the screen its middle lies nearest to. (A short panel
        // is wider than high on a side edge too.)
        const QRectF screen = screens.at(screenIndex)->geometry();
        for (const QRectF &bounds : told ? QList<QRectF>() : m_windowWatcher.dockWindowBounds())
        {
            if (!bounds.intersects(screen) || bounds.isEmpty())
                continue;
            const QPointF middle = bounds.center();
            const std::array<std::pair<qreal, const char *>, 4> sides{{
                {middle.y() - screen.top(), "top"}, {screen.bottom() - middle.y(), "bottom"},
                {middle.x() - screen.left(), "left"}, {screen.right() - middle.x(), "right"}}};
            occupied.insert(QString::fromLatin1(std::min_element(sides.cbegin(), sides.cend(),
                [](const auto &one, const auto &other) { return one.first < other.first; })->second));
        }
    }
    QStringList edges(occupied.cbegin(), occupied.cend());
    edges.sort();
    return edges;
}

QVariantMap PanelWindow::removePanel(const QString &panelId)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto refused = [&panelId](const QString &errorCode, const QString &message)
    {
        qWarning().noquote() << QStringLiteral("Panel %1 was not removed (%2): %3")
                                    .arg(panelId, errorCode, message);
        return QVariantMap{{QStringLiteral("success"), false},
                           {QStringLiteral("errorCode"), errorCode},
                           {QStringLiteral("message"), message}};
    };
    const QVariantMap removed{{QStringLiteral("success"), true}};

    if (profileBusy())
        return refused(QStringLiteral("profile-recovery-or-apply-active"),
                       profileBusyMessage(tr("A profile is being applied. Remove the panel again when it has finished.")));

    // A trial on the panel ends first, the panel put back as it was: a trial
    // on a new panel, which has no record yet, goes with it here.
    if (!endPresetTrialOf(panelId))
        return refused(QStringLiteral("preset-audition-active"),
                       tr("The preview running on this panel could not be ended, so the panel stays. "
                          "Press Cancel in Panel Studio, then remove the panel again, or remove it in Plasma's edit mode."));
    // Brought back later, a bar has no widget removed during the trial.
    takeOutWidgetsRemovedInTrials();

    if (!m_panelRegistry.panelIds().contains(panelId))
    {
        return removed;
    }

    if (m_panelRegistry.isBuiltIn(panelId))
    {
        if (!setPanelVisible(panelId, false))
            return refused(QStringLiteral("hide-failed"), tr("Plasma did not remove this panel. Try again."));
        qInfo() << "Edge panel" << panelId << "is switched off: its owner removed it.";
        return removed;
    }

    // The panel's settings are kept before anything is removed, so that it
    // can be brought back; when they cannot be, nothing is removed.
    const QVariantMap kept = m_panelRegistry.panelSnapshot(panelId);
    const QString cause = QStringLiteral("its owner removed it");
    QString keepError;
    const QString keptKey = keepRemovedPanelSettings(kept, cause, &keepError);
    if (keptKey.isEmpty())
        return refused(QStringLiteral("settings-not-kept"),
                       tr("Arch Dock could not keep this panel's settings to bring it back (%1), so the panel stays.")
                           .arg(keepError));
    const auto refusedAndKept = [&](const QString &errorCode, const QString &message)
    {
        forgetKeptPanelSettings(keptKey);
        return refused(errorCode, message);
    };

    if (m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() ==
        QStringLiteral("free"))
    {
        // While Plasma still loads its layout no widget is found, and one that
        // is only not there yet would stay behind without its panel.
        if (!plasmaDesktopsLoaded())
            return refusedAndKept(QStringLiteral("owned-host-query-failed"),
                                  tr("Plasma did not answer. Try again in a moment."));
        ArchDock::FreePanelController controller(
            m_panelRegistry, freePanelHostOperations());
        ArchDock::FreePanelLifecycleResult result = controller.remove(panelId);
        if (!result.success && result.outcome == ArchDock::FreePanelLifecycleOutcome::Conflict)
        {
            // Two widgets show this panel (one put back while Plasma later
            // restored the other, say): the owner asked for the panel to go,
            // so every copy goes, then the panel's record. Plasma takes the
            // widgets away after the removal script has run, so the record
            // goes on the script's word, not on a second look.
            const auto association = m_panelRegistry.freeHostAssociation(panelId);
            const QString token = association.has_value() ? association->ownershipToken : QString{};
            const std::optional<int> gone = token.isEmpty()
                ? std::nullopt : removeEveryOwnedFreePanelHost(panelId, token);
            if (!gone.has_value() || *gone < 2)
                return refusedAndKept(result.errorCode,
                                      tr("This panel has two copies on the desktop, and Plasma did not remove them "
                                         "(the desktop's widgets may be locked). Try again, or remove the copies "
                                         "in Plasma's edit mode."));
            qInfo() << "Free panel" << panelId << "had" << *gone << "copies on the desktop; all were removed.";
            if (!m_panelRegistry.detachFreeHostAssociation(panelId, token, QStringLiteral("owned-host-removed"))
                || !m_panelRegistry.removeDetachedFreePanel(panelId))
                return refusedAndKept(QStringLiteral("free-record-removal-persist-failed"),
                                      tr("The panel's copies were removed, but Arch Dock could not remove its record. Try again."));
            reportRemovedPanel(kept, cause);
            updateDesktopSuite();
            return removed;
        }
        if (!result.success)
            return refusedAndKept(result.errorCode,
                                  result.errorCode == QStringLiteral("owned-host-query-failed")
                                      ? tr("Plasma did not answer. Try again in a moment.")
                                      : tr("Plasma refused to remove this panel's widget. Try again, or remove it in Plasma's edit mode."));
        reportRemovedPanel(kept, cause);
        updateDesktopSuite();
        return removed;
    }

    // A bar of Arch Dock's own leaves the bar host with its record.
    if (!barHosted(panelId) && !removeNativeKdePanel(panelId))
    {
        return refusedAndKept(QStringLiteral("native-removal-refused"),
                              tr("Plasma refused to remove this panel. Try again, or remove it in Plasma's edit mode."));
    }
    if (!m_panelRegistry.removePanel(panelId))
        return refusedAndKept(QStringLiteral("record-removal-persist-failed"),
                              tr("Arch Dock could not save that this panel is removed. Try again."));
    reportRemovedPanel(kept, cause);
    updateDesktopSuite();
    return removed;
}

QVariantMap PanelWindow::removePanelOfWidget(const QString &panelId, const QString &ownerToken, int appletId)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    // A panel Arch Dock has no record of, such as those its Add Panel entries
    // made before 0.1.1-60, is only what stands in Plasma. A new panel a
    // preset is tried on has no record yet: removing it ends the trial.
    if (!m_panelRegistry.panelIds().contains(panelId) &&
        !(m_presetAudition && m_presetAudition->previewDefinition(panelId)))
    {
        return removeLeftoverWidget(panelId, appletId);
    }
    // A panel number is never given out again, but a widget left over from
    // before that rule can still carry the number of a newer panel: its
    // Remove Panel must not remove that panel. A free panel's widget carries
    // its panel's token.
    if (m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() == QStringLiteral("free"))
    {
        const auto association = m_panelRegistry.freeHostAssociation(panelId);
        const QString token = association.has_value() ? association->ownershipToken.trimmed() : QString{};
        if (!ownerToken.isEmpty() && !token.isEmpty() && ownerToken != token)
        {
            qInfo() << "A leftover widget asked to remove panel" << panelId << "; it is not that panel's widget.";
            return {{QStringLiteral("success"), false},
                    {QStringLiteral("errorCode"), QStringLiteral("not-this-panels-widget")},
                    {QStringLiteral("message"),
                     tr("This widget is left over from a panel that was removed; remove it in Plasma's edit mode.")}};
        }
    }
    // The copy Plasma's Clone Panel makes of an edge panel has a widget with
    // the panel's id too: the panel itself is not to go in its place.
    if (isWidgetOfPanelCopy(panelId, appletId))
    {
        qInfo().noquote() << QStringLiteral("Widget %1, in a copy of panel %2, asked to remove it; the panel stays.")
                                 .arg(appletId).arg(panelId);
        return {{QStringLiteral("success"), false},
                {QStringLiteral("errorCode"), QStringLiteral("not-this-panels-widget")},
                {QStringLiteral("message"),
                 tr("This panel is a copy of another one; remove it with Delete Panel in Plasma's edit mode.")}};
    }
    return removePanel(panelId);
}

QVariantMap PanelWindow::removeLeftoverWidget(const QString &panelId, int appletId)
{
    const auto stays = [&panelId](const QString &errorCode, const QString &message)
    {
        qInfo().noquote() << QStringLiteral("What is left of panel %1 stays (%2).").arg(panelId, errorCode);
        return QVariantMap{{QStringLiteral("success"), false},
                           {QStringLiteral("errorCode"), errorCode},
                           {QStringLiteral("message"), message}};
    };
    // While the saved panels cannot be read every panel looks like one Arch
    // Dock does not have.
    if (m_panelRegistry.persistenceBlocked())
        return stays(QStringLiteral("panels-not-read"),
                     tr("Arch Dock could not read its saved panels, so it removes none. Open Panel Studio to see why."));
    if (profileBusy())
        return stays(QStringLiteral("profile-recovery-or-apply-active"), profileRefusal());
    if (panelId.isEmpty() || appletId < 0)
        return stays(QStringLiteral("panel-not-found"),
                     tr("Arch Dock does not have this panel; remove it in Plasma's edit mode."));

    // Its answer is four times the number of what held the widget, plus what
    // went: 1 the panel, 2 the widget in a panel, 3 the widget on a desktop.
    const QString script = QStringLiteral(R"JS(
let outcome = 0;
const isLeftover = function(widget) {
    if (!widget || widget.type !== "org.archdock.dock")
        return false;
    widget.currentConfigGroup = ["General"];
    return String(widget.readConfig("panelId", "")) === %2;
};
const everyPanel = panels();
for (let index = 0; index < everyPanel.length && outcome === 0; ++index) {
    const panel = panelById(Number(everyPanel[index].id));
    const widget = panel ? panel.widgetById(%1) : null;
    if (!isLeftover(widget))
        continue;
    panel.currentConfigGroup = ["ArchDock"];
    const mark = String(panel.readConfig("panelId", ""));
    const alone = panel.widgets().length === 1 && (mark === "" || mark === %2);
    outcome = Number(panel.id) * 4 + (alone ? 1 : 2);
    if (alone)
        panel.remove();
    else
        widget.remove();
}
const everyDesktop = desktops();
for (let index = 0; index < everyDesktop.length && outcome === 0; ++index) {
    const desktop = desktopById(Number(everyDesktop[index].id));
    const widget = desktop ? desktop.widgetById(%1) : null;
    if (!isLeftover(widget))
        continue;
    outcome = Number(desktop.id) * 4 + 3;
    widget.remove();
}
print("ARCHDOCK_RESULT:" + String(outcome));
)JS").arg(appletId).arg(plasmaScriptStringLiteral(panelId));
    const std::optional<int> outcome = evaluatePlasmaScriptResultOptional(script);
    if (!outcome)
        return stays(QStringLiteral("owned-host-query-failed"), tr("Plasma did not answer. Try again in a moment."));
    if (*outcome <= 0)
        return stays(QStringLiteral("panel-not-found"),
                     tr("Arch Dock does not have this panel; remove it in Plasma's edit mode."));

    // Plasma removes after the script has run, so only a second one tells.
    const int holder = *outcome / 4;
    const int what = *outcome % 4;
    const std::optional<int> left = evaluatePlasmaScriptResultOptional(
        QStringLiteral("const holder = %1(%2); print('ARCHDOCK_RESULT:' + String(holder%3 ? 1 : 0));")
            .arg(what == 3 ? QStringLiteral("desktopById") : QStringLiteral("panelById"), QString::number(holder),
                 what == 1 ? QString{} : QStringLiteral(" && holder.widgetById(%1)").arg(appletId)));
    if (left != 0)
        return stays(QStringLiteral("native-removal-refused"),
                     tr("Plasma did not remove this panel. Try again, or remove it in Plasma's edit mode."));
    qInfo().noquote() << QStringLiteral("What was left of panel %1 in Plasma is removed: %2.")
                             .arg(panelId, what == 1 ? QStringLiteral("its panel") : QStringLiteral("its widget"));
    return {{QStringLiteral("success"), true}};
}

namespace
{
const QString builtInKey = QStringLiteral("built-in:");

// What kind of panel a kept record was, as Panel Studio names it.
QString removedPanelKind(const QVariantMap &record)
{
    if (record.value(QStringLiteral("edge")).toString() == QStringLiteral("free"))
        return QStringLiteral("free");
    return record.value(QStringLiteral("edgeHost")).toString() == QStringLiteral("bar")
        ? QStringLiteral("bar") : QStringLiteral("edge");
}
}

QVariantList PanelWindow::removedPanels() const
{
    QVariantList result;
    const ArchDock::RemovedPanelStore store;
    for (const ArchDock::RemovedPanelStore::Entry &entry : store.entries())
    {
        result.append(QVariantMap{
            {QStringLiteral("key"), entry.key},
            {QStringLiteral("name"), entry.record.value(QStringLiteral("name")).toString()},
            {QStringLiteral("kind"), removedPanelKind(entry.record)},
            {QStringLiteral("edge"), entry.record.value(QStringLiteral("edge")).toString()},
            {QStringLiteral("removedAt"), entry.removedAt.toLocalTime()},
            {QStringLiteral("cause"), entry.cause}});
    }
    for (const QString &panelId : m_panelRegistry.panelIds())
    {
        if (!builtInPanelRemoved(panelId))
            continue;
        const QVariantMap record = m_panelRegistry.panelSnapshot(panelId);
        result.append(QVariantMap{
            {QStringLiteral("key"), builtInKey + panelId},
            {QStringLiteral("name"), m_panelRegistry.panelName(panelId)},
            {QStringLiteral("kind"), removedPanelKind(record)},
            {QStringLiteral("edge"), record.value(QStringLiteral("edge")).toString()}});
    }
    return result;
}

QVariantMap PanelWindow::bringBackRemovedPanel(const QString &key)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    const auto failed = [](const QString &errorCode, const QString &message)
    {
        qWarning().noquote() << "A removed panel was not brought back:" << errorCode;
        return QVariantMap{{QStringLiteral("success"), false},
                           {QStringLiteral("errorCode"), errorCode},
                           {QStringLiteral("message"), message}};
    };
    if (profileBusy())
        return failed(QStringLiteral("profile-recovery-or-apply-active"), profileRefusal());

    if (key.startsWith(builtInKey))
    {
        const QString panelId = key.mid(builtInKey.size());
        if (!builtInPanelRemoved(panelId))
            return failed(QStringLiteral("removed-panel-not-found"), tr("This panel is not hidden any more."));
        const QString edge = m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString();
        if (occupiedEdgesOfScreen(screenIndexForPanel(panelId)).contains(edge))
            return failed(QStringLiteral("edge-taken"),
                          tr("Another panel already stands on the screen's %1 edge. Remove it first.").arg(edge));
        if (!showEdgePanelAsBar(panelId))
            return failed(QStringLiteral("panel-creation-failed"), tr("The panel could not be added. Try again."));
        return {{QStringLiteral("success"), true}, {QStringLiteral("panelId"), panelId},
                {QStringLiteral("message"), QString{}}};
    }

    ArchDock::RemovedPanelStore store;
    const auto entry = store.entry(key);
    if (!entry.has_value())
        return failed(QStringLiteral("removed-panel-not-found"), tr("This removed panel is no longer kept."));
    const QVariantMap &record = entry->record;
    const QString kind = removedPanelKind(record);
    const QString edge = record.value(QStringLiteral("edge")).toString();

    // The screen it stood on, found as a live panel's is: by the screen's own
    // id, for its number changes with the order of the screens, and on its
    // monitor where that is at another connector now.
    const QString recordedScreenId = record.value(QStringLiteral("screenId")).toString();
    const QString keptScreenId = monitorsMoved({recordedScreenId}).value(recordedScreenId, recordedScreenId);
    int screenIndex = -1;
    (void)screenAreaFor(keptScreenId, record.value(QStringLiteral("screen")).toInt(), &screenIndex);

    // A new panel of the same kind, made the usual way, then given the kept
    // settings: Plasma (or the bar host) gets a widget of its own for it.
    QString panelId;
    if (kind == QStringLiteral("free"))
    {
        ArchDock::FreePanelCreationRequest request;
        request.origin = ArchDock::FreePanelCreationOrigin::Studio;
        request.screenIndex = screenIndex;
        const ArchDock::FreePanelCreationResult created = createFreePanelTransaction(request, false);
        if (!created.success)
            return failed(created.errorCode, tr("Plasma did not add the panel to the desktop. Try again."));
        panelId = created.panelId;
    }
    else
    {
        if (occupiedEdgesOfScreen(screenIndex).contains(edge))
            return failed(QStringLiteral("edge-taken"),
                          tr("Another panel already stands on the screen's %1 edge. Remove it first.").arg(edge));
        const QString type = record.value(QStringLiteral("type")).toString();
        // While its screen is gone the panel stands on another and keeps the
        // screen's id, as a live panel does: it goes back when the screen
        // returns.
        const QVariantMap keptScreen{
            {QStringLiteral("screen"), qMax(0, screenIndex)},
            {QStringLiteral("screenId"), keptScreenId.isEmpty() ? screenIdForIndex(screenIndex) : keptScreenId}};
        panelId = kind == QStringLiteral("bar") ? addBar(edge, type, keptScreen)
                                                : addNativePanel(edge, type, keptScreen);
        if (panelId.isEmpty())
            return failed(QStringLiteral("panel-creation-failed"), tr("The panel could not be added. Try again."));
        if (kind == QStringLiteral("bar"))
            m_formerBarIds.insert(panelId, record.value(QStringLiteral("id")).toString());
    }

    // Everything but what ties the old record to its place in Plasma, which
    // the new panel has of its own.
    static const QStringList hostKeys{
        QStringLiteral("hostKind"), QStringLiteral("edge"), QStringLiteral("edgeHost"),
        QStringLiteral("screen"), QStringLiteral("screenId"),
        QStringLiteral("nativePanelId"), QStringLiteral("nativeControlAppletId"),
        QStringLiteral("nativeDockAppletId"), QStringLiteral("nativeOwnershipToken"),
        QStringLiteral("nativeRecoveryState"), QStringLiteral("nativeRecoveryError"),
        QStringLiteral("freeDesktopContainmentId"), QStringLiteral("freeDockAppletId"),
        QStringLiteral("freeOwnershipToken"), QStringLiteral("freeHostMode"),
        QStringLiteral("freeHostState"), QStringLiteral("freeCreationState"),
        QStringLiteral("freeCreationError"), QStringLiteral("freeRollbackError"),
        QStringLiteral("freeRecoveryError")};
    QVariantMap values = record;
    for (const QString &hostKey : hostKeys) values.remove(hostKey);
    values.insert(QStringLiteral("visible"), true);
    if (kind == QStringLiteral("bar") && ArchDock::sizesNeverTurned(record))
    {
        values.insert(QStringLiteral("width"), record.value(QStringLiteral("height")));
        values.insert(QStringLiteral("height"), record.value(QStringLiteral("width")));
    }
    // Its old name, unless another panel has taken it meanwhile.
    const QString name = values.value(QStringLiteral("name")).toString();
    for (const QString &otherId : m_panelRegistry.panelIds())
    {
        if (otherId != panelId && m_panelRegistry.panelName(otherId) == name)
        {
            values.remove(QStringLiteral("name"));
            break;
        }
    }
    const bool settingsBack = m_panelRegistry.updatePanelChecked(panelId, values);
    // Back among the panels where it was listed: bars on one edge stand in
    // that order. One that came back itself meanwhile has another number.
    const QStringList listed = m_panelRegistry.panelIds();
    for (const QString &followedBy : entry->followedBy)
    {
        const QString following = listed.contains(followedBy) ? followedBy : m_formerBarIds.key(followedBy);
        if (!listed.contains(following) || following == panelId)
            continue;
        if (!m_panelRegistry.listPanelBefore(panelId, following))
            qWarning() << "Panel" << panelId << "could not be listed where it was before.";
        break;
    }
    if (kind == QStringLiteral("free"))
        moveFreePanelToSavedPlace(panelId);
    updateDesktopSuite();
    if (!settingsBack)
    {
        // The kept copy stays, so the settings are not lost with it.
        qWarning() << "Panel" << panelId << "is added, but its kept settings could not be saved to it;"
                   << "the kept copy stays listed.";
        return {{QStringLiteral("success"), true},
                {QStringLiteral("panelId"), panelId},
                {QStringLiteral("message"),
                 tr("The panel was added with a new panel's settings: its kept settings could not be saved to it. "
                    "They stay under Removed panels.")}};
    }
    QString forgetError;
    if (!store.forget(key, &forgetError))
        qWarning() << "The kept copy of a panel brought back stays listed:" << forgetError;
    qInfo().noquote() << QStringLiteral("Panel \"%1\" is back as %2.")
                             .arg(record.value(QStringLiteral("name")).toString(), panelId);
    return {{QStringLiteral("success"), true},
            {QStringLiteral("panelId"), panelId},
            {QStringLiteral("message"), QString{}}};
}
