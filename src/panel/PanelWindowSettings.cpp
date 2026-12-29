// PanelWindow: a panel's configuration and how it changes. Renderer
// configuration and capability resolution (what the panel's look and host can
// draw), the Panel Studio settings editor (fields, values, drafts and
// snapshots), and settings transactions, which change the registry and the
// panel's Plasma host together and roll both back when either fails.

#include "PanelWindow.h"
#include "PanelWindowHelpers.h"

#include "../PanelVisibility.h"
#include "../ScreenIdentity.h"
#include "../integration/PlasmaPanelAdapter.h"
#include "../model/PanelIconCapacity.h"
#include "../model/PanelEdgeSize.h"
#include "../model/PanelNaming.h"
#include "../model/PanelSettingsSchema.h"
#include "../presets/PresetApplication.h"

#include <QDBusArgument>
#include <QDBusVariant>
#include <QGuiApplication>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>
#include <QSet>

#include <algorithm>
#include <utility>
#include "updates/UpdateHold.h"

using PanelWindowHelpers::plasmaScriptStringLiteral;
using PanelWindowHelpers::panelTypeNeedsDockApplet;

namespace
{
// Nested maps cross to QML, and between programs, much more slowly than the
// same settings as text.
QString jsonText(const QVariantMap &values)
{
    return QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(values)).toJson(QJsonDocument::Compact));
}

QString jsonText(const QVariantList &values)
{
    return QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(values)).toJson(QJsonDocument::Compact));
}

// A stored code word as a list shows it: "counter-clockwise" as
// "Counter clockwise".
QString readableChoice(const QString &choice)
{
    QString text = choice;
    text.replace(QLatin1Char('-'), QLatin1Char(' '));
    return text.isEmpty() ? text : text.left(1).toUpper() + text.mid(1);
}

// The settings an edge panel's Plasma panel itself carries: its edge,
// screen, size and place along the edge.
const QStringList &nativePlacementKeys()
{
    static const QStringList keys{
        QStringLiteral("edge"),
        QStringLiteral("screen"),
        QStringLiteral("screenId"),
        QStringLiteral("alignment"),
        QStringLiteral("offset"),
        QStringLiteral("dynamic"),
        QStringLiteral("width"),
        QStringLiteral("height"),
        QStringLiteral("floatingMargin"),
        QStringLiteral("thickness"),
        QStringLiteral("lengthMode"),
        QStringLiteral("minimumLength"),
        QStringLiteral("maximumLength"),
    };
    return keys;
}

QVariantMap nativePlacementValues(const ArchDock::PanelDefinition &panel)
{
    const QVariantMap values = panel.toLegacyMap();
    QVariantMap placement;
    for (const QString &key : nativePlacementKeys())
        if (values.contains(key)) placement.insert(key, values.value(key));
    // An edge panel's own offset, 0 where it has none: placed from these
    // values, a panel put back also goes back to where it stood along its
    // edge, whatever the saved settings say meanwhile.
    if (panel.placement.edge != QLatin1String("free"))
        placement.insert(QStringLiteral("offset"), panel.placement.offset.value_or(0));
    return placement;
}

// Layouts whose entries stand on a curved track, as LayoutEngine.curvedLayout()
// in the shared renderer decides: closed shapes, the star among them, and the
// open sweep paths.
bool curvedLayout(const QString &pathType)
{
    static const QStringList curved = {
        QStringLiteral("circular"), QStringLiteral("ring"), QStringLiteral("ellipse"),
        QStringLiteral("polygon"), QStringLiteral("triangle"), QStringLiteral("square"),
        QStringLiteral("pentagon"), QStringLiteral("hexagon"), QStringLiteral("octagon"),
        QStringLiteral("star"), QStringLiteral("arc"), QStringLiteral("semicircle"),
        QStringLiteral("fan"), QStringLiteral("radial")};
    return curved.contains(pathType);
}

// Whether light round a surface of this look makes sense: not round grass
// (Organic), marble (Pedestal) or a lime's peel, the natural materials,
// where a glow would not be practical, so the setting is hidden. Glass,
// energy, circuitry and the tech metals
// glow.
bool glowFitsLook(const QString &look)
{
    // A picture is worn as the thing it shows, which mostly does not glow
    // (stone, wood, a mountain).
    const QString name = look.trimmed().toLower();
    return name != QStringLiteral("organic") && name != QStringLiteral("pedestal")
        && name != QStringLiteral("lime") && name != QStringLiteral("picture")
        && name != QStringLiteral("river");
}

// The looks a panel's surface is drawn in, its material and its texture
// ("none" for no texture): its flat look, or in 3D its platform's material
// and texture, "theme" being the flat look on a generated platform.
QStringList panelLooks(const ArchDock::PanelDefinition &candidate,
                       const std::optional<ArchDock::RendererTier> &tier)
{
    const QString flat = candidate.surface.appearance;
    if (tier != ArchDock::RendererTier::True3D)
        return {flat, flat};
    const QVariantMap &values = candidate.surface.parameters3D;
    const QString material = values.value(QStringLiteral("material"), QStringLiteral("theme")).toString();
    const QString texture = values.value(QStringLiteral("texture"), QStringLiteral("theme")).toString();
    const QString surface = material == QStringLiteral("theme") ? flat : material;
    return {surface, texture == QStringLiteral("theme") ? surface : texture};
}

// The same for a stand: its own material or the panel's, and its texture,
// the material's own, none, or a look's.
QStringList standLooks(const ArchDock::PanelDefinition &candidate,
                       const std::optional<ArchDock::RendererTier> &tier,
                       const QString &prefix)
{
    const QVariantMap &values = candidate.surface.parameters3D;
    const QString material = values.value(prefix + QStringLiteral("Material"), QStringLiteral("panel")).toString();
    const QString texture = values.value(prefix + QStringLiteral("Texture"), QStringLiteral("material")).toString();
    const QString surface = material == QStringLiteral("panel") ? panelLooks(candidate, tier).first() : material;
    return {surface, texture == QStringLiteral("material") ? surface : texture};
}

// Whether the panel is drawn with the picture it was given. A picture is
// worn in its own colours, so a colour setting changes nothing under it.
bool panelWearsPicture(const ArchDock::PanelDefinition &candidate,
                       const std::optional<ArchDock::RendererTier> &tier)
{
    return !candidate.surface.picture.isEmpty()
        && panelLooks(candidate, tier).contains(QStringLiteral("picture"));
}

// Whether a panel can wear a panel decoration: a flat panel in its flat
// look's place, a 3D panel standing on a generated platform in that
// platform's place.
bool decorationFits(const std::optional<ArchDock::RendererTier> &tier, bool generatedPlatform)
{
    return tier == ArchDock::RendererTier::Procedural2D
        || (tier == ArchDock::RendererTier::True3D && generatedPlatform);
}

// Whether the panel is drawn as segments of their own, each a strip on its
// background (PanelScene.segmentedScene).
bool drawnInSegments(const ArchDock::PanelDefinition &candidate,
                     const std::optional<ArchDock::RendererTier> &tier)
{
    static const QStringList straight{QStringLiteral("horizontal"), QStringLiteral("vertical"),
                                      QStringLiteral("adaptive")};
    if (tier != ArchDock::RendererTier::Procedural2D || !straight.contains(candidate.layout.pathType))
        return false;
    const QString inherited = QStringLiteral("inherited");
    return candidate.segments.size() > 1
        || std::any_of(candidate.segments.cbegin(), candidate.segments.cend(),
                       [&inherited](const ArchDock::PanelSegmentDefinition &segment) {
            return segment.background != inherited || segment.corners != inherited
                || segment.padding >= 0 || segment.spacing >= 0
                || segment.presentation == QStringLiteral("closed") || !segment.motionProfile.isEmpty();
        });
}

// The same on a free panel: its strips are drawn in its look alone, without
// the panel's decoration, picture or glow. An edge panel or bar draws its look
// whole behind them.
bool drawnAsStrips(const ArchDock::PanelDefinition &candidate,
                   const std::optional<ArchDock::RendererTier> &tier)
{
    return candidate.host.kind == ArchDock::PanelHostKind::FreeDesktop && drawnInSegments(candidate, tier);
}

// Whether it wears one: drawn in place of the look, the look's own settings
// draw nothing on it.
bool panelWearsDecoration(const ArchDock::PanelDefinition &candidate,
                          const std::optional<ArchDock::RendererTier> &tier, bool generatedPlatform)
{
    return decorationFits(tier, generatedPlatform) && !drawnAsStrips(candidate, tier)
        && !candidate.surface.parameters3D.value(QStringLiteral("panelDecoration")).toString().trimmed().isEmpty();
}

// Whether a panel's stands (`prefix` "pedestal") or a free panel's opened
// folder's in their own style ("folderPedestal") wear the panel's decoration
// itself (on an edge panel or bar only a flat panel's own stands do; its
// opened folders' and a 3D edge panel's keep their own look):
// their Look Same as the panel on a panel wearing one, flat or 3D (as
// PanelScene3D's standsWearDecoration; PanelScene's
// flatStandsWearDecoration; the folder window's piece). They are then in the
// decoration's own colours, solid or as light, so a stand colour and opacity
// change nothing. A projector keeps its own finish.
bool standsWearDecoration(const ArchDock::PanelDefinition &candidate,
                          const std::optional<ArchDock::RendererTier> &tier, bool generatedPlatform, bool freeHost,
                          const QString &prefix = QStringLiteral("pedestal"))
{
    const QVariantMap &values = candidate.surface.parameters3D;
    const bool folder = prefix != QStringLiteral("pedestal");
    QString shape = values.value(prefix + QStringLiteral("Shape"), folder ? QStringLiteral("same") : QStringLiteral("none")).toString();
    if (shape == QStringLiteral("same"))
        shape = values.value(QStringLiteral("pedestalShape"), QStringLiteral("none")).toString();
    const QString material = values.value(prefix + QStringLiteral("Material"), QStringLiteral("panel")).toString();
    const QString texture = values.value(prefix + QStringLiteral("Texture"), QStringLiteral("material")).toString();
    const bool noPicture = values.value(prefix + QStringLiteral("Picture")).toString().isEmpty();
    const bool panelLook = material == QStringLiteral("panel") || (material == QStringLiteral("picture") && noPicture);
    const bool threeD = tier.has_value() && *tier == ArchDock::RendererTier::True3D;
    return (freeHost || (!folder && !threeD)) && panelWearsDecoration(candidate, tier, generatedPlatform)
        && shape != QStringLiteral("none") && !shape.startsWith(QStringLiteral("projector"))
        && panelLook && (texture == QStringLiteral("material") || (texture == QStringLiteral("picture") && noPicture));
}

// The same for a stand wearing a picture of its own as its look.
bool standWearsOwnPicture(const ArchDock::PanelDefinition &candidate, const QString &prefix)
{
    const QVariantMap &values = candidate.surface.parameters3D;
    if (values.value(prefix + QStringLiteral("Picture")).toString().isEmpty())
        return false;
    return values.value(prefix + QStringLiteral("Material")).toString() == QStringLiteral("picture")
        || values.value(prefix + QStringLiteral("Texture")).toString() == QStringLiteral("picture");
}

// The look whose picture a stand of `shape` in the panel's own stand settings
// is drawn with, the one a look's colour and background act on, as the
// renderers pick it (IconScene's textureLook, PanelScene3D's
// pedestalTextureLook), and whether it is the panel's look. `solid`: a 3D
// panel's own stand. In the panel's look that one shares the panel's texture
// and reads neither setting (no look here); a flat one draws the panel's flat
// look itself. A projector in the panel's look is brushed metal.
struct StandLook
{
    QString look;
    bool panels = false;
};
StandLook standLookDrawn(const ArchDock::PanelDefinition &candidate, const QString &shape, bool solid)
{
    const QVariantMap &values = candidate.surface.parameters3D;
    const QString panel = QStringLiteral("panel"), picture = QStringLiteral("picture");
    const QString material = values.value(QStringLiteral("pedestalMaterial"), panel).toString();
    const QString texture = values.value(QStringLiteral("pedestalTexture"), QStringLiteral("material")).toString();
    const bool noPicture = values.value(QStringLiteral("pedestalPicture")).toString().isEmpty();
    if (texture != QStringLiteral("material") && (texture != picture || !noPicture))
        return {texture, false};
    // Picture without a picture, on a 3D panel's stand the panel's texture.
    if (solid && texture == picture)
        return {QString(), true};
    if (material != panel && (material != picture || !noPicture))
        return {material, false};
    if (shape.startsWith(QStringLiteral("projector")) && (!solid || material == panel))
        return {QStringLiteral("metallic"), false};
    return {solid ? QString() : candidate.surface.appearance, true};
}

bool looksGlow(const QStringList &looks)
{
    return glowFitsLook(looks.first()) && (looks.last() == QStringLiteral("none") || glowFitsLook(looks.last()));
}

// Whether a stand in the panel's look takes light round it: skins and baked
// artwork do.
bool panelGlowFits(const ArchDock::PanelDefinition &candidate,
                   const std::optional<ArchDock::RendererTier> &tier)
{
    if (tier == ArchDock::RendererTier::Skinned2D || tier == ArchDock::RendererTier::Baked2_5D)
        return true;
    return looksGlow(panelLooks(candidate, tier));
}

// Whether Panels > Glow draws light round the panel, as the renderer decides
// it (PanelScene.panelGlows): the look it is drawn in takes a glow, in 3D the
// one its platform is textured with; a decoration's lights and a holographic
// panel give a glow of their own, and a free panel's segments have none. A 3D
// panel wearing a decoration keeps it for the blades of plasma, which it
// makes brighter: which decorations are plasma Panel Studio knows, and hides
// it for the others (DecorationScene.colourControls).
bool panelGlowDrawn(const ArchDock::PanelDefinition &candidate,
                    const std::optional<ArchDock::RendererTier> &tier, bool generatedPlatform)
{
    const QVariantMap &values = candidate.surface.parameters3D;
    if (values.value(QStringLiteral("hologramPanel")).toBool() || drawnAsStrips(candidate, tier))
        return false;
    if (panelWearsDecoration(candidate, tier, generatedPlatform))
        return tier == ArchDock::RendererTier::True3D;
    if (tier != ArchDock::RendererTier::True3D)
        return glowFitsLook(candidate.surface.appearance);
    // Picture without a picture is the panel's own look.
    const auto chosen = [&](const char *name) {
        const QString look = values.value(QLatin1String(name), QStringLiteral("theme")).toString();
        return look == QStringLiteral("picture") && candidate.surface.picture.isEmpty()
            ? QStringLiteral("theme") : look;
    };
    const QString material = chosen("material"), texture = chosen("texture");
    if (texture != QStringLiteral("theme"))
        return glowFitsLook(texture);
    if (material != QStringLiteral("theme"))
        return glowFitsLook(material);
    // A platform made for the layout, a Möbius strip's too, wears the flat
    // look; a 3D theme with artwork of its own glows whatever flat look is
    // kept.
    const bool madeForLayout = generatedPlatform || candidate.layout.pathType == QStringLiteral("mobius");
    return !madeForLayout || glowFitsLook(candidate.surface.appearance);
}

bool standGlowFits(const ArchDock::PanelDefinition &candidate,
                   const std::optional<ArchDock::RendererTier> &tier,
                   const QString &prefix)
{
    const QVariantMap &values = candidate.surface.parameters3D;
    const QString material = values.value(prefix + QStringLiteral("Material"), QStringLiteral("panel")).toString();
    if (material == QStringLiteral("panel") && !panelGlowFits(candidate, tier))
        return false;
    return looksGlow(standLooks(candidate, tier, prefix));
}

// D-Bus variants preserve compound values as QDBusArgument. Decode only the
// bounded segment payload here; the model still validates every key and type.
QVariant decodedSegmentValue(QVariant value, int depth = 0)
{
    if (depth > 8)
        return {};
    if (value.metaType() == QMetaType::fromType<QDBusVariant>())
        return decodedSegmentValue(value.value<QDBusVariant>().variant(), depth + 1);
    if (value.metaType() == QMetaType::fromType<QDBusArgument>())
    {
        const auto argument = value.value<QDBusArgument>();
        const QString signature = argument.currentSignature();
        if (signature == QStringLiteral("av"))
            value = qdbus_cast<QVariantList>(argument);
        else if (signature == QStringLiteral("a{sv}"))
            value = qdbus_cast<QVariantMap>(argument);
        else if (signature == QStringLiteral("aa{sv}"))
        {
            QVariantList records;
            for (const auto &record : qdbus_cast<QList<QVariantMap>>(argument))
                records.append(record);
            value = records;
        }
        else
            return {};
    }
    if (value.metaType().id() == QMetaType::QVariantList)
    {
        auto list = value.toList();
        if (list.size() > 512)
            return {};
        for (auto &item : list)
            item = decodedSegmentValue(item, depth + 1);
        return list;
    }
    if (value.metaType().id() == QMetaType::QVariantMap)
    {
        auto map = value.toMap();
        if (map.size() > 16)
            return {};
        for (auto it = map.begin(); it != map.end(); ++it)
            it.value() = decodedSegmentValue(it.value(), depth + 1);
        return map;
    }
    return value;
}
}

QVariantMap PanelWindow::dockConfiguration(const QString &panelId) const
{
    QVariantMap configuration = m_settings.transactionSnapshot();
    const QVariantMap panel = m_panelRegistry.panelSnapshot(panelId);
    if (panel.isEmpty())
    {
        return {};
    }
    for (auto it = panel.cbegin(); it != panel.cend(); ++it)
    {
        configuration.insert(it.key(), it.value());
    }
    // Reduced motion is a global setting. A panel's record keeps a flag of its
    // own, which, laid over the global settings, hid them from every dock.
    configuration.insert(QStringLiteral("reducedMotion"), m_settings.reducedMotion()
        || panel.value(QStringLiteral("reducedMotion")).toBool());
    configuration.insert(QStringLiteral("panel"), panel);
    configuration.insert(
        QStringLiteral("globalSettings"), m_settings.transactionSnapshot());
    const QVariantMap capabilityResolution = resolvePanelCapabilities(panelId);
    configuration.insert(
        QStringLiteral("capabilityResolution"), capabilityResolution);
    configuration.insert(
        QStringLiteral("effectiveRendererTier"),
        capabilityResolution.value(QStringLiteral("renderer"))
            .toMap()
            .value(QStringLiteral("effectiveTier")));
    return configuration;
}

std::optional<ArchDock::PanelDefinition> PanelWindow::runtimePanelDefinition(
    const QString &panelId) const
{
    if (m_profileManager)
    {
        const auto preview = m_profileManager->previewDefinition(panelId);
        if (preview) return preview;
    }
    if (m_presetAudition)
    {
        const auto preview = m_presetAudition->previewDefinition(panelId);
        if (preview) return preview;
    }
    auto stored = m_panelRegistry.panelDefinition(panelId);
    // A draft made on settings that have since changed elsewhere waits for
    // Panel Studio to make it again on the new ones.
    if (stored && m_studioDraft && m_studioDraft->panel.identity.id == panelId &&
        m_studioDraft->baseRevision == stored->settingsRevision)
        return m_studioDraft->panel;
    return stored;
}

QVariantMap PanelWindow::drawnGlobalSettings() const
{
    QVariantMap globals = m_settings.transactionSnapshot();
    if (m_studioDraft) globals.insert(m_studioDraft->globals);
    return globals;
}

QVariantMap PanelWindow::panelRendererConfiguration(const QString &panelId) const
{
    const std::optional<ArchDock::PanelDefinition> definition =
        runtimePanelDefinition(panelId);
    if (!definition.has_value())
    {
        return {};
    }

    QVariantMap configuration = ArchDock::PanelSettingsSchema::runtimeValues(
        ArchDock::PanelSettingsFieldScope::Global,
        drawnGlobalSettings());
    const QVariantMap panelValues = ArchDock::PanelSettingsSchema::runtimeValues(
        ArchDock::PanelSettingsFieldScope::Panel,
        definition->toLegacyMap());
    for (auto it = panelValues.cbegin(); it != panelValues.cend(); ++it)
    {
        configuration.insert(it.key(), it.value());
    }
    // Reduced motion is a global setting; the panel's own flag must not hide
    // it (as in dockConfiguration).
    configuration.insert(QStringLiteral("reducedMotion"),
        drawnGlobalSettings().value(QStringLiteral("reducedMotion")).toBool()
            || panelValues.value(QStringLiteral("reducedMotion")).toBool());
    // The panel shows its 3D gizmo only while Panel Studio holds a desktop
    // 3D edit of it.
    configuration.insert(QStringLiteral("sceneEditActive"), sceneEditActive(panelId));
    // Panel Studio edits it on the desktop: a panel that hides stays shown.
    configuration.insert(QStringLiteral("studioHoldsShown"), studioHoldsShown(panelId));
    // The dock tells it back with how thick it needs the panel to be.
    const QVariantMap record = definition->toLegacyMap();
    // A panel given no angle of its own to be seen from is seen from its
    // look's (an imported look's, say), which the schema's default angles
    // would hide.
    for (const QString &angle : {QStringLiteral("scene3DCameraPitch"), QStringLiteral("scene3DCameraYaw"),
             QStringLiteral("scene3DFieldOfView"), QStringLiteral("bakedTilt")})
        if (!record.contains(angle))
            configuration.remove(angle);
    configuration.insert(QStringLiteral("wornLook"), wornLook([&record](const QString &key) { return record.value(key); }));

    const QVariantMap capabilityResolution =
        m_panelRegistry.resolvePanelCapabilities(*definition).toVariantMap();
    configuration.insert(QStringLiteral("segmentCapabilities"),
        ArchDock::PanelCapabilityResolver::segmentCapabilities(*definition,
            m_panelRegistry.resolvePanelCapabilities(*definition), !m_systemStatus.availableSources().isEmpty()));
    configuration.insert(
        QStringLiteral("capabilityResolution"), capabilityResolution);
    configuration.insert(
        QStringLiteral("effectiveRendererTier"),
        capabilityResolution.value(QStringLiteral("renderer"))
            .toMap()
            .value(QStringLiteral("effectiveTier")));
    QString themeProjectionError;
    const std::optional<QVariantMap> themeProjection =
        m_panelRegistry.themeRuntimeProjection(
            *definition, &themeProjectionError);
    configuration.insert(
        QStringLiteral("themeDefinition"),
        themeProjection.value_or(QVariantMap{}));
    configuration.insert(
        QStringLiteral("themeProjectionStatus"),
        themeProjection.has_value()
            ? QStringLiteral("ready")
            : themeProjectionError.isEmpty()
                ? QStringLiteral("unavailable")
                : QStringLiteral("error"));
    configuration.insert(
        QStringLiteral("themeProjectionError"), themeProjectionError);
    QString iconStyleProjectionError;
    const std::optional<QVariantMap> iconStyleProjection =
        m_panelRegistry.iconStyleRuntimeProjection(
            *definition, &iconStyleProjectionError);
    configuration.insert(
        QStringLiteral("iconStyleDefinition"),
        iconStyleProjection.value_or(QVariantMap{}));
    configuration.insert(
        QStringLiteral("iconStyleProjectionStatus"),
        iconStyleProjection.has_value()
            ? QStringLiteral("ready")
            : QStringLiteral("error"));
    configuration.insert(
        QStringLiteral("iconStyleProjectionError"), iconStyleProjectionError);
    const QVariantMap animationResolution =
        m_panelRegistry.animationProfileResolution(definition->motion.iconProfile);
    configuration.insert(
        QStringLiteral("animationProfile"),
        animationResolution.value(QStringLiteral("profile")).toMap());
    configuration.insert(
        QStringLiteral("animationProfileFallbackApplied"),
        animationResolution.value(QStringLiteral("fallbackApplied")));
    configuration.insert(
        QStringLiteral("animationProfiles"),
        m_panelRegistry.animationProfileDefinitions());

    // A stable description of how this panel presents itself, published as one
    // record so a later Panel Preset can capture and restore it without having
    // to know which individual settings keys made it up. The id is derived
    // from the resolved values, so two panels that present identically carry
    // the same id and a preset can compare them.
    QStringList availableMechanisms;
    for (const QVariant &value :
         capabilityResolution.value(QStringLiteral("presentationMechanisms")).toList())
    {
        const QVariantMap decision = value.toMap();
        if (decision.value(QStringLiteral("available")).toBool())
        {
            availableMechanisms.append(
                decision.value(QStringLiteral("id")).toString());
        }
    }
    const QString profileId = QStringLiteral("%1:%2:%3:%4:%5")
        .arg(definition->presentation.mode,
             definition->presentation.collapseMechanism,
             definition->presentation.collapseAxis,
             definition->presentation.trigger,
             definition->presentation.revealHandle);
    configuration.insert(
        QStringLiteral("presentationProfile"),
        QVariantMap{
            {QStringLiteral("id"), profileId},
            {QStringLiteral("restingState"), definition->presentation.mode},
            {QStringLiteral("trigger"), definition->presentation.trigger},
            {QStringLiteral("mechanism"),
             definition->presentation.collapseMechanism},
            {QStringLiteral("axis"), definition->presentation.collapseAxis},
            {QStringLiteral("revealHandle"),
             definition->presentation.revealHandle},
            {QStringLiteral("openDelay"), definition->visibility.openDelay},
            {QStringLiteral("closeDelay"), definition->visibility.closeDelay},
            {QStringLiteral("availableMechanisms"), availableMechanisms},
        });
    return configuration;
}

