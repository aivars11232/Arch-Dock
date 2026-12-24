#include "model/PanelCapabilityResolver.h"
#include "RendererBuildConfig.h"

#include <QJsonDocument>
#include <QtTest>

#include <algorithm>

using namespace ArchDock;

namespace
{

PanelDefinition panelFor(PanelHostKind kind,
                         const QString &layout = QStringLiteral("adaptive"))
{
    PanelDefinition definition = PanelDefinition::defaults(
        QStringLiteral("capability-panel"),
        QStringLiteral("Capability Panel"),
        kind == PanelHostKind::FreeDesktop
            ? QStringLiteral("free")
            : QStringLiteral("bottom"),
        false);
    definition.layout.pathType = layout;
    definition.surface.rendererTier.clear();
    return definition;
}

ThemeCapabilityProfile themeFor(
    const QString &id,
    const QVector<PanelHostKind> &hosts,
    const QVector<PanelLayoutKind> &layouts,
    const QVector<RendererTier> &tiers,
    RendererTier preferred)
{
    ThemeCapabilityProfile theme;
    theme.id = id;
    theme.hostKinds = hosts;
    theme.capabilities = {
        PanelCapability::DynamicTint,
        PanelCapability::IconStateStyling,
    };
    theme.layouts = layouts;
    theme.rendererTiers = tiers;
    theme.preferredRendererTier = preferred;
    return theme;
}

RendererAvailability *rendererByTier(QVector<RendererAvailability> *renderers,
                                     RendererTier tier)
{
    const auto found = std::find_if(
        renderers->begin(),
        renderers->end(),
        [tier](const RendererAvailability &renderer)
        {
            return renderer.tier == tier;
        });
    return found == renderers->end() ? nullptr : &*found;
}

QVector<RendererAvailability> withoutThreeD()
{
    auto renderers = PanelCapabilityResolver::productionRenderers();
    rendererByTier(&renderers, RendererTier::True3D)->installed = false;
    return renderers;
}

const CapabilityDecision *decisionById(const QVector<CapabilityDecision> &decisions,
                                       const QString &id)
{
    const auto found = std::find_if(
        decisions.cbegin(),
        decisions.cend(),
        [&id](const CapabilityDecision &decision)
        {
            return decision.id == id;
        });
    return found == decisions.cend() ? nullptr : &*found;
}

const RendererCandidateDecision *rendererChoiceByTier(
    const QVector<RendererCandidateDecision> &choices,
    RendererTier tier)
{
    const auto found = std::find_if(
        choices.cbegin(),
        choices.cend(),
        [tier](const RendererCandidateDecision &decision)
        {
            return decision.tier == tier;
        });
    return found == choices.cend() ? nullptr : &*found;
}

QByteArray canonicalBytes(const CapabilityResolution &resolution)
{
    return QJsonDocument::fromVariant(resolution.toVariantMap()).toJson(
        QJsonDocument::Compact);
}

QVariantMap themeMap(bool reversed)
{
    QVariantMap capabilities;
    if (reversed)
    {
        capabilities.insert(
            QStringLiteral("rotation"),
            QVariantMap{{QStringLiteral("maximumDegrees"), 90.0},
                        {QStringLiteral("minimumDegrees"), -90.0},
                        {QStringLiteral("mode"), QStringLiteral("bounded")}});
        capabilities.insert(
            QStringLiteral("rendererTiers"),
            QVariantList{QStringLiteral("procedural2d")});
        capabilities.insert(
            QStringLiteral("presentationMechanisms"), QVariantList{});
        capabilities.insert(
            QStringLiteral("layouts"),
            QVariantList{QStringLiteral("adaptive"), QStringLiteral("ring")});
        capabilities.insert(
            QStringLiteral("hosts"),
            QVariantList{QStringLiteral("native-edge"), QStringLiteral("free-desktop")});
        capabilities.insert(
            QStringLiteral("features"),
            QVariantList{QStringLiteral("icon-state-styling"),
                         QStringLiteral("dynamic-tint")});
        capabilities.insert(
            QStringLiteral("fallbackRendererTiers"), QVariantList{});
        capabilities.insert(
            QStringLiteral("preferredRendererTier"),
            QStringLiteral("procedural2d"));
    }
    else
    {
        capabilities.insert(
            QStringLiteral("preferredRendererTier"),
            QStringLiteral("procedural2d"));
        capabilities.insert(
            QStringLiteral("fallbackRendererTiers"), QVariantList{});
        capabilities.insert(
            QStringLiteral("features"),
            QVariantList{QStringLiteral("dynamic-tint"),
                         QStringLiteral("icon-state-styling")});
        capabilities.insert(
            QStringLiteral("hosts"),
            QVariantList{QStringLiteral("free-desktop"), QStringLiteral("native-edge")});
        capabilities.insert(
            QStringLiteral("layouts"),
            QVariantList{QStringLiteral("ring"), QStringLiteral("adaptive")});
        capabilities.insert(
            QStringLiteral("presentationMechanisms"), QVariantList{});
        capabilities.insert(
            QStringLiteral("rendererTiers"),
            QVariantList{QStringLiteral("procedural2d")});
        capabilities.insert(
            QStringLiteral("rotation"),
            QVariantMap{{QStringLiteral("mode"), QStringLiteral("bounded")},
                        {QStringLiteral("minimumDegrees"), -90.0},
                        {QStringLiteral("maximumDegrees"), 90.0}});
    }

    QVariantMap theme;
    if (reversed)
    {
        theme.insert(QStringLiteral("capabilities"), capabilities);
        theme.insert(QStringLiteral("name"), QStringLiteral("Deterministic"));
        theme.insert(QStringLiteral("id"), QStringLiteral("deterministic"));
    }
    else
    {
        theme.insert(QStringLiteral("id"), QStringLiteral("deterministic"));
        theme.insert(QStringLiteral("name"), QStringLiteral("Deterministic"));
        theme.insert(QStringLiteral("capabilities"), capabilities);
    }
    return theme;
}

}

