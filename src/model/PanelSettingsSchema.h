#pragma once

#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>
#include <QVector>

#include <optional>

// The one list of every panel and global setting: its key, type, default,
// range or choices, where it lives in PanelDefinition, who may change it,
// and how Panel Studio shows it (page, label, control and the capability
// that gates it). Transactions, editor snapshots and migration all read it.
namespace ArchDock
{

enum class PanelSettingsFieldScope
{
    Panel,
    Global
};

enum class PanelSettingsFieldAccess
{
    Editor,
    LegacyMutable,
    Protected,
    Internal,
    Artifact
};

enum class PanelSettingsValueType
{
    Boolean,
    Integer,
    Real,
    String,
    StringList,
    List,
    Map,
    Revision
};

enum class PanelSettingsNormalization
{
    None,
    Boolean,
    TrimmedString,
    LowerString,
    HexColor,
    ChoiceLower,
    ChoiceExact,
    IntegerRange,
    RealRange,
    NonNegativeInteger,
    ScreenIndex,
    HostId,
    StringList,
    UrlList,
    // A picture Arch Dock keeps a copy of: a local file URL, or nothing.
    PictureUrl,
    Map,
    Revision
};

// What decides whether Panel Studio offers a field for the selected panel.
// Every presented field names one, and Panel Studio has one
// availability rule for each. A name that is not listed here is never offered
// (fail closed), and panel-settings-schema-test fails on a field that uses one.
enum class EditorCapability
{
    ScreenPlacement,
    ContentType,
    Segments,
    ApplicationOverlays,
    LaunchFeedback,
    DropInput,
    FolderContent,
    EdgePlacement,
    Alignment,
    DynamicPlacement,
    LengthMutation,
    ThicknessMutation,
    ArbitraryXyPlacement,
    Visibility,
    VisibilityMode,
    PresentationMechanism,
    Layout,
    WholePanelRotation,
    Scene3DQuality,
    Scene3DShape,
    BakedTilt,
    ProceduralSurface,
    SurfaceOpacity,
    DynamicTint,
    DynamicGlow,
    ArtworkFit,
    IconStateStyling,
    TileShape,
    GlobalRenderer,
    Pedestals,
    // A halo round a panel, its icons or its tiles: offered where light round
    // the look makes sense (PanelWindowSettings.cpp).
    Glow,
    // How much of the storm shows behind a lightning look's bolts.
    Lightning,
    // What the panel is called: every panel has a name.
    Identity,
    // A picture the user imported as the panel's look: worn by a panel
    // drawn flat or in 3D (baked and skinned looks are artwork already).
    PanelPicture,
    // How deep the picture a 3D panel wears stands out of it.
    PictureRelief,
    // A panel decoration remaking a flat panel's outline, and its motion.
    Decoration,
    // The colours of the decoration a flat panel wears.
    DecorationColours,
    // Holographic icons: each icon drawn as light over a projector's
    // opening, on flat and 3D panels alike.
    Hologram,
    // Real 3D icons: each icon's own picture as a solid, on flat and 3D
    // panels alike, wherever Qt Quick 3D is installed.
    IconSolid,
    // What a bar's clock, tray and other widgets stand on and look like.
    BarWidgets,
    // How deep, tall and wide the decoration along a bar is.
    BarDepth,
    Count
};

[[nodiscard]] QString editorCapabilityName(EditorCapability capability);
[[nodiscard]] std::optional<EditorCapability> editorCapabilityFromName(const QString &name);

struct PanelSettingsEditorMetadata
{
    QString section;
    QString label;
    QString control;
    QStringList consumers;
    QString capability;
    QStringList layouts;
    QVariantMap properties;

    [[nodiscard]] bool isPresented() const;
};

struct PanelSettingsFieldDescriptor
{
    QString key;
    PanelSettingsFieldScope scope = PanelSettingsFieldScope::Panel;
    PanelSettingsFieldAccess access = PanelSettingsFieldAccess::Internal;
    PanelSettingsValueType valueType = PanelSettingsValueType::String;
    PanelSettingsNormalization normalization = PanelSettingsNormalization::None;
    QVariant defaultValue;
    QVariant minimumValue;
    QVariant maximumValue;
    QStringList choices;
    QString persistencePath;
    QStringList mutationInterfaces;
    bool optional = false;
    bool runtimeConsumer = false;
    PanelSettingsEditorMetadata editor;

    [[nodiscard]] QVariantMap toVariantMap() const;
};

class PanelSettingsSchema final
{
public:
    static constexpr int CurrentVersion = 1;

    [[nodiscard]] static const QVector<PanelSettingsFieldDescriptor> &fields();
    [[nodiscard]] static const PanelSettingsFieldDescriptor *descriptor(
        PanelSettingsFieldScope scope,
        const QString &key);
    [[nodiscard]] static const PanelSettingsFieldDescriptor *panelDescriptor(
        const QString &key);
    [[nodiscard]] static const PanelSettingsFieldDescriptor *globalDescriptor(
        const QString &key);

    [[nodiscard]] static QStringList keys(PanelSettingsFieldScope scope);
    [[nodiscard]] static QStringList editorKeys(PanelSettingsFieldScope scope);
    [[nodiscard]] static bool isKnownPanelField(const QString &key);
    [[nodiscard]] static bool isKnownGlobalField(const QString &key);
    [[nodiscard]] static bool isEditorField(PanelSettingsFieldScope scope,
                                            const QString &key);
    [[nodiscard]] static bool isTransactionPanelField(const QString &key);
    [[nodiscard]] static bool isTransactionGlobalField(const QString &key);
    // Whether the value is one every look can take, also where the field is
    // not offered: standing open, and not turned.
    [[nodiscard]] static bool standsPlain(const QString &key, const QVariant &value);
    // How a panel on this edge closes under a look that lacks its own way of
    // closing, as values of its record, the best first: along its length, or
    // else not at all.
    [[nodiscard]] static QList<QVariantMap> otherWaysToClose(const QString &edge);
    [[nodiscard]] static bool supportsMutationInterface(
        PanelSettingsFieldScope scope,
        const QString &key,
        const QString &interfaceName);

    [[nodiscard]] static QVariant normalizePanelValue(const QString &key,
                                                      const QVariant &value);
    [[nodiscard]] static bool normalizeGlobalValues(
        const QVariantMap &currentValues,
        const QVariantMap &submittedValues,
        int maximumScreenIndex,
        QVariantMap *candidate,
        QString *errorMessage = nullptr);

    [[nodiscard]] static QVariantMap editorValues(
        PanelSettingsFieldScope scope,
        const QVariantMap &record);
    [[nodiscard]] static QVariantMap runtimeValues(
        PanelSettingsFieldScope scope,
        const QVariantMap &record);
    // The editor-owned surface, layout and icon appearance a platform keeps. This is
    // projection data, including values whose controls are currently hidden.
    [[nodiscard]] static QVariantMap flatLookValues(const QVariantMap &record);
    [[nodiscard]] static QVariantList editorDescriptors(
        PanelSettingsFieldScope scope,
        const QString &consumer);
};

}
