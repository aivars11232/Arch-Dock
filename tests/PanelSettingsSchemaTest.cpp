#include "model/PanelDefinition.h"
#include "model/PanelSettingsSchema.h"

#include <QSet>
#include <QTest>

#include <algorithm>

using ArchDock::PanelDefinition;
using ArchDock::PanelSettingsFieldAccess;
using ArchDock::PanelSettingsFieldDescriptor;
using ArchDock::PanelSettingsFieldScope;
using ArchDock::PanelSettingsSchema;

class PanelSettingsSchemaTest final : public QObject
{
    Q_OBJECT

private slots:
    void overlayPreferencesUseTheSettingsContract()
    {
        auto panel = ArchDock::PanelDefinition::defaults("overlays", "Overlays", "free", false);
        auto record = panel.toPersistedMap();
        for (const auto &key : {"showBadges", "showProgress", "showTemporaryStatus"}) {
            QVERIFY(ArchDock::PanelSettingsSchema::panelDescriptor(QString::fromLatin1(key)));
            record.insert(QString::fromLatin1(key), false);
        }
        const auto restored = ArchDock::PanelDefinition::fromLegacyMap(record);
        QVERIFY(restored);
        QVERIFY(!restored->content.showBadges);
        QVERIFY(!restored->content.showProgress);
        QVERIFY(!restored->content.showTemporaryStatus);
    }
    void descriptorsAreUniqueAndComplete();
    void descriptorMapsContainOnlyValidValues();
    void persistedPanelFieldsAreClassified();
    void editorCandidatesExcludeProtectedAndHiddenState();
    void runtimeProjectionContainsOnlyDeclaredConsumerValues();
    void transactionAccessPreservesLegacyPlacementWithoutExposingIt();
    void legacyMutationInterfacesAreSchemaBounded();
    void panelNormalizationMatchesTheDurableModelContract();
    void globalNormalizationIsSchemaDrivenAndStrictForChoices();
    void consumerProjectionCannotBroadenTransactionAuthority();
    void sceneQualityIsBoundedAndReversible();
    void materialsAndFlatLookRoundTrip();
    void iconParametersRoundTripAndRespectBounds();
    void pedestalParametersRoundTripAndRespectBounds();
    void hologramParametersRoundTripAndRespectBounds();
    void tileParametersRoundTripAndRestoreWithTheFlatLook();
    void tiltScalarsPreserveParameterMaps();
    void sceneTransformFieldsAreBoundedAndReversible();
    void folderSettingsPreserveLegacyValues();
    void everyEditorCapabilityHasAnAvailabilityRule();
};

// Panel Studio offers a field only through the availability
// rule of its capability, and the rules switch over EditorCapability, which
// the compiler checks for completeness. A presented field naming a capability
// with no rule would never be shown, so it fails here instead; a name the rule
// set does not know is never offered (fail closed).
void PanelSettingsSchemaTest::everyEditorCapabilityHasAnAvailabilityRule()
{
    QSet<int> used;
    for (const PanelSettingsFieldDescriptor &field : PanelSettingsSchema::fields())
    {
        if (!field.editor.isPresented())
            continue;
        const auto capability = ArchDock::editorCapabilityFromName(field.editor.capability);
        QVERIFY2(capability.has_value(), qPrintable(field.key + QStringLiteral(": capability '")
            + field.editor.capability + QStringLiteral("' has no availability rule")));
        used.insert(static_cast<int>(*capability));
    }
    for (int value = 0; value < static_cast<int>(ArchDock::EditorCapability::Count); ++value)
    {
        const auto capability = static_cast<ArchDock::EditorCapability>(value);
        const QString name = ArchDock::editorCapabilityName(capability);
        QVERIFY2(!name.isEmpty(), qPrintable(QString::number(value)));
        QVERIFY2(ArchDock::editorCapabilityFromName(name) == capability, qPrintable(name));
        QVERIFY2(used.contains(value), qPrintable(name + QStringLiteral(" is a rule no field uses")));
    }
    for (const QString &unknown : {QString{}, QStringLiteral("native-edge-placement"),
                                   QStringLiteral("invented-capability")})
        QVERIFY2(!ArchDock::editorCapabilityFromName(unknown).has_value(), qPrintable(unknown));
}

void PanelSettingsSchemaTest::descriptorMapsContainOnlyValidValues()
{
    for (const auto &field : PanelSettingsSchema::fields())
    {
        const auto map = field.toVariantMap();
        for (auto it = map.cbegin(); it != map.cend(); ++it)
            QVERIFY2(it.value().isValid(), qPrintable(field.key + QLatin1Char(':') + it.key()));
        QCOMPARE(map.contains(QStringLiteral("minimumValue")), field.minimumValue.isValid());
        QCOMPARE(map.contains(QStringLiteral("maximumValue")), field.maximumValue.isValid());
    }
}

void PanelSettingsSchemaTest::folderSettingsPreserveLegacyValues()
{
    const auto legacy = PanelDefinition::fromLegacyMap({
        {QStringLiteral("id"), QStringLiteral("legacy-folder")}});
    QVERIFY(legacy.has_value());
    QVERIFY(legacy->content.folderShowNames);
    for (const QString &layout : {QStringLiteral("fan"), QStringLiteral("grid"),
         QStringLiteral("arc"), QStringLiteral("ring"),
         QStringLiteral("spiral"), QStringLiteral("physics")})
    {
        const auto definition = PanelDefinition::fromLegacyMap({
            {QStringLiteral("id"), QStringLiteral("folder-test")},
            {QStringLiteral("folderLayout"), layout},
            {QStringLiteral("folderSpeed"), 9999},
            {QStringLiteral("folderEasing"), QStringLiteral("spring")},
            {QStringLiteral("folderExpandOnClick"), false},
            {QStringLiteral("folderShowNames"), false}});
        QVERIFY(definition.has_value());
        const auto roundTrip = PanelDefinition::fromLegacyMap(definition->toPersistedMap());
        QVERIFY(roundTrip.has_value());
        QCOMPARE(roundTrip->content.folderLayout, layout);
        QCOMPARE(roundTrip->content.folderSpeed, 1200);
        QCOMPARE(roundTrip->content.folderEasing, QStringLiteral("spring"));
        QVERIFY(!roundTrip->content.folderExpandOnClick);
        QVERIFY(!roundTrip->content.folderShowNames);
    }
    for (const QString &key : {QStringLiteral("folderLayout"), QStringLiteral("folderSpeed"),
         QStringLiteral("folderEasing"), QStringLiteral("folderExpandOnClick"),
         QStringLiteral("folderShowNames"), QStringLiteral("folderFanOpening"),
         QStringLiteral("folderRingSize")})
        QVERIFY(PanelSettingsSchema::isTransactionPanelField(key));

    // A free panel's folder shapes. A saved panel without
    // them opens a 90 degree fan and a small ring. A stack saved by an
    // older version opens as a fan.
    QCOMPARE(legacy->content.folderFanOpening, 90);
    QCOMPARE(legacy->content.folderRingSize, QStringLiteral("small"));
    const auto stacked = PanelDefinition::fromLegacyMap({
        {QStringLiteral("id"), QStringLiteral("folder-stacked")},
        {QStringLiteral("folderLayout"), QStringLiteral("stack")},
        {QStringLiteral("folderStackLength"), 7}});
    QVERIFY(stacked.has_value());
    QCOMPARE(stacked->content.folderLayout, QStringLiteral("fan"));
    QVERIFY(!stacked->toPersistedMap().contains(QStringLiteral("folderStackLength")));
    const auto shapes = PanelDefinition::fromLegacyMap({
        {QStringLiteral("id"), QStringLiteral("folder-shapes")},
        {QStringLiteral("folderFanOpening"), 400},
        {QStringLiteral("folderRingSize"), QStringLiteral("PANEL")}});
    QVERIFY(shapes.has_value());
    QCOMPARE(shapes->content.folderFanOpening, 160);
    QCOMPARE(shapes->content.folderRingSize, QStringLiteral("panel"));
    const auto shapesBack = PanelDefinition::fromLegacyMap(shapes->toPersistedMap());
    QVERIFY(shapesBack.has_value());
    QCOMPARE(shapesBack->content.folderFanOpening, 160);
    QCOMPARE(shapesBack->content.folderRingSize, QStringLiteral("panel"));
    const auto narrow = PanelDefinition::fromLegacyMap({
        {QStringLiteral("id"), QStringLiteral("folder-narrow")},
        {QStringLiteral("folderFanOpening"), 10},
        {QStringLiteral("folderRingSize"), QStringLiteral("huge")}});
    QVERIFY(narrow.has_value());
    QCOMPARE(narrow->content.folderFanOpening, 40);
    QCOMPARE(narrow->content.folderRingSize, QStringLiteral("small"));
}