class PanelCapabilityResolverTest final : public QObject
{
    Q_OBJECT

private slots:
    void statusSegmentsRequireProviderAndExistingSurfaceCapability()
    {
        auto panel = panelFor(PanelHostKind::FreeDesktop, "horizontal");
        CapabilityResolution resolution;
        resolution.available = true;
        resolution.renderer.effectiveTier = RendererTier::Procedural2D;
        QVERIFY(!PanelCapabilityResolver::segmentCapabilities(panel, resolution)
                     .value("sources").toStringList().contains("status"));
        QVERIFY(PanelCapabilityResolver::segmentCapabilities(panel, resolution, true)
                    .value("sources").toStringList().contains("status"));
        panel.layout.pathType = "ring";
        QVERIFY(PanelCapabilityResolver::segmentCapabilities(panel, resolution, true)
                    .value("sources").toStringList().isEmpty());
    }
    void layoutVocabularyRoundTrips();
    void nativeEdgeUsesOnlyLinearProceduralCapabilities();
    void nativeEdgeRejectsRingTheme();
    void edgePanelThemesAreJudgedByTheDrawnLayout();
    void freeDesktopAcceptsRingTheme();
    void hostsDeclareTheMechanismsTheySurfaceCanActuallyRun();
    void aMechanismNeedsBothHostAndThemeDeclaration();
    void radialIsOfferedByNoHost();
    void openIsNotADeclarableMechanism();
    void freeDesktopResolvesBoundedRotation();
    void productionNativeRotationIsUnavailable();
    void syntheticNativeRotationCanBeBounded();
    void freeRotationVocabularyMapsToArbitrary();
    void productionSkinnedTwoDIsAvailableOnSupportedHosts();
    void dynamicGlowRequiresHostAndThemeDeclaration();
    void bakedTwoPointFiveDIsAvailableOnTheFreeHostOnly();
    void trueThreeDIsAvailableOnEdgePanels();
    void trueThreeDReportsNotInstalled();
    void productionBuildFactsAreNotSettings();
    void trueThreeDReportsDisabledSeparately();
    void meshPartsRequireDeclaredPartsAndAnActiveMeshRenderer();
    void selectsFirstSafeFallback();
    void noFallbackReturnsDeterministicUnavailableResult();
    void equivalentSourceMapsSerializeIdentically();
    void resolvingHasNoInputSideEffects();
};

void PanelCapabilityResolverTest::layoutVocabularyRoundTrips()
{
    for (int value = 0; value < static_cast<int>(PanelLayoutKind::Count); ++value)
    {
        const auto kind = static_cast<PanelLayoutKind>(value);
        const QString name = panelLayoutKindName(kind);
        QVERIFY(!name.isEmpty());
        QCOMPARE(panelLayoutKindFromName(name), std::optional<PanelLayoutKind>(kind));
        QCOMPARE(PanelDefinition::normalizeLegacyValue(
                     QStringLiteral("layout"), name.toUpper()).toString(),
                 name);
    }
}

void PanelCapabilityResolverTest::nativeEdgeUsesOnlyLinearProceduralCapabilities()
{
    const CapabilityResolution result = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::NativeEdge),
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::NativeEdge),
        PanelCapabilityResolver::proceduralThemeProfile(),
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(result.available);
    QCOMPARE(result.renderer.effectiveTier,
             std::optional<RendererTier>(RendererTier::Procedural2D));
    QVERIFY(decisionById(result.layouts, QStringLiteral("adaptive"))->available);
    QVERIFY(decisionById(result.layouts, QStringLiteral("horizontal"))->available);
    QVERIFY(decisionById(result.layouts, QStringLiteral("vertical"))->available);
    QVERIFY(!decisionById(result.layouts, QStringLiteral("ring"))->available);
    QVERIFY(decisionById(result.controls,
                         QStringLiteral("native-edge-placement"))->available);
    QVERIFY(!decisionById(result.controls,
                          QStringLiteral("arbitrary-xy-placement"))->available);
}

void PanelCapabilityResolverTest::nativeEdgeRejectsRingTheme()
{
    const ThemeCapabilityProfile theme = themeFor(
        QStringLiteral("ring-only"),
        {PanelHostKind::FreeDesktop},
        {PanelLayoutKind::Ring},
        {RendererTier::Procedural2D},
        RendererTier::Procedural2D);
    const CapabilityResolution result = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::NativeEdge, QStringLiteral("ring")),
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::NativeEdge),
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(!result.available);
    QCOMPARE(result.reason, CapabilityReasonCode::HostLayoutUnsupported);
    const CapabilityDecision *ring = decisionById(
        result.layouts, QStringLiteral("ring"));
    QVERIFY(ring);
    QVERIFY(!ring->available);
    QCOMPARE(ring->reason, CapabilityReasonCode::HostLayoutUnsupported);
}