QString PanelWindow::panelRendererConfigurationText(const QString &panelId) const
{
    return jsonText(panelRendererConfiguration(panelId));
}

QString PanelWindow::dockEntriesForPanelText(const QString &panelId, const QString &panelType) const
{
    return jsonText(dockEntriesForPanel(panelId, panelType));
}

std::optional<ArchDock::PanelDefinition>
PanelWindow::capabilityCandidateDefinition(
    const QString &panelId,
    const QVariantMap &candidateValues) const
{
    const std::optional<ArchDock::PanelDefinition> current =
        m_panelRegistry.panelDefinition(panelId);
    if (!current.has_value())
    {
        return std::nullopt;
    }
    return capabilityCandidateDefinitionOn(*current, candidateValues);
}

std::optional<ArchDock::PanelDefinition>
PanelWindow::capabilityCandidateDefinitionOn(
    const ArchDock::PanelDefinition &current,
    const QVariantMap &candidateValues) const
{
    QString definitionError;
    for (auto iterator = candidateValues.cbegin();
         iterator != candidateValues.cend();
         ++iterator)
    {
        if (!ArchDock::PanelSettingsSchema::isTransactionPanelField(
                iterator.key()))
        {
            return std::nullopt;
        }
    }

    QVariantMap candidateRecord = current.toLegacyMap();
    for (auto iterator = candidateValues.cbegin();
         iterator != candidateValues.cend();
         ++iterator)
    {
        candidateRecord.insert(iterator.key(), iterator.key() == QStringLiteral("segments")
            ? decodedSegmentValue(iterator.value()) : iterator.value());
    }
    if (candidateValues.contains(QStringLiteral("screen")))
    {
        const int requestedScreen = candidateValues.value(
            QStringLiteral("screen")).toInt();
        const QList<QScreen *> screens = QGuiApplication::screens();
        if (requestedScreen < 0 || requestedScreen >= screens.size())
        {
            return std::nullopt;
        }
        candidateRecord.insert(
            QStringLiteral("screenId"),
            ArchDock::persistentScreenId(screens.at(requestedScreen)));
    }
    candidateRecord.insert(
        QStringLiteral("settingsRevision"),
        QString::number(current.settingsRevision));
    const std::optional<ArchDock::PanelDefinition> candidate =
        ArchDock::PanelDefinition::fromLegacyMap(
            candidateRecord, &definitionError);
    return candidate;
}

QVariantMap PanelWindow::resolvePanelCapabilities(
    const QString &panelId,
    const QVariantMap &candidateValues) const
{
    const std::optional<ArchDock::PanelDefinition> candidate =
        capabilityCandidateDefinition(panelId, candidateValues);
    if (!candidate.has_value())
    {
        ArchDock::CapabilityResolution unavailable;
        unavailable.reason = ArchDock::CapabilityReasonCode::InvalidCapabilityInput;
        return unavailable.toVariantMap();
    }

    return m_panelRegistry.resolvePanelCapabilities(*candidate).toVariantMap();
}

QVariantList PanelWindow::resolvedThemeDefinitions(
    const QString &panelId,
    const QVariantMap &candidateValues) const
{
    // A panel a preset is tried on is taken as it is tried: a new one is in no
    // record yet.
    std::optional<ArchDock::PanelDefinition> current;
    if (m_presetAudition)
        current = m_presetAudition->previewDefinition(panelId);
    if (!current)
        current = m_panelRegistry.panelDefinition(panelId);
    return current ? resolvedThemeDefinitionsOn(*current, candidateValues) : QVariantList{};
}

QString PanelWindow::resolvedThemeDefinitionsText(const QString &panelId, const QVariantMap &candidateValues) const
{
    return jsonText(resolvedThemeDefinitions(panelId, candidateValues));
}

void PanelWindow::holdThemes(QVariantMap &answer, ThemesHeld themes, const ArchDock::PanelDefinition &current,
                             const QVariantMap &candidateValues) const
{
    if (themes == ThemesHeld::Every)
    {
        answer.insert(QStringLiteral("themes"), resolvedThemeDefinitionsOn(current, candidateValues));
        return;
    }
    const QVariantMap values = answer.value(QStringLiteral("panelValues")).toMap();
    QString worn = values.value(QStringLiteral("panelThemeId")).toString();
    if (worn.isEmpty())
    {
        worn = values.value(QStringLiteral("completeThemeId")).toString();
    }
    const QString described = answer.value(QStringLiteral("themeDefinition")).toMap()
        .value(QStringLiteral("id")).toString();
    answer.insert(QStringLiteral("themesOnRequest"), true);
    answer.insert(QStringLiteral("themes"), worn.isEmpty() || worn == described
        ? QVariantList{} : resolvedThemeDefinitionsOn(current, candidateValues, worn));
}

QVariantList PanelWindow::resolvedThemeDefinitionsOn(
    const ArchDock::PanelDefinition &current,
    const QVariantMap &candidateValues,
    const QString &onlyTheme) const
{
    const std::optional<ArchDock::PanelDefinition> candidate =
        capabilityCandidateDefinitionOn(current, candidateValues);
    if (!candidate.has_value())
    {
        return {};
    }

    QVariantList result;
    const QVariantList themes = m_panelRegistry.themeDefinitions();
    result.reserve(themes.size());
    for (const QVariant &value : themes)
    {
        const QVariantMap catalogTheme = value.toMap();
        if (!onlyTheme.isEmpty() && catalogTheme.value(QStringLiteral("id")).toString() != onlyTheme)
        {
            continue;
        }
        QVariantMap theme = catalogTheme;
        if (theme.contains(QStringLiteral("packageManifest")))
        {
            QString projectionError;
            const std::optional<QVariantMap> projection =
                m_panelRegistry.builtInThemeRuntimeProjection(
                    theme.value(QStringLiteral("id")).toString(),
                    &projectionError);
            if (!projection.has_value())
            {
                theme.insert(QStringLiteral("available"), false);
                theme.insert(
                    QStringLiteral("reasonCode"),
                    projectionError.isEmpty()
                        ? QStringLiteral("theme-package-unavailable")
                        : projectionError);
                theme.insert(
                    QStringLiteral("themeProjectionStatus"),
                    QStringLiteral("error"));
                theme.insert(
                    QStringLiteral("themeProjectionError"), projectionError);
                result.append(theme);
                continue;
            }
            for (auto iterator = projection->cbegin();
                 iterator != projection->cend(); ++iterator)
            {
                theme.insert(iterator.key(), iterator.value());
            }
            theme.insert(
                QStringLiteral("themeProjectionStatus"),
                QStringLiteral("ready"));
            theme.insert(
                QStringLiteral("themeProjectionError"), QString{});
        }
        if (!ArchDock::PanelCapabilityResolver::themeProfileFromVariantMap(theme)
                 .has_value())
        {
            continue;
        }

        // A card is resolved exactly as Load resolves it: the theme's own
        // renderer tier and layout on this panel. Resolved with the tier the
        // panel wears now, every theme of another tier reads as unavailable
        // or is drawn by the wrong renderer.
        const QVariantMap themed = m_panelRegistry.themeCandidateForTheme(
            *candidate, catalogTheme, QStringLiteral("complete"));
        const bool available = themed.value(QStringLiteral("success")).toBool();
        const QVariantMap resolution = themed.value(
            QStringLiteral("capabilityResolution")).toMap();
        theme.insert(QStringLiteral("available"), available);
        theme.insert(
            QStringLiteral("reasonCode"),
            available ? resolution.value(QStringLiteral("reasonCode"))
                      : themed.value(QStringLiteral("errorCode")));
        theme.insert(QStringLiteral("capabilityResolution"), resolution);
        result.append(theme);
    }
    return result;
}

QVariantList PanelWindow::iconStyleDefinitions() const
{
    return m_panelRegistry.iconStyleDefinitions();
}

QVariantList PanelWindow::studioSegmentEntries(const ArchDock::PanelDefinition &candidate,
                                               QVariantList *available) const
{
    QVariantList entries = contentEntries(candidate);
    entries.append(statusEntriesFor(candidate, true));
    for (auto &value : entries) {
        auto entry = value.toMap();
        if (!entry.value(QStringLiteral("isStatus")).toBool()) {
            const auto overlay = entryOverlay(entry);
            for (auto it = overlay.cbegin(); it != overlay.cend(); ++it) entry.insert(it.key(), it.value());
            if (!candidate.content.showBadges) entry[QStringLiteral("badgeText")] = QString{};
            if (!candidate.content.showProgress) entry[QStringLiteral("progress")] = -1.0;
            if (!candidate.content.showTemporaryStatus) entry[QStringLiteral("temporaryStatus")] = QString{};
        } else {
            // A status source by its name alone (as "CPU"), not its
            // reading: Panel Studio's settings stay the same from one
            // sample to the next, so they are never read again for a
            // reading and what is being typed is not written over.
            // The Studio's views that show readings take them from
            // systemStatus while they show them.
            entry[QStringLiteral("displayName")] = entry.value(QStringLiteral("displayName")).toString()
                .section(QStringLiteral(": "), 0, 0);
            entry[QStringLiteral("statusText")] = QString{};
        }
        value = entry;
    }
    if (available)
        *available = entries;
    return ArchDock::PanelContentTransaction::segmentEntries(candidate, entries);
}

void PanelWindow::addStudioPreviewEntries(QVariantMap &state, const ArchDock::PanelDefinition &candidate,
                                          const QVariantList &panelFields, const QString &consumer) const
{
    // Panel Studio's preview draws the entries Panels > Segments carries.
    // Where that page is not offered (in 3D, with a skin), an Empty edge
    // panel or bar still shows the items it holds, as the desktop does.
    // With nothing on it, and on every other panel, the preview stays as it
    // was: a bare 3D preview would draw a stand and a bubble on each place.
    // The picture of a bar also has to know which widgets stand on it: it
    // grows for them as the bar does. They are no setting of the draft.
    if (consumer == QStringLiteral("studio") && candidate.host.edgeHost == QLatin1String("bar"))
        state.insert(QStringLiteral("barWidgets"), candidate.content.barWidgets);
    if (consumer != QStringLiteral("studio") || candidate.host.kind == ArchDock::PanelHostKind::FreeDesktop
        || !candidate.holdsOwnEntries())
        return;
    for (const QVariant &field : panelFields)
    {
        if (field.toMap().value(QStringLiteral("key")).toString() == QStringLiteral("segments"))
            return;
    }
    const QVariantList entries = studioSegmentEntries(candidate);
    if (!entries.isEmpty())
        state.insert(QStringLiteral("previewEntries"), entries);
}