void PanelSettingsSchemaTest::sceneQualityIsBoundedAndReversible()
{
    QVariantMap values{{QStringLiteral("id"), QStringLiteral("quality-test")},
        {QStringLiteral("surface3D"), QVariantMap{{QStringLiteral("futureData"), 7}}}};
    for (const QString &quality : {QStringLiteral("low"), QStringLiteral("high"), QStringLiteral("low")})
    {
        values.insert(QStringLiteral("scene3DQuality"), quality);
        const auto definition = PanelDefinition::fromLegacyMap(values);
        QVERIFY(definition.has_value());
        QCOMPARE(definition->surface.parameters3D.value(QStringLiteral("quality")).toString(), quality);
        QCOMPARE(definition->surface.parameters3D.value(QStringLiteral("futureData")).toInt(), 7);
        values = definition->toPersistedMap();
        QCOMPARE(values.value(QStringLiteral("scene3DQuality")).toString(), quality);
    }
    values.insert(QStringLiteral("scene3DQuality"), QStringLiteral("unbounded"));
    const auto normalized = PanelDefinition::fromLegacyMap(values);
    QVERIFY(normalized.has_value());
    QCOMPARE(normalized->surface.parameters3D
                 .value(QStringLiteral("quality")).toString(), QStringLiteral("medium"));
}

void PanelSettingsSchemaTest::materialsAndFlatLookRoundTrip()
{
    const QVariantMap flat{{"rendererTier", "procedural2d"}, {"appearance", "floating-glass"},
        {"color", "#345678"}, {"opacity", 0.43}, {"layout", "circular"}, {"layoutRadius", 137.0}};
    const auto panel = PanelDefinition::fromLegacyMap({{"id", "materials"},
        {"previousFlatLook", flat}, {"sparkleIntensity", 0.6},
        {"scene3DColor", "#987654"}, {"scene3DMaterial", "METALLIC"},
        {"scene3DTexture", "organic"}, {"surface2D", QVariantMap{{"futureData", 7}}}});
    QVERIFY(panel);
    const auto restored = PanelDefinition::fromLegacyMap(panel->toPersistedMap());
    QVERIFY(restored);
    QCOMPARE(restored->surface.parameters2D.value("previousFlatLook").toMap(), flat);
    QCOMPARE(restored->surface.parameters2D.value("sparkleIntensity").toReal(), 0.6);
    QCOMPARE(restored->surface.parameters2D.value("futureData").toInt(), 7);
    QCOMPARE(restored->surface.parameters3D.value("color").toString(), QStringLiteral("#987654"));
    QCOMPARE(restored->surface.parameters3D.value("material").toString(), QStringLiteral("metallic"));
    QCOMPARE(restored->surface.parameters3D.value("texture").toString(), QStringLiteral("organic"));
    const auto bounded = PanelDefinition::fromLegacyMap({{"id", "bounded-material"},
        {"sparkleIntensity", 8.0}, {"scene3DTexture", "../../outside.svg"}});
    QVERIFY(bounded);
    QCOMPARE(bounded->surface.parameters2D.value("sparkleIntensity").toReal(), 1.0);
    QCOMPARE(bounded->surface.parameters3D.value("texture").toString(), QStringLiteral("theme"));
    const auto snapshot = PanelSettingsSchema::flatLookValues(panel->toLegacyMap());
    QVERIFY(snapshot.contains("appearance") && snapshot.contains("layout"));
    for (const auto *key : {"id", "host", "visible", "previousFlatLook", "launchers", "surface2D"})
        QVERIFY(!snapshot.contains(QLatin1String(key)));
}

void PanelSettingsSchemaTest::tiltScalarsPreserveParameterMaps()
{
    auto definition = PanelDefinition::fromLegacyMap({
        {"id", "tilt-test"}, {"scene3DCameraPitch", 900.0}, {"bakedTilt", -900.0},
        {"scene3DCameraYaw", 900.0}, {"scene3DThickness", 900.0}, {"scene3DIconElevation", -900.0},
        {"surface3D", QVariantMap{{"futureData", 7}}},
        {"surface2_5D", QVariantMap{{"futureData", 9}}}});
    QVERIFY(definition);
    QCOMPARE(definition->surface.parameters3D.value("cameraPitch").toDouble(), 180.0);
    QCOMPARE(definition->surface.parameters3D.value("cameraYaw").toDouble(), 180.0);
    QCOMPARE(definition->surface.parameters3D.value("thickness").toDouble(), 20.0);
    QCOMPARE(definition->surface.parameters3D.value("iconElevation").toDouble(), 0.0);
    QCOMPARE(definition->surface.parameters2_5D.value("tilt").toDouble(), -60.0);
    auto values = definition->toPersistedMap();
    values.insert("scene3DCameraPitch", -35.0);
    values.insert("scene3DCameraYaw", -20.0);
    values.insert("scene3DThickness", 1.6);
    values.insert("scene3DIconElevation", 0.5);
    values.insert("bakedTilt", 8.0);
    definition = PanelDefinition::fromLegacyMap(values);
    QVERIFY(definition);
    const auto restored = PanelDefinition::fromLegacyMap(definition->toPersistedMap());
    QVERIFY(restored);
    QCOMPARE(restored->surface.parameters3D.value("cameraPitch").toDouble(), -35.0);
    QCOMPARE(restored->surface.parameters3D.value("cameraYaw").toDouble(), -20.0);
    QCOMPARE(restored->surface.parameters3D.value("thickness").toDouble(), 1.6);
    QCOMPARE(restored->surface.parameters3D.value("iconElevation").toDouble(), 0.5);
    QCOMPARE(restored->surface.parameters2_5D.value("tilt").toDouble(), 8.0);
    QCOMPARE(restored->surface.parameters3D.value("futureData").toInt(), 7);
    QCOMPARE(restored->surface.parameters2_5D.value("futureData").toInt(), 9);
    for (const QString &key : {QStringLiteral("x"), QStringLiteral("y"),
         QStringLiteral("openDelay"), QStringLiteral("closeDelay")})
        QVERIFY(PanelSettingsSchema::isEditorField(PanelSettingsFieldScope::Panel, key));
}