void PanelCapabilityResolverTest::edgePanelThemesAreJudgedByTheDrawnLayout()
{
    // An edge panel's applet lays its row out along its edge
    // whatever Dock layout its record holds, and that field is not offered
    // there. A theme made for horizontal panels fits a bottom or top panel
    // whatever its record says, and never a left or right one.
    const ThemeCapabilityProfile horizontalOnly = themeFor(
        QStringLiteral("horizontal-only"),
        {PanelHostKind::NativeEdge, PanelHostKind::FreeDesktop},
        {PanelLayoutKind::Horizontal},
        {RendererTier::Procedural2D},
        RendererTier::Procedural2D);
    const auto resolveAt = [](const QString &edge, const QString &layout,
                              const ThemeCapabilityProfile &theme)
    {
        PanelDefinition panel = panelFor(PanelHostKind::NativeEdge, layout);
        panel.placement.edge = edge;
        return PanelCapabilityResolver::resolve(
            panel,
            PanelCapabilityResolver::productionHostProfile(PanelHostKind::NativeEdge),
            theme,
            PanelCapabilityResolver::productionRenderers(),
            PanelCapabilityResolver::productionPlatform());
    };
    for (const QString &stored : {QStringLiteral("adaptive"), QStringLiteral("horizontal"),
                                  QStringLiteral("vertical")})
    {
        QVERIFY2(resolveAt(QStringLiteral("bottom"), stored, horizontalOnly).available,
                 qPrintable(stored));
        QVERIFY2(resolveAt(QStringLiteral("top"), stored, horizontalOnly).available,
                 qPrintable(stored));
        const CapabilityResolution left = resolveAt(QStringLiteral("left"), stored, horizontalOnly);
        QVERIFY2(!left.available, qPrintable(stored));
        QCOMPARE(left.reason, CapabilityReasonCode::ThemeLayoutUnsupported);
    }
    // A theme that adapts to its edge fits either orientation.
    ThemeCapabilityProfile adaptiveOnly = horizontalOnly;
    adaptiveOnly.id = QStringLiteral("adaptive-only");
    adaptiveOnly.layouts = {PanelLayoutKind::Adaptive};
    QVERIFY(resolveAt(QStringLiteral("bottom"), QStringLiteral("vertical"), adaptiveOnly).available);
    QVERIFY(resolveAt(QStringLiteral("right"), QStringLiteral("horizontal"), adaptiveOnly).available);
}

void PanelCapabilityResolverTest::freeDesktopAcceptsRingTheme()
{
    ThemeCapabilityProfile theme = themeFor(
        QStringLiteral("ring"),
        {PanelHostKind::FreeDesktop},
        {PanelLayoutKind::Ring},
        {RendererTier::Procedural2D},
        RendererTier::Procedural2D);
    theme.rotation = {RotationSupport::Bounded, -90.0, 90.0};
    const CapabilityResolution result = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::FreeDesktop, QStringLiteral("ring")),
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::FreeDesktop),
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(result.available);
    QVERIFY(decisionById(result.layouts, QStringLiteral("ring"))->available);
}

// A mechanism the host cannot run is not a mechanism.
//
// Before this, neither production host declared any presentation mechanism at
// all, so every mechanism resolved unavailable and the editor could never offer
// one. These three tests pin the two halves of the intersection separately so a
// future profile edit cannot quietly re-open or close the whole set.
void PanelCapabilityResolverTest::hostsDeclareTheMechanismsTheySurfaceCanActuallyRun()
{
    ThemeCapabilityProfile theme = PanelCapabilityResolver::proceduralThemeProfile();
    theme.presentationMechanisms = {
        PanelPresentationMechanism::Open,
        PanelPresentationMechanism::CollapseHorizontal,
        PanelPresentationMechanism::CollapseVertical,
        PanelPresentationMechanism::CollapseRadial,
        PanelPresentationMechanism::Split,
        PanelPresentationMechanism::Shutter,
    };

    const CapabilityResolution nativeResult = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::NativeEdge),
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::NativeEdge),
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    for (const QString &mechanism : {QStringLiteral("open"),
                                     QStringLiteral("collapse-horizontal"),
                                     QStringLiteral("collapse-vertical"),
                                     QStringLiteral("split"),
                                     QStringLiteral("shutter")})
    {
        const CapabilityDecision *decision = decisionById(
            nativeResult.presentationMechanisms, mechanism);
        QVERIFY2(decision, qPrintable(mechanism));
        QVERIFY2(decision->available, qPrintable(mechanism));
    }

    // A free panel
    // offers no opening or closing mechanism. It is always open, whatever its
    // theme declares.
    const auto freeHost = PanelCapabilityResolver::productionHostProfile(PanelHostKind::FreeDesktop);
    const CapabilityResolution freeResult = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::FreeDesktop),
        freeHost,
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    for (int value = 0;
         value < static_cast<int>(PanelPresentationMechanism::Count);
         ++value)
    {
        const auto kind = static_cast<PanelPresentationMechanism>(value);
        const QString mechanism = panelPresentationMechanismName(kind);
        const CapabilityDecision *decision = decisionById(
            freeResult.presentationMechanisms, mechanism);
        QVERIFY2(decision, qPrintable(mechanism));
        QCOMPARE(decision->available, kind == PanelPresentationMechanism::Open);
        if (kind != PanelPresentationMechanism::Open)
        {
            QCOMPARE(decision->reason, CapabilityReasonCode::PresentationMechanismUnavailable);
            QCOMPARE(decision->blockedBy, freeHost.id);
        }
    }
    QVERIFY(freeResult.available);
}

void PanelCapabilityResolverTest::aMechanismNeedsBothHostAndThemeDeclaration()
{
    // The procedural surface can reveal along either axis, but it declares
    // no mechanical split. Host support alone cannot invent theme parts. The
    // edge host declares split; free panels declare no mechanism.
    const CapabilityResolution undeclared = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::NativeEdge),
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::NativeEdge),
        PanelCapabilityResolver::proceduralThemeProfile(),
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    const CapabilityDecision *blocked = decisionById(
        undeclared.presentationMechanisms, QStringLiteral("split"));
    QVERIFY(blocked);
    QVERIFY(!blocked->available);
    QCOMPARE(blocked->reason,
             CapabilityReasonCode::PresentationMechanismUnavailable);
    QCOMPARE(blocked->blockedBy,
             PanelCapabilityResolver::proceduralThemeProfile().id);
    QVERIFY(decisionById(undeclared.presentationMechanisms, QStringLiteral("collapse-horizontal"))->available);
    QVERIFY(decisionById(undeclared.presentationMechanisms, QStringLiteral("collapse-vertical"))->available);
}