// Panel Studio's truth: a field is offered only where it acts
// on the candidate's host, layout, renderer and theme. Every editor capability
// has exactly one rule in the switch below, which the compiler checks; a
// capability name the schema does not define is never offered (fail closed).
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wswitch"
QVariantList PanelWindow::panelSettingsEditorFields(
    const ArchDock::PanelDefinition &candidate,
    const ArchDock::CapabilityResolution &resolution,
    const QString &consumer,
    ArchDock::PanelSettingsFieldScope scope,
    const QString &savedVisibilityMode,
    const ProfilePanelContext *inProfile) const
{
    const QString normalizedConsumer = consumer.trimmed().toLower() ==
            QStringLiteral("studio")
        ? QStringLiteral("studio")
        : QStringLiteral("native");
    const bool freeHost = candidate.host.kind == ArchDock::PanelHostKind::FreeDesktop;
    const std::optional<ArchDock::RendererTier> tier = resolution.available
        ? resolution.renderer.effectiveTier : std::nullopt;
    // A 3D panel on a platform the renderer generates, which a decoration can
    // stand in the place of.
    const bool generatedPlatform = tier == ArchDock::RendererTier::True3D
        && m_panelRegistry.standsOnGeneratedPlatform(candidate);
    const QString content = candidate.content.type;
    // Content that holds applications: launchers, running tasks or both.
    const bool applicationContent = content == QStringLiteral("launcher") ||
        content == QStringLiteral("tasks") || content == QStringLiteral("hybrid");
    // An Empty panel, free, along an edge or a bar, holds the folders, files
    // and applications added to it.
    const bool emptyContent = content == QStringLiteral("empty");
    // Content filled by dropping applications, folders and files on it:
    // launchers, both kinds, and every Empty panel's own items.
    const bool droppedContent = content == QStringLiteral("launcher") ||
        content == QStringLiteral("hybrid") || emptyContent;
    // Whether an Empty panel holds an application among its own items: what
    // applications report shows on those alone. Looked up once, and only when
    // a Notifications row asks.
    std::optional<bool> heldApplication;
    const auto holdsApplication = [&]()
    {
        if (!heldApplication.has_value())
        {
            heldApplication = emptyContent && holdsOwnApplication(candidate);
        }
        return *heldApplication;
    };
    const auto controlAvailable = [&resolution](const QString &id)
    {
        for (const ArchDock::CapabilityDecision &decision : resolution.controls)
        {
            if (decision.id == id)
            {
                return decision.available;
            }
        }
        return false;
    };
    const auto layoutAvailable = [&resolution](const QString &id)
    {
        for (const ArchDock::CapabilityDecision &decision : resolution.layouts)
        {
            if (decision.id == id)
            {
                return decision.available;
            }
        }
        return false;
    };
    // The screen the candidate stands on, found as Arch Dock finds a
    // panel's; -1 without screens.
    const auto candidateScreenIndex = [&candidate]()
    {
        QStringList screenIds;
        for (const QScreen *screen : QGuiApplication::screens())
            screenIds.append(ArchDock::persistentScreenId(screen));
        return ArchDock::resolvedScreenIndex(screenIds, candidate.host.screenId, candidate.host.screenIndex);
    };

    // The edge panels the candidate stands among, looked up once, and a
    // setting of the panel as it is saved: the desktop's, or its profile's.
    std::optional<QList<ArchDock::EdgePanel>> desktopEdgePanels;
    const auto edgePanelsAround = [&]() -> const QList<ArchDock::EdgePanel> &
    {
        if (inProfile)
            return inProfile->edgePanels;
        if (!desktopEdgePanels)
            desktopEdgePanels = edgePanels();
        return *desktopEdgePanels;
    };
    const auto savedValue = [&](const QString &key)
    {
        return inProfile ? inProfile->saved.value(key) : m_panelRegistry.panelValue(candidate.identity.id, key);
    };

    // The candidate's theme projection, built once for every field that asks
    // (it was built again for each 3D field of every edit).
    std::optional<std::optional<QVariantMap>> projectedTheme;
    const auto themeProjection = [&]() -> const std::optional<QVariantMap> & {
        if (!projectedTheme.has_value())
            projectedTheme = m_panelRegistry.themeRuntimeProjection(candidate);
        return *projectedTheme;
    };
    // Declarations govern shape and style controls. Resolve once;
    // repeated package projections would regress the Studio latency gate.
    std::optional<std::optional<QVariantMap>> projectedIconStyle;
    const auto iconStyleProjection = [&]() -> const std::optional<QVariantMap> & {
        if (!projectedIconStyle.has_value())
            projectedIconStyle = m_panelRegistry.iconStyleRuntimeProjection(candidate);
        return *projectedIconStyle;
    };
    std::optional<QVariantList> declaredIconLayers;
    const auto iconLayers = [&]() -> const QVariantList & {
        if (!declaredIconLayers.has_value())
        {
            declaredIconLayers.emplace();
            const auto &style = iconStyleProjection();
            if (style)
            {
                const auto roles = style->value(QStringLiteral("layers")).toMap();
                for (auto it = roles.cbegin(); it != roles.cend(); ++it)
                {
                    QVariantList layers = it.value().toList();
                    if (!it.value().toMap().isEmpty())
                        layers.append(it.value());
                    for (const QVariant &value : layers)
                    {
                        QVariantMap layer = value.toMap();
                        layer.insert(QStringLiteral("role"), it.key());
                        declaredIconLayers->append(layer);
                    }
                }
            }
        }
        return *declaredIconLayers;
    };
    const bool drawsTiles = candidate.iconStyle.tilesEnabled || std::any_of(
        candidate.iconStyle.perEntryOverrides.cbegin(), candidate.iconStyle.perEntryOverrides.cend(),
        [](const auto &entry) { return entry.tileEnabled.value_or(false); });
    // Whether it wears a blade of light coming out of a hilt.
    const auto wearsBlade = [&]() {
        return panelWearsDecoration(candidate, tier, generatedPlatform)
            && ArchDock::decorationHasHilt(
                candidate.surface.parameters3D.value(QStringLiteral("panelDecoration")).toString());
    };
    // Which of the widgets that any other decoration, and a skin, has a place
    // of its own for in a bar (PanelButtons.js) the bar holds: an application launcher, and a
    // power widget or a user switcher.
    const auto barHolds = [&](const QStringList &plugins) {
        return candidate.host.edgeHost == QLatin1String("bar")
            && (tier == ArchDock::RendererTier::Procedural2D || tier == ArchDock::RendererTier::Skinned2D)
            && std::any_of(candidate.content.barWidgets.cbegin(), candidate.content.barWidgets.cend(), [&](const QString &widget) {
                   return plugins.contains(widget.section(QLatin1Char(':'), 1));
               });
    };
    const bool barLauncher = barHolds({QStringLiteral("org.kde.plasma.kickoff"), QStringLiteral("org.kde.plasma.kicker"),
                                       QStringLiteral("org.kde.plasma.kickerdash")});
    const bool barPower = barHolds({QStringLiteral("org.kde.plasma.lock_logout"), QStringLiteral("org.kde.plasma.userswitcher")});
    // (The first power button and the first user switcher stand at the bar's
    // ends. On a look they are parts of it and stand on nothing.)
    const QStringList buttonsAtEnds{QStringLiteral("org.kde.plasma.lock_logout"), QStringLiteral("org.kde.plasma.userswitcher")};
    const QStringList partsOfLook = tier == ArchDock::RendererTier::Skinned2D || panelWearsDecoration(candidate, tier, generatedPlatform)
        ? buttonsAtEnds : QStringList{};
    // Whether the bar holds a widget other than one each of `parts`, its
    // launcher, what shows nothing there, and `without`.
    const auto barHoldsMore = [&](QStringList parts, const QStringList &without) {
        static const QStringList bare{QStringLiteral("org.kde.plasma.kickoff"), QStringLiteral("org.kde.plasma.kicker"),
                                      QStringLiteral("org.kde.plasma.kickerdash"), QStringLiteral("org.kde.plasma.panelspacer"),
                                      QStringLiteral("org.kde.latte.spacer"), QStringLiteral("org.kde.plasma.marginsseparator")};
        return candidate.host.edgeHost == QLatin1String("bar")
            && (tier == ArchDock::RendererTier::Procedural2D || tier == ArchDock::RendererTier::Skinned2D)
            && std::any_of(candidate.content.barWidgets.cbegin(), candidate.content.barWidgets.cend(), [&](const QString &widget) {
                   const QString plugin = widget.section(QLatin1Char(':'), 1);
                   return !plugin.isEmpty() && !bare.contains(plugin) && !without.contains(plugin) && !parts.removeOne(plugin);
               });
    };
    const bool barShowsWidgets = barHoldsMore(partsOfLook, {});
    // (The two that show applications' own icons have no letters or symbols.)
    const bool barShowsLetters = barHoldsMore(partsOfLook, {QStringLiteral("org.kde.plasma.icon"), QStringLiteral("org.kde.plasma.quicklaunch")});
    const auto glassValue = [&](const char *name, const char *usual) {
        return candidate.surface.parameters3D.value(QLatin1String(name), QLatin1String(usual)).toString();
    };
    // Whether the icons stand bare on the panel's decoration, as IconScene
    // decides it (tilePicked): no custom tile, no icon style with a tile of
    // its own, no texture or thickness on a flat panel, and no icon with its
    // own tile switched on. Looked up once, when asked.
    std::optional<bool> bareOnDecoration;
    const auto iconsBareOnDecoration = [&]() {
        if (!bareOnDecoration.has_value())
        {
            const auto &style = candidate.iconStyle;
            const bool flatTilePicked = tier != ArchDock::RendererTier::True3D
                && (style.tileTexture != QStringLiteral("none") || style.tileThickness > 0.0);
            const auto styleHasTile = [&]() {
                const auto &layers = iconLayers();
                return std::any_of(layers.cbegin(), layers.cend(), [](const QVariant &value) {
                    const QVariantMap layer = value.toMap();
                    const QString option = layer.value(QStringLiteral("option")).toString();
                    return layer.value(QStringLiteral("role")).toString() == QStringLiteral("base")
                        && option != QStringLiteral("shape-override") && option != QStringLiteral("pedestal");
                });
            };
            bareOnDecoration = panelWearsDecoration(candidate, tier, generatedPlatform)
                && style.tileMode != QStringLiteral("custom") && !flatTilePicked
                && std::none_of(style.perEntryOverrides.cbegin(), style.perEntryOverrides.cend(),
                                [](const auto &entry) { return entry.tileEnabled.value_or(false); })
                && !styleHasTile();
        }
        return *bareOnDecoration;
    };
    const auto layerDrawn = [&](const QVariantMap &layer) {
        const QString option = layer.value(QStringLiteral("option")).toString();
        return drawsTiles && !iconsBareOnDecoration()
            && candidate.iconStyle.tileMode != QStringLiteral("custom")
            && layer.value(QStringLiteral("role")).toString() != QStringLiteral("mask")
            && !(option == QStringLiteral("pedestal") && !candidate.iconStyle.pedestalEnabled)
            && !(option == QStringLiteral("shape-override")
                 && candidate.iconStyle.shape == QStringLiteral("style-default"));
    };
    const auto hasIconLayer = [&](const auto &predicate, bool drawnOnly = false) {
        const auto &layers = iconLayers();
        return std::any_of(layers.cbegin(), layers.cend(), [&](const QVariant &value) {
            const QVariantMap layer = value.toMap();
            return (!drawnOnly || layerDrawn(layer)) && predicate(layer);
        });
    };
    const auto iconStyleDrawsLayers = [&]() {
        return hasIconLayer([](const QVariantMap &) { return true; }, true);
    };
    // Whether an icon with a style of its own draws that style's reflection:
    // its tile is on, and no custom tile takes the place of the style's
    // layers. Each style is resolved once.
    const auto entryStyleReflects = [&]() {
        const auto &style = candidate.iconStyle;
        if (style.tileMode == QStringLiteral("custom"))
            return false;
        QSet<QString> asked;
        return std::any_of(style.perEntryOverrides.cbegin(), style.perEntryOverrides.cend(), [&](const auto &entry) {
            const QString &reference = entry.styleReference;
            if (reference.isEmpty() || !entry.tileEnabled.value_or(style.tilesEnabled) || asked.contains(reference))
                return false;
            asked.insert(reference);
            return !m_panelRegistry.iconStyleDefinition(reference)
                        .value(QStringLiteral("layers")).toMap()
                        .value(QStringLiteral("reflection")).toMap().isEmpty();
        });
    };
    // On a baked 2.5D look the icons stand on the track its artwork declares
    // for the current state, not on the record's layout; only a closed track
    // can turn (LayoutEngine.trackSupportsRotation).
    const auto bakedTrack = [&]() -> QVariantMap {
        const auto &theme = themeProjection();
        if (!theme)
            return {};
        for (const QVariant &value : theme->value(QStringLiteral("tracks")).toList())
        {
            const QVariantMap track = value.toMap();
            const QString state = track.value(QStringLiteral("state")).toString();
            if (state.isEmpty() || state == candidate.presentation.mode)
                return track;
        }
        return {};
    };
    const bool baked = tier == ArchDock::RendererTier::Baked2_5D;

    QVariantList result;
    const QVariantList schemaFields = ArchDock::PanelSettingsSchema::editorDescriptors(
        scope, normalizedConsumer);
    for (const QVariant &value : schemaFields)
    {
        QVariantMap field = value.toMap();
        const QString key = field.value(QStringLiteral("key")).toString();
        const ArchDock::PanelSettingsFieldDescriptor *descriptor =
            ArchDock::PanelSettingsSchema::descriptor(scope, key);
        if (!descriptor)
        {
            continue;
        }
        if (!descriptor->editor.layouts.isEmpty() &&
            !descriptor->editor.layouts.contains(candidate.layout.pathType))
        {
            continue;
        }
        const std::optional<ArchDock::EditorCapability> capability =
            ArchDock::editorCapabilityFromName(descriptor->editor.capability);
        if (!capability.has_value())
        {
            continue;
        }

        bool available = false;
        // A field of this panel that draws nothing in its present state: not
        // shown, but kept and accepted, since it acts once the state changes
        // (a mechanism is chosen, the renderer changes) or a look needs it.
        bool inactive = false;
        QString lookOriginalLabel;
        switch (*capability)
        {
        case ArchDock::EditorCapability::ScreenPlacement:
            // Another display is all this control can choose.
            // A free panel on the desktop is dragged there: its place is
            // Plasma's. One kept in a profile is made anew where it says.
            available = QGuiApplication::screens().size() > 1 && (!freeHost || inProfile);
            break;
        case ArchDock::EditorCapability::ContentType:
        case ArchDock::EditorCapability::SurfaceOpacity:
            available = true;
            break;
        case ArchDock::EditorCapability::Visibility:
            // Only an edge panel's Plasma host can be hidden; a free panel is
            // drawn whatever it holds, and is removed instead (truth matrix).
            available = !freeHost;
            break;
        case ArchDock::EditorCapability::Segments:
        {
            const auto capabilities = ArchDock::PanelCapabilityResolver::segmentCapabilities(
                candidate, resolution, !m_systemStatus.availableSources().isEmpty());
            available = capabilities.value(QStringLiteral("available")).toBool();
            // The field is dropped below where it is not offered, so its
            // lists are not built for it.
            if (!available)
                break;
            field.insert(QStringLiteral("segmentCapabilities"), capabilities);
            QVariantList entries;
            field.insert(QStringLiteral("segmentEntries"), studioSegmentEntries(candidate, &entries));
            field.insert(QStringLiteral("availableEntries"), entries);
            break;
        }
        case ArchDock::EditorCapability::ApplicationOverlays:
            // Badges and progress come from the applications on this panel,
            // when the system reports them: an Empty panel's while it holds
            // one.
            available = m_overlayModel.available() && (applicationContent || holdsApplication());
            break;
        case ArchDock::EditorCapability::LaunchFeedback:
            available = applicationContent || holdsApplication();
            break;
        case ArchDock::EditorCapability::DropInput:
        case ArchDock::EditorCapability::FolderContent:
        {
            // Launcher and hybrid content and every Empty panel take drops,
            // and folders arrive by being dropped.
            available = droppedContent;
            // A free panel opens its folders as a fan or a ring of its own,
            // or along the dock, each with its setting, shown while that
            // layout is chosen; an edge panel's folders open a popup.
            static const QHash<QString, QString> shapeSettings{
                {QStringLiteral("folderFanOpening"), QStringLiteral("fan")},
                {QStringLiteral("folderRingSize"), QStringLiteral("ring")},
                {QStringLiteral("folderTrackReach"), QStringLiteral("track")},
            };
            if (available && shapeSettings.contains(key))
            {
                if (freeHost)
                {
                    if (candidate.content.folderLayout != shapeSettings.value(key))
                    {
                        inactive = true;
                    }
                }
                else
                {
                    // An edge panel's or a bar's popup opens every saved
                    // layout but Grid, Ring and Möbius as a fan, Fan opening
                    // wide, as a free panel's Fan opens. Ring size and how
                    // far a folder opens along the dock belong to free panels.
                    const QString &layout = candidate.content.folderLayout;
                    available = key == QStringLiteral("folderFanOpening");
                    if (available && (layout == QStringLiteral("grid") || layout == QStringLiteral("ring")
                                      || layout == QStringLiteral("mobius")))
                    {
                        inactive = true;
                    }
                }
            }
            // A ring the size of the panel needs a dock with a radius: the
            // layouts that turn and travel. Elsewhere Small is the only size.
            if (available && key == QStringLiteral("folderRingSize"))
            {
                const auto *sensitivity = ArchDock::PanelSettingsSchema::descriptor(
                    scope, QStringLiteral("scrollSensitivity"));
                if (!sensitivity || !sensitivity->editor.layouts.contains(candidate.layout.pathType))
                {
                    inactive = true;
                }
            }
            break;
        }
        case ArchDock::EditorCapability::EdgePlacement:
        case ArchDock::EditorCapability::Alignment:
        case ArchDock::EditorCapability::DynamicPlacement:
        case ArchDock::EditorCapability::VisibilityMode:
            // Placement along a screen edge and Plasma's panel visibility
            // belong to edge panels; a free panel has neither.
            available = !freeHost;
            // A bar of Arch Dock's own stands anywhere along its edge; a
            // panel Plasma holds stands its own offset past Arch Dock's usual
            // place, which Plasma uses only at the start or end of the edge
            // and set to a length: elsewhere, and on a panel as long as its
            // edge (its range below), the setting is hidden.
            if (key == QStringLiteral("offset") && available && candidate.host.edgeHost != QLatin1String("bar"))
                inactive = candidate.placement.alignment == QLatin1String("center") || candidate.placement.dynamic;
            // A panel that fills its edge runs it end to end, its icons in
            // the middle: there is no place along the edge to choose.
            if ((key == QStringLiteral("offset") || key == QStringLiteral("alignment")) && available
                && ArchDock::panelLengthChoice(candidate.placement.dynamic,
                                               candidate.placement.lengthMode.value_or(QString()))
                    == QLatin1String("fill"))
                inactive = true;
            break;
        case ArchDock::EditorCapability::LengthMutation:
        case ArchDock::EditorCapability::ThicknessMutation:
            // A free panel is drawn from its layout's radius, scale and icons;
            // a stored width or height reaches no renderer.
            available = !freeHost && controlAvailable(descriptor->editor.capability);
            break;
        case ArchDock::EditorCapability::ArbitraryXyPlacement:
            available = controlAvailable(descriptor->editor.capability);
            break;
        case ArchDock::EditorCapability::IconStateStyling:
        {
            available = controlAvailable(descriptor->editor.capability);
            // An icon's motion settings with no motion chosen move nothing,
            // so they are unseen until it has one.
            if (available && (key == QStringLiteral("animationTrigger") || key == QStringLiteral("animationSpeed")
                              || key == QStringLiteral("animationIntensity")))
                inactive = candidate.motion.iconProfile == QStringLiteral("none");
            // A whole turn stays one, however strong (MotionChannels.turnsWhole).
            if (key == QStringLiteral("animationIntensity")
                && QStringList{QStringLiteral("spin"), QStringLiteral("idle-rotate"), QStringLiteral("slow-y-turn")}
                       .contains(candidate.motion.iconProfile))
                inactive = true;
            // A spiral's icons and a star's stand where its shape puts them,
            // unless a theme's own track holds them. Only beside a hilt on a
            // star does the spacing keep them off it.
            if (available && freeHost && !baked && key == QStringLiteral("spacing"))
            {
                const QString &path = candidate.layout.pathType;
                const QString decoration = candidate.surface.parameters3D.value(QStringLiteral("panelDecoration")).toString();
                inactive = path == QStringLiteral("spiral") || (path == QStringLiteral("star")
                    && !(panelWearsDecoration(candidate, tier, generatedPlatform)
                         && ArchDock::decorationHiltReach(decoration) > 0));
            }
            const bool tileParameter = key == QStringLiteral("iconTileTexture")
                || key == QStringLiteral("iconTileThickness") || key == QStringLiteral("iconTileIconOffsetX")
                || key == QStringLiteral("iconTileIconOffsetY") || key == QStringLiteral("iconTileIconScale")
                || key == QStringLiteral("iconTileBevel") || key == QStringLiteral("iconTileMaterial")
                || key == QStringLiteral("iconTileElevation") || key == QStringLiteral("iconTileForm");
            if (available && tileParameter)
            {
                // Every tile holds its icon like a bubble: on a 3D panel a
                // glass shell, on a flat one the tile itself, so the flat 3D
                // plate's form, bevel and material are gone. The elevation
                // lifts a 3D panel's bubble; the texture and thickness belong
                // to a flat panel's tile.
                const bool true3D = tier == ArchDock::RendererTier::True3D;
                if (key == QStringLiteral("iconTileForm") || key == QStringLiteral("iconTileBevel")
                    || key == QStringLiteral("iconTileMaterial"))
                    available = false;
                else if (key == QStringLiteral("iconTileElevation"))
                    available = true3D;
                else if (key == QStringLiteral("iconTileTexture") || key == QStringLiteral("iconTileThickness"))
                    available = !true3D && (candidate.iconStyle.tileMode == QStringLiteral("custom")
                        || !iconStyleDrawsLayers() || hasIconLayer([](const QVariantMap &layer) {
                            return layer.value(QStringLiteral("role")).toString() == QStringLiteral("base")
                                && layer.value(QStringLiteral("followsIconShape")).toBool();
                        }));
                // A texture or a thickness picks a tile for icons standing
                // bare on a decoration; the rest needs a tile to act on.
                const bool picksTile = key == QStringLiteral("iconTileTexture")
                    || key == QStringLiteral("iconTileThickness");
                inactive = available && (!drawsTiles || (!picksTile && iconsBareOnDecoration()));
            }
            // Told to Panel Studio, whose Tile appearance then says so.
            if (available && key == QStringLiteral("iconTileMode"))
                field.insert(QStringLiteral("bareOnDecoration"), drawsTiles && iconsBareOnDecoration());
            // The tile's fill colour, opacity and border colour the panel's
            // own tile and a 3D panel's bubble; a flat panel showing an icon
            // style's own tile keeps the style's colours.
            const bool tileColour = key == QStringLiteral("iconTileColor") || key == QStringLiteral("iconTileOpacity")
                || key == QStringLiteral("iconTileBorderColor") || key == QStringLiteral("iconTileBorderWidth");
            if (available && tileColour)
            {
                const bool styleTile = candidate.iconStyle.tileMode != QStringLiteral("custom")
                    && iconStyleDrawsLayers() && hasIconLayer([](const QVariantMap &layer) {
                        return layer.value(QStringLiteral("role")).toString() == QStringLiteral("base");
                    });
                available = tier == ArchDock::RendererTier::True3D || !styleTile;
                inactive = available && (!drawsTiles || iconsBareOnDecoration());
            }
            const bool parameter = key == QStringLiteral("iconDiameter") || key == QStringLiteral("iconLogoSize")
                || key == QStringLiteral("iconOutlineWidth") || key == QStringLiteral("iconBodyColor")
                || key == QStringLiteral("iconOutlineColor") || key == QStringLiteral("iconGlowColor")
                || key == QStringLiteral("iconPedestalEnabled") || key == QStringLiteral("iconPedestalHeight")
                || key == QStringLiteral("iconPedestalColor");
            if (available && parameter)
            {
                const auto &style = iconStyleProjection();
                available = style && style->value(QStringLiteral("extensions")).toMap()
                    .contains(QStringLiteral("org.archdock.iconParameters"));
                // The colour of the light round every icon (Icons > Glow) is
                // this one too: offered while that glow shines, whatever the
                // style.
                const bool iconHalo = candidate.surface.parameters3D.value(QStringLiteral("iconGlow"), 0.0)
                    .toDouble() > 0.0;
                if (available && key.startsWith(QStringLiteral("iconPedestal")))
                {
                    available = drawsTiles && candidate.iconStyle.tileMode != QStringLiteral("custom")
                        && hasIconLayer([](const QVariantMap &layer) {
                            return layer.value(QStringLiteral("option")).toString() == QStringLiteral("pedestal");
                        });
                    inactive = available && key != QStringLiteral("iconPedestalEnabled")
                        && !candidate.iconStyle.pedestalEnabled;
                }
                else if (available && key == QStringLiteral("iconBodyColor"))
                {
                    available = hasIconLayer([](const QVariantMap &layer) {
                        return layer.value(QStringLiteral("role")).toString() == QStringLiteral("base")
                            && layer.value(QStringLiteral("option")).toString() != QStringLiteral("pedestal");
                    }, true);
                }
                else if (key == QStringLiteral("iconGlowColor"))
                {
                    available = iconHalo || (available && hasIconLayer([](const QVariantMap &layer) {
                        return layer.value(QStringLiteral("role")).toString() == QStringLiteral("glow");
                    }, true));
                }
                else if (available && (key == QStringLiteral("iconOutlineWidth")
                         || key == QStringLiteral("iconOutlineColor")))
                {
                    available = hasIconLayer([](const QVariantMap &layer) {
                        return layer.value(QStringLiteral("borderWidth")).toDouble() > 0;
                    }, true);
                    inactive = available && key == QStringLiteral("iconOutlineColor")
                        && candidate.iconStyle.outlineWidth == 0;
                }
            }
            break;
        }
        case ArchDock::EditorCapability::DynamicTint:
            // A theme's 2D tint capability does not tint its native mesh.
            // Native colour is the live material control on Panels > 3D. An
            // edge panel's 3D page holds its tilt and its render quality: the
            // panel's own colour still colours the platform generated for it.
            available = (tier != ArchDock::RendererTier::True3D || (!freeHost && generatedPlatform))
                && controlAvailable(descriptor->editor.capability);
            // A picture covers the whole band in its own colours, and a
            // decoration is drawn in its own.
            if (available && key == QStringLiteral("color")
                && (panelWearsPicture(candidate, tier) || panelWearsDecoration(candidate, tier, generatedPlatform)))
                inactive = true;
            break;
        case ArchDock::EditorCapability::DynamicGlow:
        {
            // The look's own light: a skin's or baked platform's glow art,
            // and the bright parts of an energy look - bolts, gas, tubes,
            // circuitry - in 2D and 3D, named for the look. A look with no
            // light of its own has nothing for it to scale.
            const QString look = panelLooks(candidate, tier).first().trimmed().toLower();
            const QString texture = panelLooks(candidate, tier).last().trimmed().toLower();
            static const QHash<QString, QString> names{
                {QStringLiteral("lightning"), QStringLiteral("Lightning glow")},
                {QStringLiteral("plasma"), QStringLiteral("Plasma glow")},
                {QStringLiteral("neon"), QStringLiteral("Neon glow")},
                {QStringLiteral("futuristic"), QStringLiteral("Circuit glow")},
                {QStringLiteral("aurora"), QStringLiteral("Aurora glow")}};
            const QString energy = names.contains(texture) ? texture : look;
            // A 3D platform's rim glows in every look; a flat surface has
            // light of its own only in an energy look.
            const bool lit = tier == ArchDock::RendererTier::Skinned2D
                || tier == ArchDock::RendererTier::Baked2_5D || tier == ArchDock::RendererTier::True3D;
            // An edge panel's or a bar's flat look is a band as deep as the
            // panel, drawn without a halo so that its light stays in the
            // panel (PanelProcedural2D). Neon's light is all halo and
            // Aurora's curtains do not take the setting, so neither has a
            // light there for it to scale; Lightning's strikes and Plasma's
            // and Circuit's moving light still do.
            const bool bandWithoutLight = !freeHost && tier == ArchDock::RendererTier::Procedural2D
                && (energy == QStringLiteral("neon") || energy == QStringLiteral("aurora"));
            available = tier.has_value() && (lit ? controlAvailable(descriptor->editor.capability)
                                                 : names.contains(energy) && !bandWithoutLight);
            if (available && names.contains(energy))
                field.insert(QStringLiteral("label"), names.value(energy));
            // A decoration is drawn with its own lights in the look's place.
            if (panelWearsDecoration(candidate, tier, generatedPlatform))
                inactive = true;
            break;
        }
        case ArchDock::EditorCapability::PresentationMechanism:
        {
            // Only mechanisms this panel's host and theme both declare may be
            // offered. The whole presentation group disappears when the panel
            // has no way to collapse at all, rather than presenting a resting
            // state or a reveal handle that nothing could ever draw. A free
            // panel has none.
            QStringList mechanisms;
            for (const ArchDock::CapabilityDecision &decision :
                 resolution.presentationMechanisms)
            {
                if (decision.available)
                {
                    mechanisms.append(decision.id);
                }
            }
            const bool collapsible = std::any_of(
                mechanisms.cbegin(),
                mechanisms.cend(),
                [](const QString &mechanism)
                {
                    return mechanism != QStringLiteral("open");
                });
            available = resolution.available && collapsible;
            // With the open mechanism nothing opens or closes, so only the
            // choice of a mechanism and the resting state are shown; the
            // settings of a mechanism wait until one is chosen.
            if (available && candidate.presentation.collapseMechanism == QStringLiteral("open") &&
                key != QStringLiteral("presentationMode") && key != QStringLiteral("collapseMechanism"))
            {
                inactive = true;
            }
            // A blade of light closes into its hilt whatever the mechanism,
            // and the hilt is what is left to open it by.
            if (available && (key == QStringLiteral("collapseMechanism") || key == QStringLiteral("collapseAxis")
                              || key == QStringLiteral("revealHandle"))
                && wearsBlade())
            {
                inactive = true;
            }
            // A branch, a banner or a wand has nothing that opens and closes:
            // that is offered on one only while it rests closed already, for
            // it to be opened again.
            if (available && !wearsBlade() && panelWearsDecoration(candidate, tier, generatedPlatform)
                && candidate.presentation.collapseMechanism == QStringLiteral("open")
                && candidate.presentation.mode == QStringLiteral("open"))
            {
                inactive = true;
            }
            if (available && key == QStringLiteral("collapseMechanism"))
            {
                field.insert(QStringLiteral("choices"), mechanisms);
            }
            break;
        }
        case ArchDock::EditorCapability::Layout:
            // A native panel's applet lays its own row out along the edge, so
            // the record's layout, scale and padding never reach it.
            if (!freeHost)
            {
                break;
            }
            available = key == QStringLiteral("layout")
                ? true
                : layoutAvailable(candidate.layout.pathType);
            // A baked look places its icons on its artwork's own track, so
            // its Dock layout draws nothing different; it still decides the
            // look's compatibility and the 3D and flat drawings (truth matrix).
            if (available && key == QStringLiteral("layout") && baked)
            {
                inactive = true;
            }
            // Padding is the margin of a skin's artwork around the icons; the
            // other renderers draw nothing in it.
            if (available && key == QStringLiteral("layoutPadding"))
            {
                available = tier == ArchDock::RendererTier::Skinned2D;
            }
            // A true-3D icon stands upright facing the viewer on any path.
            if (available && key == QStringLiteral("pathOrientation"))
            {
                available = tier != ArchDock::RendererTier::True3D;
            }
            break;
        case ArchDock::EditorCapability::WholePanelRotation:
        {
            available = resolution.rotation.available;
            // An open baked track (an arc) cannot turn under its artwork; any
            // other track is closed, as LayoutEngine.trackShape() reads it.
            // Its entries still travel along it, so the
            // motion settings stay and move the items only.
            const bool turns = !(available && baked &&
                bakedTrack().value(QStringLiteral("shape")).toString() == QStringLiteral("arc"));
            const bool itemMotion = key == QStringLiteral("panelRotationMode") ||
                key == QStringLiteral("panelRotationTrigger") ||
                key == QStringLiteral("panelMotionTarget") ||
                key == QStringLiteral("panelTravelSpeed") ||
                key == QStringLiteral("scrollSensitivity");
            if (available && !turns && !itemMotion)
            {
                available = false;
            }
            // Only the static layout angle takes the resolved degree range;
            // the motion fields share the gate but keep their own schema
            // bounds.
            if (available && key == QStringLiteral("layoutAngle"))
            {
                field.insert(QStringLiteral("minimumValue"),
                             resolution.rotation.minimumDegrees);
                field.insert(QStringLiteral("maximumValue"),
                             resolution.rotation.maximumDegrees);
            }
            // The speeds and the trigger act while continuous motion runs,
            // each speed on what it moves; the wheel follows "Continuous
            // motion moves" whether or not anything runs.
            if (available)
            {
                const bool continuous = candidate.layout.rotationMode != QStringLiteral("none");
                const QString target = turns ? candidate.layout.motionTarget : QStringLiteral("items");
                if (key == QStringLiteral("panelMotionTarget") && !turns)
                {
                    inactive = true;
                }
                if (key == QStringLiteral("panelRotationTrigger") && !continuous)
                {
                    inactive = true;
                }
                if (key == QStringLiteral("panelTravelSpeed") &&
                    (!continuous || target == QStringLiteral("panel")))
                {
                    inactive = true;
                }
                if (key == QStringLiteral("panelRotationSpeed") &&
                    (!continuous || target == QStringLiteral("items")))
                {
                    inactive = true;
                }
            }
            break;
        }
        case ArchDock::EditorCapability::Scene3DQuality:
        case ArchDock::EditorCapability::Scene3DShape:
        {
            const auto renderer = std::find_if(resolution.rendererChoices.cbegin(),
                resolution.rendererChoices.cend(), [](const auto &choice) {
                    return choice.tier == ArchDock::RendererTier::True3D && choice.available;
                });
            // An edge panel in 3D has settings of its own: its tilt, how far
            // it leans from the screen's edge toward the middle, the quality
            // it is drawn at, and the height of its Auto stands' column, as a
            // free panel's. The scene sets the rest of its 3D for it.
            const bool edgeTilt = !freeHost && key == QStringLiteral("scene3DCameraPitch");
            static const QSet<QString> edgeOwn{QStringLiteral("scene3DCameraPitch"),
                                               QStringLiteral("scene3DQuality"),
                                               QStringLiteral("scene3DIconElevation")};
            const bool edgeOffered = !freeHost && edgeOwn.contains(key);
            available = (freeHost || edgeOffered) && resolution.available
                && resolution.renderer.effectiveTier == ArchDock::RendererTier::True3D
                && renderer != resolution.rendererChoices.cend();
            if (available)
            {
                const auto &theme = themeProjection();
                available = theme && theme->value(QStringLiteral("valid")).toBool()
                    && !theme->value(QStringLiteral("scene3D")).toMap().isEmpty()
                    && !theme->value(QStringLiteral("scene3DResources")).toMap().isEmpty();
                // Seen as its look is, where the panel was given no angle of
                // its own.
                static const QHash<QString, std::pair<QString, double>> seenAs{
                    {QStringLiteral("scene3DCameraPitch"), {QStringLiteral("cameraPitch"), 25.0}},
                    {QStringLiteral("scene3DCameraYaw"), {QStringLiteral("cameraYaw"), 0.0}},
                    {QStringLiteral("scene3DFieldOfView"), {QStringLiteral("fieldOfView"), 40.0}}};
                if (const auto angle = seenAs.constFind(key); available && angle != seenAs.cend())
                    field.insert(QStringLiteral("defaultValue"), theme->value(QStringLiteral("scene3D"))
                        .toMap().value(angle->first, angle->second));
                // It leans either way, its side toward the screen's middle
                // going into the screen above 0 and its side on the screen's
                // edge below 0, as far as its icons still fit in the panel
                // (PanelScene3D.edgeTiltLimit).
                if (available && edgeTilt)
                {
                    field.insert(QStringLiteral("label"), QStringLiteral("Tilt"));
                    field.insert(QStringLiteral("minimumValue"), -60.0);
                    field.insert(QStringLiteral("maximumValue"), 60.0);
                    field.insert(QStringLiteral("defaultValue"),
                        qBound(-60.0, field.value(QStringLiteral("defaultValue")).toDouble(), 60.0));
                    // A round blade has no tilt (PanelScene3D.decorationRound).
                    inactive = wearsBlade()
                        && candidate.surface.parameters3D.value(QStringLiteral("panelDecorationShape")).toString()
                               == QStringLiteral("round");
                }
                // Only a generated platform has a shape to adjust; a theme's
                // own mesh is drawn as its theme made it.
                if (available && *capability == ArchDock::EditorCapability::Scene3DShape)
                    available = theme->value(QStringLiteral("scene3D")).toMap()
                        .contains(QStringLiteral("generated"));
                // Pedestal height is Auto's column height; with another stand
                // choice it changes nothing, so it is kept unseen.
                if (available && key == QStringLiteral("scene3DIconElevation")
                    && candidate.surface.parameters3D.value(QStringLiteral("pedestalShape"),
                           QStringLiteral("none")).toString() != QStringLiteral("auto"))
                    inactive = true;
                // An edge panel's near camera sees a taller column as a spike
                // running off the screen, so there it goes up to 1.2 icon
                // sizes (PanelScene3D.autoColumnHeight).
                if (available && !freeHost && key == QStringLiteral("scene3DIconElevation"))
                    field.insert(QStringLiteral("maximumValue"), 1.2);
                // The platform colour does nothing under a picture or a
                // decoration.
                if (available && key == QStringLiteral("scene3DColor")
                    && (panelWearsPicture(candidate, tier) || panelWearsDecoration(candidate, tier, generatedPlatform)))
                    inactive = true;
            }
            break;
        }
        case ArchDock::EditorCapability::BakedTilt:
        {
            const auto &theme = themeProjection();
            if (freeHost && resolution.available
                && resolution.renderer.effectiveTier == ArchDock::RendererTier::Baked2_5D && theme)
            {
                const auto tracks = theme->value(QStringLiteral("tracks")).toList();
                for (const auto &trackValue : tracks)
                {
                    const auto track = trackValue.toMap();
                    const auto state = track.value(QStringLiteral("state")).toString();
                    if (!state.isEmpty() && state != candidate.presentation.mode) continue;
                    const auto tilt = track.value(QStringLiteral("tilt")).toMap();
                    if (tilt.isEmpty()) continue;
                    const double minimum = qMax(-60.0, tilt.value(QStringLiteral("minimumDegrees")).toDouble());
                    const double maximum = qMin(60.0, tilt.value(QStringLiteral("maximumDegrees")).toDouble());
                    if (maximum <= minimum) continue;
                    field.insert(QStringLiteral("minimumValue"), minimum);
                    field.insert(QStringLiteral("maximumValue"), maximum);
                    field.insert(QStringLiteral("defaultValue"), qBound(minimum,
                        tilt.value(QStringLiteral("defaultDegrees"), 0.0).toDouble(), maximum));
                    available = true;
                    break;
                }
            }
            break;
        }
        case ArchDock::EditorCapability::ProceduralSurface:
            // An edge panel's or a bar's 3D plate is generated along its edge
            // and wears the flat panelpaper as its Default (PanelScene3D); its
            // 3D page holds its own few settings, so the list stays on
            // Appearance. A free 3D panel picks its look in its 3D Panelpaper.
            available = tier == ArchDock::RendererTier::Procedural2D
                || (key == QStringLiteral("appearance") && !freeHost && generatedPlatform);
            if (key == QStringLiteral("sparkleIntensity"))
                available = available && (candidate.surface.appearance == QStringLiteral("crystal")
                    || candidate.surface.appearance == QStringLiteral("plasma"));
            // A decoration is drawn in the look's place.
            inactive = panelWearsDecoration(candidate, tier, generatedPlatform);
            break;
        case ArchDock::EditorCapability::Decoration:
            // A decoration remakes a flat panel's outline, or stands as a
            // solid in a generated 3D platform's place; its motion only while
            // one is worn, its speed only while it moves.
            available = decorationFits(tier, generatedPlatform);
            if (key != QStringLiteral("panelDecoration"))
                inactive = !panelWearsDecoration(candidate, tier, generatedPlatform)
                    || (key == QStringLiteral("panelDecorationSpeed")
                        && !candidate.surface.parameters3D.value(QStringLiteral("panelDecorationAnimation"), true).toBool());
            // Which of the two is on the bar, where only one is: Panel Studio
            // names the end that one is at.
            if (key == QStringLiteral("panelDecorationHandleSide") && barLauncher != barPower)
                field.insert(QStringLiteral("barButtons"), barLauncher ? QStringLiteral("launcher") : QStringLiteral("power"));
            // A skin along a bar has the launcher and the power button on its
            // end pieces, and one with no decoration on its round ends, where
            // they only glide.
            if (candidate.host.edgeHost == QLatin1String("bar")
                && (tier == ArchDock::RendererTier::Skinned2D
                    || (tier == ArchDock::RendererTier::Procedural2D && key != QStringLiteral("panelDecorationSlide")
                        && !panelWearsDecoration(candidate, tier, generatedPlatform)))
                && (key == QStringLiteral("panelDecorationHandleSide") || key == QStringLiteral("panelDecorationButtons")
                    || key == QStringLiteral("panelDecorationSlide")))
            {
                available = true;
                inactive = key == QStringLiteral("panelDecorationButtons") ? !barLauncher || !barPower : !barLauncher && !barPower;
                break;
            }
            // Only an edge panel in 3D presses what it wears flat.
            if (key == QStringLiteral("panelDecorationShape"))
            {
                available = available && !freeHost && tier == ArchDock::RendererTier::True3D;
                inactive = inactive || !wearsBlade();
            }
            // A hilt goes from end to end of a panel that has two, and along a
            // straight row from gap to gap (PanelScene.hiltSlides).
            if (key == QStringLiteral("panelDecorationHandleSide") || key == QStringLiteral("panelDecorationHandlePlace"))
            {
                static const QStringList rows{QStringLiteral("horizontal"), QStringLiteral("vertical"),
                                              QStringLiteral("adaptive")};
                static const QStringList open{QStringLiteral("diagonal"), QStringLiteral("arc"), QStringLiteral("semicircle"),
                                              QStringLiteral("fan"), QStringLiteral("radial"), QStringLiteral("ribbon"),
                                              QStringLiteral("horizontal-curve"), QStringLiteral("vertical-curve")};
                const bool side = key == QStringLiteral("panelDecorationHandleSide");
                const bool twin = ArchDock::decorationHiltReach(
                    candidate.surface.parameters3D.value(QStringLiteral("panelDecoration")).toString()) > 0;
                const QString &layout = candidate.layout.pathType;
                // On another decoration a bar's launcher and power button go
                // from end to end too.
                inactive = inactive || (wearsBlade() ? side == twin || !(rows.contains(layout) || (side && open.contains(layout)))
                                                     : !side || (!barLauncher && !barPower));
            }
            // They are seen on their way on a flat panel at a screen edge that
            // runs straight (PanelDecoration2D.slideLine).
            if (key == QStringLiteral("panelDecorationSlide"))
            {
                static const QStringList straight{QStringLiteral("horizontal"), QStringLiteral("vertical"), QStringLiteral("adaptive")};
                available = available && !freeHost && tier != ArchDock::RendererTier::True3D;
                // (A single blade's hilt goes over the row only in a bar.)
                const bool slides = wearsBlade()
                    ? candidate.host.edgeHost == QLatin1String("bar") || ArchDock::decorationHiltReach(
                          candidate.surface.parameters3D.value(QStringLiteral("panelDecoration")).toString()) > 0
                    : barLauncher || barPower;
                inactive = inactive || !straight.contains(candidate.layout.pathType) || !slides;
            }
            if (key == QStringLiteral("panelDecorationButtons"))
            {
                available = available && candidate.host.edgeHost == QLatin1String("bar");
                inactive = inactive || wearsBlade() || !barLauncher || !barPower;
            }
            break;
        case ArchDock::EditorCapability::BarWidgets:
            // A bar that holds a widget other than its launcher and what
            // shows nothing there (the bar's `glassed`). The glass's own
            // settings act while there is any, its colour on tinted glass, and
            // a symbol style's while one is chosen, its colour as "custom".
            available = barShowsWidgets;
            // Only what stands in the bar's row asks for room.
            if (key == QStringLiteral("barGrows") || key == QStringLiteral("barGlassRoom"))
                available = barHoldsMore(buttonsAtEnds, {});
            // It grows for the icons that hang from a branch or a vine too.
            if (key == QStringLiteral("barGrows"))
                available = available || (candidate.host.edgeHost == QLatin1String("bar") && panelWearsDecoration(candidate, tier, generatedPlatform)
                    && ArchDock::decorationHangsIcons(candidate.surface.parameters3D.value(QStringLiteral("panelDecoration")).toString()));
            else if (key.startsWith(QStringLiteral("barSymbol")))
            {
                available = barShowsLetters;
                inactive = key != QStringLiteral("barSymbolStyle") && (glassValue("barSymbolStyle", "plain") == QStringLiteral("plain")
                    || (key == QStringLiteral("barSymbolColour") && glassValue("barSymbolFinish", "own") != QStringLiteral("custom")));
            }
            else
                inactive = key != QStringLiteral("barGlass") && (glassValue("barGlass", "together") == QStringLiteral("off")
                    || (key == QStringLiteral("barGlassColour") && glassValue("barGlassKind", "frosted") != QStringLiteral("tinted")));
            break;
        case ArchDock::EditorCapability::BarDepth:
            // Of the decoration along a bar, or of the flat look it wears
            // without one: on which of them its relief and its thickness show
            // Panel Studio knows (DecorationScene.js, LayoutEngine.js).
            available = candidate.host.edgeHost == QLatin1String("bar");
            inactive = panelWearsDecoration(candidate, tier, generatedPlatform) == key.startsWith(QLatin1String("barPaper"))
                || tier != ArchDock::RendererTier::Procedural2D;
            break;
        case ArchDock::EditorCapability::DecorationColours:
            // Which colours a decoration takes is its own: Panel Studio
            // offers only those (DecorationScene.colourControls).
            available = decorationFits(tier, generatedPlatform);
            inactive = !panelWearsDecoration(candidate, tier, generatedPlatform);
            break;
        case ArchDock::EditorCapability::ArtworkFit:
            // How an imported picture is fitted into the file made of it for
            // the panel's size. No renderer draws that file: a package's
            // pictures are drawn as the package says.
            available = false;
            break;
        case ArchDock::EditorCapability::TileShape:
            // A package-declared silhouette follows the chosen shape.
            available = controlAvailable(QStringLiteral("icon-state-styling")) &&
                drawsTiles && (candidate.iconStyle.tileMode == QStringLiteral("custom") || !iconStyleDrawsLayers()
                    || hasIconLayer([](const QVariantMap &layer) {
                        return layer.value(QStringLiteral("followsIconShape")).toBool();
                    }));
            inactive = available && iconsBareOnDecoration();
            break;
        case ArchDock::EditorCapability::Identity:
            available = true;
            break;
        case ArchDock::EditorCapability::PanelPicture:
            available = tier == ArchDock::RendererTier::Procedural2D || tier == ArchDock::RendererTier::True3D;
            inactive = panelWearsDecoration(candidate, tier, generatedPlatform) || drawnAsStrips(candidate, tier);
            break;
        case ArchDock::EditorCapability::PictureRelief:
            // A panel wearing a picture stands out in relief, flat (its
            // picture embossed by its brightness) or in 3D (its mesh moving);
            // the direction, in or out of the band, is a 3D panel's.
            available = true;
            inactive = !panelWearsPicture(candidate, tier) || drawnAsStrips(candidate, tier)
                || (key == QStringLiteral("panelPictureDirection") && tier != ArchDock::RendererTier::True3D);
            break;
        case ArchDock::EditorCapability::Pedestals:
        {
            // Pedestals stand under the icons on every host and renderer:
            // Auto is a column on flat and 3D panels alike; new panels have
            // none. A setting that draws nothing is kept unseen: the panel's
            // stand settings without a shape, the speed without a motion,
            // the folder items' settings on content that holds no folders,
            // without stands under them or without Own settings.
            available = true;
            const QVariantMap &values = candidate.surface.parameters3D;
            const QString shape = values.value(QStringLiteral("pedestalShape"), QStringLiteral("none")).toString();
            const QString folderShape = values.value(QStringLiteral("folderPedestalShape"), QStringLiteral("same")).toString();
            const bool drawn = shape != QStringLiteral("none");
            const bool folderDrawn = folderShape == QStringLiteral("same") ? drawn : folderShape != QStringLiteral("none");
            const bool folderOwn = values.value(QStringLiteral("folderPedestalOwnStyle"), false).toBool();
            if (key.startsWith(QStringLiteral("folderPedestal")))
            {
                if (key == QStringLiteral("folderPedestalOwnStyle"))
                    inactive = !folderDrawn;
                else if (key != QStringLiteral("folderPedestalShape"))
                    inactive = !folderDrawn || !folderOwn;
                if (!droppedContent)
                    inactive = true;
                // On a 3D panel an opened folder's stands are seen as the
                // panel's own are, whatever their View angle.
                if (key == QStringLiteral("folderPedestalViewAngle"))
                    inactive = inactive || tier == ArchDock::RendererTier::True3D;
                if (key == QStringLiteral("folderPedestalAnimationSpeed"))
                    inactive = inactive || values.value(QStringLiteral("folderPedestalAnimation"),
                        QStringLiteral("none")).toString() == QStringLiteral("none");
                // A stand's colour does nothing under its own picture, nor
                // on stands wearing the panel's decoration (with no opacity
                // either). They are drawn flat on every panel, so a picture
                // on them never stands out in relief.
                const bool folderWearsDecoration
                    = standsWearDecoration(candidate, tier, generatedPlatform, freeHost, QStringLiteral("folderPedestal"));
                if (key == QStringLiteral("folderPedestalColor"))
                    inactive = inactive || standWearsOwnPicture(candidate, QStringLiteral("folderPedestal"))
                        || folderWearsDecoration;
                if (key == QStringLiteral("folderPedestalOpacity"))
                    inactive = inactive || folderWearsDecoration;
                if (key.startsWith(QStringLiteral("folderPedestalPicture")) && key != QStringLiteral("folderPedestalPicture"))
                    inactive = true;
                // Glow where light round the stand makes sense; its reach
                // only while it shines.
                if (key.startsWith(QStringLiteral("folderPedestalGlow")))
                    inactive = inactive || !standGlowFits(candidate, tier,
                        folderOwn ? QStringLiteral("folderPedestal") : QStringLiteral("pedestal"));
                if (key == QStringLiteral("folderPedestalGlowReach"))
                    inactive = inactive || (values.value(QStringLiteral("folderPedestalGlow"), 0.0).toDouble() <= 0.0
                        && values.value(QStringLiteral("folderPedestalAnimation"),
                               QStringLiteral("none")).toString() != QStringLiteral("glow"));
                if (key == QStringLiteral("folderPedestalAnimation")
                    && !standGlowFits(candidate, tier, QStringLiteral("folderPedestal")))
                {
                    QStringList choices = field.value(QStringLiteral("choices")).toStringList();
                    choices.removeAll(QStringLiteral("glow"));
                    field.insert(QStringLiteral("choices"), choices);
                }
            }
            else if (key != QStringLiteral("pedestalShape"))
            {
                inactive = !drawn;
                // View angle is a level stand's: every stand of a flat panel,
                // a 3D panel's unless it always lies on the panel (Stand facing:
                // On panel), where it takes the panel's own view. Stand facing
                // turns a 3D panel's stands only.
                const bool solidPanel = tier == ArchDock::RendererTier::True3D;
                if (key == QStringLiteral("pedestalViewAngle"))
                    inactive = inactive || (solidPanel && values.value(QStringLiteral("pedestalFacing"),
                        QStringLiteral("auto")).toString() == QStringLiteral("on-panel"));
                if (key == QStringLiteral("pedestalFacing"))
                    inactive = inactive || !solidPanel;
                if (key == QStringLiteral("pedestalAnimationSpeed"))
                    inactive = inactive || values.value(QStringLiteral("pedestalAnimation"),
                        QStringLiteral("none")).toString() == QStringLiteral("none");
                // A stand's colour does nothing under its own picture, nor
                // on stands wearing the panel's decoration (solid, so no
                // opacity either; an opened folder's stands following these
                // wear it too); its relief is a 3D stand's wearing one.
                const bool wearsDecoration = standsWearDecoration(candidate, tier, generatedPlatform, freeHost);
                if (key == QStringLiteral("pedestalColor"))
                    inactive = inactive || standWearsOwnPicture(candidate, QStringLiteral("pedestal")) || wearsDecoration;
                if (key == QStringLiteral("pedestalOpacity"))
                    inactive = inactive || wearsDecoration;
                if (key.startsWith(QStringLiteral("pedestalPicture")) && key != QStringLiteral("pedestalPicture"))
                    inactive = inactive || tier != ArchDock::RendererTier::True3D
                        || !standWearsOwnPicture(candidate, QStringLiteral("pedestal"));
                // Glow where light round the stand makes sense; its reach and
                // colour only while it shines; no glowing motion without it.
                const bool glowFits = standGlowFits(candidate, tier, QStringLiteral("pedestal"));
                const bool shining = values.value(QStringLiteral("pedestalGlow"), 0.0).toDouble() > 0.0
                    || values.value(QStringLiteral("pedestalAnimation"), QStringLiteral("none")).toString()
                        == QStringLiteral("glow");
                if (key.startsWith(QStringLiteral("pedestalGlow")))
                    inactive = inactive || !glowFits;
                if (key == QStringLiteral("pedestalGlowReach") || key == QStringLiteral("pedestalGlowColor"))
                    inactive = inactive || !shining;
                if (key == QStringLiteral("pedestalAnimation") && !glowFits)
                {
                    QStringList choices = field.value(QStringLiteral("choices")).toStringList();
                    choices.removeAll(QStringLiteral("glow"));
                    field.insert(QStringLiteral("choices"), choices);
                }
            }
            break;
        }
        case ArchDock::EditorCapability::Glow:
        {
            // Light round the panel, its icons or its tiles, each with its
            // own settings on its own Appearance:
            // where light round the look makes sense, and the reach and
            // colour only while it shines. An icon's picture glows in any
            // look; a tile glows where tiles are drawn.
            available = true;
            const QVariantMap &values = candidate.surface.parameters3D;
            const auto shining = [&values](const QString &intensity) {
                return values.value(intensity, 0.0).toDouble() > 0.0;
            };
            if (key.startsWith(QStringLiteral("panelGlow")))
            {
                // Plasma shines in its own colour (Light colour), so the
                // glow's has nothing to colour on a decoration.
                inactive = !panelGlowDrawn(candidate, tier, generatedPlatform)
                    || (key != QStringLiteral("panelGlow") && !shining(QStringLiteral("panelGlow")))
                    || (key == QStringLiteral("panelGlowColor")
                        && panelWearsDecoration(candidate, tier, generatedPlatform));
            }
            else if (key.startsWith(QStringLiteral("iconTileGlow")))
            {
                // Any tile that is drawn can glow: a custom one, the icon
                // style's own or, where the style has none, the panel's. The
                // texture is a flat tile's alone; a 3D panel's bubble glows
                // whatever the flat tile wears.
                inactive = !drawsTiles || iconsBareOnDecoration()
                    || (tier != ArchDock::RendererTier::True3D
                        && candidate.iconStyle.tileTexture != QStringLiteral("none")
                        && !glowFitsLook(candidate.iconStyle.tileTexture))
                    || (key != QStringLiteral("iconTileGlow") && !shining(QStringLiteral("iconTileGlow")));
            }
            else if (key.startsWith(QStringLiteral("iconGlow")))
            {
                inactive = key != QStringLiteral("iconGlow") && !shining(QStringLiteral("iconGlow"));
            }
            break;
        }
        case ArchDock::EditorCapability::IconSolid:
        {
            // 3D icons on every panel, flat or 3D, free, edge or bar, and
            // before any panel is made: offered unless Qt Quick 3D is known
            // to be missing (not installed, switched off or without its
            // scene), even where this panel cannot use the 3D renderer whole.
            const auto renderer = std::find_if(resolution.rendererChoices.cbegin(),
                resolution.rendererChoices.cend(), [](const auto &choice) {
                    return choice.tier == ArchDock::RendererTier::True3D;
                });
            available = renderer == resolution.rendererChoices.cend() || renderer->available
                || (renderer->reason != ArchDock::CapabilityReasonCode::RendererNotInstalled
                    && renderer->reason != ArchDock::CapabilityReasonCode::RendererDisabled
                    && renderer->reason != ArchDock::CapabilityReasonCode::RendererSceneUnavailable);
            break;
        }
        case ArchDock::EditorCapability::Hologram:
        {
            // Holograms on every Arch Dock panel, flat or 3D, each on its
            // part's own Hologram tab: the icons, the panel itself and its
            // stands (only where stands are drawn), each switched on of its
            // own. Its settings show while it is on; the glow's colour and
            // reach while it glows; the icons' Turning only on a 3D panel,
            // where they are solids; the projector light's colours,
            // strength, height and motion while it is on.
            available = true;
            const QVariantMap &values = candidate.surface.parameters3D;
            const auto flag = [&values](const char *name, bool fallback) {
                return values.value(QLatin1String(name), fallback).toBool();
            };
            const bool standsDrawn = values.value(QStringLiteral("pedestalShape"), QStringLiteral("none")).toString()
                != QStringLiteral("none");
            const bool icons = flag("hologramIcons", false);
            const bool beam = icons && flag("hologramBeam", true);
            const auto glowOff = [&values, &key](const QString &prefix) {
                return (key == prefix + QStringLiteral("GlowReach") || key == prefix + QStringLiteral("GlowColor"))
                    && values.value(prefix + QStringLiteral("Glow"), 1.0).toDouble() <= 0.0;
            };
            // Each part's hologram switch is always offered: turned on while
            // the stands have no shape, Panel Studio gives them one.
            if (key == QStringLiteral("hologramIcons") || key == QStringLiteral("hologramPanel")
                || key == QStringLiteral("hologramPedestals"))
                inactive = false;
            else if (key.startsWith(QStringLiteral("hologramPedestal")))
                inactive = !standsDrawn || !flag("hologramPedestals", false)
                    || glowOff(QStringLiteral("hologramPedestal"));
            else if (key.startsWith(QStringLiteral("hologramPanel")))
                inactive = !flag("hologramPanel", false) || glowOff(QStringLiteral("hologramPanel"));
            else if (key == QStringLiteral("hologramIconTurning"))
                inactive = !icons || tier != ArchDock::RendererTier::True3D;
            else if (key.startsWith(QStringLiteral("hologramIcon")) || key == QStringLiteral("hologramBeam"))
                inactive = !icons || glowOff(QStringLiteral("hologramIcon"));
            else
                // The projector light's colours, strength, glow, height and
                // motion; its glow's reach while it glows.
                inactive = !beam || glowOff(QStringLiteral("hologramBeam"));
            break;
        }
        case ArchDock::EditorCapability::Lightning:
        {
            // How much of the dark storm shows behind a lightning look's
            // bolts, only where something is drawn in lightning; on a free 3D
            // panel beside its material on the 3D page, on an edge panel's or
            // a bar's beside its panelpaper on Appearance.
            available = true;
            const bool stand = key.startsWith(QStringLiteral("pedestal"));
            const QVariantMap &values = candidate.surface.parameters3D;
            const QString shape = values.value(QStringLiteral("pedestalShape"), QStringLiteral("none")).toString();
            const bool drawn = shape != QStringLiteral("none");
            QStringList looks = stand ? QStringList{QString()} : panelLooks(candidate, tier);
            bool panelsPalette = false;
            if (stand)
            {
                // The looks the panel's stands are drawn in, and an opened
                // folder's following them, which are flat on every panel:
                // none for those wearing the panel's decoration, on an edge
                // panel or a bar the panel's own alone.
                const auto add = [&](const StandLook &worn) {
                    looks.append(worn.look);
                    panelsPalette = panelsPalette || (worn.panels && !worn.look.isEmpty());
                };
                if (!standsWearDecoration(candidate, tier, generatedPlatform, freeHost))
                    add(standLookDrawn(candidate, shape, tier == ArchDock::RendererTier::True3D));
                const QString chosen = values.value(QStringLiteral("folderPedestalShape"), QStringLiteral("same")).toString();
                const QString folderShape = chosen == QStringLiteral("same") ? shape : chosen;
                ArchDock::PanelDefinition folder = candidate;
                folder.surface.parameters3D.insert(QStringLiteral("pedestalShape"), folderShape);
                if (droppedContent && folderShape != QStringLiteral("none")
                    && !values.value(QStringLiteral("folderPedestalOwnStyle"), false).toBool()
                    && !(freeHost && standsWearDecoration(folder, tier, generatedPlatform, freeHost)))
                    add(standLookDrawn(candidate, folderShape, false));
            }
            const bool lightning = looks.contains(QStringLiteral("lightning"));
            const bool aurora = looks.contains(QStringLiteral("aurora"));
            // A 3D panel's scene paces the lightning on its stands too,
            // whatever the panel itself wears; stands wearing its decoration
            // have none.
            const bool standsStrike = !stand && drawn && tier == ArchDock::RendererTier::True3D
                && standLooks(candidate, tier, QStringLiteral("pedestal")).contains(QStringLiteral("lightning"))
                && !standsWearDecoration(candidate, tier, generatedPlatform, freeHost);
            // A decoration is drawn in the panel's look's place.
            const bool lookCovered = !stand && panelWearsDecoration(candidate, tier, generatedPlatform);
            if (key.endsWith(QStringLiteral("LookBackground")))
            {
                // The dark sky behind a clear-ground look's light.
                inactive = !lightning && !aurora;
                field.insert(QStringLiteral("label"), lightning ? QStringLiteral("Lightning background")
                                                                : QStringLiteral("Aurora background"));
            }
            else if (key.endsWith(QStringLiteral("LookColour")))
            {
                // A glowing look's palettes, its own first under its name.
                struct Palettes { const char *name; const char *original; QStringList others; };
                static const QList<std::pair<QString, Palettes>> palettes{
                    {QStringLiteral("lightning"), {"Lightning colour", "Storm",
                        {QStringLiteral("ice"), QStringLiteral("crimson"), QStringLiteral("toxic"),
                         QStringLiteral("solar"), QStringLiteral("arcane"), QStringLiteral("void"),
                         QStringLiteral("aurora"), QStringLiteral("rainbow")}}},
                    {QStringLiteral("aurora"), {"Aurora colour", "Borealis",
                        {QStringLiteral("emerald"), QStringLiteral("australis"), QStringLiteral("cosmic"),
                         QStringLiteral("solar"), QStringLiteral("rainbow")}}},
                    {QStringLiteral("plasma"), {"Plasma colour", "Violet", {QStringLiteral("rainbow")}}},
                    {QStringLiteral("neon"), {"Neon colour", "Cyan", {QStringLiteral("rainbow")}}},
                    {QStringLiteral("futuristic"), {"Circuit colour", "Original", {QStringLiteral("rainbow")}}},
                    // Polished metal's faint rainbow; a lime stays a lime.
                    {QStringLiteral("metallic"), {"Metal finish", "Steel",
                        {QStringLiteral("chameleon"), QStringLiteral("iridescent")}}},
                    {QStringLiteral("plate"), {"Metal finish", "Steel",
                        {QStringLiteral("chameleon"), QStringLiteral("iridescent")}}},
                    // Water in its moods, and lava in its heats.
                    {QStringLiteral("river"), {"Water", "River",
                        {QStringLiteral("clear"), QStringLiteral("deep"), QStringLiteral("jade"),
                         QStringLiteral("sunset")}}},
                    {QStringLiteral("magma"), {"Lava", "Magma",
                        {QStringLiteral("ember"), QStringLiteral("blaze"), QStringLiteral("molten")}}}};
                const auto found = std::find_if(palettes.cbegin(), palettes.cend(), [&](const auto &entry) {
                    return looks.contains(entry.first);
                });
                inactive = found == palettes.cend();
                if (!inactive)
                {
                    field.insert(QStringLiteral("label"), QString::fromLatin1(found->second.name));
                    field.insert(QStringLiteral("choices"),
                                 QStringList{QStringLiteral("original")} + found->second.others);
                    // A stand in the panel's look wears the panel's palette
                    // until it is given one of its own.
                    lookOriginalLabel = panelsPalette ? tr("Same as the panel")
                                                      : QString::fromLatin1(found->second.original);
                }
            }
            else if (key == QStringLiteral("lookMotionSpeed"))
            {
                // Only an animated look moves: lightning strikes, plasma,
                // circuitry, aurora, water and lava flow; reduced motion
                // keeps them still.
                const bool flows = !lookCovered && (aurora || looks.contains(QStringLiteral("plasma"))
                    || looks.contains(QStringLiteral("futuristic")) || looks.contains(QStringLiteral("river"))
                    || looks.contains(QStringLiteral("magma")));
                const bool strikes = lightning && !lookCovered;
                inactive = !strikes && !flows && !standsStrike;
                field.insert(QStringLiteral("label"), strikes || !flows ? QStringLiteral("Strike rate")
                                                                        : QStringLiteral("Flow speed"));
            }
            if (stand)
                inactive = inactive || !drawn;
            else if (tier == ArchDock::RendererTier::True3D && freeHost)
                field.insert(QStringLiteral("section"), QStringLiteral("panels-3d"));
            if (lookCovered && key != QStringLiteral("lookMotionSpeed"))
                inactive = true;
            break;
        }
        case ArchDock::EditorCapability::GlobalRenderer:
            // Running-application indicators belong to edge panels and bars
            // whose entries carry running state: running tasks, both kinds,
            // and launchers, which mark those of theirs that run. An Empty
            // panel's own items never run; a free panel offers none.
            available = key != QStringLiteral("showIndicators") || (!freeHost && applicationContent);
            // Reflections: a 3D panel and 3D icons mirror their surroundings,
            // and an icon style, the panel's or one icon's own, may bring a
            // reflection. A flat panel with plain icons has nothing that
            // mirrors.
            if (key == QStringLiteral("showReflections"))
            {
                inactive = tier != ArchDock::RendererTier::True3D
                    && !candidate.surface.parameters3D.value(QStringLiteral("iconSolid"), false).toBool()
                    && !hasIconLayer([](const QVariantMap &layer) {
                        return layer.value(QStringLiteral("role")).toString() == QStringLiteral("reflection");
                    }, true)
                    && !entryStyleReflects();
            }
            break;
        case ArchDock::EditorCapability::Count:
            break;
        }
        if (!available)
        {
            continue;
        }

        QStringList choices = field.value(QStringLiteral("choices")).toStringList();
        if (key == QStringLiteral("folderLayout"))
        {
            // A folder opens as a fan, a grid or a ring, on a curved free
            // panel along the dock too (an arc is the same opening), and on
            // a free panel as a Möbius band; an edge panel's popup draws no
            // band. A stack saved by an older version opens as a fan.
            choices = {QStringLiteral("fan"), QStringLiteral("grid"), QStringLiteral("ring")};
            if (freeHost && curvedLayout(candidate.layout.pathType))
            {
                choices.insert(1, QStringLiteral("track"));
            }
            if (freeHost || candidate.content.folderLayout == QStringLiteral("mobius"))
            {
                choices.append(QStringLiteral("mobius"));
            }
            field.insert(QStringLiteral("choices"), choices);
        }
        else if (key == QStringLiteral("pedestalMaterial") || key == QStringLiteral("pedestalTexture")
                 || key == QStringLiteral("folderPedestalMaterial")
                 || key == QStringLiteral("folderPedestalTexture"))
        {
            // Platform, Plate and Pedestal are panel looks that draw a flat
            // panel as a slab; a stand has its own form in its Shape, so a
            // stand's look does not offer them. A stand that wears one keeps
            // it, listed, until another is chosen.
            const QString current = candidate.surface.parameters3D.value(key).toString();
            for (const QString &look : {QStringLiteral("platform"), QStringLiteral("plate"),
                                        QStringLiteral("pedestal")})
            {
                if (look != current)
                {
                    choices.removeAll(look);
                }
            }
            field.insert(QStringLiteral("choices"), choices);
        }
        else if (key == QStringLiteral("iconAnimation"))
        {
            // Idle rotate turns each icon on its upright axis over its stand,
            // which a 3D panel draws; a flat panel could only spin the icon
            // flat, stand and all, so it is offered on 3D panels alone.
            if (tier != ArchDock::RendererTier::True3D
                && candidate.motion.iconProfile != QStringLiteral("idle-rotate"))
            {
                choices.removeAll(QStringLiteral("idle-rotate"));
                field.insert(QStringLiteral("choices"), choices);
            }
        }
        else if (key == QStringLiteral("iconStyle"))
        {
            choices.clear();
            for (const QVariant &styleValue : m_panelRegistry.iconStyleDefinitions())
            {
                const QString styleId = styleValue.toMap()
                    .value(QStringLiteral("id")).toString();
                if (!styleId.isEmpty())
                {
                    choices.append(styleId);
                }
            }
            if (choices.isEmpty())
            {
                continue;
            }
            field.insert(QStringLiteral("choices"), choices);
        }
        else if (key == QStringLiteral("layout"))
        {
            // A layout that draws exactly like another is no choice: a ring
            // and a circle place icons and platforms alike, and on a free
            // panel adaptive is the horizontal row. The current layout keeps
            // its own name.
            const auto drawing = [freeHost](const QString &layout)
            {
                if (layout == QStringLiteral("ring"))
                {
                    return QStringLiteral("circular");
                }
                if (freeHost && layout == QStringLiteral("adaptive"))
                {
                    return QStringLiteral("horizontal");
                }
                return layout;
            };
            const QString current = candidate.layout.pathType;
            QSet<QString> drawings{drawing(current)};
            QStringList availableChoices;
            // A panel set to 3D is offered the layouts its look can stand on
            // a 3D platform; any other one would turn the panel flat.
            const bool threeD = candidate.surface.rendererTier == QStringLiteral("true3d");
            const QStringList drawnIn3D = threeD
                ? m_panelRegistry.layoutsDrawnIn3D(candidate, choices) : QStringList{};
            for (const QString &choice : choices)
            {
                if (!layoutAvailable(choice))
                {
                    continue;
                }
                // Triangle to octagon are the polygon with that many
                // corners, set beside it; and on a free panel adaptive is
                // listed as the row it is.
                if (ArchDock::namedPolygonCorners(choice) > 0 ||
                    (freeHost && choice == QStringLiteral("adaptive") && choice != current))
                {
                    continue;
                }
                if (threeD && choice != current && !drawnIn3D.contains(choice))
                {
                    continue;
                }
                if (choice == current || !drawings.contains(drawing(choice)))
                {
                    availableChoices.append(choice);
                    drawings.insert(drawing(choice));
                }
            }
            choices = availableChoices;
            if (choices.isEmpty())
            {
                continue;
            }
            // One layout left is no choice to show, but it is kept: a look
            // may need the one layout it is made for.
            if (choices.size() < 2)
            {
                inactive = true;
            }
            field.insert(QStringLiteral("choices"), choices);
        }
        else if (key == QStringLiteral("type") && !freeHost)
        {
            // Every edge panel and bar is offered Empty: it holds the folders,
            // files and applications added to it, beside its Plasma widgets,
            // and never an open application.
            field.insert(QStringLiteral("choices"), choices);
        }
        else if (key == QStringLiteral("edge"))
        {
            choices = {
                QStringLiteral("top"),
                QStringLiteral("bottom"),
                QStringLiteral("left"),
                QStringLiteral("right"),
            };
            // An edge another switched-on panel fills has no room for this
            // one, nor one where a panel of Plasma's own stands, nor, for a
            // Plasma panel fitting its content, one where a panel listed
            // before it stands at its corner: Plasma would stand it over
            // that panel. Its own edge stays.
            if (!freeHost)
            {
                const QString saved = savedValue(QStringLiteral("edge")).toString();
                const bool fitting = candidate.host.edgeHost != QLatin1String("bar")
                    && ArchDock::panelLengthChoice(candidate.placement.dynamic,
                                                   candidate.placement.lengthMode.value_or(QString()))
                        == QLatin1String("fit");
                const QStringList plasmas = plasmasOwnPanelEdges(candidateScreenIndex(), false);
                choices.removeIf([&](const QString &edge) {
                    return edge != candidate.placement.edge && edge != saved
                        && (plasmas.contains(edge)
                            || anotherPanelOnEdge(edgePanelsAround(), candidate.identity.id, edge,
                                                  candidateScreenIndex(), true)
                            || (fitting
                                && panelBeforeAtCorner(edgePanelsAround(), candidate.identity.id, edge,
                                                       candidateScreenIndex(),
                                                       ArchDock::edgeEnd(edge, candidate.placement.alignment,
                                                                         false))));
                });
            }
            field.insert(QStringLiteral("choices"), choices);
        }
        else if (key == QStringLiteral("alignment") && !freeHost
                 && candidate.host.edgeHost != QLatin1String("bar")
                 && ArchDock::panelLengthChoice(candidate.placement.dynamic,
                                                candidate.placement.lengthMode.value_or(QString()))
                     == QLatin1String("fit"))
        {
            // A Plasma panel fitting its content is not offered a corner
            // where a panel listed before it stands: Plasma would stand it
            // over that panel. Its own corner stays.
            const QString saved = savedValue(QStringLiteral("alignment")).toString();
            choices.removeIf([&](const QString &alignment) {
                return alignment != candidate.placement.alignment && alignment != saved
                    && panelBeforeAtCorner(edgePanelsAround(), candidate.identity.id, candidate.placement.edge,
                                           candidateScreenIndex(),
                                           ArchDock::edgeEnd(candidate.placement.edge, alignment, false));
            });
            field.insert(QStringLiteral("choices"), choices);
        }
        else if (key == QStringLiteral("lengthMode"))
        {
            // Fill runs the whole edge: offered while no other switched-on
            // panel stands on it, and kept while the panel fills it already.
            const QString saved = ArchDock::panelLengthChoice(
                savedValue(QStringLiteral("dynamic")).toBool(), savedValue(QStringLiteral("lengthMode")).toString());
            const QString chosen = ArchDock::panelLengthChoice(candidate.placement.dynamic,
                                                               candidate.placement.lengthMode.value_or(QString()));
            if (saved != QLatin1String("fill") && chosen != QLatin1String("fill")
                && anotherPanelOnEdge(edgePanelsAround(), candidate.identity.id, candidate.placement.edge,
                                      candidateScreenIndex(), false))
                choices.removeAll(QStringLiteral("fill"));
            // Fit content is offered a Plasma panel where no panel listed
            // before it stands at its corner: Plasma stands a panel fitting
            // its content at its corner whatever its offset, so over that
            // one. Kept while the panel fits its content already.
            if (!freeHost && candidate.host.edgeHost != QLatin1String("bar")
                && saved != QLatin1String("fit") && chosen != QLatin1String("fit")
                && panelBeforeAtCorner(edgePanelsAround(), candidate.identity.id, candidate.placement.edge,
                                       candidateScreenIndex(),
                                       ArchDock::edgeEnd(candidate.placement.edge, candidate.placement.alignment,
                                                         false)))
                choices.removeAll(QStringLiteral("fit"));
            field.insert(QStringLiteral("choices"), choices);
            // The preview draws a filling panel, or one longer than its
            // screen's side, as long as the side.
            const QList<QScreen *> screens = QGuiApplication::screens();
            const int screenIndex = candidateScreenIndex();
            if (screenIndex >= 0 && screenIndex < screens.size())
            {
                field.insert(QStringLiteral("screenWidth"), screens.at(screenIndex)->geometry().width());
                field.insert(QStringLiteral("screenHeight"), screens.at(screenIndex)->geometry().height());
            }
        }
        else if (key == QStringLiteral("visibilityMode") && !freeHost)
        {
            // The ways its host hides, from the panel's own record: a saved
            // profile's copy of a panel not on the desktop, or a new panel a
            // preset is tried on, is offered what it will have there.
            ArchDock::NativeVisibilityCapabilities capabilities =
                nativeVisibilityCapabilities(candidate);
            // Hide for maximized windows is offered once KWin has sent its
            // list of windows, but a panel already set to it keeps it
            // meanwhile (it is decided on the windows known until then), so
            // the page goes on showing the panel's own setting, and it can
            // be picked again after another one was picked before Apply.
            const auto hidesForMaximized = [](const QString &mode) {
                return ArchDock::normalizedPanelVisibilityMode(mode) ==
                    ArchDock::PanelVisibilityMode::HideForMaximizedOrFullscreen;
            };
            if (hidesForMaximized(candidate.visibility.hostMode) ||
                hidesForMaximized(savedVisibilityMode))
            {
                capabilities.coverController = true;
            }
            const QStringList supportedModes =
                ArchDock::supportedNativeVisibilityModes(capabilities);
            QStringList supportedChoices;
            for (const QString &choice : choices)
            {
                if (supportedModes.contains(choice))
                {
                    supportedChoices.append(choice);
                }
            }
            choices = supportedChoices;
            // A panel that rests collapsed is there to be seen at rest: it
            // hides from windows only (PanelDefinition::fromLegacyMap).
            if (candidate.presentation.mode == QStringLiteral("collapsed"))
            {
                choices.removeAll(QStringLiteral("auto-hide"));
            }
            field.insert(QStringLiteral("choices"), choices);
        }

        QVariantList options;
        if (key == QStringLiteral("iconStyle"))
        {
            for (const QVariant &styleValue : m_panelRegistry.iconStyleDefinitions())
            {
                const QVariantMap style = styleValue.toMap();
                options.append(QVariantMap{
                    {QStringLiteral("description"),
                     style.value(QStringLiteral("description"))},
                    {QStringLiteral("label"), style.value(QStringLiteral("name"))},
                    {QStringLiteral("value"), style.value(QStringLiteral("id"))},
                });
            }
        }
        else for (const QString &choice : choices)
        {
            // Plain names where the stored value is a code word.
            static const QHash<QString, QHash<QString, const char *>> labels{
                {QStringLiteral("folderLayout"), {{QStringLiteral("track"), QT_TR_NOOP("Along the dock")}}},
                {QStringLiteral("type"), {{QStringLiteral("hybrid"), QT_TR_NOOP("Launcher + open apps")}}},
                // The surface a panel's own design gives it: its flat panelpaper
                // on a generated platform, a decoration's artwork on its own
                // mesh; and the picture the user imported, in every look list.
                {QStringLiteral("scene3DMaterial"), {{QStringLiteral("theme"), QT_TR_NOOP("Default")},
                                                     {QStringLiteral("picture"), QT_TR_NOOP("Imported picture")}}},
                {QStringLiteral("scene3DTexture"), {{QStringLiteral("theme"), QT_TR_NOOP("Default")},
                                                    {QStringLiteral("picture"), QT_TR_NOOP("Imported picture")}}},
                {QStringLiteral("appearance"), {{QStringLiteral("picture"), QT_TR_NOOP("Imported picture")}}},
                {QStringLiteral("pedestalMaterial"), {{QStringLiteral("picture"), QT_TR_NOOP("Imported picture")}}},
                {QStringLiteral("pedestalTexture"), {{QStringLiteral("picture"), QT_TR_NOOP("Imported picture")}}},
                {QStringLiteral("folderPedestalMaterial"), {{QStringLiteral("picture"), QT_TR_NOOP("Imported picture")}}},
                {QStringLiteral("folderPedestalTexture"), {{QStringLiteral("picture"), QT_TR_NOOP("Imported picture")}}},
                {QStringLiteral("folderRingSize"),
                 {{QStringLiteral("small"), QT_TR_NOOP("Small")},
                  {QStringLiteral("panel"), QT_TR_NOOP("Same as panel")}}},
                {QStringLiteral("folderTrackReach"),
                 {{QStringLiteral("auto"), QT_TR_NOOP("As far as needed")},
                  {QStringLiteral("quarter"), QT_TR_NOOP("A quarter round")},
                  {QStringLiteral("third"), QT_TR_NOOP("A third round")},
                  {QStringLiteral("half"), QT_TR_NOOP("Half round")},
                  {QStringLiteral("three-quarters"), QT_TR_NOOP("Three quarters round")},
                  {QStringLiteral("full"), QT_TR_NOOP("All the way round")}}},
                {QStringLiteral("panelRotationMode"),
                 {{QStringLiteral("none"), QT_TR_NOOP("Off")},
                  {QStringLiteral("clockwise"), QT_TR_NOOP("Clockwise")},
                  {QStringLiteral("counter-clockwise"), QT_TR_NOOP("Counterclockwise")}}},
                {QStringLiteral("panelRotationTrigger"),
                 {{QStringLiteral("idle"), QT_TR_NOOP("Always")},
                  {QStringLiteral("hover"), QT_TR_NOOP("While the pointer is over the panel")}}},
                // Modelled makes each icon with the AI helper, tens of seconds
                // of the processor per icon the first time: the name says so.
                {QStringLiteral("scene3DIconRelief"),
                 {{QStringLiteral("auto"), QT_TR_NOOP("Auto (instant)")},
                  {QStringLiteral("modelled"), QT_TR_NOOP("Modelled (AI, made in the background)")}}},
                {QStringLiteral("panelMotionTarget"),
                 {{QStringLiteral("items"), QT_TR_NOOP("Items along the path")},
                  {QStringLiteral("panel"), QT_TR_NOOP("Whole panel")},
                  {QStringLiteral("both"), QT_TR_NOOP("Both")}}},
                // The names every message about a panel's hiding uses.
                {QStringLiteral("visibilityMode"),
                 {{QStringLiteral("always"), QT_TR_NOOP("Always visible")},
                  {QStringLiteral("auto-hide"), QT_TR_NOOP("Auto-hide")},
                  {QStringLiteral("dodge"), QT_TR_NOOP("Dodge windows")},
                  {QStringLiteral("cover"), QT_TR_NOOP("Hide for maximized windows")}}},
                // Plasma's own names for its three length choices.
                {QStringLiteral("lengthMode"),
                 {{QStringLiteral("fill"), QT_TR_NOOP("Fill")},
                  {QStringLiteral("fit"), QT_TR_NOOP("Fit content")},
                  {QStringLiteral("fixed"), QT_TR_NOOP("Custom")}}},
            };
            const char *label = labels.value(key).value(choice, nullptr);
            // A shape by its name, any other code word made readable.
            QString text = label ? tr(label)
                : key == QStringLiteral("layout") || key == QStringLiteral("folderLayout")
                ? ArchDock::panelShapeName(choice) : readableChoice(choice);
            // A glowing look's own palette under its own name, the others
            // capitalised.
            if (key.endsWith(QStringLiteral("LookColour")))
                text = choice == QStringLiteral("original") && !lookOriginalLabel.isEmpty()
                    ? lookOriginalLabel : choice.left(1).toUpper() + choice.mid(1);
            // On a side edge an alignment is named by the end it puts the
            // panel at, as in Plasma's own settings: a panel Plasma holds
            // starts at the bottom there, a bar at the top.
            if (key == QStringLiteral("alignment") && ArchDock::isSideEdge(candidate.placement.edge))
            {
                const ArchDock::EdgeEnd end = ArchDock::edgeEnd(
                    candidate.placement.edge, choice, candidate.host.edgeHost == QLatin1String("bar"));
                if (end == ArchDock::EdgeEnd::First)
                    text = tr("Top");
                else if (end == ArchDock::EdgeEnd::Last)
                    text = tr("Bottom");
            }
            options.append(QVariantMap{
                {QStringLiteral("label"), text},
                {QStringLiteral("value"), choice},
            });
        }
        // Listed from the top down there, whichever end the panel starts at.
        if (key == QStringLiteral("alignment") && ArchDock::isSideEdge(candidate.placement.edge)
            && candidate.host.edgeHost != QLatin1String("bar"))
        {
            std::reverse(options.begin(), options.end());
        }
        if (key == QStringLiteral("screen"))
        {
            options.clear();
            const QVariantList screens = availableScreens();
            for (const QVariant &screenValue : screens)
            {
                const QVariantMap screen = screenValue.toMap();
                options.append(QVariantMap{
                    {QStringLiteral("label"), screen.value(QStringLiteral("label"))},
                    {QStringLiteral("value"), screen.value(QStringLiteral("index"))},
                });
            }
            field.insert(QStringLiteral("minimumValue"), 0);
            field.insert(QStringLiteral("maximumValue"), qMax(0, options.size() - 1));
        }
        // A free panel's radius and icon size stop where its own icons would
        // no longer fit side by side - never on the wrong side of the value
        // it has, which a panel already holding more may be past.
        if (freeHost && (key == QStringLiteral("layoutRadius") || key == QStringLiteral("iconSize")))
        {
            const int lowest = field.value(QStringLiteral("minimumValue")).toInt();
            const int highest = field.value(QStringLiteral("maximumValue")).toInt();
            const double seen = predictedSeenRoom(candidate);
            if (key == QStringLiteral("layoutRadius"))
            {
                if (const auto least = ArchDock::panelMinimumRadius(candidate, seen))
                    field.insert(QStringLiteral("minimumValue"),
                                 qBound(lowest, qMin(*least, candidate.layout.radius), highest));
            }
            else if (const auto most = ArchDock::panelMaximumIconSize(candidate, seen))
            {
                field.insert(QStringLiteral("maximumValue"),
                             qBound(lowest, qMax(*most, candidate.iconStyle.size), highest));
            }
        }
        // An edge panel's or a bar's icons stop at what its thickness holds
        // (its band is the thickness less 8), as a free panel's stop where
        // they fit - never below the size they have.
        if (!freeHost && key == QStringLiteral("iconSize"))
        {
            const int thickness = ArchDock::isSideEdge(candidate.placement.edge)
                ? candidate.placement.width : candidate.placement.height;
            if (thickness > 0)
            {
                const int lowest = field.value(QStringLiteral("minimumValue")).toInt();
                const int highest = field.value(QStringLiteral("maximumValue")).toInt();
                field.insert(QStringLiteral("maximumValue"),
                             qBound(lowest, qMax(thickness - 8, candidate.iconStyle.size), highest));
            }
        }
        // How far a size or an offset goes where nothing else bounds it, on
        // a screen whose own side is not longer still.
        constexpr int usualReach = 4096;
        // An edge panel's or a bar's own length reaches its screen's side
        // along the edge, its thickness and a free panel's sizes the usual
        // reach. Never below the size it has, which a panel saved larger
        // may be past.
        if (key == QStringLiteral("width") || key == QStringLiteral("height"))
        {
            const bool upright = key == QStringLiteral("height");
            const bool isLength = !freeHost && upright == ArchDock::isSideEdge(candidate.placement.edge);
            const std::optional<int> side = screenLengthAlongEdge(
                candidate.host.screenId, candidate.host.screenIndex,
                upright ? QStringLiteral("left") : QStringLiteral("top"));
            if (side || !isLength)
            {
                const int own = upright ? candidate.placement.height : candidate.placement.width;
                const int reach = isLength ? *side : qMax(usualReach, side.value_or(0));
                const int lowest = field.value(QStringLiteral("minimumValue")).toInt();
                const int highest = field.value(QStringLiteral("maximumValue")).toInt();
                field.insert(QStringLiteral("maximumValue"), qBound(lowest, qMax(reach, own), highest));
            }
        }
        // A Plasma panel's own offset reaches from the corner to as far along
        // as the panel still ends 8 px short of the screen's far end, within
        // the Offset's own range - never on the wrong side of the value it
        // has, which a panel already holding more may be past.
        if (!freeHost && key == QStringLiteral("offset") && candidate.host.edgeHost != QLatin1String("bar"))
        {
            const QString &edge = candidate.placement.edge;
            if (const std::optional<int> side =
                    screenLengthAlongEdge(candidate.host.screenId, candidate.host.screenIndex, edge))
            {
                const int usual = inProfile
                    ? usualOffsetAmong(inProfile->edgePanels, candidate.identity.id, edge, candidateScreenIndex(),
                                       candidate.placement.alignment, false)
                    : usualNativePanelOffset(candidate.identity.id, edge, candidateScreenIndex(),
                                             candidate.placement.alignment, false);
                const int length = ArchDock::isSideEdge(edge) ? candidate.placement.height
                                                              : candidate.placement.width;
                const int own = candidate.placement.offset.value_or(0);
                const int lowest = field.value(QStringLiteral("minimumValue")).toInt();
                const int highest = field.value(QStringLiteral("maximumValue")).toInt();
                field.insert(QStringLiteral("minimumValue"), qBound(lowest, qMin(-usual, own), highest));
                field.insert(QStringLiteral("maximumValue"),
                             qBound(lowest, qMax(qMax(0, own), *side - 8 - length - usual), highest));
                // As long as its edge, the panel has no room to move along
                // it: it can only stand at the corner, and the setting is
                // hidden.
                if (*side - length <= 0)
                {
                    inactive = true;
                }
            }
        }
        // A bar's goes the usual reach either way.
        else if (!freeHost && key == QStringLiteral("offset"))
        {
            const int reach = qMax(usualReach, screenLengthAlongEdge(candidate.host.screenId, candidate.host.screenIndex,
                                                                     candidate.placement.edge)
                                                   .value_or(0));
            const int own = candidate.placement.offset.value_or(0);
            field.insert(QStringLiteral("minimumValue"), qMin(-reach, own));
            field.insert(QStringLiteral("maximumValue"), qMax(reach, own));
        }
        if (!options.isEmpty())
        {
            field.insert(QStringLiteral("options"), options);
        }
        if (inactive)
        {
            field.insert(QStringLiteral("inactive"), true);
        }
        result.append(field);
    }
    return result;
}
#pragma GCC diagnostic pop