// The 3D page's transform, view, light and motion settings are
// saved in the same 3D parameter map, bounded, and read back unchanged. Every
// 3D setting belongs to the one 3D page.
void PanelSettingsSchemaTest::sceneTransformFieldsAreBoundedAndReversible()
{
    const QList<std::tuple<QString, QString, double, double, double>> ranges{
        {"scene3DRoll", "roll", -180.0, 180.0, 0.0},
        {"scene3DPositionX", "positionX", -1.0, 1.0, 0.0},
        {"scene3DPositionY", "positionY", -1.0, 1.0, 0.0},
        {"scene3DPositionZ", "positionZ", -1.0, 1.0, 0.0},
        // All the way round, and scales with no practical limit, all ways or
        // sideways and up and down on their own.
        {"scene3DCameraPitch", "cameraPitch", -180.0, 180.0, 25.0},
        {"scene3DScale", "scale", 0.05, 20.0, 1.0},
        {"scene3DScaleX", "scaleX", 0.05, 20.0, 1.0},
        {"scene3DScaleY", "scaleY", 0.05, 20.0, 1.0},
        {"scene3DThickness", "thickness", 0.05, 20.0, 1.0},
        {"scene3DFieldOfView", "fieldOfView", 20.0, 70.0, 40.0},
        {"scene3DKeyLight", "keyLightBrightness", 0.0, 4.0, 1.0},
        {"scene3DFillLight", "fillLightBrightness", 0.0, 2.0, 0.4}};
    QVariantMap tooLarge{{"id", "transform-test"}, {"surface3D", QVariantMap{{"futureData", 7}}}};
    QVariantMap tooSmall = tooLarge;
    for (const auto &[key, parameter, minimum, maximum, fallback] : ranges)
    {
        const auto *descriptor = PanelSettingsSchema::panelDescriptor(key);
        QVERIFY2(descriptor, qPrintable(key));
        QCOMPARE(descriptor->editor.section, QStringLiteral("panels-3d"));
        QCOMPARE(descriptor->editor.capability, QStringLiteral("scene3d-quality"));
        QCOMPARE(descriptor->defaultValue.toDouble(), fallback);
        QVERIFY(PanelSettingsSchema::isTransactionPanelField(key));
        tooLarge.insert(key, maximum + 1000.0);
        tooSmall.insert(key, minimum - 1000.0);
    }
    const auto large = PanelDefinition::fromLegacyMap(tooLarge);
    const auto small = PanelDefinition::fromLegacyMap(tooSmall);
    QVERIFY(large && small);
    for (const auto &[key, parameter, minimum, maximum, fallback] : ranges)
    {
        QCOMPARE(large->surface.parameters3D.value(parameter).toDouble(), maximum);
        QCOMPARE(small->surface.parameters3D.value(parameter).toDouble(), minimum);
    }
    QCOMPARE(large->surface.parameters3D.value("futureData").toInt(), 7);

    // Values inside the ranges and both switches survive a save and reload.
    QVariantMap values{{"id", "transform-test"}, {"scene3DRoll", -12.5},
        {"scene3DPositionX", 0.25}, {"scene3DPositionY", -0.5}, {"scene3DPositionZ", 0.1},
        {"scene3DScale", 0.85}, {"scene3DScaleX", 3.5}, {"scene3DScaleY", 0.4},
        {"scene3DCameraPitch", 150.0}, {"scene3DFieldOfView", 55.0}, {"scene3DKeyLight", 2.5},
        {"scene3DFillLight", 0.75}, {"scene3DTransitions", false}, {"scene3DFloat", true}};
    const auto saved = PanelDefinition::fromLegacyMap(values);
    QVERIFY(saved);
    const auto restored = PanelDefinition::fromLegacyMap(saved->toPersistedMap());
    QVERIFY(restored);
    const QVariantMap persisted = restored->toPersistedMap();
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        if (it.key() != QStringLiteral("id"))
            QVERIFY2(persisted.value(it.key()) == it.value(), qPrintable(it.key()));
    QCOMPARE(restored->surface.parameters3D.value("transitions").toBool(), false);
    QCOMPARE(restored->surface.parameters3D.value("float").toBool(), true);

    // A panel saved before these settings existed keeps its look: none of them
    // is written until the person changes it.
    const auto legacy = PanelDefinition::fromLegacyMap({{"id", "legacy-3d"},
        {"scene3DCameraPitch", 30.0}});
    QVERIFY(legacy);
    for (const auto &[key, parameter, minimum, maximum, fallback] : ranges)
        if (parameter != QStringLiteral("cameraPitch")) // the one it was saved with
            QVERIFY2(!legacy->surface.parameters3D.contains(parameter), qPrintable(parameter));
    QCOMPARE(legacy->surface.parameters3D.value("cameraPitch").toDouble(), 30.0);

    for (const QString &key : {QStringLiteral("scene3DQuality"), QStringLiteral("scene3DCameraPitch"),
             QStringLiteral("scene3DCameraYaw"), QStringLiteral("scene3DThickness"),
             QStringLiteral("scene3DTransitions"), QStringLiteral("scene3DFloat")})
        QCOMPARE(PanelSettingsSchema::panelDescriptor(key)->editor.section, QStringLiteral("panels-3d"));
    // A 3D panel, 3D icons and 3D stands are each their own choice: the
    // icons' 3D is on Icons > 3D, off until chosen, and the stands' on
    // Pedestals > 3D.
    for (const QString &key : {QStringLiteral("scene3DIconSolid"), QStringLiteral("scene3DIconDepth"),
             QStringLiteral("scene3DIconTurn"), QStringLiteral("scene3DIconRelief"),
             QStringLiteral("scene3DIconLighting")})
        QCOMPARE(PanelSettingsSchema::panelDescriptor(key)->editor.section, QStringLiteral("icons-3d"));
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("scene3DIconSolid"))->defaultValue.toBool(), false);
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("scene3DIconElevation"))->editor.section,
             QStringLiteral("pedestals-3d"));
}

void PanelSettingsSchemaTest::descriptorsAreUniqueAndComplete()
{
    QSet<QString> identities;
    for (const auto &field : PanelSettingsSchema::fields())
    {
        const QString identity = QString::number(static_cast<int>(field.scope)) +
            QLatin1Char(':') + field.key;
        QVERIFY2(!field.key.isEmpty(), "schema field key must not be empty");
        QVERIFY2(!field.persistencePath.isEmpty(),
                 qPrintable(QStringLiteral("missing persistence path for %1")
                                .arg(identity)));
        QVERIFY2(!identities.contains(identity),
                 qPrintable(QStringLiteral("duplicate schema field %1").arg(identity)));
        identities.insert(identity);

        if (field.access == PanelSettingsFieldAccess::Editor &&
            field.editor.isPresented())
        {
            // A panel's name is who it is, shown by Panel Studio and the
            // Profiles page; nothing on the desktop draws it.
            QVERIFY2(field.runtimeConsumer || field.key == QStringLiteral("name"),
                     qPrintable(QStringLiteral("presented field has no runtime consumer: %1")
                                    .arg(identity)));
            QVERIFY(!field.editor.consumers.isEmpty());
            QVERIFY(!field.editor.control.isEmpty());
            QVERIFY(!field.editor.section.isEmpty());
        }
    }

    QVERIFY(PanelSettingsSchema::keys(PanelSettingsFieldScope::Panel).size() > 100);
    QCOMPARE(PanelSettingsSchema::keys(PanelSettingsFieldScope::Global).size(), 29);
}

void PanelSettingsSchemaTest::persistedPanelFieldsAreClassified()
{
    PanelDefinition definition = PanelDefinition::defaults(
        QStringLiteral("schema-test"),
        QStringLiteral("Schema test"),
        QStringLiteral("free"),
        false);
    definition.placement.offset = 4;
    definition.placement.floatingMargin = 8;
    definition.placement.thickness = 72;
    definition.placement.lengthMode = QStringLiteral("fixed");
    definition.placement.minimumLength = 48;
    definition.placement.maximumLength = 800;
    definition.presetOrigin = ArchDock::PanelPresetOrigin{};
    definition.extensions.insert(QStringLiteral("futureField"), 7);

    const QVariantMap persisted = definition.toPersistedMap();
    for (auto it = persisted.cbegin(); it != persisted.cend(); ++it)
    {
        if (it.key() == QStringLiteral("futureField"))
        {
            continue;
        }
        QVERIFY2(PanelSettingsSchema::isKnownPanelField(it.key()),
                 qPrintable(QStringLiteral("unclassified persisted field: %1")
                                .arg(it.key())));
    }
}

void PanelSettingsSchemaTest::editorCandidatesExcludeProtectedAndHiddenState()
{
    QVariantMap record{
        {QStringLiteral("id"), QStringLiteral("bottom")},
        {QStringLiteral("builtIn"), true},
        {QStringLiteral("nativeOwnershipToken"), QStringLiteral("secret")},
        {QStringLiteral("screenId"), QStringLiteral("forged")},
        {QStringLiteral("visible"), true},
        {QStringLiteral("opacity"), 0.75},
        {QStringLiteral("iconStyle"), QStringLiteral("plain-original")},
        {QStringLiteral("iconThemeId"), QStringLiteral("forged-theme")},
        {QStringLiteral("glowIntensity"), 1.4},
        {QStringLiteral("physicsEnabled"), true},
        {QStringLiteral("folderLayout"), QStringLiteral("fan")},
        {QStringLiteral("pathAnchor"), QStringLiteral("center")},
        {QStringLiteral("surface3D"), QVariantMap{{QStringLiteral("depth"), 12}}},
    };

    const QVariantMap editor = PanelSettingsSchema::editorValues(
        PanelSettingsFieldScope::Panel, record);
    QVERIFY(editor.contains(QStringLiteral("visible")));
    QVERIFY(editor.contains(QStringLiteral("opacity")));
    QVERIFY(editor.contains(QStringLiteral("glowIntensity")));
    QCOMPARE(editor.value(QStringLiteral("iconStyle")).toString(),
             QStringLiteral("plain-original"));
    QVERIFY(!editor.contains(QStringLiteral("iconThemeId")));
    QVERIFY(!editor.contains(QStringLiteral("id")));
    QVERIFY(!editor.contains(QStringLiteral("builtIn")));
    QVERIFY(!editor.contains(QStringLiteral("nativeOwnershipToken")));
    QVERIFY(!editor.contains(QStringLiteral("screenId")));
    QVERIFY(!editor.contains(QStringLiteral("physicsEnabled")));
    QCOMPARE(editor.value(QStringLiteral("folderLayout")).toString(), QStringLiteral("fan"));
    QVERIFY(!editor.contains(QStringLiteral("pathAnchor")));
    QVERIFY(!editor.contains(QStringLiteral("surface3D")));

    QVERIFY(!PanelSettingsSchema::isTransactionPanelField(
        QStringLiteral("physicsEnabled")));
    QVERIFY(!PanelSettingsSchema::isTransactionPanelField(
        QStringLiteral("surface3D")));

    // Presentation left the hidden-state group once it had a renderer. physicsEnabled and surface3D stay hidden because the features
    // behind them still do not exist; presentation is now a real editor field,
    // and it is gated by capability rather than by concealment.
    for (const QString &key : {QStringLiteral("presentationMode"),
                               QStringLiteral("presentationTrigger"),
                               QStringLiteral("collapseMechanism"),
                               QStringLiteral("collapseAxis"),
                               QStringLiteral("revealHandle")})
    {
        QVERIFY2(PanelSettingsSchema::isTransactionPanelField(key),
                 qPrintable(key));
        QVERIFY2(PanelSettingsSchema::isEditorField(
                     PanelSettingsFieldScope::Panel, key),
                 qPrintable(key));
        const PanelSettingsFieldDescriptor *descriptor =
            PanelSettingsSchema::panelDescriptor(key);
        QVERIFY2(descriptor, qPrintable(key));
        // Opening and
        // closing is shown on one page, Animations > Opening and closing.
        QCOMPARE(descriptor->editor.section, QStringLiteral("panels-animations"));
        QCOMPARE(descriptor->editor.capability,
                 QStringLiteral("presentation-mechanism"));
        QVERIFY2(!descriptor->choices.isEmpty(), qPrintable(key));
        QVERIFY2(descriptor->choices.contains(
                     descriptor->defaultValue.toString()),
                 qPrintable(key));
    }
}