void PanelCapabilityResolverTest::radialIsOfferedByNoHost()
{
    ThemeCapabilityProfile theme = PanelCapabilityResolver::proceduralThemeProfile();
    theme.presentationMechanisms = {PanelPresentationMechanism::CollapseRadial};

    const CapabilityResolution nativeResult = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::NativeEdge),
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::NativeEdge),
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());
    const CapabilityDecision *nativeRadial = decisionById(
        nativeResult.presentationMechanisms,
        QStringLiteral("collapse-radial"));
    QVERIFY(nativeRadial);
    QVERIFY(!nativeRadial->available);
    QCOMPARE(nativeRadial->blockedBy,
             PanelCapabilityResolver::productionHostProfile(
                 PanelHostKind::NativeEdge).id);

    // Free panels, the only host
    // that could close like an iris, offer no mechanism any more, so no host
    // offers radial.
    const auto freeHost = PanelCapabilityResolver::productionHostProfile(PanelHostKind::FreeDesktop);
    const CapabilityResolution freeResult = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::FreeDesktop),
        freeHost,
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());
    const CapabilityDecision *freeRadial = decisionById(
        freeResult.presentationMechanisms, QStringLiteral("collapse-radial"));
    QVERIFY(freeRadial);
    QVERIFY(!freeRadial->available);
    QCOMPARE(freeRadial->blockedBy, freeHost.id);
}

// Being open is what a panel does when it is not collapsed.
//
// Treating it as a declarable capability made every panel with a procedural
// theme resolve unavailable, because no theme profile declares "open" - and an
// unavailable resolution refuses every settings transaction on that panel. The
// rule is pinned here in both directions: open survives an empty declaration on
// either side, and a real mechanism still does not.
void PanelCapabilityResolverTest::openIsNotADeclarableMechanism()
{
    HostCapabilityProfile host = PanelCapabilityResolver::productionHostProfile(
        PanelHostKind::NativeEdge);
    host.presentationMechanisms.clear();
    ThemeCapabilityProfile theme = PanelCapabilityResolver::proceduralThemeProfile();
    theme.presentationMechanisms.clear();
    QVERIFY(theme.presentationMechanisms.isEmpty());

    const CapabilityResolution result = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::NativeEdge),
        host,
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(decisionById(result.presentationMechanisms,
                         QStringLiteral("open"))->available);
    QVERIFY(!decisionById(result.presentationMechanisms,
                          QStringLiteral("split"))->available);

    // The panel as a whole stays usable: a default definition asks for the
    // "open" mechanism, and that must never make the panel unresolvable.
    PanelDefinition definition = panelFor(PanelHostKind::NativeEdge);
    QCOMPARE(definition.presentation.collapseMechanism, QStringLiteral("open"));
    QVERIFY(result.available);
    QCOMPARE(result.reason, CapabilityReasonCode::None);
}

void PanelCapabilityResolverTest::freeDesktopResolvesBoundedRotation()
{
    PanelDefinition definition = panelFor(
        PanelHostKind::FreeDesktop, QStringLiteral("ring"));
    definition.layout.angle = 45.0;
    ThemeCapabilityProfile theme = themeFor(
        QStringLiteral("bounded-ring"),
        {PanelHostKind::FreeDesktop},
        {PanelLayoutKind::Ring},
        {RendererTier::Procedural2D},
        RendererTier::Procedural2D);
    theme.rotation = {RotationSupport::Bounded, -60.0, 75.0};

    const CapabilityResolution result = PanelCapabilityResolver::resolve(
        definition,
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::FreeDesktop),
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(result.available);
    QVERIFY(result.rotation.available);
    QCOMPARE(result.rotation.support, RotationSupport::Bounded);
    QCOMPARE(result.rotation.minimumDegrees, -60.0);
    QCOMPARE(result.rotation.maximumDegrees, 75.0);
}

void PanelCapabilityResolverTest::productionNativeRotationIsUnavailable()
{
    PanelDefinition definition = panelFor(PanelHostKind::NativeEdge);
    definition.layout.angle = 10.0;
    const CapabilityResolution result = PanelCapabilityResolver::resolve(
        definition,
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::NativeEdge),
        PanelCapabilityResolver::proceduralThemeProfile(),
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(!result.available);
    QVERIFY(!result.rotation.available);
    QCOMPARE(result.rotation.reason,
             CapabilityReasonCode::HostCapabilityUnavailable);
}

void PanelCapabilityResolverTest::syntheticNativeRotationCanBeBounded()
{
    PanelDefinition definition = panelFor(PanelHostKind::NativeEdge);
    definition.layout.angle = 12.0;
    HostCapabilityProfile host =
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::NativeEdge);
    host.id = QStringLiteral("synthetic-native-bounded");
    host.capabilities.append(PanelCapability::WholePanelRotation);
    host.rotation = {RotationSupport::Bounded, -30.0, 30.0};
    ThemeCapabilityProfile theme = PanelCapabilityResolver::proceduralThemeProfile(
        QStringLiteral("synthetic-bounded-theme"));
    theme.rotation = {RotationSupport::Bounded, -15.0, 20.0};

    const CapabilityResolution result = PanelCapabilityResolver::resolve(
        definition,
        host,
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(result.available);
    QVERIFY(result.rotation.available);
    QCOMPARE(result.rotation.support, RotationSupport::Bounded);
    QCOMPARE(result.rotation.minimumDegrees, -15.0);
    QCOMPARE(result.rotation.maximumDegrees, 20.0);
}