QVariantMap PanelWindow::panelSettingsEditorValues(
    const ArchDock::PanelDefinition &candidate,
    const QVariantList &fields) const
{
    QSet<QString> includedKeys;
    QVariantMap projectedDefaults;
    for (const QVariant &value : fields)
    {
        const auto field = value.toMap();
        const auto key = field.value(QStringLiteral("key")).toString();
        includedKeys.insert(key);
        projectedDefaults.insert(key, field.value(QStringLiteral("defaultValue")));
    }
    for (const ArchDock::PanelSettingsFieldDescriptor &field :
         ArchDock::PanelSettingsSchema::fields())
    {
        if (field.scope == ArchDock::PanelSettingsFieldScope::Panel &&
            field.access == ArchDock::PanelSettingsFieldAccess::Editor &&
            !field.editor.isPresented())
        {
            includedKeys.insert(field.key);
        }
    }

    const QVariantMap record = candidate.toLegacyMap();
    QVariantMap result;
    for (const QString &key : std::as_const(includedKeys))
    {
        const ArchDock::PanelSettingsFieldDescriptor *field =
            ArchDock::PanelSettingsSchema::panelDescriptor(key);
        if (field)
        {
            result.insert(key, record.value(key, projectedDefaults.value(key, field->defaultValue)));
        }
    }
    // The length choice the panel has: a panel saved before the choice came
    // has the one its Fit content switch gives it.
    if (result.contains(QStringLiteral("lengthMode")))
        result.insert(QStringLiteral("lengthMode"), ArchDock::panelLengthChoice(record));
    // The screen the panel is found on by its own id: a saved profile keeps
    // the number the screen had when it was saved.
    int screenIndex = -1;
    if (result.contains(QStringLiteral("screen"))
        && screenAreaFor(candidate.host.screenId, candidate.host.screenIndex, &screenIndex))
        result.insert(QStringLiteral("screen"), screenIndex);
    return result;
}