void PanelSettingsSchemaTest::runtimeProjectionContainsOnlyDeclaredConsumerValues()
{
    const QVariantMap record{
        {QStringLiteral("id"), QStringLiteral("bottom")},
        {QStringLiteral("nativeOwnershipToken"), QStringLiteral("secret")},
        {QStringLiteral("visible"), true},
        {QStringLiteral("opacity"), 0.74},
        {QStringLiteral("glowIntensity"), 1.25},
        {QStringLiteral("iconStyle"), QStringLiteral("plain-original")},
        {QStringLiteral("iconThemeId"), QStringLiteral("plain-original")},
        {QStringLiteral("themeAsset"), QStringLiteral("file:///managed.png")},
        {QStringLiteral("surface3D"), QVariantMap{{QStringLiteral("depth"), 12}}},
        {QStringLiteral("themeStatus"), QStringLiteral("diagnostic")},
    };

    const QVariantMap runtime = PanelSettingsSchema::runtimeValues(
        PanelSettingsFieldScope::Panel, record);
    QCOMPARE(runtime.value(QStringLiteral("visible")).toBool(), true);
    QCOMPARE(runtime.value(QStringLiteral("opacity")).toReal(), 0.74);
    QCOMPARE(runtime.value(QStringLiteral("glowIntensity")).toReal(), 1.25);
    QCOMPARE(runtime.value(QStringLiteral("iconStyle")).toString(),
             QStringLiteral("plain-original"));
    QVERIFY(!runtime.contains(QStringLiteral("iconThemeId")));
    QCOMPARE(runtime.value(QStringLiteral("themeAsset")).toString(),
             QStringLiteral("file:///managed.png"));
    QVERIFY(!runtime.contains(QStringLiteral("id")));
    QVERIFY(!runtime.contains(QStringLiteral("nativeOwnershipToken")));
    QVERIFY(!runtime.contains(QStringLiteral("surface3D")));
    QVERIFY(!runtime.contains(QStringLiteral("themeStatus")));
}

void PanelSettingsSchemaTest::transactionAccessPreservesLegacyPlacementWithoutExposingIt()
{
    QVERIFY(PanelSettingsSchema::isTransactionPanelField(
        QStringLiteral("floatingMargin")));
    QVERIFY(!PanelSettingsSchema::isEditorField(
        PanelSettingsFieldScope::Panel, QStringLiteral("floatingMargin")));
    QVERIFY(!PanelSettingsSchema::editorValues(
        PanelSettingsFieldScope::Panel,
        {{QStringLiteral("floatingMargin"), 12}})
                 .contains(QStringLiteral("floatingMargin")));
}

void PanelSettingsSchemaTest::legacyMutationInterfacesAreSchemaBounded()
{
    const auto supportsPanel = [](const QString &key, const QString &interfaceName)
    {
        return PanelSettingsSchema::supportsMutationInterface(
            PanelSettingsFieldScope::Panel, key, interfaceName);
    };
    const auto supportsGlobal = [](const QString &key, const QString &interfaceName)
    {
        return PanelSettingsSchema::supportsMutationInterface(
            PanelSettingsFieldScope::Global, key, interfaceName);
    };

    QVERIFY(supportsPanel(QStringLiteral("opacity"),
                          QStringLiteral("dock-configuration")));
    QVERIFY(supportsPanel(QStringLiteral("acceptDrops"),
                          QStringLiteral("dock-configuration")));
    QVERIFY(!supportsPanel(QStringLiteral("layout"),
                           QStringLiteral("dock-configuration")));
    QVERIFY(!supportsPanel(QStringLiteral("physicsEnabled"),
                           QStringLiteral("dock-configuration")));
    QVERIFY(!supportsPanel(QStringLiteral("id"),
                           QStringLiteral("dock-configuration")));

    QVERIFY(supportsPanel(QStringLiteral("screen"),
                          QStringLiteral("native-placement")));
    QVERIFY(supportsPanel(QStringLiteral("floatingMargin"),
                          QStringLiteral("native-placement")));
    QVERIFY(!supportsPanel(QStringLiteral("screenId"),
                           QStringLiteral("native-placement")));
    QVERIFY(!supportsPanel(QStringLiteral("pathAnchor"),
                           QStringLiteral("native-placement")));
    QVERIFY(supportsPanel(QStringLiteral("screen"),
                          QStringLiteral("panel-screen")));
    QVERIFY(supportsPanel(QStringLiteral("type"),
                          QStringLiteral("native-type")));
    QVERIFY(supportsPanel(QStringLiteral("visible"),
                          QStringLiteral("native-visibility")));
    QVERIFY(supportsPanel(QStringLiteral("visibilityMode"),
                          QStringLiteral("native-visibility")));

    QVERIFY(supportsGlobal(QStringLiteral("showTooltips"),
                           QStringLiteral("dock-configuration")));
    QVERIFY(!supportsGlobal(QStringLiteral("alignment"),
                            QStringLiteral("dock-configuration")));
}

void PanelSettingsSchemaTest::panelNormalizationMatchesTheDurableModelContract()
{
    QCOMPARE(PanelSettingsSchema::normalizePanelValue(
                 QStringLiteral("edge"), QStringLiteral(" RIGHT ")).toString(),
             QStringLiteral("right"));
    QCOMPARE(PanelSettingsSchema::normalizePanelValue(
                 QStringLiteral("edge"), QStringLiteral("unknown")).toString(),
             QStringLiteral("bottom"));
    QCOMPARE(PanelSettingsSchema::normalizePanelValue(
                 QStringLiteral("iconSize"), 999).toInt(),
             128);
    QCOMPARE(PanelSettingsSchema::normalizePanelValue(
                 QStringLiteral("iconStyle"),
                 QStringLiteral("not-installed")).toString(),
             QStringLiteral("plain-original"));
    QCOMPARE(PanelSettingsSchema::normalizePanelValue(
                 QStringLiteral("iconStyle"),
                 QStringLiteral("neon-orange")).toString(),
             QStringLiteral("neon-orange"));
    QCOMPARE(PanelSettingsSchema::normalizePanelValue(
                 QStringLiteral("layoutAngle"), -900.0).toReal(),
             -180.0);
    QCOMPARE(PanelSettingsSchema::normalizePanelValue(
                 QStringLiteral("glowIntensity"), 9.0).toReal(),
             2.0);
    QCOMPARE(PanelSettingsSchema::normalizePanelValue(
                 QStringLiteral("glowIntensity"), -1.0).toReal(),
             0.0);
    QCOMPARE(PanelSettingsSchema::normalizePanelValue(
                 QStringLiteral("nativePanelId"), -8).toInt(),
             -1);
    QCOMPARE(PanelSettingsSchema::normalizePanelValue(
                 QStringLiteral("contentAppIds"),
                 QStringList{QStringLiteral(" app "), QStringLiteral("app"), {}})
                 .toStringList(),
             QStringList{QStringLiteral("app")});

    const auto *glow = PanelSettingsSchema::panelDescriptor(
        QStringLiteral("glowIntensity"));
    QVERIFY(glow);
    QCOMPARE(glow->editor.control, QStringLiteral("slider"));
    QCOMPARE(glow->editor.capability, QStringLiteral("dynamic-glow"));
    QCOMPARE(glow->minimumValue.toReal(), 0.0);
    QCOMPARE(glow->maximumValue.toReal(), 2.0);

    const auto *iconStyle = PanelSettingsSchema::panelDescriptor(
        QStringLiteral("iconStyle"));
    QVERIFY(iconStyle);
    QCOMPARE(iconStyle->access, PanelSettingsFieldAccess::Editor);
    QCOMPARE(iconStyle->defaultValue.toString(),
             QStringLiteral("plain-original"));
    QCOMPARE(iconStyle->editor.control, QStringLiteral("combo"));
    QVERIFY(iconStyle->editor.consumers.contains(QStringLiteral("studio")));
    QVERIFY(iconStyle->editor.consumers.contains(QStringLiteral("native")));
    QVERIFY(PanelSettingsSchema::isTransactionPanelField(
        QStringLiteral("iconStyle")));
    QVERIFY(!PanelSettingsSchema::isTransactionPanelField(
        QStringLiteral("iconThemeId")));
}