void PanelCapabilityResolverTest::freeRotationVocabularyMapsToArbitrary()
{
    QVariantMap theme = themeMap(false);
    QVariantMap capabilities = theme.value(
        QStringLiteral("capabilities")).toMap();
    capabilities.insert(
        QStringLiteral("rotation"),
        QVariantMap{{QStringLiteral("mode"), QStringLiteral("free")}});
    theme.insert(QStringLiteral("capabilities"), capabilities);

    QString errorCode;
    const auto profile = PanelCapabilityResolver::themeProfileFromVariantMap(
        theme, &errorCode);
    QVERIFY2(profile.has_value(), qPrintable(errorCode));
    QCOMPARE(profile->rotation.support, RotationSupport::Arbitrary);
    QCOMPARE(profile->rotation.minimumDegrees, -180.0);
    QCOMPARE(profile->rotation.maximumDegrees, 180.0);
}

void PanelCapabilityResolverTest::productionSkinnedTwoDIsAvailableOnSupportedHosts()
{
    ThemeCapabilityProfile theme = themeFor(
        QStringLiteral("skinned-with-safe-fallback"),
        {PanelHostKind::NativeEdge, PanelHostKind::FreeDesktop},
        {PanelLayoutKind::Adaptive},
        {RendererTier::Skinned2D, RendererTier::Procedural2D},
        RendererTier::Skinned2D);
    theme.fallbackRendererTiers = {RendererTier::Procedural2D};
    const CapabilityResolution freeResult = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::FreeDesktop),
        PanelCapabilityResolver::productionHostProfile(
            PanelHostKind::FreeDesktop),
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(freeResult.available);
    QVERIFY(!freeResult.renderer.fallbackApplied);
    QCOMPARE(freeResult.renderer.effectiveTier,
             std::optional<RendererTier>(RendererTier::Skinned2D));
    QCOMPARE(freeResult.renderer.reason, CapabilityReasonCode::None);
    QCOMPARE(freeResult.renderer.evaluatedTiers.constFirst().tier,
             RendererTier::Skinned2D);
    QCOMPARE(freeResult.renderer.evaluatedTiers.constFirst().reason,
             CapabilityReasonCode::None);
    const RendererCandidateDecision *freeChoice = rendererChoiceByTier(
        freeResult.rendererChoices, RendererTier::Skinned2D);
    QVERIFY(freeChoice);
    QVERIFY(freeChoice->available);
    QCOMPARE(freeChoice->reason, CapabilityReasonCode::None);

    const CapabilityResolution nativeResult = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::NativeEdge),
        PanelCapabilityResolver::productionHostProfile(
            PanelHostKind::NativeEdge),
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());
    QVERIFY(nativeResult.available);
    QVERIFY(!nativeResult.renderer.fallbackApplied);
    QCOMPARE(nativeResult.renderer.effectiveTier,
             std::optional<RendererTier>(RendererTier::Skinned2D));
    const RendererCandidateDecision *nativeChoice = rendererChoiceByTier(
        nativeResult.rendererChoices, RendererTier::Skinned2D);
    QVERIFY(nativeChoice);
    QVERIFY(nativeChoice->available);
    QCOMPARE(nativeChoice->reason, CapabilityReasonCode::None);
}

void PanelCapabilityResolverTest::dynamicGlowRequiresHostAndThemeDeclaration()
{
    const HostCapabilityProfile host =
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::FreeDesktop);
    QVERIFY(host.capabilities.contains(PanelCapability::DynamicGlow));

    ThemeCapabilityProfile theme = themeFor(
        QStringLiteral("energy-with-optional-glow"),
        {PanelHostKind::FreeDesktop},
        {PanelLayoutKind::Adaptive},
        {RendererTier::Skinned2D, RendererTier::Procedural2D},
        RendererTier::Skinned2D);
    theme.fallbackRendererTiers = {RendererTier::Procedural2D};

    const CapabilityResolution undeclared = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::FreeDesktop), host, theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());
    const CapabilityDecision *blocked = decisionById(
        undeclared.controls, QStringLiteral("dynamic-glow"));
    QVERIFY(blocked);
    QVERIFY(!blocked->available);
    QCOMPARE(blocked->reason, CapabilityReasonCode::ThemeCapabilityUndeclared);

    theme.capabilities.append(PanelCapability::DynamicGlow);
    const CapabilityResolution declared = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::FreeDesktop), host, theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());
    const CapabilityDecision *available = decisionById(
        declared.controls, QStringLiteral("dynamic-glow"));
    QVERIFY(available);
    QVERIFY(available->available);
    QCOMPARE(panelCapabilityFromName(QStringLiteral("DYNAMIC-GLOW")),
             std::optional<PanelCapability>(PanelCapability::DynamicGlow));
}