std::optional<ArchDock::PanelSettingsTransactionDraft>
PanelWindow::preparePanelSettingsDraft(
    const QString &panelId,
    qulonglong expectedRevision,
    const QVariantMap &panelValues,
    const QVariantMap &globalValues,
    ArchDock::PanelSettingsTransactionOutcome *outcome,
    bool pastUpdateHold,
    bool sizesForNewEdge) const
{
    QString snapshotError;
    const std::optional<ArchDock::PanelDefinition> current =
        m_panelRegistry.panelDefinition(panelId, &snapshotError);
    if (!current.has_value())
    {
        if (outcome)
        {
            *outcome = {};
            outcome->panelId = panelId;
            outcome->expectedRevision = expectedRevision;
            outcome->status = ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
            outcome->errorCode = QStringLiteral("panel-not-found");
            outcome->errorMessage = snapshotError;
        }
        return std::nullopt;
    }
    return preparePanelSettingsDraftOn(*current, expectedRevision, panelValues, globalValues, outcome,
                                       nullptr, pastUpdateHold, sizesForNewEdge);
}

std::optional<ArchDock::PanelSettingsTransactionDraft>
PanelWindow::preparePanelSettingsDraftOn(
    const ArchDock::PanelDefinition &currentPanel,
    qulonglong expectedRevision,
    const QVariantMap &panelValues,
    const QVariantMap &globalValues,
    ArchDock::PanelSettingsTransactionOutcome *outcome,
    const QStringList *takenNames,
    bool pastUpdateHold,
    bool sizesForNewEdge,
    const ProfilePanelContext *inProfile) const
{
    const QString panelId = currentPanel.identity.id;
    if (outcome)
    {
        *outcome = {};
        outcome->panelId = panelId;
        outcome->expectedRevision = expectedRevision;
    }
    if (outcome)
    {
        outcome->previousRevision = currentPanel.settingsRevision;
        outcome->revision = currentPanel.settingsRevision;
    }

    const QVariantMap currentGlobals = m_settings.transactionSnapshot();
    QVariantMap candidateGlobals;
    QString globalError;
    if (!m_settings.stageTransaction(globalValues, &candidateGlobals, &globalError))
    {
        if (outcome)
        {
            outcome->status = ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
            outcome->errorCode = QStringLiteral("invalid-global-settings");
            outcome->errorMessage = globalError;
        }
        return std::nullopt;
    }

    ArchDock::PanelSettingsTransactionRequest request;
    request.panelId = panelId;
    request.expectedRevision = expectedRevision;
    request.panelValues = panelValues;
    request.pastUpdateHold = pastUpdateHold;
    const QVariantMap stored = currentPanel.toLegacyMap();
    const QString edge = stored.value(QStringLiteral("edge")).toString();
    // A panel moved between a top or bottom edge and a side edge keeps its
    // thickness and length: its width and height trade places, unless the
    // same change sets them anew (PanelEdgeSize.h), or gives them already
    // for that edge, as what Arch Dock takes of Plasma's own settings does.
    // It comes first, so that the two rules below read the sizes on the
    // edge the panel goes to.
    const QStringList carried =
        ArchDock::keepThicknessAcrossEdges(stored, &request.panelValues, sizesForNewEdge);
    const bool across = request.panelValues.contains(QStringLiteral("edge"))
        && ArchDock::edgeTurnsAcross(edge, request.panelValues.value(QStringLiteral("edge")).toString());
    const QString sizedEdge = across ? request.panelValues.value(QStringLiteral("edge")).toString() : edge;
    const auto lengthKeyOn = [](const QString &on) {
        return ArchDock::isSideEdge(on) ? QStringLiteral("height") : QStringLiteral("width");
    };
    // A length set by hand ends fitting to content and filling the edge
    // alike, as Plasma's panel takes a custom length: fitted or filling, the
    // panel would take no length. Not where the same change chooses how
    // long the panel is (a length choice, or Fit content switched on), and a
    // length a move carried over was not set by hand.
    const QString lengthKey = lengthKeyOn(sizedEdge);
    const QString storedChoice = ArchDock::panelLengthChoice(stored);
    if (request.panelValues.contains(lengthKey) && !carried.contains(lengthKey)
        && !request.panelValues.contains(QStringLiteral("lengthMode"))
        && !ArchDock::PanelSettingsSchema::normalizePanelValue(
                QStringLiteral("dynamic"), request.panelValues.value(QStringLiteral("dynamic"), false)).toBool()
        && storedChoice != QLatin1String("fixed"))
        request.panelValues.insert(QStringLiteral("lengthMode"), QStringLiteral("fixed"));
    // The length choice and the Fit content switch say one thing: another
    // choice sets the switch, and the switch set alone, as older callers
    // set it, sets the choice. The choice the panel has already, which
    // Panel Studio's whole draft carries, is no change.
    if (request.panelValues.contains(QStringLiteral("lengthMode")))
    {
        const QString mode = ArchDock::PanelSettingsSchema::normalizePanelValue(
            QStringLiteral("lengthMode"), request.panelValues.value(QStringLiteral("lengthMode"))).toString();
        if (mode == storedChoice)
        {
            request.panelValues.remove(QStringLiteral("lengthMode"));
        }
        else
        {
            request.panelValues.insert(QStringLiteral("lengthMode"), mode);
            request.panelValues.insert(QStringLiteral("dynamic"), mode == QLatin1String("fit"));
        }
    }
    if (!request.panelValues.contains(QStringLiteral("lengthMode"))
        && request.panelValues.contains(QStringLiteral("dynamic")))
    {
        const bool fits = ArchDock::PanelSettingsSchema::normalizePanelValue(
            QStringLiteral("dynamic"), request.panelValues.value(QStringLiteral("dynamic"))).toBool();
        if (fits != stored.value(QStringLiteral("dynamic")).toBool())
            request.panelValues.insert(QStringLiteral("lengthMode"),
                                       fits ? QStringLiteral("fit") : QStringLiteral("fixed"));
    }
    // An edge panel made thicker or thinner by hand takes its icons with
    // it, as Plasma's panel icons follow the panel's thickness, unless the
    // same change sets the icon size itself. Icons that fill the panel (its
    // thickness less a margin, the default) keep filling it, so a thickness
    // set back gives the same icons back; icons of a size chosen by hand
    // scale by the thickness's ratio, within their range. The thickness it
    // had is read on the edge it leaves: a move across keeps the thickness,
    // and with it the icons. Sizes never turned (moved across before sizes
    // turned) already fit the edge it goes to, so they are read there; not
    // on Plasma's own edits, where such sizes are a panel Plasma made that
    // thick (PanelEdgeSize.h).
    const QString thicknessKey = lengthKey == QStringLiteral("height") ? QStringLiteral("width")
                                                                       : QStringLiteral("height");
    const QString thicknessWasOn =
        across && !sizesForNewEdge && ArchDock::sizesNeverTurned(stored) ? sizedEdge : edge;
    const int oldThickness = stored.value(lengthKeyOn(thicknessWasOn) == QStringLiteral("height")
        ? QStringLiteral("width") : QStringLiteral("height")).toInt();
    const int newThickness = request.panelValues.value(thicknessKey).toInt();
    if (edge != QStringLiteral("free") && request.panelValues.contains(thicknessKey)
        && !request.panelValues.contains(QStringLiteral("iconSize")) && oldThickness > 0 && newThickness > 0
        && newThickness != oldThickness)
    {
        const auto filling = [](int thickness) { return std::clamp(thickness - 24, 24, 128); };
        const int oldIconSize = stored.value(QStringLiteral("iconSize"), 52).toInt();
        const int newIconSize = oldIconSize == filling(oldThickness)
            ? filling(newThickness)
            // Never past what the new thickness holds (its band, the
            // thickness less 8: Icons > Size's stop on edge panels).
            : std::clamp(qRound(double(oldIconSize) * newThickness / oldThickness), 24,
                         std::max(24, std::min(128, newThickness - 8)));
        request.panelValues.insert(QStringLiteral("iconSize"), newIconSize);
    }
    if (request.panelValues.contains(QStringLiteral("segments")))
        request.panelValues.insert(QStringLiteral("segments"),
            decodedSegmentValue(request.panelValues.value(QStringLiteral("segments"))));
    request.globalValues = globalValues;
    const auto prepared = [&]
    {
        return ArchDock::PanelSettingsTransaction::prepare(
            currentPanel, currentGlobals, candidateGlobals, request, outcome,
            [this](const ArchDock::PanelDefinition &candidate)
            {
                return m_panelRegistry.resolvePanelCapabilities(candidate);
            });
    };
    std::optional<ArchDock::PanelSettingsTransactionDraft> draft = prepared();
    // A blade of light closes into its hilt also where the panel has no other
    // way to close (in 3D, or a look that never closes). Without the hilt
    // such a panel stands open: when the saved panel wears the blade, and in
    // 3D also when the blade was only tried, as its record may still name a
    // way to close.
    const QString decorationKey = QStringLiteral("panelDecoration");
    const auto wanted = [&](const QString &key) {
        return request.panelValues.value(key, stored.value(key)).toString();
    };
    QStringList opened;
    if (!draft.has_value()
        && PanelWindowHelpers::isNativeDockPanelEdge(stored.value(QStringLiteral("edge")).toString())
        && !ArchDock::decorationHasHilt(wanted(decorationKey))
        && (ArchDock::decorationHasHilt(stored.value(decorationKey).toString())
            || wanted(QStringLiteral("rendererTier")) == QStringLiteral("true3d")))
    {
        opened = {QStringLiteral("presentationMode"), QStringLiteral("collapseMechanism")};
        for (const QString &key : std::as_const(opened))
            request.panelValues.insert(key, QStringLiteral("open"));
        draft = prepared();
    }
    // Another look may lack the panel's way of closing (a skin that splits in
    // two, exchanged for a plain surface). That is no reason to refuse the
    // look: the panel closes along its length instead, and stands open where
    // it cannot. A way asked for by this very change is refused as ever.
    const QString wayKey = QStringLiteral("collapseMechanism");
    if (!draft.has_value() && outcome
        && outcome->errorMessage == ArchDock::capabilityReasonCodeName(
               ArchDock::CapabilityReasonCode::PresentationMechanismUnavailable)
        && wanted(wayKey) == stored.value(wayKey).toString())
    {
        const auto others = ArchDock::PanelSettingsSchema::otherWaysToClose(wanted(QStringLiteral("edge")));
        for (auto way = others.cbegin(); way != others.cend() && !draft.has_value(); ++way)
        {
            opened.append(way->keys());
            request.panelValues.insert(*way);
            draft = prepared();
        }
    }
    if (!draft.has_value())
    {
        return std::nullopt;
    }

    if (draft->candidatePanel.segments != currentPanel.segments)
    {
        QVariantList entries = contentEntries(draft->candidatePanel);
        entries.append(statusEntriesFor(draft->candidatePanel, true));
        QStringList held;
        for (const auto &segment : currentPanel.segments)
            held.append(segment.entryIds);
        QString segmentError;
        const auto projected = ArchDock::PanelContentTransaction::segmentEntries(
            draft->candidatePanel, entries, &segmentError, true, held);
        Q_UNUSED(projected);
        if (!segmentError.isEmpty())
        {
            if (outcome)
            {
                outcome->status = ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
                outcome->revision = currentPanel.settingsRevision;
                outcome->errorCode = QStringLiteral("invalid-segment-ownership");
                outcome->errorMessage = segmentError;
            }
            return std::nullopt;
        }
    }

    if (panelValues.contains(QStringLiteral("screen")))
    {
        const int requestedScreen = panelValues.value(QStringLiteral("screen")).toInt();
        const QList<QScreen *> screens = QGuiApplication::screens();
        int presentScreen = -1;
        (void)screenAreaFor(currentPanel.host.screenId, currentPanel.host.screenIndex, &presentScreen);
        // Panel Studio's whole draft names the screen the panel stands on
        // now. That is no new choice: the panel keeps its own screen's id,
        // also while that screen is away and another one holds the panel.
        const bool staysOnItsScreen = presentScreen >= 0 && requestedScreen == presentScreen
            && !currentPanel.host.screenId.isEmpty();
        if (requestedScreen < 0 || requestedScreen >= screens.size())
        {
            if (outcome)
            {
                outcome->status = ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
                outcome->revision = currentPanel.settingsRevision;
                outcome->errorCode = QStringLiteral("screen-out-of-range");
                outcome->errorMessage = QStringLiteral(
                    "the requested screen is not available");
            }
            return std::nullopt;
        }
        draft->candidatePanel.host.screenIndex = requestedScreen;
        if (!staysOnItsScreen)
            draft->candidatePanel.host.screenId = ArchDock::persistentScreenId(
                screens.at(requestedScreen));
    }

    // A panel nobody named goes by what it is, given another shape or edge.
    m_panelRegistry.followShapeName(currentPanel, draft->candidatePanel, takenNames);

    const ArchDock::CapabilityResolution resolution =
        m_panelRegistry.resolvePanelCapabilities(draft->candidatePanel);
    const auto segmentCapabilities = ArchDock::PanelCapabilityResolver::segmentCapabilities(
        draft->candidatePanel, resolution, !m_systemStatus.availableSources().isEmpty());
    const bool inheritedSegment = draft->candidatePanel.segments ==
        QList<ArchDock::PanelSegmentDefinition>{ArchDock::PanelSegmentDefinition{}};
    QString segmentError;
    if (!inheritedSegment && !segmentCapabilities.value(QStringLiteral("available")).toBool())
        segmentError = segmentCapabilities.value(QStringLiteral("reasonCode")).toString();
    if (!inheritedSegment)
    {
        for (const auto &segment : draft->candidatePanel.segments)
        {
            const bool retainedStatus = segment.source == QStringLiteral("status")
                && std::any_of(currentPanel.segments.cbegin(), currentPanel.segments.cend(),
                    [&segment](const auto &old) { return old == segment; });
            if ((!retainedStatus && !segmentCapabilities.value(QStringLiteral("sources")).toStringList().contains(segment.source)) ||
                !segmentCapabilities.value(QStringLiteral("motionProfiles")).toStringList().contains(segment.motionProfile))
                segmentError = QStringLiteral("the segment source or motion profile is unavailable");
            if (segment.background != QStringLiteral("solid") && segment.corners != QStringLiteral("inherited"))
                segmentError = QStringLiteral("segment corner overrides require a solid background");
        }
    }
    if (!segmentError.isEmpty())
    {
        if (outcome)
        {
            outcome->status = ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
            outcome->revision = currentPanel.settingsRevision;
            outcome->errorCode = QStringLiteral("unavailable-segment-feature");
            outcome->errorMessage = segmentError;
        }
        return std::nullopt;
    }
    if (outcome)
    {
        outcome->capabilityResolution = resolution;
    }
    const QVariantList broadFields = panelSettingsEditorFields(
        draft->candidatePanel, resolution, QStringLiteral("studio"),
        ArchDock::PanelSettingsFieldScope::Panel, {}, inProfile);
    QSet<QString> availableFields;
    QVariantMap tiltEditor;
    for (const QVariant &value : broadFields)
    {
        availableFields.insert(
            value.toMap().value(QStringLiteral("key")).toString());
        if (value.toMap().value(QStringLiteral("key")).toString() == QStringLiteral("bakedTilt"))
            tiltEditor = value.toMap();
    }
    const QVariantMap currentValues = currentPanel.toLegacyMap();
    const QVariantMap candidateValues = draft->candidatePanel.toLegacyMap();
    if (!tiltEditor.isEmpty() && panelValues.contains(QStringLiteral("bakedTilt"))
        && candidateValues.value(QStringLiteral("bakedTilt")) != currentValues.value(QStringLiteral("bakedTilt")))
    {
        const double tilt = candidateValues.value(QStringLiteral("bakedTilt")).toDouble();
        if (tilt < tiltEditor.value(QStringLiteral("minimumValue")).toDouble()
            || tilt > tiltEditor.value(QStringLiteral("maximumValue")).toDouble())
        {
            if (outcome)
            {
                outcome->status = ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
                outcome->errorCode = QStringLiteral("tilt-out-of-range");
                outcome->errorMessage = QStringLiteral("the requested tilt exceeds this theme's declared range");
            }
            return std::nullopt;
        }
    }
    for (auto it = panelValues.cbegin(); it != panelValues.cend(); ++it)
    {
        const ArchDock::PanelSettingsFieldDescriptor *field =
            ArchDock::PanelSettingsSchema::panelDescriptor(it.key());
        if (field && field->access == ArchDock::PanelSettingsFieldAccess::Editor &&
            field->editor.isPresented() && !availableFields.contains(it.key()))
        {
            // Studio submits its full snapshot when changing capabilities, and
            // presets and profiles carry values for fields that do not act on
            // this panel. A value that stays as it is changes nothing and is
            // retained; only a change to a field the panel does not offer is
            // refused.
            // (`opened` was opened above, whatever the snapshot says. Standing
            // open and straight is something every look can.)
            if (opened.contains(it.key()) ||
                ArchDock::PanelSettingsSchema::standsPlain(it.key(), candidateValues.value(it.key())) ||
                candidateValues.value(it.key(), field->defaultValue) ==
                    currentValues.value(it.key(), field->defaultValue))
            {
                continue;
            }
            // Platform off restores the exact saved look, including material values
            // whose controls disappear in the flat tier. Only values equal
            // to this panel's durable snapshot can use this exception.
            const auto remembered = currentPanel.surface.parameters2D
                .value(QStringLiteral("previousFlatLook")).toMap();
            const auto restoredTier = draft->candidatePanel.surface.rendererTier;
            if (panelValues.contains(QStringLiteral("previousFlatLook"))
                && panelValues.value(QStringLiteral("previousFlatLook")).toMap().isEmpty()
                && restoredTier != QStringLiteral("true3d")
                && restoredTier != QStringLiteral("baked2.5d")
                && ArchDock::PanelSettingsSchema::flatLookValues(currentValues).contains(it.key())
                && remembered.contains(it.key())
                && candidateValues.value(it.key()) == remembered.value(it.key()))
                continue;
            if (outcome)
            {
                outcome->status = ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
                outcome->revision = currentPanel.settingsRevision;
                outcome->errorCode = QStringLiteral("unavailable-panel-field");
                outcome->errorMessage = QStringLiteral(
                    "the field '%1' is unavailable for the resolved candidate")
                    .arg(it.key());
                outcome->errorField = it.key();
            }
            return std::nullopt;
        }
    }

    QString validationError;
    if (!draft->candidatePanel.isValid(&validationError))
    {
        if (outcome)
        {
            outcome->status = ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
            outcome->revision = currentPanel.settingsRevision;
            outcome->errorCode = QStringLiteral("invalid-panel-definition");
            outcome->errorMessage = validationError;
        }
        return std::nullopt;
    }
    return draft;
}