void PanelSettingsSchemaTest::globalNormalizationIsSchemaDrivenAndStrictForChoices()
{
    QVariantMap current;
    for (const QString &key : PanelSettingsSchema::keys(
             PanelSettingsFieldScope::Global))
    {
        const auto *field = PanelSettingsSchema::globalDescriptor(key);
        QVERIFY(field);
        current.insert(key, field->defaultValue);
    }

    QVariantMap candidate;
    QString error;
    QVERIFY(PanelSettingsSchema::normalizeGlobalValues(
        current,
        {{QStringLiteral("magnification"), 9.0},
         {QStringLiteral("showTooltips"), false},
         {QStringLiteral("monitorIndex"), 99}},
        2,
        &candidate,
        &error));
    QCOMPARE(candidate.value(QStringLiteral("magnification")).toReal(), 2.4);
    QCOMPARE(candidate.value(QStringLiteral("showTooltips")).toBool(), false);
    QCOMPARE(candidate.value(QStringLiteral("monitorIndex")).toInt(), 2);
    QCOMPARE(candidate.size(), 29);

    QVERIFY(!PanelSettingsSchema::normalizeGlobalValues(
        current,
        {{QStringLiteral("alignment"), QStringLiteral("forged")}},
        2,
        &candidate,
        &error));
    QVERIFY(error.contains(QStringLiteral("alignment")));

    QVERIFY(!PanelSettingsSchema::normalizeGlobalValues(
        current,
        {{QStringLiteral("notASetting"), true}},
        2,
        &candidate,
        &error));
    QVERIFY(error.contains(QStringLiteral("notASetting")));
}

void PanelSettingsSchemaTest::consumerProjectionCannotBroadenTransactionAuthority()
{
    const QVariantList studio = PanelSettingsSchema::editorDescriptors(
        PanelSettingsFieldScope::Panel, QStringLiteral("studio"));
    const QVariantList native = PanelSettingsSchema::editorDescriptors(
        PanelSettingsFieldScope::Panel, QStringLiteral("native"));
    QVERIFY(studio.size() > native.size());
    const auto containsKey = [](const QVariantList &fields, const QString &key)
    {
        return std::any_of(fields.cbegin(), fields.cend(), [&key](const QVariant &value)
        {
            return value.toMap().value(QStringLiteral("key")).toString() == key;
        });
    };
    QVERIFY(containsKey(studio, QStringLiteral("iconStyle")));
    QVERIFY(containsKey(native, QStringLiteral("iconStyle")));

    for (const QVariantList &projection : {studio, native})
    {
        for (const QVariant &value : projection)
        {
            const QString key = value.toMap().value(QStringLiteral("key")).toString();
            QVERIFY(PanelSettingsSchema::isEditorField(
                PanelSettingsFieldScope::Panel, key));
            QVERIFY(key != QStringLiteral("id"));
            QVERIFY(key != QStringLiteral("screenId"));
            QVERIFY(key != QStringLiteral("nativeOwnershipToken"));
        }
    }
    QVERIFY(!PanelSettingsSchema::isTransactionPanelField(QStringLiteral("id")));
    QVERIFY(!PanelSettingsSchema::isTransactionPanelField(QStringLiteral("screenId")));
}

void PanelSettingsSchemaTest::tileParametersRoundTripAndRestoreWithTheFlatLook()
{
    // Bounded durable settings consumed by both
    // Renderers; the complete flat-look restore includes these values.
    const QVariantMap values{{"iconTileTexture", "organic"}, {"iconTileThickness", 8.0},
        {"iconTileIconOffsetX", -7.0}, {"iconTileIconOffsetY", 5.0}, {"iconTileIconScale", 85},
        {"iconTileBevel", 3.0}, {"iconTileMaterial", "metallic"}, {"iconTileElevation", 12.0}};
    auto panel = ArchDock::PanelDefinition::defaults("tile-options", "Tile options", "free", false);
    auto record = panel.toPersistedMap();
    record.insert(values);
    const auto restored = ArchDock::PanelDefinition::fromLegacyMap(record);
    QVERIFY(restored);
    const auto saved = restored->toPersistedMap();
    const auto flat = PanelSettingsSchema::flatLookValues(saved);
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        QVERIFY2(PanelSettingsSchema::descriptor(ArchDock::PanelSettingsFieldScope::Panel, it.key()), qPrintable(it.key()));
        QCOMPARE(saved.value(it.key()), it.value());
        QCOMPARE(flat.value(it.key()), it.value());
    }
    record.insert("iconTileThickness", -9);
    record.insert("iconTileIconOffsetX", -100);
    record.insert("iconTileIconScale", 200);
    record.insert("iconTileBevel", 99);
    record.insert("iconTileElevation", 999);
    record.insert("iconTileTexture", "unknown");
    const auto bounded = ArchDock::PanelDefinition::fromLegacyMap(record);
    QVERIFY(bounded);
    const auto result = bounded->toPersistedMap();
    QCOMPARE(result.value("iconTileThickness").toDouble(), 0.0);
    QCOMPARE(result.value("iconTileIconOffsetX").toDouble(), -40.0);
    QCOMPARE(result.value("iconTileIconScale").toInt(), 150);
    QCOMPARE(result.value("iconTileBevel").toDouble(), 12.0);
    QCOMPARE(result.value("iconTileElevation").toDouble(), 96.0);
    QCOMPARE(result.value("iconTileTexture").toString(), QStringLiteral("none"));
}