// The baked 2.5D renderer is installed, but only the free desktop host
// can present it: a Plasma edge panel is a fixed rectangle and cannot host a
// perspective platform. A native panel therefore falls back rather than
// pretending the tier is unavailable everywhere.
void PanelCapabilityResolverTest::bakedTwoPointFiveDIsAvailableOnTheFreeHostOnly()
{
    ThemeCapabilityProfile theme = themeFor(
        QStringLiteral("baked"),
        {PanelHostKind::FreeDesktop, PanelHostKind::NativeEdge},
        {PanelLayoutKind::Adaptive},
        {RendererTier::Baked2_5D, RendererTier::Procedural2D},
        RendererTier::Baked2_5D);
    theme.fallbackRendererTiers = {RendererTier::Procedural2D};

    const CapabilityResolution freeResult = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::FreeDesktop),
        PanelCapabilityResolver::productionHostProfile(
            PanelHostKind::FreeDesktop),
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(freeResult.available);
    QVERIFY(!freeResult.renderer.fallbackApplied);
    QCOMPARE(freeResult.renderer.effectiveTier,
             std::optional<RendererTier>(RendererTier::Baked2_5D));
    const RendererCandidateDecision *freeChoice = rendererChoiceByTier(
        freeResult.rendererChoices, RendererTier::Baked2_5D);
    QVERIFY(freeChoice);
    QVERIFY(freeChoice->available);
    QCOMPARE(freeChoice->reason, CapabilityReasonCode::None);

    const CapabilityResolution nativeResult = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::NativeEdge),
        PanelCapabilityResolver::productionHostProfile(
            PanelHostKind::NativeEdge),
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(nativeResult.available);
    QVERIFY(nativeResult.renderer.fallbackApplied);
    QCOMPARE(nativeResult.renderer.effectiveTier,
             std::optional<RendererTier>(RendererTier::Procedural2D));
    QCOMPARE(nativeResult.renderer.reason,
             CapabilityReasonCode::RendererHostUnsupported);
    const RendererCandidateDecision *nativeChoice = rendererChoiceByTier(
        nativeResult.rendererChoices, RendererTier::Baked2_5D);
    QVERIFY(nativeChoice);
    QVERIFY(!nativeChoice->available);
    QCOMPARE(nativeChoice->reason,
             CapabilityReasonCode::RendererHostUnsupported);
}

// An edge panel can be drawn in 3D, on a straight platform along its edge;
// baked 2.5D stays the free host's.
void PanelCapabilityResolverTest::trueThreeDIsAvailableOnEdgePanels()
{
    ThemeCapabilityProfile theme = themeFor(
        QStringLiteral("generated-platform"),
        {PanelHostKind::FreeDesktop, PanelHostKind::NativeEdge},
        {PanelLayoutKind::Adaptive},
        {RendererTier::Procedural2D, RendererTier::True3D},
        RendererTier::Procedural2D);
    theme.fallbackRendererTiers = {RendererTier::Procedural2D};
    PanelDefinition panel = panelFor(PanelHostKind::NativeEdge);
    panel.surface.rendererTier = QStringLiteral("true3d");

    const CapabilityResolution result = PanelCapabilityResolver::resolve(
        panel,
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::NativeEdge),
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(result.available);
    const RendererCandidateDecision *choice = rendererChoiceByTier(
        result.rendererChoices, RendererTier::True3D);
    QVERIFY(choice);
    const bool built = ARCHDOCK_QUICK3D_BUILT != 0 && ARCHDOCK_SCENE3D_BUILT != 0;
    QCOMPARE(choice->available, built);
    if (built)
    {
        QCOMPARE(result.renderer.effectiveTier,
                 std::optional<RendererTier>(RendererTier::True3D));
    }
    const RendererCandidateDecision *baked = rendererChoiceByTier(
        result.rendererChoices, RendererTier::Baked2_5D);
    QVERIFY(baked);
    QVERIFY(!baked->available);

    // One that opens and closes by a mechanism a generated platform cannot
    // draw is not offered 3D.
    PanelDefinition closing = panelFor(PanelHostKind::NativeEdge);
    closing.presentation.collapseMechanism = QStringLiteral("collapse-horizontal");
    const CapabilityResolution closingResult = PanelCapabilityResolver::resolve(
        closing,
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::NativeEdge),
        theme,
        PanelCapabilityResolver::productionRenderers(),
        PanelCapabilityResolver::productionPlatform());
    const RendererCandidateDecision *closingChoice = rendererChoiceByTier(
        closingResult.rendererChoices, RendererTier::True3D);
    QVERIFY(closingChoice);
    QVERIFY(!closingChoice->available);
    if (built)
        QCOMPARE(closingChoice->reason, CapabilityReasonCode::PresentationMechanismUnavailable);

    // A blade of light on it closes into its own hilt, flat and in 3D alike;
    // nothing else on the platform closes.
    theme.decorationMechanisms = {PanelPresentationMechanism::CollapseHorizontal,
                                  PanelPresentationMechanism::CollapseVertical};
    for (const char *tier : {"procedural2d", "true3d"})
    {
        closing.surface.rendererTier = QString::fromLatin1(tier);
        const CapabilityResolution blade = PanelCapabilityResolver::resolve(
            closing,
            PanelCapabilityResolver::productionHostProfile(PanelHostKind::NativeEdge),
            theme,
            PanelCapabilityResolver::productionRenderers(),
            PanelCapabilityResolver::productionPlatform());
        QVERIFY2(blade.available, tier);
        QCOMPARE(rendererChoiceByTier(blade.rendererChoices, RendererTier::True3D)->available, built);
        for (const char *way : {"collapse-horizontal", "collapse-vertical"})
            QVERIFY2(decisionById(blade.presentationMechanisms, QString::fromLatin1(way))->available, way);
        QVERIFY2(!decisionById(blade.presentationMechanisms, QStringLiteral("collapse-radial"))->available, tier);
    }
}