QVariantMap PanelWindow::panelSettingsEditorSnapshot(
    const QString &panelId,
    const QString &consumer) const
{
    const std::optional<ArchDock::PanelDefinition> definition =
        m_panelRegistry.panelDefinition(panelId);
    if (!definition.has_value())
    {
        return {
            {QStringLiteral("success"), false},
            {QStringLiteral("status"), QStringLiteral("validation-failed")},
            {QStringLiteral("errorCode"), QStringLiteral("panel-not-found")},
            {QStringLiteral("panelId"), panelId},
        };
    }
    return panelSettingsEditorSnapshotOf(*definition, consumer);
}

QString PanelWindow::panelSettingsEditorSnapshotText(const QString &panelId, const QString &consumer) const
{
    const std::optional<ArchDock::PanelDefinition> definition = m_panelRegistry.panelDefinition(panelId);
    return jsonText(definition ? panelSettingsEditorSnapshotOf(*definition, consumer, nullptr, ThemesHeld::Worn)
                               : panelSettingsEditorSnapshot(panelId, consumer));
}

QVariantMap PanelWindow::panelSettingsEditorSnapshotOf(
    const ArchDock::PanelDefinition &panel,
    const QString &consumer,
    const ProfilePanelContext *inProfile,
    ThemesHeld themes) const
{
    const QString panelId = panel.identity.id;
    const QString normalizedConsumer = consumer.trimmed().toLower() ==
            QStringLiteral("studio")
        ? QStringLiteral("studio")
        : QStringLiteral("native");
    const ArchDock::CapabilityResolution resolution =
        m_panelRegistry.resolvePanelCapabilities(panel);
    const QVariantList panelFields = panelSettingsEditorFields(
        panel, resolution, normalizedConsumer,
        ArchDock::PanelSettingsFieldScope::Panel, {}, inProfile);
    const QVariantList globalFields = panelSettingsEditorFields(
        panel, resolution, normalizedConsumer, ArchDock::PanelSettingsFieldScope::Global);
    QSet<QString> globalKeys;
    for (const QVariant &value : globalFields)
    {
        globalKeys.insert(value.toMap().value(QStringLiteral("key")).toString());
    }
    QVariantMap globalValues;
    const QVariantMap globalSnapshot = m_settings.editorTransactionSnapshot();
    for (const QString &key : std::as_const(globalKeys))
    {
        globalValues.insert(key, globalSnapshot.value(key));
    }
    QString themeProjectionError;
    const std::optional<QVariantMap> themeProjection =
        m_panelRegistry.themeRuntimeProjection(
            panel, &themeProjectionError);
    QString iconStyleProjectionError;
    const std::optional<QVariantMap> iconStyleProjection =
        m_panelRegistry.iconStyleRuntimeProjection(
            panel, &iconStyleProjectionError);

    QVariantMap snapshot{
        {QStringLiteral("success"), true},
        {QStringLiteral("status"), QStringLiteral("loaded")},
        {QStringLiteral("errorCode"), QString{}},
        {QStringLiteral("schemaVersion"), ArchDock::PanelSettingsSchema::CurrentVersion},
        {QStringLiteral("panelId"), panelId},
        {QStringLiteral("revision"),
         QVariant::fromValue<qulonglong>(panel.settingsRevision)},
        {QStringLiteral("consumer"), normalizedConsumer},
        {QStringLiteral("panelValues"),
         panelSettingsEditorValues(panel, panelFields)},
        {QStringLiteral("flatLookValues"),
         ArchDock::PanelSettingsSchema::flatLookValues(panel.toLegacyMap())},
        {QStringLiteral("globalValues"), globalValues},
        {QStringLiteral("panelFields"), panelFields},
        {QStringLiteral("globalFields"), globalFields},
        {QStringLiteral("capabilityResolution"), resolution.toVariantMap()},
        {QStringLiteral("themeDefinition"),
         themeProjection.value_or(QVariantMap{})},
        {QStringLiteral("themeProjectionStatus"),
         themeProjection.has_value()
             ? QStringLiteral("ready")
             : themeProjectionError.isEmpty()
                 ? QStringLiteral("unavailable")
                 : QStringLiteral("error")},
        {QStringLiteral("themeProjectionError"), themeProjectionError},
        {QStringLiteral("iconStyleDefinition"),
         iconStyleProjection.value_or(QVariantMap{})},
        {QStringLiteral("iconStyleProjectionStatus"),
         iconStyleProjection.has_value()
             ? QStringLiteral("ready") : QStringLiteral("error")},
        {QStringLiteral("iconStyleProjectionError"), iconStyleProjectionError},
        {QStringLiteral("iconStyles"), m_panelRegistry.iconStyleDefinitions()},
        {QStringLiteral("animationProfiles"),
         m_panelRegistry.animationProfileDefinitions()},
    };
    holdThemes(snapshot, themes, panel, {});
    addStudioPreviewEntries(snapshot, panel, panelFields, normalizedConsumer);
    return snapshot;
}