void PanelSettingsSchemaTest::iconParametersRoundTripAndRespectBounds()
{
    // One durable panel record owns these controls,
    // including explicit shapes which override the style's signature.
    auto record = PanelDefinition::defaults(
        QStringLiteral("icon-parameters"), QStringLiteral("Icon parameters"),
        QStringLiteral("free"), false).toPersistedMap();
    const QVariantMap values{
        {QStringLiteral("iconShape"), QStringLiteral("diamond")},
        {QStringLiteral("iconDiameter"), 72},
        {QStringLiteral("iconLogoSize"), 88},
        {QStringLiteral("iconOutlineWidth"), 4},
        {QStringLiteral("iconBodyColor"), QStringLiteral("#114477")},
        {QStringLiteral("iconOutlineColor"), QStringLiteral("#abcdef")},
        {QStringLiteral("iconGlowColor"), QStringLiteral("#66ff22")},
        {QStringLiteral("iconPedestalEnabled"), true},
        {QStringLiteral("iconPedestalHeight"), 35},
        {QStringLiteral("iconPedestalColor"), QStringLiteral("#445566")},
    };
    for (auto it = values.cbegin(); it != values.cend(); ++it)
    {
        QVERIFY(PanelSettingsSchema::isEditorField(PanelSettingsFieldScope::Panel, it.key()));
        record.insert(it.key(), it.value());
    }
    const auto restored = PanelDefinition::fromLegacyMap(record);
    QVERIFY(restored.has_value());
    QCOMPARE(restored->iconStyle.shape, QStringLiteral("diamond"));
    QCOMPARE(restored->iconStyle.diameter, 72);
    QCOMPARE(restored->iconStyle.logoSize, 88);
    QCOMPARE(restored->iconStyle.outlineWidth, 4);
    QCOMPARE(restored->iconStyle.bodyColor, QStringLiteral("#114477"));
    QCOMPARE(restored->iconStyle.outlineColor, QStringLiteral("#abcdef"));
    QCOMPARE(restored->iconStyle.glowColor, QStringLiteral("#66ff22"));
    QVERIFY(restored->iconStyle.pedestalEnabled);
    QCOMPARE(restored->iconStyle.pedestalHeight, 35);
    QCOMPARE(restored->iconStyle.pedestalColor, QStringLiteral("#445566"));
    const QVariantMap saved = restored->toPersistedMap();
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        QCOMPARE(saved.value(it.key()), it.value());
    for (const QString &shape : {QStringLiteral("rounded"), QStringLiteral("circle")})
    {
        record.insert(QStringLiteral("iconShape"), shape);
        const auto explicitChoice = PanelDefinition::fromLegacyMap(record);
        QVERIFY(explicitChoice.has_value());
        QCOMPARE(explicitChoice->iconStyle.shape, shape);
    }
    record.insert(QStringLiteral("iconDiameter"), 0);
    record.insert(QStringLiteral("iconLogoSize"), 200);
    record.insert(QStringLiteral("iconOutlineWidth"), 64);
    record.insert(QStringLiteral("iconPedestalHeight"), -20);
    record.insert(QStringLiteral("iconBodyColor"), QStringLiteral("invalid"));
    const auto bounded = PanelDefinition::fromLegacyMap(record);
    QVERIFY(bounded.has_value());
    QCOMPARE(bounded->iconStyle.diameter, 40);
    QCOMPARE(bounded->iconStyle.logoSize, 100);
    QCOMPARE(bounded->iconStyle.outlineWidth, 12);
    QCOMPARE(bounded->iconStyle.pedestalHeight, 5);
    QCOMPARE(bounded->iconStyle.bodyColor, QString{});
}

void PanelSettingsSchemaTest::pedestalParametersRoundTripAndRespectBounds()
{
    // Pedestals: one page of their own, on every host and
    // renderer, stored beside the 3D parameters and bounded like them; the
    // icon stands in one section, the folder item stands in another, with
    // their own settings behind Own settings.
    const QVariantMap values{
        {QStringLiteral("pedestalShape"), QStringLiteral("goblet")},
        {QStringLiteral("pedestalSize"), 2.6},
        {QStringLiteral("pedestalThickness"), 1.8},
        {QStringLiteral("pedestalLift"), 1.4},
        {QStringLiteral("pedestalFacing"), QStringLiteral("viewer")},
        {QStringLiteral("pedestalViewAngle"), 35.0},
        {QStringLiteral("pedestalMaterial"), QStringLiteral("organic")},
        {QStringLiteral("pedestalTexture"), QStringLiteral("neon")},
        {QStringLiteral("pedestalColor"), QStringLiteral("#22aa66")},
        {QStringLiteral("pedestalOpacity"), 0.6},
        {QStringLiteral("pedestalGlow"), 0.45},
        {QStringLiteral("pedestalGlowReach"), 0.3},
        {QStringLiteral("pedestalAnimation"), QStringLiteral("sway")},
        {QStringLiteral("pedestalAnimationSpeed"), 4.5},
        {QStringLiteral("folderPedestalShape"), QStringLiteral("crystal")},
        {QStringLiteral("folderPedestalOwnStyle"), true},
        {QStringLiteral("folderPedestalSize"), 0.4},
        {QStringLiteral("folderPedestalThickness"), 3.0},
        {QStringLiteral("folderPedestalLift"), 0.9},
        {QStringLiteral("folderPedestalViewAngle"), 5.0},
        {QStringLiteral("folderPedestalMaterial"), QStringLiteral("metallic")},
        {QStringLiteral("folderPedestalTexture"), QStringLiteral("none")},
        {QStringLiteral("folderPedestalColor"), QStringLiteral("#ff8800")},
        {QStringLiteral("folderPedestalOpacity"), 0.35},
        {QStringLiteral("folderPedestalGlow"), 1.0},
        {QStringLiteral("folderPedestalGlowReach"), 0.9},
        {QStringLiteral("folderPedestalAnimation"), QStringLiteral("float")},
        {QStringLiteral("folderPedestalAnimationSpeed"), 0.2},
    };
    auto record = PanelDefinition::defaults(
        QStringLiteral("pedestal-parameters"), QStringLiteral("Pedestal parameters"),
        QStringLiteral("free"), false).toPersistedMap();
    for (auto it = values.cbegin(); it != values.cend(); ++it)
    {
        const auto *descriptor = PanelSettingsSchema::panelDescriptor(it.key());
        QVERIFY2(descriptor, qPrintable(it.key()));
        // The stands' glow is grouped on the page as Glow.
        QCOMPARE(descriptor->editor.section, it.key().startsWith(QStringLiteral("folder"))
            ? QStringLiteral("pedestals-folder")
            : it.key().startsWith(QStringLiteral("pedestalGlow")) ? QStringLiteral("pedestals-glow")
            : QStringLiteral("pedestals"));
        QCOMPARE(descriptor->editor.capability, QStringLiteral("pedestals"));
        QVERIFY(PanelSettingsSchema::isEditorField(PanelSettingsFieldScope::Panel, it.key()));
        QVERIFY(PanelSettingsSchema::isTransactionPanelField(it.key()));
        record.insert(it.key(), it.value());
    }
    const auto restored = PanelDefinition::fromLegacyMap(record);
    QVERIFY(restored.has_value());
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        QCOMPARE(restored->surface.parameters3D.value(it.key()), it.value());
    const QVariantMap saved = restored->toPersistedMap();
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        QCOMPARE(saved.value(it.key()), it.value());
    // Defaults: a new panel has no stands,
    // no motion, folder items like the icons.
    const auto defaults = PanelDefinition::defaults(
        QStringLiteral("pedestal-defaults"), QStringLiteral("Pedestal defaults"),
        QStringLiteral("free"), false);
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("pedestalShape"))->defaultValue.toString(),
             QStringLiteral("none"));
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("pedestalAnimation"))->defaultValue.toString(),
             QStringLiteral("none"));
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("folderPedestalShape"))->defaultValue.toString(),
             QStringLiteral("same"));
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("folderPedestalOwnStyle"))->defaultValue.toBool(),
             false);
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("pedestalFacing"))->defaultValue.toString(),
             QStringLiteral("auto"));
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("pedestalViewAngle"))->defaultValue.toDouble(), 20.0);
    // A fresh panel persists no pedestal keys: the renderers apply the
    // schema's defaults themselves, like the other 3D parameters.
    QVERIFY(!defaults.toPersistedMap().contains(QStringLiteral("pedestalShape")));
    // Every shape the renderers draw is a choice, for the icons and the
    // folder items alike.
    const QStringList shapes{QStringLiteral("column"), QStringLiteral("plate"), QStringLiteral("disc"),
        QStringLiteral("ring"), QStringLiteral("saucer"), QStringLiteral("cube"), QStringLiteral("hexagon"),
        QStringLiteral("octagon"), QStringLiteral("star"), QStringLiteral("cone"), QStringLiteral("pyramid"),
        QStringLiteral("dome"), QStringLiteral("orb"), QStringLiteral("bowl"), QStringLiteral("pillar"),
        QStringLiteral("tiered"), QStringLiteral("goblet"), QStringLiteral("hourglass"),
        QStringLiteral("crystal"), QStringLiteral("halo")};
    for (const QString &shape : shapes)
    {
        QVERIFY2(PanelSettingsSchema::panelDescriptor(QStringLiteral("pedestalShape"))->choices.contains(shape),
                 qPrintable(shape));
        QVERIFY2(PanelSettingsSchema::panelDescriptor(QStringLiteral("folderPedestalShape"))->choices.contains(shape),
                 qPrintable(shape));
    }
    // Bounds and choices.
    record.insert(QStringLiteral("pedestalSize"), 9.0);
    record.insert(QStringLiteral("pedestalThickness"), 0.0);
    record.insert(QStringLiteral("pedestalLift"), -2.0);
    record.insert(QStringLiteral("pedestalOpacity"), 0.0);
    record.insert(QStringLiteral("pedestalGlow"), 5.0);
    record.insert(QStringLiteral("pedestalGlowReach"), -1.0);
    record.insert(QStringLiteral("pedestalAnimationSpeed"), 0.0);
    record.insert(QStringLiteral("pedestalShape"), QStringLiteral("Plate"));
    record.insert(QStringLiteral("pedestalMaterial"), QStringLiteral("marble"));
    record.insert(QStringLiteral("pedestalTexture"), QStringLiteral("wood"));
    record.insert(QStringLiteral("pedestalColor"), QStringLiteral("green"));
    record.insert(QStringLiteral("pedestalAnimation"), QStringLiteral("dance"));
    record.insert(QStringLiteral("folderPedestalShape"), QStringLiteral("spaceship"));
    record.insert(QStringLiteral("folderPedestalSize"), 0.01);
    // Earlier versions' word for their default, lying on the panel: a panel
    // saved with it takes today's default.
    record.insert(QStringLiteral("pedestalFacing"), QStringLiteral("panel"));
    record.insert(QStringLiteral("pedestalViewAngle"), 120.0);
    const auto bounded = PanelDefinition::fromLegacyMap(record);
    QVERIFY(bounded.has_value());
    const QVariantMap &result = bounded->surface.parameters3D;
    QCOMPARE(result.value(QStringLiteral("folderPedestalShape")).toString(), QStringLiteral("same"));
    QCOMPARE(result.value(QStringLiteral("folderPedestalSize")).toDouble(), 0.2);
    QCOMPARE(result.value(QStringLiteral("pedestalSize")).toDouble(), 4.0);
    QCOMPARE(result.value(QStringLiteral("pedestalThickness")).toDouble(), 0.2);
    QCOMPARE(result.value(QStringLiteral("pedestalLift")).toDouble(), 0.0);
    QCOMPARE(result.value(QStringLiteral("pedestalOpacity")).toDouble(), 0.1);
    QCOMPARE(result.value(QStringLiteral("pedestalGlow")).toDouble(), 1.0);
    QCOMPARE(result.value(QStringLiteral("pedestalGlowReach")).toDouble(), 0.0);
    // A glow reaches as far as its default reach.
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("pedestalGlowReach"))->defaultValue.toDouble(), 0.75);
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("folderPedestalGlowReach"))->defaultValue.toDouble(), 0.75);
    // Each of the panel, its icons, its tiles and its stands has its own
    // glow, grouped as Glow on its own page, stored beside the 3D parameters
    // like the stands' and kept through a save.
    const QList<std::tuple<QString, QString, QVariant>> glows{
        {QStringLiteral("panelGlow"), QStringLiteral("panels-glow"), 0.4},
        {QStringLiteral("panelGlowReach"), QStringLiteral("panels-glow"), 0.2},
        {QStringLiteral("panelGlowColor"), QStringLiteral("panels-glow"), QStringLiteral("#11aaff")},
        {QStringLiteral("iconGlow"), QStringLiteral("icons-glow"), 0.6},
        {QStringLiteral("iconGlowReach"), QStringLiteral("icons-glow"), 0.9},
        {QStringLiteral("iconTileGlow"), QStringLiteral("icon-tiles-glow"), 0.3},
        {QStringLiteral("iconTileGlowReach"), QStringLiteral("icon-tiles-glow"), 0.1},
        {QStringLiteral("iconTileGlowColor"), QStringLiteral("icon-tiles-glow"), QStringLiteral("#ff22aa")},
        {QStringLiteral("pedestalGlowColor"), QStringLiteral("pedestals-glow"), QStringLiteral("#22ff88")},
        // A glowing look's background, colour and pace (the same day).
        {QStringLiteral("panelLookBackground"), QStringLiteral("panels-appearance"), 0.2},
        {QStringLiteral("panelLookColour"), QStringLiteral("panels-appearance"), QStringLiteral("rainbow")},
        {QStringLiteral("lookMotionSpeed"), QStringLiteral("panels-appearance"), 2.5},
        {QStringLiteral("pedestalLookBackground"), QStringLiteral("pedestals"), 0.9},
        {QStringLiteral("pedestalLookColour"), QStringLiteral("pedestals"), QStringLiteral("crimson")}};
    for (const auto &[key, section, value] : glows)
    {
        const auto *descriptor = PanelSettingsSchema::panelDescriptor(key);
        QVERIFY2(descriptor, qPrintable(key));
        QCOMPARE(descriptor->editor.section, section);
        record.insert(key, value);
    }
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("iconGlowColor"))->editor.section,
             QStringLiteral("icons-glow"));
    const auto glowing = PanelDefinition::fromLegacyMap(record);
    QVERIFY(glowing.has_value());
    const QVariantMap glowSaved = glowing->toPersistedMap();
    for (const auto &[key, section, value] : glows)
    {
        QCOMPARE(glowing->surface.parameters3D.value(key), value);
        QCOMPARE(glowSaved.value(key), value);
    }
    QCOMPARE(result.value(QStringLiteral("pedestalAnimationSpeed")).toDouble(), 0.1);
    QCOMPARE(result.value(QStringLiteral("pedestalShape")).toString(), QStringLiteral("plate"));
    QCOMPARE(result.value(QStringLiteral("pedestalMaterial")).toString(), QStringLiteral("panel"));
    QCOMPARE(result.value(QStringLiteral("pedestalTexture")).toString(), QStringLiteral("material"));
    QCOMPARE(result.value(QStringLiteral("pedestalColor")).toString(), QString{});
    QCOMPARE(result.value(QStringLiteral("pedestalAnimation")).toString(), QStringLiteral("none"));
    QCOMPARE(result.value(QStringLiteral("pedestalFacing")).toString(), QStringLiteral("auto"));
    // Up to straight from above.
    QCOMPARE(result.value(QStringLiteral("pedestalViewAngle")).toDouble(), 90.0);
}