void PanelCapabilityResolverTest::trueThreeDReportsNotInstalled()
{
    HostCapabilityProfile host =
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::FreeDesktop);
    host.rendererTiers.append(RendererTier::True3D);
    const ThemeCapabilityProfile theme = themeFor(
        QStringLiteral("true3d"),
        {PanelHostKind::FreeDesktop},
        {PanelLayoutKind::Adaptive},
        {RendererTier::True3D},
        RendererTier::True3D);

    const CapabilityResolution result = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::FreeDesktop),
        host,
        theme,
        withoutThreeD(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(!result.available);
    QCOMPARE(result.renderer.reason,
             CapabilityReasonCode::NoSafeRendererFallback);
    QCOMPARE(result.renderer.evaluatedTiers.constFirst().reason,
             CapabilityReasonCode::RendererNotInstalled);
    const RendererCandidateDecision *choice = rendererChoiceByTier(
        result.rendererChoices, RendererTier::True3D);
    QVERIFY(choice);
    QVERIFY(!choice->available);
    QCOMPARE(choice->reason, CapabilityReasonCode::RendererNotInstalled);
}

void PanelCapabilityResolverTest::productionBuildFactsAreNotSettings()
{
    auto renderers = PanelCapabilityResolver::productionRenderers();
    const auto *renderer = rendererByTier(&renderers, RendererTier::True3D);
    QVERIFY(renderer);
    QCOMPARE(renderer->installed, ARCHDOCK_QUICK3D_BUILT != 0);
    QCOMPARE(renderer->sceneImplemented, ARCHDOCK_SCENE3D_BUILT != 0);
    auto definition = panelFor(PanelHostKind::FreeDesktop);
    const auto host = PanelCapabilityResolver::productionHostProfile(
        PanelHostKind::FreeDesktop);
    const auto theme = PanelCapabilityResolver::proceduralThemeProfile();
    const auto platform = PanelCapabilityResolver::productionPlatform();
    const auto before = PanelCapabilityResolver::resolve(
        definition, host, theme, renderers, platform);
    definition.surface.rendererTier = QStringLiteral("true3d");
    const auto after = PanelCapabilityResolver::resolve(
        definition, host, theme, renderers, platform);
    QCOMPARE(before.rendererChoices, after.rendererChoices);
    const auto *choice = rendererChoiceByTier(after.rendererChoices, RendererTier::True3D);
    QVERIFY(choice);
    if (!ARCHDOCK_QUICK3D_BUILT)
        QCOMPARE(choice->reason, CapabilityReasonCode::RendererNotInstalled);
    else if (!ARCHDOCK_SCENE3D_BUILT)
        QCOMPARE(choice->reason, CapabilityReasonCode::RendererSceneUnavailable);
    // A request cannot add true3d support to a procedural-only theme.
    QCOMPARE(after.renderer.evaluatedTiers.first().reason,
             CapabilityReasonCode::ThemeCapabilityUndeclared);
}

void PanelCapabilityResolverTest::trueThreeDReportsDisabledSeparately()
{
    HostCapabilityProfile host =
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::FreeDesktop);
    host.rendererTiers.append(RendererTier::True3D);
    const ThemeCapabilityProfile theme = themeFor(
        QStringLiteral("true3d-disabled"),
        {PanelHostKind::FreeDesktop},
        {PanelLayoutKind::Adaptive},
        {RendererTier::True3D},
        RendererTier::True3D);
    QVector<RendererAvailability> renderers =
        PanelCapabilityResolver::productionRenderers();
    RendererAvailability *renderer = rendererByTier(
        &renderers, RendererTier::True3D);
    QVERIFY(renderer);
    renderer->installed = true;
    renderer->enabled = false;

    const CapabilityResolution result = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::FreeDesktop),
        host,
        theme,
        renderers,
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(!result.available);
    QCOMPARE(result.renderer.evaluatedTiers.constFirst().reason,
             CapabilityReasonCode::RendererDisabled);
    const RendererCandidateDecision *choice = rendererChoiceByTier(
        result.rendererChoices, RendererTier::True3D);
    QVERIFY(choice);
    QVERIFY(!choice->available);
    QCOMPARE(choice->reason, CapabilityReasonCode::RendererDisabled);
}

void PanelCapabilityResolverTest::meshPartsRequireDeclaredPartsAndAnActiveMeshRenderer()
{
    auto host = PanelCapabilityResolver::productionHostProfile(PanelHostKind::FreeDesktop);
    host.rendererTiers.append(RendererTier::True3D);
    // The production free host offers no mechanism; this host
    // declares one so that the mesh-part rule itself is what is tested.
    host.presentationMechanisms.append(PanelPresentationMechanism::CollapseRadial);
    auto theme = themeFor(QStringLiteral("parts"), {PanelHostKind::FreeDesktop},
        {PanelLayoutKind::Ring}, {RendererTier::True3D, RendererTier::Procedural2D}, RendererTier::True3D);
    theme.fallbackRendererTiers = {RendererTier::Procedural2D};
    theme.presentationMechanisms = {PanelPresentationMechanism::CollapseRadial};
    auto renderers = PanelCapabilityResolver::productionRenderers();
    auto *mesh = rendererByTier(&renderers, RendererTier::True3D);
    mesh->installed = true;
    mesh->enabled = true;
    mesh->sceneImplemented = true;
    const auto resolve = [&] {
        return PanelCapabilityResolver::resolve(panelFor(PanelHostKind::FreeDesktop, QStringLiteral("ring")),
            host, theme, renderers, PanelCapabilityResolver::productionPlatform());
    };
    auto result = resolve();
    QCOMPARE(result.renderer.effectiveTier, std::optional<RendererTier>(RendererTier::True3D));
    QVERIFY(!decisionById(result.presentationMechanisms, QStringLiteral("collapse-radial"))->available);
    theme.scene3DMechanisms = {PanelPresentationMechanism::CollapseRadial};
    result = resolve();
    QVERIFY(decisionById(result.presentationMechanisms, QStringLiteral("collapse-radial"))->available);
    mesh->installed = false;
    result = resolve();
    QCOMPARE(result.renderer.effectiveTier, std::optional<RendererTier>(RendererTier::Procedural2D));
    QVERIFY(!decisionById(result.presentationMechanisms, QStringLiteral("collapse-radial"))->available);
}