QVariantMap PanelWindow::resolvePanelSettingsEditorDraft(
    const QString &panelId,
    qulonglong expectedRevision,
    const QVariantMap &panelValues,
    const QVariantMap &globalValues,
    const QString &consumer) const
{
    ArchDock::PanelSettingsTransactionOutcome outcome;
    const std::optional<ArchDock::PanelSettingsTransactionDraft> draft =
        preparePanelSettingsDraft(
            panelId,
            expectedRevision,
            panelValues,
            globalValues,
            &outcome);
    if (!draft.has_value())
    {
        return outcome.toVariantMap();
    }
    return panelSettingsEditorProjection(*draft, expectedRevision, panelValues, consumer);
}

QVariantMap PanelWindow::panelSettingsEditorProjection(
    const ArchDock::PanelSettingsTransactionDraft &draft,
    qulonglong expectedRevision,
    const QVariantMap &panelValues,
    const QString &consumer,
    const ProfilePanelContext *inProfile,
    ThemesHeld themes) const
{
    const QString panelId = draft.candidatePanel.identity.id;
    const QString normalizedConsumer = consumer.trimmed().toLower() ==
            QStringLiteral("studio")
        ? QStringLiteral("studio")
        : QStringLiteral("native");
    const ArchDock::CapabilityResolution resolution =
        m_panelRegistry.resolvePanelCapabilities(draft.candidatePanel);
    const QVariantList panelFields = panelSettingsEditorFields(
        draft.candidatePanel, resolution, normalizedConsumer,
        ArchDock::PanelSettingsFieldScope::Panel,
        draft.previousPanel.visibility.hostMode, inProfile);
    const QVariantList globalFields = panelSettingsEditorFields(
        draft.candidatePanel, resolution, normalizedConsumer,
        ArchDock::PanelSettingsFieldScope::Global);
    QSet<QString> globalKeys;
    for (const QVariant &value : globalFields)
    {
        globalKeys.insert(value.toMap().value(QStringLiteral("key")).toString());
    }
    QVariantMap projectedGlobals;
    for (const QString &key : std::as_const(globalKeys))
    {
        projectedGlobals.insert(key, draft.candidateGlobals.value(key));
    }
    QString themeProjectionError;
    const std::optional<QVariantMap> themeProjection =
        m_panelRegistry.themeRuntimeProjection(
            draft.candidatePanel, &themeProjectionError);
    QString iconStyleProjectionError;
    const std::optional<QVariantMap> iconStyleProjection =
        m_panelRegistry.iconStyleRuntimeProjection(
            draft.candidatePanel, &iconStyleProjectionError);

    QVariantMap projection{
        {QStringLiteral("success"), true},
        {QStringLiteral("status"), QStringLiteral("resolved")},
        {QStringLiteral("errorCode"), QString{}},
        {QStringLiteral("schemaVersion"), ArchDock::PanelSettingsSchema::CurrentVersion},
        {QStringLiteral("panelId"), panelId},
        {QStringLiteral("revision"), QVariant::fromValue<qulonglong>(expectedRevision)},
        {QStringLiteral("candidateRevision"),
         QVariant::fromValue<qulonglong>(draft.candidatePanel.settingsRevision)},
        {QStringLiteral("consumer"), normalizedConsumer},
        {QStringLiteral("panelValues"),
         panelSettingsEditorValues(draft.candidatePanel, panelFields)},
        {QStringLiteral("flatLookValues"),
         ArchDock::PanelSettingsSchema::flatLookValues(draft.candidatePanel.toLegacyMap())},
        {QStringLiteral("globalValues"), projectedGlobals},
        {QStringLiteral("panelFields"), panelFields},
        {QStringLiteral("globalFields"), globalFields},
        {QStringLiteral("capabilityResolution"), resolution.toVariantMap()},
        {QStringLiteral("themeDefinition"),
         themeProjection.value_or(QVariantMap{})},
        {QStringLiteral("themeProjectionStatus"),
         themeProjection.has_value()
             ? QStringLiteral("ready")
             : themeProjectionError.isEmpty()
                 ? QStringLiteral("unavailable")
                 : QStringLiteral("error")},
        {QStringLiteral("themeProjectionError"), themeProjectionError},
        {QStringLiteral("iconStyleDefinition"),
         iconStyleProjection.value_or(QVariantMap{})},
        {QStringLiteral("iconStyleProjectionStatus"),
         iconStyleProjection.has_value()
             ? QStringLiteral("ready") : QStringLiteral("error")},
        {QStringLiteral("iconStyleProjectionError"), iconStyleProjectionError},
        {QStringLiteral("iconStyles"), m_panelRegistry.iconStyleDefinitions()},
        {QStringLiteral("animationProfiles"),
         m_panelRegistry.animationProfileDefinitions()},
    };
    holdThemes(projection, themes, draft.previousPanel, panelValues);
    addStudioPreviewEntries(projection, draft.candidatePanel, panelFields, normalizedConsumer);
    return projection;
}

bool PanelWindow::draftKeepsPanel(const ArchDock::PanelSettingsTransactionDraft &draft,
                                  const QVariantList &panelFields) const
{
    QVariantMap saved = draft.previousPanel.toLegacyMap();
    const QVariantMap drafted = draft.candidatePanel.toLegacyMap();
    const QVariantMap shown = panelSettingsEditorValues(draft.previousPanel, panelFields);
    for (auto setting = shown.cbegin(); setting != shown.cend(); ++setting)
    {
        const auto value = drafted.constFind(setting.key());
        if (!saved.contains(setting.key()) && value != drafted.cend() && *value == setting.value())
            saved.insert(setting.key(), *value);
    }
    // As a draft is made of the panel's record (PanelSettingsTransaction).
    saved.insert(QStringLiteral("settingsRevision"), QString::number(draft.candidatePanel.settingsRevision));
    const std::optional<ArchDock::PanelDefinition> kept = ArchDock::PanelDefinition::fromLegacyMap(saved);
    return kept && *kept == draft.candidatePanel;
}

QVariantMap PanelWindow::previewPanelSettingsEditorDraft(
    const QString &panelId,
    qulonglong expectedRevision,
    const QVariantMap &panelValues,
    const QVariantMap &globalValues,
    const QString &consumer)
{
    return showStudioDraft(panelId, expectedRevision, panelValues, globalValues, consumer, ThemesHeld::Every);
}

QVariantMap PanelWindow::showStudioDraft(
    const QString &panelId,
    qulonglong expectedRevision,
    const QVariantMap &panelValues,
    const QVariantMap &globalValues,
    const QString &consumer,
    ThemesHeld themes)
{
    ArchDock::PanelSettingsTransactionOutcome outcome;
    const std::optional<ArchDock::PanelSettingsTransactionDraft> draft =
        preparePanelSettingsDraft(panelId, expectedRevision, panelValues, globalValues, &outcome);
    if (!draft.has_value())
    {
        return outcome.toVariantMap();
    }
    QVariantMap projection = panelSettingsEditorProjection(*draft, expectedRevision, panelValues, consumer,
                                                           nullptr, themes);
    // A desktop preview or a profile already shows this panel its own way;
    // Panel Studio leaves it to them.
    const bool previewed = profileBusy() ||
        (m_presetAudition && m_presetAudition->previewDefinition(panelId));
    auto refusal = draftIconRoomRefusal(*draft);
    if (!refusal)
    {
        refusal = draftPlasmasPanelRefusal(*draft);
    }
    if (refusal)
    {
        projection.insert(QStringLiteral("previewRefusal"), *refusal);
    }
    else if (!previewed)
    {
        StudioDraft shown;
        shown.panel = draft->candidatePanel;
        // Visibility, as in a desktop preview, changes on Apply: a panel
        // being edited stays in view.
        shown.panel.visibility = draft->previousPanel.visibility;
        shown.baseRevision = draft->previousPanel.settingsRevision;
        for (auto it = draft->candidateGlobals.cbegin(); it != draft->candidateGlobals.cend(); ++it)
        {
            if (draft->previousGlobals.value(it.key()) != it.value())
            {
                shown.globals.insert(it.key(), it.value());
            }
        }
        if (m_studioDraft && m_studioDraft->panel.identity.id != panelId)
        {
            clearPanelSettingsPreview();
        }
        // Where a free panel stands and how big its widget is before the
        // first draft is drawn: a draft can grow the widget (a Möbius strip
        // reaches further than a ring), and Cancel puts both back. A panel
        // still waiting to be put back from its last draft stands where that
        // draft put it, so what is known of it then is kept.
        if (m_studioDraftHost.panelId != panelId)
        {
            const std::optional<StudioDraftHost> waiting = takeStudioDraftRestore(panelId);
            m_studioDraftHost = waiting.value_or(StudioDraftHost{
                panelId, nativePlacementValues(draft->previousPanel), std::nullopt, std::nullopt});
            if ((!waiting || waiting->staysWhereMoved) &&
                draft->previousPanel.host.kind == ArchDock::PanelHostKind::FreeDesktop && !editedInPlasma(panelId))
            {
                QString geometryError;
                m_studioDraftHost.noteStanding(presetFreeHostGeometry(draft->previousPanel, &geometryError));
            }
        }
        if (shown.globals.isEmpty() &&
            draftKeepsPanel(*draft, projection.value(QStringLiteral("panelFields")).toList()))
        {
            // Every setting is as it was saved, with nothing left to cancel: a
            // panel its owner moved meanwhile stays where they put it.
            const auto &place = draft->previousPanel.placement;
            if (m_studioDraftHost.movedByHand && m_studioDraftHost.freeGeometry &&
                m_studioDraftHost.freePosition.value_or(std::pair<int, int>{place.x, place.y}) ==
                    std::pair<int, int>{place.x, place.y})
            {
                m_studioDraftHost.freeGeometry->remove(QStringLiteral("x"));
                m_studioDraftHost.freeGeometry->remove(QStringLiteral("y"));
                m_studioDraftHost.staysWhereMoved = true;
            }
            clearPanelSettingsPreview();
        }
        else
        {
            m_studioDraft = std::move(shown);
            notifyDockAndEntriesRevision();
            // A drafted status segment is sampled as a saved one is.
            updateContentDemand();
            // Plasma follows a moment later, outside this call: its scripts
            // wait for the panel to settle.
            m_studioDraftHostTimer.start();
        }
    }
    projection.insert(QStringLiteral("previewShown"), m_studioDraft.has_value() &&
        m_studioDraft->panel.identity.id == panelId && !refusal);
    return projection;
}

QString PanelWindow::previewPanelSettingsEditorDraftText(
    const QString &panelId,
    qulonglong expectedRevision,
    const QVariantMap &panelValues,
    const QVariantMap &globalValues,
    const QString &consumer)
{
    return jsonText(showStudioDraft(panelId, expectedRevision, panelValues, globalValues, consumer, ThemesHeld::Worn));
}

void PanelWindow::clearPanelSettingsPreview()
{
    m_studioDraftHostTimer.stop();
    const bool shown = m_studioDraft.has_value();
    m_studioDraft.reset();
    if (!m_studioDraftHost.panelId.isEmpty())
    {
        m_studioDraftRestores.append(m_studioDraftHost);
        m_studioDraftHost = {};
        // The panel's edge was not planned while the draft was shown: what
        // its docks told meanwhile is planned now.
        m_edgePlanTimer.start();
        // Once the widget draws the saved panel again.
        QTimer::singleShot(400, this, &PanelWindow::restoreStudioDraftHosts);
        // Before that, what Plasma's own settings changed of the panel
        // meanwhile is taken.
        resumePlasmaPanelEdits();
    }
    if (shown)
    {
        notifyDockAndEntriesRevision();
        updateContentDemand();
    }
}

void PanelWindow::showStudioDraftHost()
{
    if (!m_studioDraft || profileBusy())
    {
        return;
    }
    if (m_studioDraftHostBusy)
    {
        // Another panel is still being put back after its own draft: this
        // one follows once that is done.
        m_studioDraftHostTimer.start();
        return;
    }
    const ArchDock::PanelDefinition panel = m_studioDraft->panel;
    const QString panelId = panel.identity.id;
    const auto stored = m_panelRegistry.panelDefinition(panelId);
    if (!stored || stored->settingsRevision != m_studioDraft->baseRevision)
    {
        return;
    }
    if (m_studioDraftHost.panelId != panelId)
    {
        m_studioDraftHost = takeStudioDraftRestore(panelId).value_or(StudioDraftHost{
            panelId, nativePlacementValues(*stored), std::nullopt, std::nullopt});
    }
    m_studioDraftHostBusy = true;
    if (panel.host.kind == ArchDock::PanelHostKind::NativeEdge)
    {
        // The edge panel's Plasma panel is placed from the panel as it is
        // drawn, the draft; not while Plasma's own settings are changing
        // it, or what they changed waits to be taken.
        const QVariantMap placement = nativePlacementValues(panel);
        if (placement != m_studioDraftHost.placement && !plasmaPanelEditPending(panelId) &&
            synchronizeNativePanelPlacement(panelId) && m_studioDraftHost.panelId == panelId)
        {
            m_studioDraftHost.placement = placement;
        }
    }
    else
    {
        const std::pair<int, int> wanted{panel.placement.x, panel.placement.y};
        const std::pair<int, int> standing = m_studioDraftHost.freePosition.value_or(
            std::pair<int, int>{stored->placement.x, stored->placement.y});
        QString error;
        ArchDock::PanelDefinition hosted = *stored;
        hosted.host = m_studioDraftHost.hostElsewhere.value_or(stored->host);
        bool answered = false;
        auto geometry = wanted != standing ? presetFreeHostGeometry(hosted, &error, &answered) : std::nullopt;
        if (!geometry && answered && !editedInPlasma(panelId))
        {
            // Dragged onto another screen since, it stands on that screen's
            // desktop, and goes back to where it was dropped there.
            const auto found = discoverOwnedFreePanelHost(panelId, stored->host.freeOwnershipToken);
            if (found.outcome == ArchDock::FreePanelHostDiscoveryOutcome::Unique)
            {
                hosted.host.freeDesktopContainmentId = found.host.desktopContainmentId;
                hosted.host.freeDockAppletId = found.host.dockAppletId;
                geometry = presetFreeHostGeometry(hosted, &error);
            }
            if (geometry && m_studioDraftHost.panelId == panelId)
            {
                m_studioDraftHost.followTo(hosted.host);
            }
        }
        if (geometry)
        {
            // Where it stood first, to go back to: the place Plasma gives
            // it, which can differ from the one saved.
            // In Plasma's edit mode, which tells another place, the saved one.
            m_studioDraftHost.noteStanding(editedInPlasma(panelId)
                ? QVariantMap{{QStringLiteral("x"), standing.first}, {QStringLiteral("y"), standing.second}}
                : *geometry);
            geometry->insert(QStringLiteral("x"), wanted.first);
            geometry->insert(QStringLiteral("y"), wanted.second);
            if (setPresetFreeHostGeometry(hosted, *geometry, &error, true) &&
                m_studioDraftHost.panelId == panelId)
            {
                m_studioDraftHost.freePosition = wanted;
            }
        }
    }
    m_studioDraftHostBusy = false;
    // A change made while Plasma was busy is shown next; a draft dropped
    // meanwhile is put back.
    if (m_studioDraft && m_studioDraft->panel != panel)
    {
        m_studioDraftHostTimer.start();
    }
    if (!m_studioDraftRestores.isEmpty())
    {
        QTimer::singleShot(0, this, &PanelWindow::restoreStudioDraftHosts);
    }
}

void PanelWindow::StudioDraftHost::noteStanding(const std::optional<QVariantMap> &geometry)
{
    if (!geometry)
    {
        return;
    }
    QVariantMap noted = *geometry;
    noted.insert(freeGeometry.value_or(QVariantMap{}));
    freeGeometry = noted;
}

void PanelWindow::StudioDraftHost::followTo(const ArchDock::PanelHost &host)
{
    if (hostElsewhere && hostElsewhere->freeDesktopContainmentId == host.freeDesktopContainmentId)
    {
        return;
    }
    hostElsewhere = host;
    movedByHand = true;
    if (freeGeometry)
    {
        freeGeometry->remove(QStringLiteral("x"));
        freeGeometry->remove(QStringLiteral("y"));
    }
}

std::optional<PanelWindow::StudioDraftHost> PanelWindow::takeStudioDraftRestore(const QString &panelId)
{
    for (qsizetype index = 0; index < m_studioDraftRestores.size(); ++index)
    {
        if (m_studioDraftRestores.at(index).panelId == panelId)
        {
            return m_studioDraftRestores.takeAt(index);
        }
    }
    return std::nullopt;
}

void PanelWindow::restoreStudioDraftHosts()
{
    // Not while a profile places the panels, or waits to be recovered: once
    // that has ended.
    while (!m_studioDraftHostBusy && !profileBusy() && !m_studioDraftRestores.isEmpty())
    {
        const StudioDraftHost host = m_studioDraftRestores.takeFirst();
        const auto stored = m_panelRegistry.panelDefinition(host.panelId);
        if (!stored)
        {
            continue;
        }
        m_studioDraftHostBusy = true;
        bool standsWhereMoved = host.staysWhereMoved || host.movedByHand;
        if (stored->host.kind == ArchDock::PanelHostKind::NativeEdge)
        {
            // A panel Plasma's own settings changed meanwhile is placed once
            // that is taken.
            if (host.placement != nativePlacementValues(*stored) && !plasmaPanelEditPending(host.panelId) &&
                !synchronizeNativePanelPlacement(host.panelId))
            {
                qWarning() << "Could not put the Plasma panel of" << host.panelId << "back after Panel Studio's draft";
            }
        }
        else if (host.freeGeometry)
        {
            QString error;
            ArchDock::PanelDefinition hosted = *stored;
            hosted.host = host.hostElsewhere.value_or(stored->host);
            const auto standing = presetFreeHostGeometry(hosted, &error);
            QVariantMap wanted = standing.value_or(QVariantMap{});
            wanted.insert(*host.freeGeometry);
            // Dragged onto another screen it is not found where it was, and
            // stays there.
            standsWhereMoved = host.staysWhereMoved || (host.movedByHand && (!standing || host.hostElsewhere));
            if (standing && *standing != wanted &&
                !setPresetFreeHostGeometry(hosted, wanted, &error, false,
                                           ArchDock::FreePanelSize::Kept))
            {
                qWarning() << "Could not put free panel" << host.panelId << "back after Panel Studio's draft:" << error;
            }
        }
        m_studioDraftHostBusy = false;
        // Left where its owner moved it: that place is saved now.
        if (standsWhereMoved)
        {
            freePanelMoved(host.panelId);
        }
    }
}

std::optional<QString> PanelWindow::draftIconRoomRefusal(
    const ArchDock::PanelSettingsTransactionDraft &draft) const
{
    // The room a free 3D panel's icons get is measured on the panel as it
    // is drawn, which is Panel Studio's draft or a desktop preview while
    // one is shown.
    const ArchDock::PanelDefinition drawn =
        runtimePanelDefinition(draft.previousPanel.identity.id).value_or(draft.previousPanel);
    return ArchDock::panelIconRoomRefusal(draft.previousPanel, draft.candidatePanel,
                                          seenRoomFactor(draft.previousPanel),
                                          predictedSeenRoom(draft.candidatePanel, &drawn));
}

std::optional<ArchDock::PanelSettingsTransactionDraft> PanelWindow::profilePanelDraft(
    const QString &profileId, const QString &panelId, qulonglong expectedRevision,
    const QVariantMap &panelValues, ArchDock::PanelSettingsTransactionOutcome *outcome) const
{
    const auto fail = [&](const QString &code) -> std::optional<ArchDock::PanelSettingsTransactionDraft> {
        if (outcome)
        {
            *outcome = {};
            outcome->panelId = panelId;
            outcome->expectedRevision = expectedRevision;
            outcome->status = code == QStringLiteral("stale-profile-revision")
                ? ArchDock::PanelSettingsTransactionStatus::RevisionConflict
                : ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
            outcome->errorCode = code;
        }
        return std::nullopt;
    };
    if (!m_profileManager) return fail(QStringLiteral("profile-panel-not-found"));
    QString error;
    int revision = 0;
    const auto panel = m_profileManager->profilePanel(profileId, panelId, &revision, &error);
    if (!panel) return fail(error.isEmpty() ? QStringLiteral("profile-panel-not-found") : error);
    if (static_cast<qulonglong>(revision) != expectedRevision) return fail(QStringLiteral("stale-profile-revision"));
    // A new automatic name is unique among the profile's panels: they are
    // the arrangement the profile puts on the desktop.
    const QStringList taken = m_profileManager->profilePanelNames(profileId, panelId);
    const ProfilePanelContext inProfile = profilePanelContext(profileId, *panel);
    auto draft = preparePanelSettingsDraftOn(*panel, panel->settingsRevision, panelValues, {}, outcome, &taken,
                                             false, false, &inProfile);
    if (outcome)
    {
        outcome->expectedRevision = outcome->previousRevision = outcome->revision = expectedRevision;
    }
    return draft;
}