void PanelSettingsSchemaTest::hologramParametersRoundTripAndRespectBounds()
{
    // Holograms: a Hologram tab each for the icons, the panel and its
    // stands, on every host and renderer, stored beside the 3D parameters
    // and bounded like them.
    const QVariantMap values{
        {QStringLiteral("hologramIcons"), true},
        {QStringLiteral("hologramIconColours"), QStringLiteral("emerald")},
        {QStringLiteral("hologramIconOutlineColor"), QStringLiteral("#ffffff")},
        {QStringLiteral("hologramIconInlineColor"), QStringLiteral("#ccffee")},
        {QStringLiteral("hologramIconVolumeColor"), QStringLiteral("#44ff99")},
        {QStringLiteral("hologramIconGlowColor"), QStringLiteral("#11dd66")},
        {QStringLiteral("hologramIconGlow"), 1.3},
        {QStringLiteral("hologramIconGlowReach"), 0.4},
        {QStringLiteral("hologramIconFlicker"), 1.5},
        {QStringLiteral("hologramIconFloat"), false},
        {QStringLiteral("hologramIconTurning"), QStringLiteral("sway")},
        {QStringLiteral("hologramIconSpeed"), 2.0},
        {QStringLiteral("hologramBeam"), false},
        {QStringLiteral("hologramLightColor"), QStringLiteral("#22d8ff")},
        {QStringLiteral("hologramOpeningColor"), QStringLiteral("#3fb0ff")},
        {QStringLiteral("hologramBeamStrength"), 0.6},
        {QStringLiteral("hologramBeamGlow"), 0.4},
        {QStringLiteral("hologramBeamGlowReach"), 0.6},
        {QStringLiteral("hologramBeamHeight"), 0.5},
        {QStringLiteral("hologramBeamMotion"), QStringLiteral("pulse")},
        {QStringLiteral("hologramPanel"), true},
        {QStringLiteral("hologramPanelColours"), QStringLiteral("violet")},
        {QStringLiteral("hologramPanelOutlineColor"), QStringLiteral("#faf5ff")},
        {QStringLiteral("hologramPanelInlineColor"), QStringLiteral("#e4d0ff")},
        {QStringLiteral("hologramPanelVolumeColor"), QStringLiteral("#b080ff")},
        {QStringLiteral("hologramPanelGlowColor"), QStringLiteral("#7a3dff")},
        {QStringLiteral("hologramPanelGlow"), 0.5},
        {QStringLiteral("hologramPanelGlowReach"), 0.2},
        {QStringLiteral("hologramPanelFlicker"), 0.0},
        {QStringLiteral("hologramPanelSpeed"), 0.5},
        {QStringLiteral("hologramPedestals"), true},
        {QStringLiteral("hologramPedestalColours"), QStringLiteral("amber")},
        {QStringLiteral("hologramPedestalOutlineColor"), QStringLiteral("#fffaf0")},
        {QStringLiteral("hologramPedestalInlineColor"), QStringLiteral("#ffe8b8")},
        {QStringLiteral("hologramPedestalVolumeColor"), QStringLiteral("#ffc04a")},
        {QStringLiteral("hologramPedestalGlowColor"), QStringLiteral("#ff9410")},
        {QStringLiteral("hologramPedestalGlow"), 0.9},
        {QStringLiteral("hologramPedestalGlowReach"), 1.0},
        {QStringLiteral("hologramPedestalFlicker"), 2.0},
        {QStringLiteral("hologramPedestalSpeed"), 3.0},
    };
    auto record = PanelDefinition::defaults(
        QStringLiteral("hologram-parameters"), QStringLiteral("Hologram parameters"),
        QStringLiteral("free"), false).toPersistedMap();
    for (auto it = values.cbegin(); it != values.cend(); ++it)
    {
        const auto *descriptor = PanelSettingsSchema::panelDescriptor(it.key());
        QVERIFY2(descriptor, qPrintable(it.key()));
        const QString &key = it.key();
        QCOMPARE(descriptor->editor.section,
                 key.startsWith(QStringLiteral("hologramPanel")) ? QStringLiteral("panels-hologram")
                 : key.startsWith(QStringLiteral("hologramPedestal")) ? QStringLiteral("pedestals-hologram")
                 : QStringLiteral("icons-hologram"));
        QCOMPARE(descriptor->editor.capability, QStringLiteral("hologram"));
        QVERIFY(PanelSettingsSchema::isEditorField(PanelSettingsFieldScope::Panel, key));
        QVERIFY(PanelSettingsSchema::isTransactionPanelField(key));
        record.insert(key, it.value());
    }
    const auto restored = PanelDefinition::fromLegacyMap(record);
    QVERIFY(restored.has_value());
    const QVariantMap saved = restored->toPersistedMap();
    for (auto it = values.cbegin(); it != values.cend(); ++it)
    {
        QCOMPARE(restored->surface.parameters3D.value(it.key()), it.value());
        QCOMPARE(saved.value(it.key()), it.value());
    }
    // A new panel has no holograms; switched on, each part keeps its own
    // colours, glows as far as the other glows reach by default, floats
    // and turns, over its projector's light rising and drifting sideways.
    const auto defaultOf = [](const char *key) {
        return PanelSettingsSchema::panelDescriptor(QString::fromLatin1(key))->defaultValue;
    };
    for (const char *key : {"hologramIcons", "hologramPanel", "hologramPedestals"})
        QCOMPARE(defaultOf(key).toBool(), false);
    for (const char *key : {"hologramIconColours", "hologramPanelColours", "hologramPedestalColours"})
        QCOMPARE(defaultOf(key).toString(), QStringLiteral("original"));
    for (const char *key : {"hologramIconGlowReach", "hologramPanelGlowReach", "hologramPedestalGlowReach"})
        QCOMPARE(defaultOf(key).toDouble(), 0.75);
    QCOMPARE(defaultOf("hologramIconOutlineColor").toString(), QString{});
    QCOMPARE(defaultOf("hologramBeam").toBool(), true);
    QCOMPARE(defaultOf("hologramIconFloat").toBool(), true);
    QCOMPARE(defaultOf("hologramIconTurning").toString(), QStringLiteral("turn"));
    QCOMPARE(defaultOf("hologramBeamMotion").toString(), QStringLiteral("rise-drift"));
    const auto fresh = PanelDefinition::defaults(
        QStringLiteral("hologram-defaults"), QStringLiteral("Hologram defaults"),
        QStringLiteral("free"), false);
    QVERIFY(!fresh.toPersistedMap().contains(QStringLiteral("hologramIcons")));
    // The choices are the ones the renderers and Panel Studio know
    // (HologramLook.js).
    const QStringList sets{QStringLiteral("original"), QStringLiteral("cyan"), QStringLiteral("ice"),
        QStringLiteral("emerald"), QStringLiteral("amber"), QStringLiteral("ruby"), QStringLiteral("violet"),
        QStringLiteral("rose")};
    for (const char *key : {"hologramIconColours", "hologramPanelColours", "hologramPedestalColours"})
        QCOMPARE(PanelSettingsSchema::panelDescriptor(QString::fromLatin1(key))->choices, sets);
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("hologramBeamMotion"))->choices,
             (QStringList{QStringLiteral("rise-drift"), QStringLiteral("rise"), QStringLiteral("pulse"),
                          QStringLiteral("sweep"), QStringLiteral("still")}));
    QCOMPARE(PanelSettingsSchema::panelDescriptor(QStringLiteral("hologramIconTurning"))->choices,
             (QStringList{QStringLiteral("turn"), QStringLiteral("sway"), QStringLiteral("still")}));
    // A projector is a stand of its own, for the icons and the folder items.
    for (const char *shape : {"projector", "projector-round"})
    {
        QVERIFY(PanelSettingsSchema::panelDescriptor(QStringLiteral("pedestalShape"))
                    ->choices.contains(QString::fromLatin1(shape)));
        QVERIFY(PanelSettingsSchema::panelDescriptor(QStringLiteral("folderPedestalShape"))
                    ->choices.contains(QString::fromLatin1(shape)));
    }
    // Bounds and choices.
    record.insert(QStringLiteral("hologramIconGlow"), 5.0);
    record.insert(QStringLiteral("hologramIconGlowReach"), -1.0);
    record.insert(QStringLiteral("hologramIconFlicker"), 9.0);
    record.insert(QStringLiteral("hologramIconSpeed"), 0.0);
    record.insert(QStringLiteral("hologramBeamStrength"), 0.0);
    record.insert(QStringLiteral("hologramBeamHeight"), 7.0);
    record.insert(QStringLiteral("hologramBeamGlow"), 5.0);
    record.insert(QStringLiteral("hologramBeamGlowReach"), -1.0);
    record.insert(QStringLiteral("hologramPanelFlicker"), -3.0);
    record.insert(QStringLiteral("hologramPedestalSpeed"), 10.0);
    record.insert(QStringLiteral("hologramIconColours"), QStringLiteral("Cyan"));
    record.insert(QStringLiteral("hologramPanelColours"), QStringLiteral("plaid"));
    record.insert(QStringLiteral("hologramIconTurning"), QStringLiteral("spin"));
    record.insert(QStringLiteral("hologramBeamMotion"), QStringLiteral("zigzag"));
    record.insert(QStringLiteral("hologramIconVolumeColor"), QStringLiteral("green"));
    const auto bounded = PanelDefinition::fromLegacyMap(record);
    QVERIFY(bounded.has_value());
    const QVariantMap &result = bounded->surface.parameters3D;
    QCOMPARE(result.value(QStringLiteral("hologramIconGlow")).toDouble(), 1.5);
    QCOMPARE(result.value(QStringLiteral("hologramIconGlowReach")).toDouble(), 0.0);
    QCOMPARE(result.value(QStringLiteral("hologramIconFlicker")).toDouble(), 2.0);
    QCOMPARE(result.value(QStringLiteral("hologramIconSpeed")).toDouble(), 0.1);
    QCOMPARE(result.value(QStringLiteral("hologramBeamStrength")).toDouble(), 0.2);
    QCOMPARE(result.value(QStringLiteral("hologramBeamHeight")).toDouble(), 2.0);
    QCOMPARE(result.value(QStringLiteral("hologramBeamGlow")).toDouble(), 1.5);
    QCOMPARE(result.value(QStringLiteral("hologramBeamGlowReach")).toDouble(), 0.0);
    QCOMPARE(result.value(QStringLiteral("hologramPanelFlicker")).toDouble(), 0.0);
    QCOMPARE(result.value(QStringLiteral("hologramPedestalSpeed")).toDouble(), 3.0);
    QCOMPARE(result.value(QStringLiteral("hologramIconColours")).toString(), QStringLiteral("cyan"));
    QCOMPARE(result.value(QStringLiteral("hologramPanelColours")).toString(), QStringLiteral("original"));
    QCOMPARE(result.value(QStringLiteral("hologramIconTurning")).toString(), QStringLiteral("turn"));
    QCOMPARE(result.value(QStringLiteral("hologramBeamMotion")).toString(), QStringLiteral("rise-drift"));
    QCOMPARE(result.value(QStringLiteral("hologramIconVolumeColor")).toString(), QString{});
}

QTEST_MAIN(PanelSettingsSchemaTest)

#include "PanelSettingsSchemaTest.moc"