void PanelCapabilityResolverTest::selectsFirstSafeFallback()
{
    HostCapabilityProfile host =
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::FreeDesktop);
    host.rendererTiers.append(RendererTier::True3D);
    host.rendererTiers.append(RendererTier::Baked2_5D);
    ThemeCapabilityProfile theme = themeFor(
        QStringLiteral("fallback"),
        {PanelHostKind::FreeDesktop},
        {PanelLayoutKind::Adaptive},
        {RendererTier::True3D, RendererTier::Baked2_5D,
         RendererTier::Procedural2D},
        RendererTier::True3D);
    theme.fallbackRendererTiers = {
        RendererTier::Baked2_5D,
        RendererTier::Procedural2D,
    };
    QVector<RendererAvailability> renderers =
        withoutThreeD();
    RendererAvailability *baked = rendererByTier(
        &renderers, RendererTier::Baked2_5D);
    QVERIFY(baked);
    baked->installed = true;
    baked->enabled = true;

    const CapabilityResolution result = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::FreeDesktop),
        host,
        theme,
        renderers,
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(result.available);
    QVERIFY(result.renderer.fallbackApplied);
    QCOMPARE(result.renderer.effectiveTier,
             std::optional<RendererTier>(RendererTier::Baked2_5D));
    QCOMPARE(result.renderer.reason,
             CapabilityReasonCode::RendererNotInstalled);
}

void PanelCapabilityResolverTest::noFallbackReturnsDeterministicUnavailableResult()
{
    HostCapabilityProfile host =
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::FreeDesktop);
    host.rendererTiers.append(RendererTier::True3D);
    const ThemeCapabilityProfile theme = themeFor(
        QStringLiteral("no-fallback"),
        {PanelHostKind::FreeDesktop},
        {PanelLayoutKind::Adaptive},
        {RendererTier::True3D},
        RendererTier::True3D);

    const CapabilityResolution first = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::FreeDesktop),
        host,
        theme,
        withoutThreeD(),
        PanelCapabilityResolver::productionPlatform());
    const CapabilityResolution second = PanelCapabilityResolver::resolve(
        panelFor(PanelHostKind::FreeDesktop),
        host,
        theme,
        withoutThreeD(),
        PanelCapabilityResolver::productionPlatform());

    QVERIFY(!first.available);
    QCOMPARE(first.reason, CapabilityReasonCode::NoSafeRendererFallback);
    QVERIFY(!first.renderer.effectiveTier.has_value());
    QCOMPARE(first.toVariantMap(), second.toVariantMap());
    QCOMPARE(canonicalBytes(first), canonicalBytes(second));
}

void PanelCapabilityResolverTest::equivalentSourceMapsSerializeIdentically()
{
    QString firstError;
    QString secondError;
    const std::optional<ThemeCapabilityProfile> firstTheme =
        PanelCapabilityResolver::themeProfileFromVariantMap(
            themeMap(false), &firstError);
    const std::optional<ThemeCapabilityProfile> secondTheme =
        PanelCapabilityResolver::themeProfileFromVariantMap(
            themeMap(true), &secondError);
    QVERIFY2(firstTheme.has_value(), qPrintable(firstError));
    QVERIFY2(secondTheme.has_value(), qPrintable(secondError));

    const PanelDefinition definition = panelFor(
        PanelHostKind::FreeDesktop, QStringLiteral("ring"));
    const HostCapabilityProfile host =
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::FreeDesktop);
    const QVector<RendererAvailability> renderers =
        PanelCapabilityResolver::productionRenderers();
    const PlatformCapabilityProfile platform =
        PanelCapabilityResolver::productionPlatform();
    const CapabilityResolution first = PanelCapabilityResolver::resolve(
        definition, host, *firstTheme, renderers, platform);
    const CapabilityResolution second = PanelCapabilityResolver::resolve(
        definition, host, *secondTheme, renderers, platform);

    QCOMPARE(first.toVariantMap(), second.toVariantMap());
    QCOMPARE(canonicalBytes(first), canonicalBytes(second));
}

void PanelCapabilityResolverTest::resolvingHasNoInputSideEffects()
{
    PanelDefinition definition = panelFor(
        PanelHostKind::FreeDesktop, QStringLiteral("ring"));
    definition.settingsRevision = 17;
    HostCapabilityProfile host =
        PanelCapabilityResolver::productionHostProfile(PanelHostKind::FreeDesktop);
    ThemeCapabilityProfile theme = PanelCapabilityResolver::proceduralThemeProfile();
    QVector<RendererAvailability> renderers =
        PanelCapabilityResolver::productionRenderers();
    PlatformCapabilityProfile platform =
        PanelCapabilityResolver::productionPlatform();
    const PanelDefinition definitionBefore = definition;
    const HostCapabilityProfile hostBefore = host;
    const ThemeCapabilityProfile themeBefore = theme;
    const QVector<RendererAvailability> renderersBefore = renderers;
    const PlatformCapabilityProfile platformBefore = platform;

    const CapabilityResolution result = PanelCapabilityResolver::resolve(
        definition, host, theme, renderers, platform);

    QVERIFY(result.available);
    QCOMPARE(definition, definitionBefore);
    QCOMPARE(host, hostBefore);
    QCOMPARE(theme, themeBefore);
    QCOMPARE(renderers, renderersBefore);
    QCOMPARE(platform, platformBefore);
}

QTEST_MAIN(PanelCapabilityResolverTest)

#include "PanelCapabilityResolverTest.moc"