QVariantMap PanelWindow::profilePanelEditorSnapshot(const QString &profileId, const QString &panelId,
                                                    const QString &consumer) const
{
    QString error;
    int revision = 0;
    const auto panel = m_profileManager
        ? m_profileManager->profilePanel(profileId, panelId, &revision, &error) : std::nullopt;
    if (!panel)
    {
        return {{QStringLiteral("success"), false},
                {QStringLiteral("status"), QStringLiteral("validation-failed")},
                {QStringLiteral("errorCode"), error.isEmpty() ? QStringLiteral("profile-panel-not-found") : error},
                {QStringLiteral("panelId"), panelId}};
    }
    const ProfilePanelContext inProfile = profilePanelContext(profileId, *panel);
    QVariantMap snapshot = panelSettingsEditorSnapshotOf(*panel, consumer, &inProfile);
    snapshot.insert(QStringLiteral("revision"), QVariant::fromValue<qulonglong>(revision));
    snapshot.insert(QStringLiteral("globalFields"), QVariantList{});
    snapshot.insert(QStringLiteral("globalValues"), QVariantMap{});
    snapshot.insert(QStringLiteral("profileId"), profileId);
    return snapshot;
}

QVariantMap PanelWindow::resolveProfilePanelEditorDraft(const QString &profileId, const QString &panelId,
                                                        qulonglong expectedRevision, const QVariantMap &panelValues,
                                                        const QString &consumer) const
{
    ArchDock::PanelSettingsTransactionOutcome outcome;
    const auto draft = profilePanelDraft(profileId, panelId, expectedRevision, panelValues, &outcome);
    if (!draft) return outcome.toVariantMap();
    const ProfilePanelContext inProfile = profilePanelContext(profileId, draft->previousPanel);
    QVariantMap projection = panelSettingsEditorProjection(*draft, expectedRevision, panelValues, consumer,
                                                           &inProfile);
    projection.insert(QStringLiteral("globalFields"), QVariantList{});
    projection.insert(QStringLiteral("globalValues"), QVariantMap{});
    projection.insert(QStringLiteral("profileId"), profileId);
    return projection;
}

QVariantMap PanelWindow::applyProfilePanelSettings(const QString &profileId, const QString &panelId,
                                                   qulonglong expectedRevision, const QVariantMap &panelValues)
{
    // While an update runs nothing is changed (UpdateHold), so the restart
    // that ends it cuts off nothing.
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    ArchDock::PanelSettingsTransactionOutcome outcome;
    auto draft = profilePanelDraft(profileId, panelId, expectedRevision, panelValues, &outcome);
    if (!draft) return outcome.toVariantMap();
    // The room its icons get is the room they had on the desktop, where
    // the profile puts the panel.
    if (const auto refusal = ArchDock::panelIconRoomRefusal(draft->previousPanel, draft->candidatePanel,
            seenRoomFactor(draft->previousPanel), predictedSeenRoom(draft->candidatePanel, &draft->previousPanel)))
    {
        outcome.status = ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
        outcome.errorCode = QStringLiteral("panel-too-small");
        outcome.errorMessage = *refusal;
        return outcome.toVariantMap();
    }
    ArchDock::PresetApplication::markCustomized(draft->previousPanel, &draft->candidatePanel);
    const QVariantMap saved = m_profileManager->replaceProfilePanel(profileId,
        static_cast<int>(expectedRevision), draft->candidatePanel);
    if (!saved.value(QStringLiteral("success")).toBool())
    {
        const QString code = saved.value(QStringLiteral("errorCode")).toString();
        outcome.status = code == QStringLiteral("stale-profile-revision")
            ? ArchDock::PanelSettingsTransactionStatus::RevisionConflict
            : ArchDock::PanelSettingsTransactionStatus::PersistenceFailed;
        outcome.errorCode = code;
        return outcome.toVariantMap();
    }
    outcome.status = ArchDock::PanelSettingsTransactionStatus::Succeeded;
    outcome.revision = saved.value(QStringLiteral("revision")).toULongLong();
    return outcome.toVariantMap();
}

QVariantMap PanelWindow::profilePanelThemeCandidate(const QString &profileId, const QString &panelId,
                                                    const QString &themeId, const QVariantMap &draftValues) const
{
    const auto panel = m_profileManager ? m_profileManager->profilePanel(profileId, panelId) : std::nullopt;
    if (!panel)
        return {{QStringLiteral("success"), false}, {QStringLiteral("errorCode"), QStringLiteral("profile-panel-not-found")},
                {QStringLiteral("values"), QVariantMap{}}};
    return themeCandidateFor(*panel, themeId, draftValues);
}

QVariantMap PanelWindow::applyPanelSettingsTransaction(
    const QString &panelId,
    qulonglong expectedRevision,
    const QVariantMap &panelValues,
    const QVariantMap &globalValues)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    return applyPanelSettingsChange(panelId, expectedRevision, panelValues, globalValues);
}

QVariantMap PanelWindow::applyPanelSettingsChange(
    const QString &panelId,
    qulonglong expectedRevision,
    const QVariantMap &panelValues,
    const QVariantMap &globalValues,
    bool sizesForNewEdge)
{
    ArchDock::PanelSettingsTransactionOutcome outcome;
    // Past an update's hold, as declared.
    const std::optional<ArchDock::PanelSettingsTransactionDraft> draft =
        preparePanelSettingsDraft(
            panelId,
            expectedRevision,
            panelValues,
            globalValues,
            &outcome,
            true,
            sizesForNewEdge);
    if (!draft.has_value())
    {
        return outcome.toVariantMap();
    }
    // A change made in Panel Studio never leaves a panel's icons less room
    // than they need.
    if (const auto refusal = draftIconRoomRefusal(*draft))
    {
        outcome.status = ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
        outcome.errorCode = QStringLiteral("panel-too-small");
        outcome.errorMessage = *refusal;
        return outcome.toVariantMap();
    }
    if (const auto refusal = draftPlasmasPanelRefusal(*draft))
    {
        outcome.status = ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
        outcome.errorCode = QStringLiteral("plasma-panel-on-edge");
        outcome.errorMessage = *refusal;
        return outcome.toVariantMap();
    }

    return commitPanelSettingsDraft(*draft, outcome);
}

bool PanelWindow::followSwitchedPanel(const ArchDock::PanelSettingsTransactionDraft &draft)
{
    const ArchDock::PanelDefinition &panel = draft.candidatePanel;
    if (panel.visibility.visible == draft.previousPanel.visibility.visible ||
        panel.host.kind != ArchDock::PanelHostKind::NativeEdge || barHosted(panel.identity.id) ||
        (m_presetAudition && m_presetAudition->active()))
    {
        // A trial being kept still looks at its Plasma panel: the recovery
        // passes follow once it has ended.
        return false;
    }
    // Where Plasma does not answer, the recovery passes try again.
    if (!synchronizeNativePanelVisibility(panel.identity.id, panel.visibility.visible))
    {
        qWarning() << "Panel" << panel.identity.id << "was switched"
                   << (panel.visibility.visible ? "on" : "off") << "but Plasma did not take it yet.";
    }
    return true;
}

QVariantMap PanelWindow::commitPanelSettingsDraft(
    ArchDock::PanelSettingsTransactionDraft draft,
    ArchDock::PanelSettingsTransactionOutcome outcome)
{
    if (profileBusy())
        return profileRefusedChange();

    // Panel Studio's Apply commits the draft the desktop shows. Another
    // change to the panel leaves that draft for Panel Studio to make again
    // on the new settings.
    bool studioApply = false;
    if (m_studioDraft && m_studioDraft->panel.identity.id == draft.candidatePanel.identity.id)
    {
        auto committed = draft.candidatePanel;
        committed.visibility = m_studioDraft->panel.visibility;
        studioApply = committed == m_studioDraft->panel;
    }
    ArchDock::PresetApplication::markCustomized(draft.previousPanel, &draft.candidatePanel);
    const auto &freeHost = draft.candidatePanel.host;
    const bool freePositionChanged = freeHost.kind == ArchDock::PanelHostKind::FreeDesktop
        && (draft.previousPanel.placement.x != draft.candidatePanel.placement.x
            || draft.previousPanel.placement.y != draft.candidatePanel.placement.y);
    if (freePositionChanged && freeHost.freeDesktopContainmentId >= 0
        && freeHost.freeDockAppletId >= 0 && !freeHost.freeOwnershipToken.isEmpty())
    {
        QString error;
        auto geometry = presetFreeHostGeometry(draft.previousPanel, &error);
        // Its owner may have dragged it onto another screen since.
        if (!geometry && followDraftedFreePanel(draft))
            geometry = presetFreeHostGeometry(draft.previousPanel, &error);
        if (!geometry)
        {
            outcome.status = ArchDock::PanelSettingsTransactionStatus::ValidationFailed;
            outcome.errorCode = error;
            outcome.errorMessage = QStringLiteral("the owned free-panel position could not be verified");
            return outcome.toVariantMap();
        }
        draft.previousFreeHostGeometry = *geometry;
        if (editedInPlasma(draft.previousPanel.identity.id))
        {
            draft.previousFreeHostGeometry.insert(QStringLiteral("x"), draft.previousPanel.placement.x);
            draft.previousFreeHostGeometry.insert(QStringLiteral("y"), draft.previousPanel.placement.y);
        }
        draft.candidateFreeHostGeometry = *geometry;
        draft.candidateFreeHostGeometry.insert(QStringLiteral("x"), draft.candidatePanel.placement.x);
        draft.candidateFreeHostGeometry.insert(QStringLiteral("y"), draft.candidatePanel.placement.y);
    }
    QString persistenceError;
    if (!m_panelRegistry.persistPanelSettingsTransaction(draft, &persistenceError))
    {
        const std::optional<ArchDock::PanelDefinition> latest =
            m_panelRegistry.panelDefinition(draft.previousPanel.identity.id);
        const bool conflict = latest.has_value() &&
            latest->settingsRevision != draft.previousPanel.settingsRevision;
        outcome.status = conflict
            ? ArchDock::PanelSettingsTransactionStatus::RevisionConflict
            : ArchDock::PanelSettingsTransactionStatus::PersistenceFailed;
        outcome.errorCode = conflict
            ? QStringLiteral("stale-revision")
            : QStringLiteral("persistence-failed");
        outcome.errorMessage = persistenceError;
        return outcome.toVariantMap();
    }

    // A free panel given a new place here no longer goes back to where it
    // stood before a dropped draft. Moving it waits on Plasma, and the queue
    // could be worked off meanwhile.
    const std::optional<StudioDraftHost> draftRestore = freePositionChanged
        ? takeStudioDraftRestore(draft.candidatePanel.identity.id) : std::nullopt;
    outcome.hostResults = applyPanelSettingsHosts(draft);
    if (ArchDock::PanelSettingsTransaction::requiredHostsSucceeded(
            outcome.hostResults))
    {
        notePlasmaPanelPlacementDecided(draft);
        m_settingsTransactionAdoptionActive = true;
        m_settings.adoptTransaction(draft.candidateGlobals);
        m_settingsTransactionAdoptionActive = false;

        ArchDock::PanelSettingsHostResult renderer;
        renderer.component = QStringLiteral("renderer-notification");
        renderer.required = true;
        renderer.success = true;
        renderer.status = QStringLiteral("published");
        outcome.hostResults.append(renderer);
        outcome.status = ArchDock::PanelSettingsTransactionStatus::Succeeded;
        outcome.revision = draft.candidatePanel.settingsRevision;
        // Panel Studio's draft of this panel is now its saved settings, and
        // Plasma already shows them.
        bool movedByHand = false;
        if (studioApply)
        {
            m_studioDraftHostTimer.stop();
            m_studioDraft.reset();
            // Unless this change leaves the place as it was saved and an
            // earlier step of the draft still shows another: then the panel
            // is put back, as when a draft is dropped, a free one with the
            // size it now has.
            const auto &panel = draft.candidatePanel;
            const QVariantMap place = nativePlacementValues(panel);
            const bool elsewhere = freeHost.kind == ArchDock::PanelHostKind::FreeDesktop
                ? !freePositionChanged && m_studioDraftHost.freePosition
                    && *m_studioDraftHost.freePosition != std::pair<int, int>{panel.placement.x, panel.placement.y}
                : nativePlacementValues(draft.previousPanel) == place && m_studioDraftHost.placement != place;
            if (elsewhere && m_studioDraftHost.panelId == panel.identity.id)
            {
                if (m_studioDraftHost.freeGeometry)
                {
                    m_studioDraftHost.freeGeometry->remove(QStringLiteral("width"));
                    m_studioDraftHost.freeGeometry->remove(QStringLiteral("height"));
                }
                m_studioDraftRestores.append(m_studioDraftHost);
                QTimer::singleShot(400, this, &PanelWindow::restoreStudioDraftHosts);
            }
            movedByHand = m_studioDraftHost.panelId == panel.identity.id && m_studioDraftHost.movedByHand &&
                !freePositionChanged && !elsewhere;
            m_studioDraftHost = {};
            // The panel's edge was not planned while the draft was shown:
            // what its docks told meanwhile is planned now.
            m_edgePlanTimer.start();
            resumePlasmaPanelEdits();
        }
        m_panelRegistry.notifyPanelSettingsTransactionAdopted(
            panelSettingsTopologyChanged(
                draft.previousPanel, draft.candidatePanel));
        const bool switched = followSwitchedPanel(draft);
        // Moved by its owner while the draft was shown, the panel stays
        // where it stands, which is saved now.
        if (movedByHand)
        {
            freePanelMoved(draft.candidatePanel.identity.id);
        }
        if (switched || movedByHand)
        {
            // The record names the Plasma panel, or that there is none, or
            // the place the panel was moved to.
            outcome.revision = m_panelRegistry.panelDefinition(draft.candidatePanel.identity.id)
                                   .value_or(draft.candidatePanel).settingsRevision;
        }
        return outcome.toVariantMap();
    }

    const QList<ArchDock::PanelSettingsHostResult> hostRollbackResults =
        rollbackPanelSettingsHosts(draft);
    outcome.hostResults.append(hostRollbackResults);
    if (draftRestore)
    {
        m_studioDraftRestores.append(*draftRestore);
        QTimer::singleShot(400, this, &PanelWindow::restoreStudioDraftHosts);
    }
    quint64 rollbackRevision = 0;
    QString rollbackError;
    if (m_panelRegistry.rollbackPanelSettingsTransaction(
            draft,
            draft.candidatePanel.settingsRevision,
            &rollbackRevision,
            &rollbackError))
    {
        outcome.status = ArchDock::PanelSettingsTransactionStatus::HostFailed;
        outcome.errorCode = QStringLiteral("required-host-apply-failed");
        outcome.errorMessage = QStringLiteral(
            "a required host change failed; the persisted draft was rolled back");
        outcome.rolledBack = true;
        outcome.rollbackRevision = rollbackRevision;
        m_panelRegistry.notifyPanelSettingsTransactionAdopted(
            panelSettingsTopologyChanged(
                draft.previousPanel, draft.candidatePanel));
        return outcome.toVariantMap();
    }

    m_settingsTransactionAdoptionActive = true;
    m_settings.adoptTransaction(draft.candidateGlobals);
    m_settingsTransactionAdoptionActive = false;
    outcome.status = ArchDock::PanelSettingsTransactionStatus::RollbackFailed;
    outcome.errorCode = QStringLiteral("rollback-persistence-failed");
    outcome.errorMessage = rollbackError;
    m_panelRegistry.notifyPanelSettingsTransactionAdopted(
        panelSettingsTopologyChanged(draft.previousPanel, draft.candidatePanel));
    return outcome.toVariantMap();
}

bool PanelWindow::setDockConfiguration(const QString &panelId,
                                       const QString &key,
                                       const QVariant &value)
{
    if (ArchDock::Updates::UpdateHold::held())
        return false;
    if (!m_panelRegistry.panelIds().contains(panelId))
    {
        return false;
    }

    const bool globalField =
        ArchDock::PanelSettingsSchema::supportsMutationInterface(
            ArchDock::PanelSettingsFieldScope::Global,
            key,
            QStringLiteral("dock-configuration"));
    const bool panelField =
        ArchDock::PanelSettingsSchema::supportsMutationInterface(
            ArchDock::PanelSettingsFieldScope::Panel,
            key,
            QStringLiteral("dock-configuration"));
    if (globalField == panelField)
    {
        return false;
    }
    const qulonglong expectedRevision = m_panelRegistry.panelValue(
        panelId, QStringLiteral("settingsRevision")).toULongLong();
    const QVariantMap result = applyPanelSettingsTransaction(
        panelId,
        expectedRevision,
        panelField ? QVariantMap{{key, value}} : QVariantMap{},
        globalField ? QVariantMap{{key, value}} : QVariantMap{});
    return result.value(QStringLiteral("success")).toBool();
}

QList<ArchDock::PanelSettingsHostResult> PanelWindow::applyPanelSettingsHosts(
    const ArchDock::PanelSettingsTransactionDraft &draft,
    bool includeVisibility)
{
    QList<ArchDock::PanelSettingsHostResult> results;
    const QVariantMap before = draft.previousPanel.toLegacyMap();
    const QVariantMap candidate = draft.candidatePanel.toLegacyMap();
    const QString panelId = draft.candidatePanel.identity.id;
    const bool nativeHost =
        draft.candidatePanel.host.kind == ArchDock::PanelHostKind::NativeEdge;
    const bool ownedHost = nativeHost &&
        draft.candidatePanel.host.nativePanelId >= 0 &&
        !draft.candidatePanel.host.nativeOwnershipToken.trimmed().isEmpty();
    const auto anyChanged = [&before, &candidate](const QStringList &keys)
    {
        for (const QString &key : keys)
        {
            if (before.value(key) != candidate.value(key))
            {
                return true;
            }
        }
        return false;
    };

    ArchDock::PanelSettingsHostResult placement;
    placement.component = QStringLiteral("native-placement");
    // A panel Plasma's own settings are changing, or whose change of them
    // waits to be taken, is placed from its settings once that is taken.
    placement.required = ownedHost && anyChanged(nativePlacementKeys()) &&
        !plasmaPanelEditPending(panelId);
    if (placement.required)
    {
        ArchDock::PlasmaPanelPlacementApplyResult applied =
            applyNativePanelPlacementTransaction(
                panelId,
                draft.candidatePanel.host.nativePanelId,
                draft.candidatePanel.host.nativeOwnershipToken,
                nativePlacementValues(draft.candidatePanel),
                false);
        placement.success = applied.success();
        placement.status = applied.status;
        placement.errorCode = applied.errorCode;
        placement.details = applied.toVariantMap();
        recordNativePanelPlacementResult(panelId, std::move(applied));
    }
    results.append(placement);

    ArchDock::PanelSettingsHostResult freePlacement;
    freePlacement.component = QStringLiteral("free-placement");
    freePlacement.required = !draft.candidateFreeHostGeometry.isEmpty();
    if (freePlacement.required)
    {
        freePlacement.success = setPresetFreeHostGeometry(draft.candidatePanel,
            draft.candidateFreeHostGeometry, &freePlacement.errorCode, true);
        freePlacement.status = freePlacement.success ? QStringLiteral("applied") : QStringLiteral("failed");
        freePlacement.details = {{QStringLiteral("requested"), draft.candidateFreeHostGeometry}};
    }
    results.append(freePlacement);

    const bool visibilityChanged = anyChanged({
        QStringLiteral("visible"),
        QStringLiteral("visibilityMode"),
    });
    ArchDock::PanelSettingsHostResult visibility;
    visibility.component = QStringLiteral("native-visibility");
    visibility.required = includeVisibility && ownedHost && visibilityChanged;
    if (visibility.required)
    {
        const ArchDock::PanelVisibilityMode mode =
            ArchDock::panelVisibilityModeFromString(
                draft.candidatePanel.visibility.hostMode);
        const bool applied = reconcileNativePanelVisibility(
            panelId,
            draft.candidatePanel.host.nativePanelId,
            draft.candidatePanel.host.nativeOwnershipToken,
            mode,
            draft.candidatePanel.visibility.visible);
        visibility.details = nativePanelVisibilityStatus(panelId);
        const QString effectiveMode = visibility.details.value(
            QStringLiteral("effectiveMode")).toString();
        visibility.success = applied &&
            (effectiveMode.isEmpty() ||
             effectiveMode == draft.candidatePanel.visibility.hostMode);
        visibility.status = visibility.details.value(
            QStringLiteral("status"),
            visibility.success ? QStringLiteral("applied")
                               : QStringLiteral("failed")).toString();
        visibility.errorCode = visibility.details.value(
            QStringLiteral("errorCode")).toString();
        if (applied && !visibility.success)
        {
            visibility.errorCode = QStringLiteral("uncommitted-visibility-fallback");
        }
    }
    results.append(visibility);

    ArchDock::PanelSettingsHostResult rendererHost;
    rendererHost.component = QStringLiteral("native-renderer");
    const bool typeChanged = before.value(QStringLiteral("type")) !=
        candidate.value(QStringLiteral("type"));
    rendererHost.required = ownedHost && typeChanged;
    if (rendererHost.required)
    {
        const QString oldType = draft.previousPanel.content.type;
        const QString newType = draft.candidatePanel.content.type;
        if (panelTypeNeedsDockApplet(oldType) && panelTypeNeedsDockApplet(newType) &&
            nativeDockAppletIsOwned(
                panelId,
                draft.candidatePanel.host.nativePanelId,
                draft.candidatePanel.host.nativeDockAppletId))
        {
            const int applied = evaluatePlasmaScriptResult(
                QStringLiteral(
                    "var result = (function() { var panel = panelById(%1);"
                    "if (!panel) return 0; panel.currentConfigGroup = ['ArchDock'];"
                    "if (String(panel.readConfig('panelId', '')) !== %4 || "
                    "String(panel.readConfig('ownerToken', '')) !== %5) return 0;"
                    "var dock = panel ? panel.widgetById(%2) : null;"
                    "if (!dock || dock.type !== 'org.archdock.dock') return 0;"
                    "dock.currentConfigGroup = ['General'];"
                    "if (String(dock.readConfig('panelId', '')) !== %4) return 0;"
                    "dock.writeConfig('panelType', %3); dock.reloadConfig();"
                    "return String(dock.readConfig('panelType', '')) === %3 ? 1 : 0; })();"
                    "print('ARCHDOCK_RESULT:' + String(result));")
                    .arg(draft.candidatePanel.host.nativePanelId)
                    .arg(draft.candidatePanel.host.nativeDockAppletId)
                    .arg(plasmaScriptStringLiteral(newType))
                    .arg(plasmaScriptStringLiteral(panelId))
                    .arg(plasmaScriptStringLiteral(draft.candidatePanel.host.nativeOwnershipToken)));
            rendererHost.success = applied == 1;
            rendererHost.status = rendererHost.success
                ? QStringLiteral("applied")
                : QStringLiteral("failed");
            rendererHost.errorCode = rendererHost.success
                ? QString{}
                : QStringLiteral("renderer-type-readback-failed");
        }
        else
        {
            rendererHost.success = false;
            rendererHost.status = QStringLiteral("unsupported");
            rendererHost.errorCode = QStringLiteral(
                "renderer-topology-change-not-atomic");
        }
    }
    results.append(rendererHost);
    return results;
}

QList<ArchDock::PanelSettingsHostResult> PanelWindow::rollbackPanelSettingsHosts(
    const ArchDock::PanelSettingsTransactionDraft &draft,
    bool includeVisibility)
{
    ArchDock::PanelSettingsTransactionDraft reverseDraft{
        draft.candidatePanel,
        draft.previousPanel,
        draft.candidateGlobals,
        draft.previousGlobals,
        draft.candidateFreeHostGeometry,
        draft.previousFreeHostGeometry,
    };
    QList<ArchDock::PanelSettingsHostResult> results =
        applyPanelSettingsHosts(reverseDraft, includeVisibility);
    for (ArchDock::PanelSettingsHostResult &result : results)
    {
        result.component.prepend(QStringLiteral("rollback-"));
    }
    return results;
}

bool PanelWindow::panelSettingsTopologyChanged(
    const ArchDock::PanelDefinition &before,
    const ArchDock::PanelDefinition &after)
{
    return before.host != after.host ||
        before.placement != after.placement ||
        before.visibility != after.visibility ||
        before.content.type != after.content.type;
}

bool PanelWindow::setDockStringConfiguration(const QString &panelId,
                                             const QString &key,
                                             const QString &value)
{
    return setDockConfiguration(panelId, key, value);
}

bool PanelWindow::setDockIntegerConfiguration(const QString &panelId,
                                              const QString &key,
                                              int value)
{
    return setDockConfiguration(panelId, key, value);
}

bool PanelWindow::setDockRealConfiguration(const QString &panelId,
                                           const QString &key,
                                           double value)
{
    return setDockConfiguration(panelId, key, value);
}

bool PanelWindow::setDockBooleanConfiguration(const QString &panelId,
                                              const QString &key,
                                              bool value)
{
    return setDockConfiguration(panelId, key, value);
}
