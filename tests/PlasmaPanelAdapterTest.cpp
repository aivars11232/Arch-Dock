#include "integration/PlasmaPanelAdapter.h"
#include "integration/PlasmaPanelEdit.h"
#include "integration/PlasmaPanelScreenGuard.h"
#include "FakePlasmaHost.h"

#include <QDirIterator>
#include <QFile>
#include <QJSEngine>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QTest>

#include <algorithm>
#include <optional>

namespace
{
using ArchDockTest::FakePlasmaHost;

ArchDock::PlasmaPanelAdapter fixtureAdapter(FakePlasmaHost *host)
{
    return ArchDock::PlasmaPanelAdapter(
        [host](const QString &script)
        {
            return host->execute(script);
        });
}

// Plasma's panel as a test row writes it, "bottom|76|none|0|start|100|fixed|600":
// its edge, thickness, hiding, screen, alignment, offset, length mode and the
// length Plasma shows, then, where a row gives them, Plasma's own lower and
// upper length limits ("...|fixed|416|300|600"); "?" or left out where Plasma
// could not say.
ArchDock::PlasmaPanelHostSettings plasmaHolds(const QString &text)
{
    const QStringList part = text.split(QLatin1Char('|'));
    const auto known = [](const QString &value)
    {
        return value == QLatin1String("?") ? QString() : value;
    };
    const auto number = [](const QString &value)
    {
        return value.isEmpty() || value == QLatin1String("?") ? std::nullopt
                                                              : std::optional<int>(value.toInt());
    };
    ArchDock::PlasmaPanelHostSettings held{part.value(0), part.value(1).toInt(), part.value(2),
                                           part.value(3).toInt()};
    held.alignment = known(part.value(4));
    held.offset = number(part.value(5));
    held.lengthMode = known(part.value(6));
    held.shownLength = number(part.value(7));
    held.minimumLength = number(part.value(8));
    held.maximumLength = number(part.value(9));
    return held;
}

// A switched-on panel on the bottom, 600 long and 76 thick, centred, set to
// that length and always shown, with what a test row gives it of its own.
QVariantMap panelOnTheBottom(const QVariantMap &own)
{
    QVariantMap record{
        {QStringLiteral("edge"), QStringLiteral("bottom")},
        {QStringLiteral("width"), 600},
        {QStringLiteral("height"), 76},
        {QStringLiteral("alignment"), QStringLiteral("center")},
        {QStringLiteral("dynamic"), false},
        {QStringLiteral("visibilityMode"), QStringLiteral("always")},
        {QStringLiteral("visible"), true},
    };
    record.insert(own);
    return record;
}
}

class PlasmaPanelAdapterTest final : public QObject
{
    Q_OBJECT

private slots:
    void roomIsDecidedAgainOnlyForAnAlwaysVisiblePanel();
    void edgesOfPlasmasOwnPanelsLeaveOutArchDocks();
    void aScreenIsFoundInPlasmasOwnOrder();
    void everyPlacementNamesPlasmasScreen();
    void edgeScriptsUseSupportedProperties_data();
    void edgeScriptsUseSupportedProperties();
    void appliesAndReadsBackEveryField();
    void mapsVerticalAlignment_data();
    void mapsVerticalAlignment();
    void mapsGeometryModes_data();
    void mapsGeometryModes();
    void fixedLengthUsesCustomBoundsDespiteContentLayout();
    void growingPanelIsAskedForItsTwoLimits();
    void aThickerPanelStaysUntilItsDecorationIsKnown();
    void aThicknessDraggedOnAGrownPanelIsReadAsTheOneSet_data();
    void aThicknessDraggedOnAGrownPanelIsReadAsTheOneSet();
    void reportsUnsupportedAndRollsBack();
    void reportsReadbackMismatchAndRollsBack();
    void rollsBackWhenPersistenceFails();
    void reportsRollbackFailurePrecisely();
    void stopsBeforeMutationWhenOwnershipIsDenied();
    void reportsMissingContainmentForEveryField();
    void reportsScriptFailureBeforeMutation();
    void rejectsInvalidRequestsWithoutExecuting();
    void escapesOwnershipValuesInEveryScript();
    void appliesAndReadsBackVisibilityState();
    void reportsUnsupportedVisibilityBeforeMutation();
    void rollsBackVisibilityReadbackMismatch();
    void rollsBackVisibilityWhenPersistenceFails();
    void reportsVisibilityRollbackFailurePrecisely();
    void stopsVisibilityMutationWhenOwnershipIsDenied();
    void rejectsInvalidVisibilityRequestsWithoutExecuting();
    void escapesVisibilityOwnershipValuesInEveryScript();
    void movesAPanelOffItsGoneScreenFirst();
    void leavesAPanelAloneWhileNoScreenIsThere();
    void neverMovesAPanelToAScreenPlasmaLacks();
    void leavesVisibilityAloneWhileTheScreenIsGone();
    void asksForTheScreenBeforeStoredSettings();
    void everyPlasmaScriptAsksForTheScreen();
    void readsWhatPlasmaHoldsWithoutChangingIt();
    void takesWhatPlasmaEditsChanged();
    void readsWherePlasmaHoldsThePanelAlongItsEdge_data();
    void readsWherePlasmaHoldsThePanelAlongItsEdge();
    void shownLengthIsPlasmasOwnSum_data();
    void shownLengthIsPlasmasOwnSum();
    void takesThePlaceAndLengthPlasmaShows_data();
    void takesThePlaceAndLengthPlasmaShows();
    void takesALengthOnlyWhereTheLimitsShowAnother_data();
    void takesALengthOnlyWhereTheLimitsShowAnother();
    void plasmaStandInFollowsPlasmasRuler_data();
    void plasmaStandInFollowsPlasmasRuler();
    void placesAPanelWhoseLowerLimitPlasmaTookBelowZero();
    void placesAPanelPlasmaHeldPastTheCorner();
    void readsAHeldValueAmongTheFailureAnswersAsAValue();

};

void PlasmaPanelAdapterTest::edgeScriptsUseSupportedProperties_data()
{
    QTest::addColumn<int>("edge");
    QTest::addColumn<QString>("propertyValue");

    using ArchDock::NativePanelEdge;
    QTest::newRow("top") << static_cast<int>(NativePanelEdge::Top) << QStringLiteral("top");
    QTest::newRow("bottom") << static_cast<int>(NativePanelEdge::Bottom)
                            << QStringLiteral("bottom");
    QTest::newRow("left") << static_cast<int>(NativePanelEdge::Left) << QStringLiteral("left");
    QTest::newRow("right") << static_cast<int>(NativePanelEdge::Right) << QStringLiteral("right");
}

void PlasmaPanelAdapterTest::edgeScriptsUseSupportedProperties()
{
    QFETCH(int, edge);
    QFETCH(QString, propertyValue);

    ArchDock::NativePanelPlacement placement;
    placement.edge = static_cast<ArchDock::NativePanelEdge>(edge);
    FakePlasmaHost host;
    const ArchDock::PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const ArchDock::PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);

    QVERIFY(result.success());
    QCOMPARE(host.scripts.size(), 27);
    QVERIFY(host.scripts.at(9).contains(
        QStringLiteral("panel.location = '%1';").arg(propertyValue)));
    QCOMPARE(result.hostState.value(QStringLiteral("edge")).toString(), propertyValue);
}

void PlasmaPanelAdapterTest::appliesAndReadsBackEveryField()
{
    using namespace ArchDock;

    NativePanelPlacement placement;
    placement.edge = NativePanelEdge::Top;
    placement.screen.fallbackIndex = 2;
    placement.alignment = NativePanelAlignment::End;
    placement.offset = 37;

    FakePlasmaHost host;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);

    QVERIFY(result.ownershipVerified);
    QVERIFY(result.success());
    QVERIFY(result.allApplied());
    QVERIFY(!result.hasUnsupported());
    QCOMPARE(result.status, QStringLiteral("applied"));
    QVERIFY(result.errorCode.isEmpty());
    QCOMPARE(result.fields.size(), 9);
    QCOMPARE(result.fields.at(0).requestedValue, QStringLiteral("top"));
    QCOMPARE(result.fields.at(1).requestedValue, QStringLiteral("2"));
    QCOMPARE(result.fields.at(2).requestedValue, QStringLiteral("end"));
    QCOMPARE(result.fields.at(3).requestedValue, QStringLiteral("37"));
    QCOMPARE(result.fields.at(4).requestedValue, QStringLiteral("76"));
    QCOMPARE(result.fields.at(5).requestedValue, QStringLiteral("720"));
    QCOMPARE(result.fields.at(6).requestedValue, QStringLiteral("720"));
    QCOMPARE(result.fields.at(7).requestedValue, QStringLiteral("720"));
    QCOMPARE(result.fields.at(8).requestedValue, QStringLiteral("fixed"));
    QVERIFY(host.scripts.at(10).contains(QStringLiteral("panel.screen = 2;")));
    QVERIFY(host.scripts.at(11).contains(QStringLiteral("panel.alignment = 'right';")));
    QVERIFY(host.scripts.at(12).contains(QStringLiteral("panel.offset = 37;")));
    QCOMPARE(result.hostState.value(QStringLiteral("screen")).toString(), QStringLiteral("2"));
    QCOMPARE(result.hostState.value(QStringLiteral("alignment")).toString(), QStringLiteral("end"));

    const QVariantMap structured = result.toVariantMap();
    QVERIFY(structured.value(QStringLiteral("success")).toBool());
    QCOMPARE(structured.value(QStringLiteral("requested")).toMap().size(), 9);
    QCOMPARE(structured.value(QStringLiteral("applied")).toMap().size(), 9);
    QVERIFY(structured.value(QStringLiteral("unsupported")).toList().isEmpty());
    QVERIFY(structured.value(QStringLiteral("failed")).toList().isEmpty());
}

void PlasmaPanelAdapterTest::mapsVerticalAlignment_data()
{
    QTest::addColumn<int>("alignment");
    QTest::addColumn<QString>("propertyValue");
    QTest::addColumn<QString>("logicalValue");

    using ArchDock::NativePanelAlignment;
    QTest::newRow("start-is-top") << static_cast<int>(NativePanelAlignment::Start)
                                  << QStringLiteral("right") << QStringLiteral("start");
    QTest::newRow("center") << static_cast<int>(NativePanelAlignment::Center)
                            << QStringLiteral("center") << QStringLiteral("center");
    QTest::newRow("end-is-bottom") << static_cast<int>(NativePanelAlignment::End)
                                   << QStringLiteral("left") << QStringLiteral("end");
}

void PlasmaPanelAdapterTest::mapsVerticalAlignment()
{
    QFETCH(int, alignment);
    QFETCH(QString, propertyValue);
    QFETCH(QString, logicalValue);

    ArchDock::NativePanelPlacement placement;
    placement.edge = ArchDock::NativePanelEdge::Left;
    placement.alignment = static_cast<ArchDock::NativePanelAlignment>(alignment);
    FakePlasmaHost host;
    const ArchDock::PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const ArchDock::PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);

    QVERIFY(result.success());
    QVERIFY(host.scripts.at(11).contains(
        QStringLiteral("panel.alignment = '%1';").arg(propertyValue)));
    QCOMPARE(result.hostState.value(QStringLiteral("alignment")).toString(), logicalValue);
}

void PlasmaPanelAdapterTest::mapsGeometryModes_data()
{
    QTest::addColumn<int>("mode");
    QTest::addColumn<QString>("plasmaMode");
    QTest::addColumn<int>("operationCount");

    using ArchDock::NativePanelLengthMode;
    QTest::newRow("fit") << static_cast<int>(NativePanelLengthMode::Fit)
                         << QStringLiteral("fit") << 8;
    QTest::newRow("fixed") << static_cast<int>(NativePanelLengthMode::Fixed)
                           << QStringLiteral("custom") << 9;
    QTest::newRow("fill") << static_cast<int>(NativePanelLengthMode::Fill)
                          << QStringLiteral("fill") << 8;
}

void PlasmaPanelAdapterTest::mapsGeometryModes()
{
    QFETCH(int, mode);
    QFETCH(QString, plasmaMode);
    QFETCH(int, operationCount);

    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.thickness = 88;
    placement.lengthMode = static_cast<NativePanelLengthMode>(mode);
    placement.minimumLength = 120;
    placement.maximumLength = 840;
    placement.fixedLength = 640;

    FakePlasmaHost host;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);

    QVERIFY(result.success());
    QCOMPARE(host.scripts.size(), operationCount * 3);
    QVERIFY(host.scripts.at(operationCount + 4).contains(QStringLiteral("panel.height = 88;")));
    QVERIFY(std::any_of(
        host.scripts.cbegin() + operationCount,
        host.scripts.cbegin() + (operationCount * 2),
        [&plasmaMode](const QString &script)
        {
            return script.contains(
                QStringLiteral("panel.lengthMode = '%1';").arg(plasmaMode));
        }));
    QCOMPARE(result.hostState.value(QStringLiteral("height")).toString(), QStringLiteral("88"));
}

void PlasmaPanelAdapterTest::fixedLengthUsesCustomBoundsDespiteContentLayout()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.lengthMode = NativePanelLengthMode::Fixed;
    placement.fixedLength = 320;
    FakePlasmaHost host;
    host.coerceFirstMutationProperty = QStringLiteral("length");
    host.coercedValue = 174;
    const auto result = fixtureAdapter(&host).applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);
    QVERIFY(result.success());
    QCOMPARE(host.values.value(QStringLiteral("length")), 174);
    QCOMPARE(result.hostState.value(QStringLiteral("fixedLength")).toString(),
             QStringLiteral("320"));

    FakePlasmaHost constrained;
    constrained.coerceFirstMutationProperty = QStringLiteral("minimumLength");
    constrained.coercedValue = 160;
    const auto mismatch = fixtureAdapter(&constrained).applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);
    QVERIFY(!mismatch.success());
    QVERIFY(mismatch.rollbackSucceeded);
}

// A panel that grows with its icons is asked for Plasma's Custom and its two
// length limits, never for a length of its own: Plasma then shows it as long
// as its icons need between the two. Its offset goes first, then the longer
// limit before the shorter, as Plasma's setters push each other. The length
// Plasma binds to the icons is neither set nor read back.
void PlasmaPanelAdapterTest::growingPanelIsAskedForItsTwoLimits()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.lengthMode = NativePanelLengthMode::Fixed;
    placement.growsWithContent = true;
    placement.offset = 8;
    placement.fixedLength = 600;
    placement.minimumLength = 600;
    placement.maximumLength = 784;
    FakePlasmaHost host;
    host.values.insert(QStringLiteral("length"), 900);
    const PlasmaPanelPlacementApplyResult result = fixtureAdapter(&host).applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);

    QVERIFY(result.success());
    QCOMPARE(host.scripts.size(), 8 * 3);
    // Every script first opens Arch Dock's own settings group to check the
    // panel is Arch Dock's: that is not a value written.
    static const QRegularExpression setting(QStringLiteral("panel\\.(\\w+) = "));
    QStringList written;
    for (const QString &script : std::as_const(host.scripts))
    {
        QRegularExpressionMatchIterator match = setting.globalMatch(script);
        while (match.hasNext())
        {
            const QString property = match.next().captured(1);
            if (property != QLatin1String("currentConfigGroup"))
                written.append(property);
        }
    }
    QCOMPARE(written,
             QStringList({"location", "screen", "alignment", "offset", "height", "maximumLength",
                          "minimumLength", "lengthMode"}));
    QCOMPARE(host.values.value(QStringLiteral("maximumLength")), 784);
    QCOMPARE(host.values.value(QStringLiteral("minimumLength")), 600);
    QCOMPARE(host.values.value(QStringLiteral("length")), 900);
    const QVariantMap requested = result.toVariantMap().value(QStringLiteral("requested")).toMap();
    QCOMPARE(requested.value(QStringLiteral("maximumLength")).toInt(), 784);
    QCOMPARE(requested.value(QStringLiteral("minimumLength")).toInt(), 600);
    QVERIFY(!requested.contains(QStringLiteral("fixedLength")));
}

// While it is not known how thick a panel's decoration needs it, a panel
// Plasma holds thicker than the thickness set stays as thick, a thinner one
// is given that thickness, and a placement that fails puts back only what it
// changed.
void PlasmaPanelAdapterTest::aThickerPanelStaysUntilItsDecorationIsKnown()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.thickness = 76;
    placement.thickerStays = true;
    const auto applied = [&placement](FakePlasmaHost &host)
    {
        return fixtureAdapter(&host).applyPlacement(
            42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);
    };
    FakePlasmaHost thicker;
    thicker.values.insert(QStringLiteral("height"), 148);
    QVERIFY(applied(thicker).success());
    QCOMPARE(thicker.values.value(QStringLiteral("height")), 148);

    FakePlasmaHost thinner;
    thinner.values.insert(QStringLiteral("height"), 60);
    QVERIFY(applied(thinner).success());
    QCOMPARE(thinner.values.value(QStringLiteral("height")), 76);

    for (const int held : {148, 60})
    {
        FakePlasmaHost failing;
        failing.values.insert(QStringLiteral("height"), held);
        failing.coerceFirstMutationProperty = QStringLiteral("minimumLength");
        failing.coercedValue = placement.minimumLength + 1;
        const PlasmaPanelPlacementApplyResult result = applied(failing);
        QVERIFY(!result.success());
        QVERIFY(result.rollbackSucceeded);
        QCOMPARE(failing.values.value(QStringLiteral("height")), held);
    }

    // Known, the thickness asked for is given to a thicker panel too.
    placement.thickerStays = false;
    QVERIFY(applied(thicker).success());
    QCOMPARE(thicker.values.value(QStringLiteral("height")), 76);
}

// A panel its decoration makes thicker than set, dragged in Plasma's edit
// mode: the thickness set for it changes so that its icons, and with them
// its decoration, grow or shrink by as much as the panel was dragged.
void PlasmaPanelAdapterTest::aThicknessDraggedOnAGrownPanelIsReadAsTheOneSet_data()
{
    QTest::addColumn<QVariantMap>("own");
    QTest::addColumn<int>("shown");
    QTest::addColumn<int>("dragged");
    QTest::addColumn<int>("set");
    const QVariantMap filling{{QStringLiteral("iconSize"), 52}};
    const QVariantMap small{{QStringLiteral("iconSize"), 32}};
    QTest::newRow("not moved") << filling << 148 << 148 << 76;
    QTest::newRow("thicker, icons filling it") << filling << 148 << 185 << 89;
    QTest::newRow("thinner, icons filling it") << filling << 148 << 100 << 59;
    QTest::newRow("thicker, smaller icons") << small << 148 << 185 << 95;
    QTest::newRow("no thicker than set") << filling << 76 << 90 << 90;
    QTest::newRow("on a side edge") << QVariantMap{{QStringLiteral("edge"), QStringLiteral("left")},
                                                    {QStringLiteral("width"), 76},
                                                    {QStringLiteral("height"), 600},
                                                    {QStringLiteral("iconSize"), 52}}
                                    << 148 << 185 << 89;
}

void PlasmaPanelAdapterTest::aThicknessDraggedOnAGrownPanelIsReadAsTheOneSet()
{
    QFETCH(QVariantMap, own);
    QFETCH(int, shown);
    QFETCH(int, dragged);
    QTEST(ArchDock::thicknessSetByDrag(panelOnTheBottom(own), shown, dragged), "set");
}

void PlasmaPanelAdapterTest::reportsUnsupportedAndRollsBack()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.edge = NativePanelEdge::Top;
    placement.offset = 17;

    FakePlasmaHost host;
    host.unsupported.insert(QStringLiteral("height"));
    const QMap<QString, int> original = host.values;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);

    QVERIFY(!result.success());
    QVERIFY(result.hasUnsupported());
    QCOMPARE(result.status, QStringLiteral("rolled-back"));
    QCOMPARE(result.errorCode, QStringLiteral("property-unsupported"));
    QVERIFY(result.rollbackAttempted);
    QVERIFY(result.rollbackSucceeded);
    QCOMPARE(result.fields.at(4).status, PlasmaPanelApplyStatus::Unsupported);
    QCOMPARE(result.fields.at(4).failure, PlasmaPanelApplyFailure::PropertyUnsupported);
    QCOMPARE(host.values, original);
    QCOMPARE(result.hostState.value(QStringLiteral("edge")).toString(), QStringLiteral("bottom"));
    QCOMPARE(result.toVariantMap().value(QStringLiteral("unsupported")).toList().size(), 1);
}

void PlasmaPanelAdapterTest::reportsReadbackMismatchAndRollsBack()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.edge = NativePanelEdge::Top;

    FakePlasmaHost host;
    host.coerceFirstMutationProperty = QStringLiteral("height");
    host.coercedValue = 77;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);

    QCOMPARE(result.status, QStringLiteral("rolled-back"));
    QCOMPARE(result.errorCode, QStringLiteral("readback-mismatch"));
    QVERIFY(result.rollbackSucceeded);
    QCOMPARE(result.fields.at(4).status, PlasmaPanelApplyStatus::Failed);
    QCOMPARE(result.fields.at(4).failure, PlasmaPanelApplyFailure::ReadbackMismatch);
    QVERIFY(result.fields.at(4).actualValue.has_value());
    QCOMPARE(*result.fields.at(4).actualValue, QStringLiteral("77"));
    QVERIFY(result.fields.at(4).hostValue.has_value());
    QCOMPARE(*result.fields.at(4).hostValue, QStringLiteral("76"));
}

void PlasmaPanelAdapterTest::rollsBackWhenPersistenceFails()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.edge = NativePanelEdge::Top;
    placement.screen.fallbackIndex = 2;

    FakePlasmaHost host;
    const QMap<QString, int> original = host.values;
    bool persistenceCalled = false;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42,
        QStringLiteral("panel-1"),
        QStringLiteral("owner-1"),
        placement,
        [&persistenceCalled]
        {
            persistenceCalled = true;
            return false;
        });

    QVERIFY(persistenceCalled);
    QVERIFY(!result.success());
    QCOMPARE(result.status, QStringLiteral("rolled-back"));
    QCOMPARE(result.errorCode, QStringLiteral("persistence-failed"));
    QVERIFY(result.allApplied());
    QVERIFY(result.rollbackAttempted);
    QVERIFY(result.rollbackSucceeded);
    QCOMPARE(host.values, original);
    QCOMPARE(result.hostState.value(QStringLiteral("screen")).toString(), QStringLiteral("0"));
}

void PlasmaPanelAdapterTest::reportsRollbackFailurePrecisely()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.edge = NativePanelEdge::Top;

    FakePlasmaHost host;
    host.coerceFirstMutationProperty = QStringLiteral("height");
    host.coercedValue = 77;
    host.failRollbackProperty = QStringLiteral("height");
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);

    QCOMPARE(result.status, QStringLiteral("rollback-failed"));
    QVERIFY(result.rollbackAttempted);
    QVERIFY(!result.rollbackSucceeded);
    QCOMPARE(result.rollbackErrorCode, QStringLiteral("script-failure"));
}

void PlasmaPanelAdapterTest::stopsBeforeMutationWhenOwnershipIsDenied()
{
    using namespace ArchDock;
    FakePlasmaHost host;
    host.forcedReplies.append(-1001);
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("wrong-owner"), {});

    QVERIFY(!result.ownershipVerified);
    QCOMPARE(host.scripts.size(), 1);
    QVERIFY(host.mutationCounts.isEmpty());
    QCOMPARE(result.fields.size(), 9);
    for (const PlasmaPanelFieldResult &field : result.fields)
    {
        QCOMPARE(field.status, PlasmaPanelApplyStatus::Failed);
        QCOMPARE(field.failure, PlasmaPanelApplyFailure::OwnershipDenied);
    }
}

void PlasmaPanelAdapterTest::reportsMissingContainmentForEveryField()
{
    using namespace ArchDock;
    FakePlasmaHost host;
    host.forcedReplies.append(-1000);
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), {});

    QCOMPARE(host.scripts.size(), 1);
    for (const PlasmaPanelFieldResult &field : result.fields)
    {
        QCOMPARE(field.failure, PlasmaPanelApplyFailure::ContainmentMissing);
    }
}

void PlasmaPanelAdapterTest::reportsScriptFailureBeforeMutation()
{
    using namespace ArchDock;
    FakePlasmaHost host;
    host.forcedReplies.append(std::nullopt);
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), {});

    QCOMPARE(host.scripts.size(), 1);
    QVERIFY(host.mutationCounts.isEmpty());
    QVERIFY(!result.ownershipVerified);
    QCOMPARE(result.errorCode, QStringLiteral("script-failure"));
    for (const PlasmaPanelFieldResult &field : result.fields)
    {
        QCOMPARE(field.failure, PlasmaPanelApplyFailure::ScriptFailure);
    }
}

void PlasmaPanelAdapterTest::rejectsInvalidRequestsWithoutExecuting()
{
    using namespace ArchDock;
    FakePlasmaHost host;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(-1, {}, {}, {});

    QVERIFY(host.scripts.isEmpty());
    QCOMPARE(result.errorCode, QStringLiteral("invalid-request"));
    QCOMPARE(result.fields.size(), 9);
    for (const PlasmaPanelFieldResult &field : result.fields)
    {
        QCOMPARE(field.failure, PlasmaPanelApplyFailure::InvalidRequest);
    }
}

void PlasmaPanelAdapterTest::escapesOwnershipValuesInEveryScript()
{
    using namespace ArchDock;
    const QString panelId = QStringLiteral("panel-'") + QLatin1Char('\\') +
        QStringLiteral("line\nnext") + QChar(0x2028) + QStringLiteral("id");
    const QString token = QStringLiteral("owner-'") + QLatin1Char('\\') +
        QStringLiteral("line\rnext") + QChar(0x2029) + QStringLiteral("token");
    FakePlasmaHost host;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(42, panelId, token, {});

    QVERIFY(result.success());
    QCOMPARE(host.scripts.size(), 27);
    for (const QString &script : host.scripts)
    {
        QVERIFY(script.contains(QStringLiteral("var panel = panelById(42);")));
        QVERIFY(script.contains(QStringLiteral("panel.readConfig('ownerToken', '')")));
        QVERIFY(script.contains(QStringLiteral("panel.readConfig('panelId', '')")));
        QVERIFY(script.contains(QStringLiteral("panel-\\'\\\\line\\nnext\\u2028id")));
        QVERIFY(script.contains(QStringLiteral("owner-\\'\\\\line\\rnext\\u2029token")));
        QVERIFY(!script.contains(panelId));
        QVERIFY(!script.contains(token));
    }
}

void PlasmaPanelAdapterTest::appliesAndReadsBackVisibilityState()
{
    using namespace ArchDock;

    FakePlasmaHost host;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelVisibilityApplyResult result = adapter.applyVisibility(
        42,
        QStringLiteral("panel-1"),
        QStringLiteral("owner-1"),
        PlasmaPanelHidingMode::DodgeWindows,
        true);

    QVERIFY(result.success());
    QVERIFY(result.ownershipVerified);
    QCOMPARE(result.status, QStringLiteral("applied"));
    QVERIFY(result.errorCode.isEmpty());
    QCOMPARE(result.requestedHostMode, QStringLiteral("dodgewindows"));
    QVERIFY(result.requestedTemporaryHidden);
    QVERIFY(result.actualHostMode.has_value());
    QVERIFY(result.actualTemporaryHidden.has_value());
    QCOMPARE(*result.actualHostMode, QStringLiteral("dodgewindows"));
    QCOMPARE(*result.actualTemporaryHidden, true);
    QCOMPARE(host.values.value(QStringLiteral("hiding")), 2);
    QCOMPARE(host.values.value(QStringLiteral("temporaryHidden")), 1);
    QCOMPARE(host.scripts.size(), 3);

    const QVariantMap structured = result.toVariantMap();
    QVERIFY(structured.value(QStringLiteral("success")).toBool());
    QCOMPARE(structured.value(QStringLiteral("requested")).toMap()
                 .value(QStringLiteral("hostMode")).toString(),
             QStringLiteral("dodgewindows"));
    QCOMPARE(structured.value(QStringLiteral("hostState")).toMap()
                 .value(QStringLiteral("temporaryHidden")).toBool(),
             true);
}

void PlasmaPanelAdapterTest::reportsUnsupportedVisibilityBeforeMutation()
{
    using namespace ArchDock;

    FakePlasmaHost host;
    host.unsupported.insert(QStringLiteral("hiding"));
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelVisibilityApplyResult result = adapter.applyVisibility(
        42,
        QStringLiteral("panel-1"),
        QStringLiteral("owner-1"),
        PlasmaPanelHidingMode::AutoHide,
        false);

    QVERIFY(!result.success());
    QVERIFY(result.ownershipVerified);
    QCOMPARE(result.errorCode, QStringLiteral("property-unsupported"));
    QCOMPARE(host.scripts.size(), 1);
    QVERIFY(host.mutationCounts.isEmpty());
}

void PlasmaPanelAdapterTest::rollsBackVisibilityReadbackMismatch()
{
    using namespace ArchDock;

    FakePlasmaHost host;
    host.coerceFirstMutationProperty = QStringLiteral("hiding");
    host.coercedValue = 0;
    const QMap<QString, int> original = host.values;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelVisibilityApplyResult result = adapter.applyVisibility(
        42,
        QStringLiteral("panel-1"),
        QStringLiteral("owner-1"),
        PlasmaPanelHidingMode::AutoHide,
        true);

    QVERIFY(!result.success());
    QCOMPARE(result.status, QStringLiteral("rolled-back"));
    QCOMPARE(result.errorCode, QStringLiteral("readback-mismatch"));
    QVERIFY(result.rollbackAttempted);
    QVERIFY(result.rollbackSucceeded);
    QCOMPARE(host.values, original);
    QCOMPARE(*result.actualHostMode, QStringLiteral("none"));
    QCOMPARE(*result.actualTemporaryHidden, false);
}

void PlasmaPanelAdapterTest::rollsBackVisibilityWhenPersistenceFails()
{
    using namespace ArchDock;

    FakePlasmaHost host;
    const QMap<QString, int> original = host.values;
    bool persistenceCalled = false;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelVisibilityApplyResult result = adapter.applyVisibility(
        42,
        QStringLiteral("panel-1"),
        QStringLiteral("owner-1"),
        PlasmaPanelHidingMode::AutoHide,
        false,
        [&persistenceCalled]
        {
            persistenceCalled = true;
            return false;
        });

    QVERIFY(persistenceCalled);
    QCOMPARE(result.status, QStringLiteral("rolled-back"));
    QCOMPARE(result.errorCode, QStringLiteral("persistence-failed"));
    QVERIFY(result.rollbackSucceeded);
    QCOMPARE(host.values, original);
}

void PlasmaPanelAdapterTest::reportsVisibilityRollbackFailurePrecisely()
{
    using namespace ArchDock;

    FakePlasmaHost host;
    host.coerceFirstMutationProperty = QStringLiteral("hiding");
    host.coercedValue = 0;
    host.failRollbackProperty = QStringLiteral("hiding");
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelVisibilityApplyResult result = adapter.applyVisibility(
        42,
        QStringLiteral("panel-1"),
        QStringLiteral("owner-1"),
        PlasmaPanelHidingMode::AutoHide,
        false);

    QCOMPARE(result.status, QStringLiteral("rollback-failed"));
    QVERIFY(result.rollbackAttempted);
    QVERIFY(!result.rollbackSucceeded);
    QCOMPARE(result.rollbackErrorCode, QStringLiteral("script-failure"));
}

void PlasmaPanelAdapterTest::stopsVisibilityMutationWhenOwnershipIsDenied()
{
    using namespace ArchDock;

    FakePlasmaHost host;
    host.forcedReplies.append(-1001);
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelVisibilityApplyResult result = adapter.applyVisibility(
        42,
        QStringLiteral("panel-1"),
        QStringLiteral("wrong-owner"),
        PlasmaPanelHidingMode::AutoHide,
        false);

    QVERIFY(!result.ownershipVerified);
    QCOMPARE(result.errorCode, QStringLiteral("ownership-denied"));
    QCOMPARE(host.scripts.size(), 1);
    QVERIFY(host.mutationCounts.isEmpty());
}

void PlasmaPanelAdapterTest::rejectsInvalidVisibilityRequestsWithoutExecuting()
{
    using namespace ArchDock;

    FakePlasmaHost host;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelVisibilityApplyResult result = adapter.applyVisibility(
        -1, {}, {}, PlasmaPanelHidingMode::None, false);

    QCOMPARE(result.errorCode, QStringLiteral("invalid-request"));
    QVERIFY(host.scripts.isEmpty());
}

void PlasmaPanelAdapterTest::escapesVisibilityOwnershipValuesInEveryScript()
{
    using namespace ArchDock;

    const QString panelId = QStringLiteral("panel-'") + QLatin1Char('\\') +
        QStringLiteral("line\nnext") + QChar(0x2028) + QStringLiteral("id");
    const QString token = QStringLiteral("owner-'") + QLatin1Char('\\') +
        QStringLiteral("line\rnext") + QChar(0x2029) + QStringLiteral("token");
    FakePlasmaHost host;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelVisibilityApplyResult result = adapter.applyVisibility(
        42, panelId, token, PlasmaPanelHidingMode::AutoHide, false);

    QVERIFY(result.success());
    QCOMPARE(host.scripts.size(), 3);
    for (const QString &script : host.scripts)
    {
        QVERIFY(script.contains(QStringLiteral("var panel = panelById(42);")));
        QVERIFY(script.contains(QStringLiteral("panel.readConfig('ownerToken', '')")));
        QVERIFY(script.contains(QStringLiteral("panel.readConfig('panelId', '')")));
        QVERIFY(script.contains(QStringLiteral("panel-\\'\\\\line\\nnext\\u2028id")));
        QVERIFY(script.contains(QStringLiteral("owner-\\'\\\\line\\rnext\\u2029token")));
        QVERIFY(!script.contains(panelId));
        QVERIFY(!script.contains(token));
    }
}

// While its screen is switched off Plasma keeps a panel without a window and
// reads its stored settings through that screen, which crashes it. The panel
// is first moved to the screen it falls back to, with nothing stored read,
// and placed there as asked.
void PlasmaPanelAdapterTest::movesAPanelOffItsGoneScreenFirst()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.edge = NativePanelEdge::Top;
    placement.screen.fallbackIndex = 0;
    placement.alignment = NativePanelAlignment::End;
    placement.offset = 37;

    FakePlasmaHost host;
    host.values[QStringLiteral("screen")] = 1;
    host.screenCount = 1;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);

    QVERIFY(result.success());
    QCOMPARE(host.values.value(QStringLiteral("screen")), 0);
    QCOMPARE(host.values.value(QStringLiteral("offset")), 37);
    // Its edge and screen read, then its alignment, which stopped; then the
    // move, before anything else changed.
    QVERIFY(host.scripts.size() > 4);
    QVERIFY(host.scripts.at(3).contains(QStringLiteral("panel.screen = 0;")));
    for (qsizetype index = 0; index < 3; ++index)
        QVERIFY(!host.scripts.at(index).contains(QStringLiteral(" = '")));
}

// With no screen to go to, nothing is read or changed - not even its screen
// - and the placement waits for the screen to come back.
void PlasmaPanelAdapterTest::leavesAPanelAloneWhileNoScreenIsThere()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.edge = NativePanelEdge::Top;
    placement.screen.fallbackIndex = 1;
    placement.alignment = NativePanelAlignment::End;
    placement.offset = 37;

    FakePlasmaHost host;
    host.values[QStringLiteral("screen")] = 2;
    host.screenCount = 1;
    QMap<QString, int> before = host.values;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);

    QVERIFY(!result.success());
    QCOMPARE(result.errorCode, QStringLiteral("screen-unavailable"));
    QCOMPARE(result.fields.size(), 9);
    for (const PlasmaPanelFieldResult &field : result.fields)
    {
        QCOMPARE(field.status, PlasmaPanelApplyStatus::Failed);
        QCOMPARE(field.failure, PlasmaPanelApplyFailure::ScreenUnavailable);
    }
    // The move was asked for, to a screen that is not there either, and
    // refused.
    QVERIFY(host.mutationCounts.isEmpty());
    QCOMPARE(host.values, before);

    // Back on its screen, the same placement goes through.
    host.screenCount = 2;
    QVERIFY(adapter.applyPlacement(42, QStringLiteral("panel-1"), QStringLiteral("owner-1"),
                                   placement).success());
}

// A placement asking for a screen Plasma does not have (yet) leaves the
// panel where it stands: moved there, it would lose its window.
void PlasmaPanelAdapterTest::neverMovesAPanelToAScreenPlasmaLacks()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.edge = NativePanelEdge::Top;
    placement.screen.fallbackIndex = 3;
    placement.alignment = NativePanelAlignment::End;
    FakePlasmaHost host;
    host.screenCount = 2;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelPlacementApplyResult result = adapter.applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);
    QVERIFY(!result.success());
    QCOMPARE(result.fields.at(1).status, PlasmaPanelApplyStatus::Failed);
    // Asked for, refused, and the panel still on its own screen (put back
    // there with the rest when the placement failed).
    QVERIFY(std::any_of(host.scripts.cbegin(), host.scripts.cend(), [](const QString &script) {
        return script.contains(QStringLiteral("panel.screen = 3;"));
    }));
    QCOMPARE(host.values.value(QStringLiteral("screen")), 0);
}

void PlasmaPanelAdapterTest::leavesVisibilityAloneWhileTheScreenIsGone()
{
    using namespace ArchDock;
    FakePlasmaHost host;
    host.values[QStringLiteral("screen")] = 1;
    host.screenCount = 1;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const PlasmaPanelVisibilityApplyResult result = adapter.applyVisibility(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"),
        PlasmaPanelHidingMode::DodgeWindows, true);

    QVERIFY(!result.success());
    QVERIFY(host.mutationCounts.isEmpty());
    QCOMPARE(host.values.value(QStringLiteral("hiding")), 0);
    QCOMPARE(host.scripts.size(), 1);
}

// Every script that reads or sets a stored setting asks for the panel's
// screen before it, the way Plasma looks it up; the edge and the screen,
// read without them, do not.
void PlasmaPanelAdapterTest::asksForTheScreenBeforeStoredSettings()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.edge = NativePanelEdge::Top;
    placement.screen.fallbackIndex = 2;
    placement.alignment = NativePanelAlignment::End;
    placement.offset = 37;
    FakePlasmaHost host;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    QVERIFY(adapter.applyPlacement(42, QStringLiteral("panel-1"), QStringLiteral("owner-1"),
                                   placement).success());
    QVERIFY(adapter.applyVisibility(42, QStringLiteral("panel-1"), QStringLiteral("owner-1"),
                                    PlasmaPanelHidingMode::AutoHide, false).success());
    QCOMPARE(plasmaPanelScreenGone(),
             QStringLiteral("(!(screenCount > Math.max(Number(panel.screen), 0)))"));
    static const QRegularExpression stored(QStringLiteral(
        "panel\\.(alignment|offset|height|length|minimumLength|maximumLength|lengthMode|hiding"
        "|floating|floatingApplets|opacity)\\b"));
    int guarded = 0;
    for (const QString &script : std::as_const(host.scripts))
    {
        const QRegularExpressionMatch first = stored.match(script);
        const qsizetype check = script.indexOf(plasmaPanelScreenGone());
        if (!first.hasMatch())
        {
            QVERIFY2(check < 0, qPrintable(script));
            continue;
        }
        QVERIFY2(check >= 0 && check < first.capturedStart(), qPrintable(script));
        ++guarded;
    }
    QVERIFY(guarded >= 14);
}

// The same rule for every other Plasma script in Arch Dock's sources: a line
// of script that reads or sets a panel's stored setting has the screen check
// built into the same script nearby (the adapter's own scripts are checked
// above, as they run).
void PlasmaPanelAdapterTest::everyPlasmaScriptAsksForTheScreen()
{
    static const QRegularExpression stored(QStringLiteral(
        "\\b(panel|p)(\\.(alignment|offset|height|minimumLength|maximumLength|lengthMode|hiding"
        "|floating|floatingApplets|opacity)\\b|\\[keys\\[i\\]\\])"));
    static const QRegularExpression scriptText(QStringLiteral("\"|'"));
    QDirIterator files(QStringLiteral(ARCHDOCK_SOURCE_DIR "/src"), {QStringLiteral("*.cpp")},
                       QDir::Files, QDirIterator::Subdirectories);
    int sites = 0;
    while (files.hasNext())
    {
        const QString path = files.next();
        if (path.endsWith(QLatin1String("/integration/PlasmaPanelAdapter.cpp")))
            continue;
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
        bool rawScript = false;
        for (qsizetype index = 0; index < lines.size(); ++index)
        {
            const QString &line = lines.at(index);
            if (line.contains(QLatin1String("R\"JS(")))
                rawScript = true;
            const bool inScript = rawScript || line.contains(scriptText);
            if (line.contains(QLatin1String(")JS\"")))
                rawScript = false;
            if (!inScript || !line.contains(stored) || line.trimmed().startsWith(QLatin1String("//")))
                continue;
            bool guarded = false;
            for (qsizetype near = qMax<qsizetype>(0, index - 40);
                 near < qMin<qsizetype>(lines.size(), index + 40) && !guarded; ++near)
                guarded = lines.at(near).contains(QLatin1String("plasmaPanelScreenGone"));
            QVERIFY2(guarded, qPrintable(QStringLiteral("%1:%2: %3").arg(path).arg(index + 1).arg(line.trimmed())));
            ++sites;
        }
    }
    QVERIFY(sites >= 5);
}

// Where Plasma holds a panel, read with the scripts Arch Dock's own changes
// read back with and one for how long Plasma shows it, setting nothing;
// nothing when its edge, thickness or hiding cannot be read, its screen not
// known when that cannot.
void PlasmaPanelAdapterTest::readsWhatPlasmaHoldsWithoutChangingIt()
{
    using namespace ArchDock;
    FakePlasmaHost host;
    host.values[QStringLiteral("edge")] = 2;
    host.values[QStringLiteral("height")] = 92;
    host.values[QStringLiteral("hiding")] = 3;
    host.values[QStringLiteral("temporaryHidden")] = 1;
    host.values[QStringLiteral("screen")] = 1;
    const PlasmaPanelAdapter adapter = fixtureAdapter(&host);
    const std::optional<PlasmaPanelHostSettings> held =
        adapter.readHostSettings(42, QStringLiteral("panel-1"), QStringLiteral("owner-1"));
    QVERIFY(held.has_value());
    QCOMPARE(held->edge, QStringLiteral("left"));
    QCOMPARE(held->thickness, 92);
    // Windows go below, which Plasma's scripts name "none" (FakePlasmaHost
    // answers so), told apart by Plasma's stored panel settings.
    QCOMPARE(held->hiding, QStringLiteral("windowsgobelow"));
    QCOMPARE(held->screen, 1);
    QCOMPARE(host.scripts.size(), 10);
    QVERIFY(host.mutationCounts.isEmpty());
    // A call of writeConfig, not the check that Plasma offers it, and no
    // setting written into Plasma's stored ones either.
    static const QRegularExpression sets(QStringLiteral(
        "panel\\.(location|height|hiding|alignment|offset|length|minimumLength|maximumLength"
        "|lengthMode|screen) = |writeConfig\\(|writeEntry\\(|deleteEntry\\("));
    for (const QString &script : std::as_const(host.scripts))
    {
        QVERIFY2(!sets.match(script).hasMatch(), qPrintable(script));
    }

    // Not this panel's, gone, or a script failing: nothing, and no more is
    // asked.
    for (const int refusal : {-1001, -1000, -1003})
    {
        FakePlasmaHost refused;
        refused.forcedReplies.append(refusal);
        QVERIFY(!fixtureAdapter(&refused)
                     .readHostSettings(42, QStringLiteral("panel-1"), QStringLiteral("owner-1"))
                     .has_value());
        QCOMPARE(refused.scripts.size(), 1);
    }
    // A screen Plasma does not name: the rest, the screen not known.
    FakePlasmaHost unnamed;
    unnamed.unsupported.insert(QStringLiteral("screen"));
    const std::optional<PlasmaPanelHostSettings> unscreened =
        fixtureAdapter(&unnamed).readHostSettings(42, QStringLiteral("panel-1"), QStringLiteral("owner-1"));
    QVERIFY(unscreened.has_value());
    QCOMPARE(unscreened->edge, QStringLiteral("bottom"));
    QCOMPARE(unscreened->screen, -1);
    // Its screen gone, or a hiding Plasma does not have: nothing either.
    FakePlasmaHost gone;
    gone.values[QStringLiteral("screen")] = 1;
    gone.screenCount = 1;
    QVERIFY(!fixtureAdapter(&gone)
                 .readHostSettings(42, QStringLiteral("panel-1"), QStringLiteral("owner-1"))
                 .has_value());
    QVERIFY(gone.mutationCounts.isEmpty());
    FakePlasmaHost unknown;
    unknown.values[QStringLiteral("hiding")] = 4;
    QVERIFY(!fixtureAdapter(&unknown)
                 .readHostSettings(42, QStringLiteral("panel-1"), QStringLiteral("owner-1"))
                 .has_value());
    // Nothing is asked without a panel and its owner.
    FakePlasmaHost unasked;
    QVERIFY(!fixtureAdapter(&unasked)
                 .readHostSettings(-1, QStringLiteral("panel-1"), QStringLiteral("owner-1"))
                 .has_value());
    QVERIFY(!fixtureAdapter(&unasked)
                 .readHostSettings(42, QStringLiteral("panel-1"), QStringLiteral(" "))
                 .has_value());
    QVERIFY(unasked.scripts.isEmpty());
}

// What a panel takes from an editing in Plasma's own settings: each of the
// edge, thickness and hiding the editing changed, as the panel's settings
// name them; nothing the editing left as it was, nothing the panel already
// says, and no hiding it cannot have.
void PlasmaPanelAdapterTest::takesWhatPlasmaEditsChanged()
{
    using namespace ArchDock;
    const QVariantMap record{
        {QStringLiteral("edge"), QStringLiteral("bottom")},
        {QStringLiteral("width"), 720},
        {QStringLiteral("height"), 76},
        {QStringLiteral("visibilityMode"), QStringLiteral("cover")},
        {QStringLiteral("visible"), true},
    };
    // Hidden by Hide for maximized windows when the editing began.
    const PlasmaPanelHostSettings before{QStringLiteral("bottom"), 76, QStringLiteral("autohide")};
    const QStringList modes{QStringLiteral("always"), QStringLiteral("auto-hide"),
                            QStringLiteral("dodge"), QStringLiteral("cover")};
    // Arch Dock's usual offset, the same along every edge and at either
    // corner here.
    const auto usual = [](const QString &, const QString &) { return 8; };
    const auto taken = [&](const PlasmaPanelHostSettings &after, const QVariantMap &own = {})
    {
        QVariantMap panel = record;
        panel.insert(own);
        return settingsFromPlasmaEdit(panel, before, after, usual, modes, 48, 4096);
    };

    // Nothing changed: nothing taken, Arch Dock's own hiding included.
    QVERIFY(taken(before).isEmpty());
    // Moved along or across: the edge alone (the thickness Plasma kept is
    // not set again).
    QCOMPARE(taken({QStringLiteral("top"), 76, QStringLiteral("autohide")}),
             (QVariantMap{{QStringLiteral("edge"), QStringLiteral("top")}}));
    QCOMPARE(taken({QStringLiteral("left"), 76, QStringLiteral("autohide")}),
             (QVariantMap{{QStringLiteral("edge"), QStringLiteral("left")}}));
    // Moved across and made thicker: the thickness is a side panel's width.
    QCOMPARE(taken({QStringLiteral("left"), 92, QStringLiteral("autohide")}),
             (QVariantMap{{QStringLiteral("edge"), QStringLiteral("left")},
                          {QStringLiteral("width"), 92}}));
    // Made thinner where it stands: a bottom panel's height, no thinner than
    // a panel may be.
    QCOMPARE(taken({QStringLiteral("bottom"), 60, QStringLiteral("autohide")}),
             (QVariantMap{{QStringLiteral("height"), 60}}));
    QCOMPARE(taken({QStringLiteral("bottom"), 40, QStringLiteral("autohide")}),
             (QVariantMap{{QStringLiteral("height"), 48}}));
    // One as thin as a panel may be, made thinner still: nothing.
    QVERIFY(settingsFromPlasmaEdit(QVariantMap{{QStringLiteral("edge"), QStringLiteral("bottom")},
                                               {QStringLiteral("height"), 48},
                                               {QStringLiteral("visible"), true}},
                                   {QStringLiteral("bottom"), 48, QStringLiteral("none")},
                                   {QStringLiteral("bottom"), 30, QStringLiteral("none")}, usual, modes, 48, 4096)
                .isEmpty());
    // A side panel made thicker, or moved across to the bottom and so.
    const QVariantMap side{{QStringLiteral("edge"), QStringLiteral("left")},
                           {QStringLiteral("width"), 76},
                           {QStringLiteral("height"), 720},
                           {QStringLiteral("visible"), true}};
    const PlasmaPanelHostSettings onTheLeft{QStringLiteral("left"), 76, QStringLiteral("none")};
    QCOMPARE(settingsFromPlasmaEdit(side, onTheLeft, {QStringLiteral("left"), 90, QStringLiteral("none")}, usual, modes,
                                    48, 4096),
             (QVariantMap{{QStringLiteral("width"), 90}}));
    QCOMPARE(settingsFromPlasmaEdit(side, onTheLeft, {QStringLiteral("bottom"), 90, QStringLiteral("none")},
                                    usual, modes, 48, 4096),
             (QVariantMap{{QStringLiteral("edge"), QStringLiteral("bottom")},
                          {QStringLiteral("height"), 90}}));
    // Moved to another screen: the move goes back whole, its edge with it;
    // a thickness or hiding set with it is still taken. Screens not known
    // (-1) are not taken for a move.
    const PlasmaPanelHostSettings onTheFirst{QStringLiteral("bottom"), 76, QStringLiteral("autohide"), 0};
    QVERIFY(settingsFromPlasmaEdit(record, onTheFirst, {QStringLiteral("top"), 76, QStringLiteral("autohide"), 1},
                                   usual, modes, 48, 4096).isEmpty());
    QCOMPARE(settingsFromPlasmaEdit(record, onTheFirst, {QStringLiteral("top"), 90, QStringLiteral("none"), 1},
                                    usual, modes, 48, 4096),
             (QVariantMap{{QStringLiteral("height"), 90},
                          {QStringLiteral("visibilityMode"), QStringLiteral("always")}}));
    QCOMPARE(settingsFromPlasmaEdit(record, onTheFirst, {QStringLiteral("top"), 76, QStringLiteral("autohide"), 0},
                                    usual, modes, 48, 4096),
             (QVariantMap{{QStringLiteral("edge"), QStringLiteral("top")}}));
    QCOMPARE(settingsFromPlasmaEdit(record, onTheFirst, {QStringLiteral("top"), 76, QStringLiteral("autohide"), -1},
                                    usual, modes, 48, 4096),
             (QVariantMap{{QStringLiteral("edge"), QStringLiteral("top")}}));
    // Another hiding: the Visibility it stands for.
    QCOMPARE(taken({QStringLiteral("bottom"), 76, QStringLiteral("none")}),
             (QVariantMap{{QStringLiteral("visibilityMode"), QStringLiteral("always")}}));
    QCOMPARE(taken({QStringLiteral("bottom"), 76, QStringLiteral("dodgewindows")}),
             (QVariantMap{{QStringLiteral("visibilityMode"), QStringLiteral("dodge")}}));
    // Windows go below, which Arch Dock has no Visibility for, a switched-off
    // panel's hiding, and a Visibility the panel cannot have now: not taken.
    QVERIFY(taken({QStringLiteral("bottom"), 76, QStringLiteral("windowsgobelow")}).isEmpty());
    QVERIFY(taken({QStringLiteral("bottom"), 76, QStringLiteral("none")},
                  {{QStringLiteral("visible"), false}}).isEmpty());
    QVERIFY(settingsFromPlasmaEdit(record, before, {QStringLiteral("bottom"), 76, QStringLiteral("dodgewindows")},
                                   usual, {QStringLiteral("always")}, 48, 4096).isEmpty());
    // What the panel already says (Panel Studio set it meanwhile) is not set
    // again.
    QVERIFY(taken({QStringLiteral("top"), 60, QStringLiteral("none")},
                  {{QStringLiteral("edge"), QStringLiteral("top")},
                   {QStringLiteral("height"), 60},
                   {QStringLiteral("visibilityMode"), QStringLiteral("always")}}).isEmpty());
    // Plasma's hidings as Visibilities.
    QVERIFY(panelVisibilityModeForPlasmaHiding(QStringLiteral("none")) == PanelVisibilityMode::AlwaysVisible);
    QVERIFY(panelVisibilityModeForPlasmaHiding(QStringLiteral("autohide")) == PanelVisibilityMode::AutoHide);
    QVERIFY(panelVisibilityModeForPlasmaHiding(QStringLiteral("dodgewindows")) ==
            PanelVisibilityMode::DodgeActiveWindow);
    QVERIFY(!panelVisibilityModeForPlasmaHiding(QStringLiteral("windowsgobelow")));
    QVERIFY(!panelVisibilityModeForPlasmaHiding(QString()));
}

// Where along its edge Plasma holds a panel and how long it shows it, read
// with its edge, thickness and hiding: each value on its own, Plasma's names
// on the edge the panel is on (the left end of a side edge, where Plasma's
// "left" is, is its end), any offset and length limit Plasma holds, and a
// value Plasma cannot say left unknown without losing the others.
void PlasmaPanelAdapterTest::readsWherePlasmaHoldsThePanelAlongItsEdge_data()
{
    QTest::addColumn<QString>("field");
    QTest::addColumn<int>("edge");
    QTest::addColumn<int>("alignment");
    QTest::addColumn<int>("offset");
    QTest::addColumn<int>("lengthMode");
    QTest::addColumn<int>("lower");
    QTest::addColumn<int>("upper");
    QTest::addColumn<QString>("unsupported");
    QTest::addColumn<QString>("expected");

    QTest::newRow("alignment") << "alignment" << 1 << 0 << 100 << 1 << 720 << 720 << QString() << "start";
    QTest::newRow("alignment on a side edge") << "alignment" << 2 << 0 << 100 << 1 << 720 << 720 << QString()
                                              << "end";
    QTest::newRow("offset") << "offset" << 1 << 0 << 100 << 1 << 720 << 720 << QString() << "100";
    QTest::newRow("offset below zero") << "offset" << 1 << 0 << -8 << 1 << 720 << 720 << QString() << "-8";
    QTest::newRow("length mode") << "lengthMode" << 1 << 1 << 0 << 0 << 720 << 720 << QString() << "fit";
    QTest::newRow("shown length") << "shownLength" << 1 << 1 << 0 << 1 << 720 << 720 << QString() << "720";
    QTest::newRow("lower length limit") << "minimumLength" << 1 << 0 << 8 << 1 << 300 << 900 << QString()
                                        << "300";
    QTest::newRow("upper length limit") << "maximumLength" << 1 << 0 << 8 << 1 << 300 << 900 << QString()
                                        << "900";
    QTest::newRow("lower length limit below zero") << "minimumLength" << 1 << 1 << 0 << 1 << -320 << 7776
                                                   << QString() << "-320";
    QTest::newRow("the rest without the offset") << "alignment" << 1 << 0 << 100 << 1 << 720 << 720
                                                 << QStringLiteral("offset") << "start";
    QTest::newRow("the rest without the shown length") << "lengthMode" << 1 << 1 << 0 << 2 << 720 << 720
                                                       << QStringLiteral("shownLength") << "fill";
    QTest::newRow("the rest without the lower length limit") << "maximumLength" << 1 << 0 << 8 << 1 << 300
                                                             << 900 << QStringLiteral("minimumLength")
                                                             << "900";
}

void PlasmaPanelAdapterTest::readsWherePlasmaHoldsThePanelAlongItsEdge()
{
    using namespace ArchDock;
    QFETCH(QString, field);
    QFETCH(int, edge);
    QFETCH(int, alignment);
    QFETCH(int, offset);
    QFETCH(int, lengthMode);
    QFETCH(int, lower);
    QFETCH(int, upper);
    QFETCH(QString, unsupported);
    QFETCH(QString, expected);

    FakePlasmaHost host;
    host.values[QStringLiteral("edge")] = edge;
    host.values[QStringLiteral("alignment")] = alignment;
    host.values[QStringLiteral("offset")] = offset;
    host.values[QStringLiteral("lengthMode")] = lengthMode;
    host.values[QStringLiteral("minimumLength")] = lower;
    host.values[QStringLiteral("maximumLength")] = upper;
    if (!unsupported.isEmpty())
    {
        host.unsupported.insert(unsupported);
    }
    const std::optional<PlasmaPanelHostSettings> held =
        fixtureAdapter(&host).readHostSettings(42, QStringLiteral("panel-1"), QStringLiteral("owner-1"));
    QVERIFY(held.has_value());
    const auto number = [](const std::optional<int> &value)
    {
        return value ? QString::number(*value) : QString();
    };
    const QString read = field == QLatin1String("alignment") ? held->alignment
        : field == QLatin1String("offset")                    ? number(held->offset)
        : field == QLatin1String("lengthMode")                ? held->lengthMode
        : field == QLatin1String("minimumLength")             ? number(held->minimumLength)
        : field == QLatin1String("maximumLength")             ? number(held->maximumLength)
                                                              : number(held->shownLength);
    QCOMPARE(read, expected);
    QVERIFY(host.mutationCounts.isEmpty());
    // A value Plasma cannot say is not known; the edge, thickness and
    // hiding are read all the same.
    if (unsupported == QLatin1String("offset"))
    {
        QVERIFY(!held->offset.has_value());
    }
    if (unsupported == QLatin1String("shownLength"))
    {
        QVERIFY(!held->shownLength.has_value());
    }
    if (unsupported == QLatin1String("minimumLength"))
    {
        QVERIFY(!held->minimumLength.has_value());
    }
    QCOMPARE(held->thickness, 76);
}

// How long Plasma shows a panel, read by a script that does Plasma's own sum
// (PanelView::preferredSize, Plasma 6.8) with Plasma's own numbers: run here
// as Plasma's scripting runs it, on a 1920 x 1080 screen. Set, the panel's
// widgets and Plasma's floating gap (16 px) held between its two limits, the
// upper one stopping at the screen's end; fitting its content, the content
// and gap, no longer than the screen; filling it, the whole edge.
void PlasmaPanelAdapterTest::shownLengthIsPlasmasOwnSum_data()
{
    QTest::addColumn<QString>("location");
    QTest::addColumn<QString>("lengthMode");
    QTest::addColumn<int>("offset");
    QTest::addColumn<int>("length");
    QTest::addColumn<int>("minimum");
    QTest::addColumn<int>("maximum");
    QTest::addColumn<bool>("floating");
    QTest::addColumn<int>("shown");

    QTest::newRow("limits equal") << "bottom" << "custom" << 8 << 400 << 600 << 600 << true << 600;
    QTest::newRow("limits apart") << "bottom" << "custom" << 8 << 400 << 300 << 900 << true << 416;
    QTest::newRow("upper limit under the content") << "bottom" << "custom" << 8 << 400 << 300 << 350 << true
                                                   << 350;
    QTest::newRow("not floating") << "bottom" << "custom" << 8 << 400 << 300 << 900 << false << 400;
    QTest::newRow("past the screen's end") << "bottom" << "custom" << 1700 << 400 << 300 << 900 << true << 300;
    QTest::newRow("lower limit below zero") << "bottom" << "custom" << 0 << 400 << -320 << 7776 << true << 416;
    QTest::newRow("side edge") << "left" << "custom" << 8 << 400 << 300 << 1500 << true << 416;
    QTest::newRow("side edge, longer than the screen") << "right" << "custom" << 8 << 1200 << 300 << 1500
                                                       << true << 1072;
    QTest::newRow("fit content") << "top" << "fit" << 8 << 400 << 600 << 600 << true << 416;
    QTest::newRow("fit content, longer than the screen") << "bottom" << "fit" << 8 << 2400 << 600 << 600
                                                         << true << 1920;
    QTest::newRow("fill") << "left" << "fill" << 8 << 400 << 600 << 600 << true << 1080;
}

void PlasmaPanelAdapterTest::shownLengthIsPlasmasOwnSum()
{
    QFETCH(QString, location);
    QFETCH(QString, lengthMode);
    QFETCH(int, offset);
    QFETCH(int, length);
    QFETCH(int, minimum);
    QFETCH(int, maximum);
    QFETCH(bool, floating);
    QFETCH(int, shown);

    // The script, as Arch Dock sends it: the one that asks Plasma for the
    // screen's size.
    FakePlasmaHost host;
    (void)fixtureAdapter(&host).readHostSettings(42, QStringLiteral("panel-1"), QStringLiteral("owner-1"));
    QString script;
    for (const QString &sent : std::as_const(host.scripts))
    {
        if (sent.contains(QStringLiteral("screenGeometry(")))
        {
            script = sent;
        }
    }
    QVERIFY2(!script.isEmpty(), "no script reads how long Plasma shows the panel");

    // Plasma's scripting as far as the script meets it: the panel by its
    // id, Arch Dock's marks on it, its screen and that screen's size, and
    // print() for the answer.
    const auto plasmaWithLimits = [&](int lower, int upper)
    {
        return QStringLiteral(
            "var printed = '';"
            "function print(text) { printed = String(text); }"
            "var screenCount = 1;"
            "function screenGeometry(screen) { return {x: 0, y: 0, width: 1920, height: 1080}; }"
            "var held = {location: '%1', lengthMode: '%2', offset: %3, length: %4, minimumLength: %5,"
            " maximumLength: %6, floating: %7, height: 76, screen: 0, alignment: 'left',"
            " readConfig: function(key, fallback) {"
            "  return key === 'ownerToken' ? 'owner-1' : key === 'panelId' ? 'panel-1' : fallback; }};"
            "function panelById(id) { return id === 42 ? held : null; }")
            .arg(location, lengthMode)
            .arg(offset)
            .arg(length)
            .arg(lower)
            .arg(upper)
            .arg(floating ? QStringLiteral("true") : QStringLiteral("false"));
    };
    QJSEngine engine;
    const QJSValue answer =
        engine.evaluate(plasmaWithLimits(minimum, maximum) + script + QStringLiteral("\nprinted;"));
    QVERIFY2(!answer.isError(), qPrintable(answer.toString()));
    QCOMPARE(answer.toString(), QStringLiteral("ARCHDOCK_RESULT:%1").arg(shown));

    // Asked how long Plasma would show the panel with two limits given, the
    // same sum with those in place of the panel's own (here others, which
    // would give another length where the limits count), setting nothing.
    FakePlasmaHost asked;
    (void)fixtureAdapter(&asked).readShownLengthWithin(42, QStringLiteral("panel-1"), QStringLiteral("owner-1"),
                                                       minimum, maximum);
    QCOMPARE(asked.scripts.size(), 1);
    QVERIFY(asked.mutationCounts.isEmpty());
    QJSEngine other;
    const QJSValue within =
        other.evaluate(plasmaWithLimits(50, 60) + asked.scripts.constFirst() + QStringLiteral("\nprinted;"));
    QVERIFY2(!within.isError(), qPrintable(within.toString()));
    QCOMPARE(within.toString(), QStringLiteral("ARCHDOCK_RESULT:%1").arg(shown));
    // No answer from a failing script, and nothing asked without a panel
    // and its owner.
    FakePlasmaHost refused;
    refused.forcedReplies.append(-1001);
    QVERIFY(!fixtureAdapter(&refused).readShownLengthWithin(42, QStringLiteral("panel-1"),
                                                            QStringLiteral("owner-1"), minimum, maximum));
    FakePlasmaHost unasked;
    QVERIFY(!fixtureAdapter(&unasked).readShownLengthWithin(-1, QStringLiteral("panel-1"),
                                                            QStringLiteral("owner-1"), minimum, maximum));
    QVERIFY(!fixtureAdapter(&unasked).readShownLengthWithin(42, QStringLiteral("panel-1"), QStringLiteral(" "),
                                                            minimum, maximum));
    QVERIFY(unasked.scripts.isEmpty());
}

// An Always visible panel is set to another hiding and back, which makes
// Plasma decide again about its room; no other panel is touched. Run as
// Plasma's script engine would, the hidings set are listed in their order.
void PlasmaPanelAdapterTest::roomIsDecidedAgainOnlyForAnAlwaysVisiblePanel()
{
    QString script;
    const ArchDock::PlasmaPanelAdapter adapter([&script](const QString &asked) -> std::optional<int>
                                     {
                                         script = asked;
                                         return 1;
                                     });
    QVERIFY(adapter.decideRoomAgain(42, QStringLiteral("panel-1"), QStringLiteral("owner-1")));
    const auto hidingsSet = [&script](const QString &hiding, int stored, const QString &owner)
    {
        QJSEngine engine;
        const QJSValue seen = engine.evaluate(
            QStringLiteral("var screenCount = 1, printed = '', set = [], hidingNow = '%1';"
                           "function print(text) { printed += text; }"
                           "function ConfigFile(file, group) { return { readEntry: function() { return '%2'; } }; }"
                           "function panelById(id) { return { screen: 0,"
                           " get hiding() { return hidingNow; },"
                           " set hiding(value) { hidingNow = value; set.push(value); },"
                           " readConfig: function(key) { return key === 'ownerToken' ? '%3' : 'panel-1'; } }; }")
                .arg(hiding).arg(stored).arg(owner) + script +
            QStringLiteral("\nset.concat([printed]).join(' ');"));
        return seen.toString();
    };
    QCOMPARE(hidingsSet(QStringLiteral("none"), 0, QStringLiteral("owner-1")),
             QStringLiteral("dodgewindows none ARCHDOCK_RESULT:1"));
    QCOMPARE(hidingsSet(QStringLiteral("none"), 3, QStringLiteral("owner-1")), QStringLiteral("ARCHDOCK_RESULT:0"));
    QCOMPARE(hidingsSet(QStringLiteral("autohide"), 1, QStringLiteral("owner-1")),
             QStringLiteral("ARCHDOCK_RESULT:0"));
    QVERIFY(!hidingsSet(QStringLiteral("none"), 0, QStringLiteral("another")).contains(QStringLiteral("none")));

    script.clear();
    QVERIFY(!adapter.decideRoomAgain(-1, QStringLiteral("panel-1"), QStringLiteral("owner-1")));
    QVERIFY(!adapter.decideRoomAgain(42, QStringLiteral("panel-1"), QStringLiteral(" ")));
    QVERIFY(script.isEmpty());
}

// The edges where a panel of Plasma's own stands: any Plasma panel on that
// screen without Arch Dock's mark, whatever else it is. Run as Plasma's
// script engine would.
void PlasmaPanelAdapterTest::edgesOfPlasmasOwnPanelsLeaveOutArchDocks()
{
    QString script;
    std::optional<int> answer = 0;
    const ArchDock::PlasmaPanelAdapter adapter([&](const QString &asked) -> std::optional<int>
                                     {
                                         script = asked;
                                         return answer;
                                     });
    QCOMPARE(adapter.edgesOfPlasmasOwnPanels(0), std::optional<QStringList>(QStringList{}));
    // Each panel: its number, screen, edge, and Arch Dock's marks on it.
    const auto found = [&script](const QString &held)
    {
        QJSEngine engine;
        const QJSValue seen = engine.evaluate(
            QStringLiteral("var printed = '', held = [%1];"
                           "function print(text) { printed += text; }"
                           "function wrapped(p) { return { id: p[0], screen: p[1], location: p[2],"
                           " readConfig: function(key, fallback) {"
                           "  return String(this.currentConfigGroup) !== 'ArchDock' ? 'elsewhere'"
                           "   : key === 'panelId' ? p[3] : key === 'ownerToken' ? p[4] : fallback; },"
                           " widgets: function(type) { return type === 'org.archdock.control' && p[5] !== undefined"
                           "  ? [{ readConfig: function(key) { return String(this.currentConfigGroup) === 'General'"
                           "    && key === 'bootstrapToken' ? p[5] : ''; } }] : []; } }; }"
                           "function panels() { return held.map(wrapped); }"
                           "function panelById(id) {"
                           " var one = held.filter(function(p) { return p[0] === id; })[0];"
                           " return one ? wrapped(one) : null; }").arg(held) + script +
            QStringLiteral("\nprinted;"));
        return seen.toString();
    };
    QCOMPARE(found(QString()), QStringLiteral("ARCHDOCK_RESULT:0"));
    // Plasma's own at the bottom and on the left; Arch Dock's at the top (a
    // mark of either kind) and one of Plasma's on another screen.
    QCOMPARE(found(QStringLiteral("[1,0,'bottom','',''],[2,0,'left','',''],[3,0,'top','panel-1','owner-1'],"
                                  "[4,0,'top','panel-2',''],[5,1,'right','','']")),
             QStringLiteral("ARCHDOCK_RESULT:6"));
    // Beside one of Arch Dock's on the same edge, and a floating one.
    QCOMPARE(found(QStringLiteral("[1,0,'top','panel-1','owner-1'],[2,0,'top','',''],[3,0,'floating','','']")),
             QStringLiteral("ARCHDOCK_RESULT:1"));
    // One Plasma's Add Panel menu made to order one of Arch Dock's is not
    // Plasma's own; one with Arch Dock's control widget, which orders nothing, is.
    QCOMPARE(found(QStringLiteral("[1,0,'top','','','token-1'],[2,0,'right','','','']")),
             QStringLiteral("ARCHDOCK_RESULT:8"));

    answer = 6;
    QCOMPARE(adapter.edgesOfPlasmasOwnPanels(0),
             std::optional<QStringList>(QStringList({QStringLiteral("bottom"), QStringLiteral("left")})));
    for (const std::optional<int> &failed : {std::optional<int>(), std::optional<int>(-1), std::optional<int>(16)})
    {
        answer = failed;
        QVERIFY(!adapter.edgesOfPlasmasOwnPanels(0));
    }
    script.clear();
    QVERIFY(!adapter.edgesOfPlasmasOwnPanels(-1));
    QVERIFY(script.isEmpty());
}

// Plasma counts its screens in its own order, the primary one first: a
// screen is found there by the part of the desktop it covers. Run as
// Plasma's script engine would.
void PlasmaPanelAdapterTest::aScreenIsFoundInPlasmasOwnOrder()
{
    QStringList screens;
    const ArchDock::PlasmaPanelAdapter adapter([&screens](const QString &script) -> std::optional<int>
                                     {
                                         QJSEngine engine;
                                         const QString seen = engine.evaluate(
                                             QStringLiteral("var printed = '', held = [%1], screenCount = held.length;"
                                                            "function print(text) { printed += text; }"
                                                            "function screenGeometry(i) { var s = held[i];"
                                                            " return { x: s[0], y: s[1], width: s[2], height: s[3] }; }")
                                                 .arg(screens.join(QLatin1Char(','))) + script +
                                             QStringLiteral("\nprinted;")).toString();
                                         const QString marker = QStringLiteral("ARCHDOCK_RESULT:");
                                         return seen.startsWith(marker)
                                             ? std::optional<int>(seen.mid(marker.size()).toInt())
                                             : std::nullopt;
                                     });
    const QRect laptop(0, 0, 1920, 1200);
    const QRect external(1920, -240, 2560, 1440);
    screens = {QStringLiteral("[1920, -240, 2560, 1440]"), QStringLiteral("[0, 0, 1920, 1200]")};
    QCOMPARE(adapter.screenShowing(laptop), std::optional<int>(1));
    QCOMPARE(adapter.screenShowing(external), std::optional<int>(0));
    screens = {QStringLiteral("[0, 0, 1920, 1200]"), QStringLiteral("[1920, -240, 2560, 1440]")};
    QCOMPARE(adapter.screenShowing(laptop), std::optional<int>(0));
    QCOMPARE(adapter.screenShowing(external), std::optional<int>(1));
    // One of the same size elsewhere, none at all, and no answer.
    QVERIFY(!adapter.screenShowing(laptop.translated(0, 1200)));
    screens.clear();
    QVERIFY(!adapter.screenShowing(laptop));
    QVERIFY(!adapter.screenShowing(QRect()));
    const ArchDock::PlasmaPanelAdapter silent([](const QString &) -> std::optional<int> { return std::nullopt; });
    QVERIFY(!silent.screenShowing(laptop));
}

// Every placement Arch Dock's sources give Plasma names the screen by
// Plasma's own number: a panel's own, a profile's and a tried preset's.
void PlasmaPanelAdapterTest::everyPlacementNamesPlasmasScreen()
{
    QDirIterator files(QStringLiteral(ARCHDOCK_SOURCE_DIR "/src/panel"), {QStringLiteral("*.cpp")},
                       QDir::Files, QDirIterator::Subdirectories);
    int sites = 0;
    while (files.hasNext())
    {
        const QString path = files.next();
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString source = QString::fromUtf8(file.readAll());
        const QString call = QStringLiteral("adapter.applyPlacement(");
        for (qsizetype at = source.indexOf(call); at >= 0; at = source.indexOf(call, at + 1))
        {
            const QString statement = source.mid(at, source.indexOf(QLatin1Char(';'), at) - at);
            QVERIFY2(statement.contains(QLatin1String("onPlasmasScreen(")),
                     qPrintable(path + QStringLiteral(": ") + statement));
            ++sites;
        }
    }
    QVERIFY(sites >= 4);
}

// What a panel takes of where along its edge Plasma's own settings put it
// and how long: where they moved it, the alignment it ends with and, at the
// start or end of its edge, its exact spot, as its own offset past Arch
// Dock's usual place there (whatever its length mode, a move along or across
// included; a centred panel's offset moves nothing); set to fit its content
// or not; set, the length Plasma shows once its mode changed, a length was
// set on its ruler (see takesALengthOnlyWhereTheLimitsShowAnother) or a
// panel not set to fit its content changed edge (not the room Plasma's
// configure button adds while its edit mode is open), with the thickness on
// a move across, so that both are kept.
// Not after a move to another screen, and nothing Plasma could not say (an
// alignment not known takes no place). Plasma's panel is written
// "edge|thickness|hiding|screen|alignment|offset|mode|shown[|lower|upper]".
void PlasmaPanelAdapterTest::takesThePlaceAndLengthPlasmaShows_data()
{
    QTest::addColumn<QVariantMap>("own");
    QTest::addColumn<QString>("before");
    QTest::addColumn<QString>("after");
    QTest::addColumn<int>("usualAtTheBottomStart");
    QTest::addColumn<QVariantMap>("taken");

    const QString start = QStringLiteral("start");
    const QVariantMap atTheStart{{QStringLiteral("alignment"), start},
                                 {QStringLiteral("offset"), 92}};
    QTest::newRow("alignment") << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600"
                               << "bottom|76|none|0|start|8|fixed|600" << 8
                               << QVariantMap{{QStringLiteral("alignment"), start}};
    QTest::newRow("position") << QVariantMap{{QStringLiteral("alignment"), start}}
                              << "bottom|76|none|0|start|8|fixed|600"
                              << "bottom|76|none|0|start|100|fixed|600" << 8
                              << QVariantMap{{QStringLiteral("offset"), 92}};
    QTest::newRow("position, far along a very wide screen")
        << QVariantMap{{QStringLiteral("alignment"), start}} << "bottom|76|none|0|start|8|fixed|600"
        << "bottom|76|none|0|start|5008|fixed|600" << 8 << QVariantMap{{QStringLiteral("offset"), 5000}};
    QTest::newRow("position, past an earlier panel at that corner")
        << QVariantMap{{QStringLiteral("alignment"), start}} << "bottom|76|none|0|start|92|fixed|600"
        << "bottom|76|none|0|start|150|fixed|600" << 92 << QVariantMap{{QStringLiteral("offset"), 58}};
    // The usual place at the corner Plasma ends with, not the one the
    // panel's settings name: none stands at the end before it.
    QTest::newRow("moved to the other corner, past nothing there")
        << QVariantMap{{QStringLiteral("alignment"), start}} << "bottom|76|none|0|start|92|fixed|600"
        << "bottom|76|none|0|end|150|fixed|600" << 92
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("end")}, {QStringLiteral("offset"), 142}};
    QTest::newRow("moved along onto an earlier panel's edge")
        << QVariantMap{{QStringLiteral("edge"), QStringLiteral("top")}, {QStringLiteral("alignment"), start}}
        << "top|76|none|0|start|8|fixed|600" << "bottom|76|none|0|start|8|fixed|600" << 92
        << QVariantMap{{QStringLiteral("edge"), QStringLiteral("bottom")}, {QStringLiteral("offset"), -84}};
    QTest::newRow("moved across") << atTheStart << "bottom|76|none|0|start|100|fixed|600"
                                  << "left|76|none|0|end|100|fixed|592" << 8
                                  << QVariantMap{{QStringLiteral("edge"), QStringLiteral("left")},
                                                 {QStringLiteral("alignment"), QStringLiteral("end")},
                                                 {QStringLiteral("height"), 592},
                                                 {QStringLiteral("width"), 76}};
    QTest::newRow("moved across, as long there as it was thick") << QVariantMap{}
        << "bottom|76|none|0|center|8|fixed|600" << "left|76|none|0|center|0|fixed|76" << 8
        << QVariantMap{{QStringLiteral("edge"), QStringLiteral("left")},
                       {QStringLiteral("height"), 76},
                       {QStringLiteral("width"), 76}};
    QTest::newRow("alignment after a drag") << atTheStart << "bottom|76|none|0|start|100|fixed|600"
                                            << "bottom|76|none|0|end|0|fixed|600" << 8
                                            << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("end")},
                                                           {QStringLiteral("offset"), -8}};
    QTest::newRow("drag, then fill") << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600"
                                     << "bottom|76|none|0|end|50|fill|800" << 8
                                     << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("end")},
                                                    {QStringLiteral("offset"), 42},
                                                    {QStringLiteral("lengthMode"), QStringLiteral("fill")}};
    // Filling the whole edge, and from it to a length of its own (the length
    // Plasma shows, where it is another) or to fitting its content.
    const QVariantMap filling{{QStringLiteral("lengthMode"), QStringLiteral("fill")}};
    QTest::newRow("filling from set") << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600"
                                      << "bottom|76|none|0|center|8|fill|800" << 8
                                      << QVariantMap{{QStringLiteral("lengthMode"), QStringLiteral("fill")}};
    QTest::newRow("filling from fitting") << QVariantMap{{QStringLiteral("dynamic"), true}}
                                          << "bottom|76|none|0|center|8|fit|446"
                                          << "bottom|76|none|0|center|8|fill|800" << 8
                                          << QVariantMap{{QStringLiteral("lengthMode"), QStringLiteral("fill")}};
    QTest::newRow("set from filling") << filling << "bottom|76|none|0|center|8|fill|800"
                                      << "bottom|76|none|0|center|8|fixed|600" << 8
                                      << QVariantMap{{QStringLiteral("lengthMode"), QStringLiteral("fixed")}};
    QTest::newRow("set from filling, another length") << filling << "bottom|76|none|0|center|8|fill|800"
                                                      << "bottom|76|none|0|center|8|fixed|500" << 8
                                                      << QVariantMap{{QStringLiteral("lengthMode"),
                                                                      QStringLiteral("fixed")},
                                                                     {QStringLiteral("width"), 500}};
    QTest::newRow("fitting from filling") << filling << "bottom|76|none|0|center|8|fill|800"
                                          << "bottom|76|none|0|center|8|fit|416" << 8
                                          << QVariantMap{{QStringLiteral("dynamic"), true}};
    // A move to another edge while it fills its edge: no length is taken.
    QTest::newRow("filling, moved along")
        << QVariantMap{{QStringLiteral("edge"), QStringLiteral("top")},
                       {QStringLiteral("lengthMode"), QStringLiteral("fill")}}
        << "top|76|none|0|center|8|fill|800"
                                          << "bottom|76|none|0|center|8|fill|800" << 8
                                          << QVariantMap{{QStringLiteral("edge"), QStringLiteral("bottom")}};
    QTest::newRow("drag, then fit content") << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600"
                                            << "bottom|76|none|0|start|100|fit|416" << 8
                                            << QVariantMap{{QStringLiteral("alignment"), start},
                                                           {QStringLiteral("offset"), 92},
                                                           {QStringLiteral("dynamic"), true}};
    QTest::newRow("to the middle") << atTheStart << "bottom|76|none|0|start|100|fixed|600"
                                   << "bottom|76|none|0|center|0|fixed|600" << 8
                                   << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("center")}};
    QTest::newRow("set from fitting") << QVariantMap{{QStringLiteral("dynamic"), true}}
                                      << "bottom|76|none|0|center|8|fit|446"
                                      << "bottom|76|none|0|center|8|fixed|416" << 8
                                      << QVariantMap{{QStringLiteral("dynamic"), false},
                                                     {QStringLiteral("width"), 416}};
    QTest::newRow("fitting from set") << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600"
                                      << "bottom|76|none|0|center|8|fit|416" << 8
                                      << QVariantMap{{QStringLiteral("dynamic"), true}};
    QTest::newRow("shorter") << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600|600|600"
                             << "bottom|76|none|0|center|8|fixed|416|300|600" << 8
                             << QVariantMap{{QStringLiteral("width"), 416}};
    // An offset Plasma measures from a side its alignment no longer says
    // where: no place is taken.
    QTest::newRow("offset known, alignment not") << QVariantMap{{QStringLiteral("alignment"), start}}
                                                 << "bottom|76|none|0|start|8|fixed|600"
                                                 << "bottom|76|none|0|?|100|fixed|600" << 8 << QVariantMap{};
    QTest::newRow("alignment known, offset not") << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600"
                                                 << "bottom|76|none|0|start|?|fixed|600" << 8
                                                 << QVariantMap{{QStringLiteral("alignment"), start}};
    // Panel Studio's alignment set during the editing (Plasma read again
    // then), then Plasma's position handle: Plasma's place, from Plasma's side.
    QTest::newRow("Studio's alignment, then a position")
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("end")}}
        << "bottom|76|none|0|start|8|fixed|600" << "bottom|76|none|0|start|150|fixed|600" << 8
        << QVariantMap{{QStringLiteral("alignment"), start}, {QStringLiteral("offset"), 142}};
    // A centred panel's offset moves nothing: Studio's alignment stays.
    QTest::newRow("Studio's alignment, then the middle snapped back")
        << QVariantMap{{QStringLiteral("alignment"), start}}
        << "bottom|76|none|0|center|8|fixed|600" << "bottom|76|none|0|center|0|fixed|600" << 8
        << QVariantMap{};
    // Plasma's configure button makes the panel longer while its edit mode
    // is open; its limits say the length did not change.
    QTest::newRow("the edit mode's room, limits unchanged") << QVariantMap{}
        << "bottom|76|none|0|center|8|fixed|446|300|600" << "bottom|76|none|0|center|8|fixed|416|300|600"
        << 8 << QVariantMap{};
    // Rows the old rules pass too: what the new ones must not take.
    QTest::newRow("another screen") << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600"
                                    << "top|76|none|1|start|100|fixed|500" << 8 << QVariantMap{};
    QTest::newRow("nothing known") << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600"
                                   << "bottom|76|none|0|?|?|?|?" << 8 << QVariantMap{};
    QTest::newRow("a centred panel's offset") << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600"
                                              << "bottom|76|none|0|center|0|fixed|600" << 8 << QVariantMap{};
    QTest::newRow("a length the panel has") << QVariantMap{{QStringLiteral("width"), 416}}
                                            << "bottom|76|none|0|center|8|fixed|600"
                                            << "bottom|76|none|0|center|8|fixed|416" << 8 << QVariantMap{};
}

void PlasmaPanelAdapterTest::takesThePlaceAndLengthPlasmaShows()
{
    using namespace ArchDock;
    QFETCH(QVariantMap, own);
    QFETCH(QString, before);
    QFETCH(QString, after);
    QFETCH(int, usualAtTheBottomStart);
    QFETCH(QVariantMap, taken);

    // Arch Dock's usual offset: at the start of the bottom edge, past an
    // earlier panel standing there; 8 px everywhere else.
    const auto usual = [usualAtTheBottomStart](const QString &edge, const QString &alignment)
    {
        return edge == QLatin1String("bottom") && alignment == QLatin1String("start")
            ? usualAtTheBottomStart : 8;
    };
    QCOMPARE(settingsFromPlasmaEdit(panelOnTheBottom(own), plasmaHolds(before), plasmaHolds(after), usual,
                                    {QStringLiteral("always")}, 48, 4096),
             taken);
}

// A move of Plasma's length limits sets a length only where they were moved
// along edges of one orientation, not by Plasma's ruler alone, and Plasma,
// asked with the limits as they were, would show another length or cannot
// say. The ruler moves both limits halfway towards the length the panel has
// in its edit mode each time its position handle takes the panel out of the
// middle of its edge, and as far again away each time the handle brings it
// back (the Alignment menu's own moves of the panel move no limit, but after
// a drag its Centre for a panel at one end halves them); Arch Dock tells
// that from the limits after one or two such moves the same way, or a move
// out and back, however the panel's alignment ends. A person's drag of one limit leaves the other
// where it was, unless it passes it, when Plasma moves that one with it. A
// length set ends fitting the content; a move of the limits that sets none,
// or a length Plasma cannot say, does not.
void PlasmaPanelAdapterTest::takesALengthOnlyWhereTheLimitsShowAnother_data()
{
    QTest::addColumn<QVariantMap>("own");
    QTest::addColumn<QString>("before");
    QTest::addColumn<QString>("after");
    QTest::addColumn<int>("shownBefore"); // 0: Plasma cannot say
    QTest::addColumn<QString>("asked");   // the limits asked with, "lower-upper"
    QTest::addColumn<QVariantMap>("taken");

    const QVariantMap fits{{QStringLiteral("dynamic"), true}};
    QTest::newRow("limits moved, the length as it was")
        << QVariantMap{} << "bottom|76|none|0|center|8|fixed|500|500|500"
        << "bottom|76|none|0|center|8|fixed|500|300|700" << 500 << "500-500" << QVariantMap{};
    QTest::newRow("limits moved, another length")
        << QVariantMap{} << "bottom|76|none|0|center|8|fixed|500|500|500"
        << "bottom|76|none|0|center|8|fixed|450|450|450" << 500 << "500-500"
        << QVariantMap{{QStringLiteral("width"), 450}};
    QTest::newRow("limits moved, Plasma cannot say")
        << QVariantMap{} << "bottom|76|none|0|center|8|fixed|500|500|500"
        << "bottom|76|none|0|center|8|fixed|500|300|700" << 0 << "500-500"
        << QVariantMap{{QStringLiteral("width"), 500}};
    QTest::newRow("fitting, then a length set")
        << fits << "bottom|76|none|0|center|8|fixed|416|416|416"
        << "bottom|76|none|0|center|8|fixed|500|500|500" << 416 << "416-416"
        << QVariantMap{{QStringLiteral("dynamic"), false}, {QStringLiteral("width"), 500}};
    QTest::newRow("fitting, limits moved, the length as it was")
        << fits << "bottom|76|none|0|center|8|fixed|416|416|416"
        << "bottom|76|none|0|center|8|fixed|416|300|700" << 416 << "416-416" << QVariantMap{};
    QTest::newRow("fitting, limits moved, the length not known")
        << fits << "bottom|76|none|0|center|8|fixed|416|416|416"
        << "bottom|76|none|0|center|8|fixed|?|300|700" << 500 << "" << QVariantMap{};
    QTest::newRow("limits as they were: not asked")
        << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600|600|600"
        << "bottom|76|none|0|center|8|fixed|500|600|600" << 500 << "" << QVariantMap{};
    QTest::newRow("an earlier limit not known: not asked")
        << QVariantMap{} << "bottom|76|none|0|center|8|fixed|500|500|?"
        << "bottom|76|none|0|center|8|fixed|450|450|450" << 500 << ""
        << QVariantMap{{QStringLiteral("width"), 450}};

    // Plasma's ruler, as its position handle takes the panel out of the
    // middle of its edge, moves both limits halfway towards the length the
    // panel has then, in Plasma's edit mode with the room for its configure
    // button (446 here), and as the handle brings it back to the middle, as
    // far again away from it: no length set.
    const QVariantMap studiosWidth{{QStringLiteral("width"), 500}};
    QTest::newRow("the ruler leaving the middle: no length set, not asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|420|600"
        << "bottom|76|none|0|start|150|fixed|433|433|523" << 420 << ""
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 142}};
    QTest::newRow("the ruler back to the middle: no length set, not asked")
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 92},
                       {QStringLiteral("width"), 500}}
        << "bottom|76|none|0|start|100|fixed|446|420|600" << "bottom|76|none|0|center|0|fixed|416|394|754"
        << 420 << "" << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("center")}};
    QTest::newRow("the ruler leaving the middle and a length set: asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|420|600"
        << "bottom|76|none|0|start|150|fixed|450|450|523" << 420 << "420-600"
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 142},
                       {QStringLiteral("width"), 450}};
    QTest::newRow("both limits towards a length outside them: asked")
        << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600|600|600"
        << "bottom|76|none|0|start|150|fixed|500|500|500" << 600 << "600-600"
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 142},
                       {QStringLiteral("width"), 500}};
    // Both limits halfway towards a length outside them, 400 below the lower
    // one here: the ruler moves them towards the panel's length only, which
    // Plasma holds between them, so this is a length set, with the limits
    // apart as well as at one length.
    QTest::newRow("both limits apart, moved towards a length outside them: asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|420|600"
        << "bottom|76|none|0|start|150|fixed|416|410|500" << 420 << "420-600"
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 142},
                       {QStringLiteral("width"), 416}};
    // And halfway towards one past the upper limit, 700 here.
    QTest::newRow("both limits apart, moved towards a length past the upper one: asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|420|600"
        << "bottom|76|none|0|center|8|fixed|560|560|650" << 420 << "420-600"
        << QVariantMap{{QStringLiteral("width"), 560}};
    // The place read when the editing began, centred; the length read later,
    // once the panel had left the middle: the limits alone tell the ruler's
    // move back, whatever alignment either was read at.
    QTest::newRow("back to the middle since the length was read: not asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|433|523"
        << "bottom|76|none|0|center|0|fixed|420|420|600" << 433 << "" << QVariantMap{};
    // Out of the middle and back, Plasma's half of an odd room losing its
    // fraction: the limits end a pixel short, which is no length set; nor
    // are both limits 2 pixels off, while 3 pixels are, also where Plasma's
    // ruler alone leaves them so, twice out of the middle and twice back
    // (written down as a limit).
    QTest::newRow("out of the middle and back, a pixel short: not asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|421|601"
        << "bottom|76|none|0|center|0|fixed|420|420|600" << 421 << "" << QVariantMap{};
    QTest::newRow("both limits 2 pixels off: not asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|421|601"
        << "bottom|76|none|0|center|8|fixed|419|419|599" << 421 << "" << QVariantMap{};
    QTest::newRow("both limits 3 pixels off: asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|421|601"
        << "bottom|76|none|0|center|8|fixed|418|418|598" << 421 << "421-601"
        << QVariantMap{{QStringLiteral("width"), 418}};
    // The ruler's own moves, told from the limits alone: out of the middle
    // from a limit an odd distance from the panel's length, Plasma dropping
    // the half pixel as it stores the limit; with the lower limit a few
    // pixels from the panel's length, so that it moves by a pixel only; twice
    // out of the middle, the second time by the Centre of Plasma's Alignment
    // menu, which for a panel dragged to one end halves the limits again and
    // leaves the panel there; twice back to the middle, the menu taking the
    // panel to the end between without moving the limits (its Start and End
    // both do so for a centred panel once it was dragged in the same
    // editing).
    QTest::newRow("out of the middle, a limit an odd distance from the panel: not asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|421|600"
        << "bottom|76|none|0|start|150|fixed|433|433|523" << 421 << ""
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 142}};
    QTest::newRow("out of the middle, the lower limit near the panel's length: not asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|443|573"
        << "bottom|76|none|0|start|150|fixed|444|444|509" << 443 << ""
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 142}};
    QTest::newRow("twice out of the middle: not asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|420|600"
        << "bottom|76|none|0|start|150|fixed|439|439|484" << 420 << ""
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 142}};
    QTest::newRow("twice back to the middle: not asked")
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 92},
                       {QStringLiteral("width"), 500}}
        << "bottom|76|none|0|start|100|fixed|446|420|520" << "bottom|76|none|0|center|0|fixed|416|342|742"
        << 420 << "" << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("center")}};
    // A person's length set moving both limits by the same amount, 10 pixels
    // longer here, with the panel dragged out of the middle once after it or
    // before it: the limits end where one move of the ruler takes them,
    // towards a length 10 pixels past the panel's where the length set came
    // first, 20 where the move out did, so the length set is taken for the
    // ruler's move (written down as a limit).
    QTest::newRow("both limits moved alike, then out of the middle: not asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|420|600"
        << "bottom|76|none|0|start|150|fixed|438|438|528" << 420 << ""
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 142}};
    QTest::newRow("out of the middle, then both limits moved alike: not asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|420|600"
        << "bottom|76|none|0|start|150|fixed|443|443|533" << 420 << ""
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 142}};
    // A person's drag of one limit leaves the other where it was, unless it
    // passes it, when Plasma moves that one with it (as in the two rows that
    // shorten Arch Dock's own length below); a drag of the upper limit alone
    // is a length set even where it ends where the ruler would have taken
    // it; and the ruler cannot move Arch Dock's own length, both limits at
    // one length, so a few pixels less on it is a length set, and so are two.
    QTest::newRow("the upper limit alone moved as far as the ruler would: asked")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|600|420|600"
        << "bottom|76|none|0|center|8|fixed|523|420|523" << 600 << "420-600"
        << QVariantMap{{QStringLiteral("width"), 523}};
    QTest::newRow("a length a few pixels shorter, both limits with it: asked")
        << QVariantMap{} << "bottom|76|none|0|center|8|fixed|500|500|500"
        << "bottom|76|none|0|center|8|fixed|496|496|496" << 500 << "500-500"
        << QVariantMap{{QStringLiteral("width"), 496}};
    QTest::newRow("a length two pixels shorter, both limits with it: asked")
        << QVariantMap{} << "bottom|76|none|0|center|8|fixed|500|500|500"
        << "bottom|76|none|0|center|8|fixed|498|498|498" << 500 << "500-500"
        << QVariantMap{{QStringLiteral("width"), 498}};
    // Written down as limits, where Arch Dock takes the length Plasma shows:
    // three moves of the limits out of the middle (a drag, the menu's Centre
    // halving them again, and after Centre again a drag); three moves back to
    // the middle, the menu taking the panel to the end between without moving
    // them; once out and three times back, the half pixel Plasma dropped
    // doubled by each move back (as twice out and twice back, the 3 pixel row
    // above); the panel in Plasma's edit mode as long as its upper limit, so
    // that the ruler moves the lower one alone, as a person's drag does; back
    // to the middle with the upper limit doubled past the screen's end, which
    // Plasma brings in there.
    QTest::newRow("three times out of the middle: asked, the length taken")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|446|420|600"
        << "bottom|76|none|0|start|150|fixed|442|442|465" << 420 << "420-600"
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 142},
                       {QStringLiteral("width"), 442}};
    QTest::newRow("three times back to the middle: asked, the length taken")
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 92},
                       {QStringLiteral("width"), 500}}
        << "bottom|76|none|0|start|100|fixed|446|420|460" << "bottom|76|none|0|center|0|fixed|416|238|558"
        << 420 << "420-460"
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("center")}, {QStringLiteral("width"), 416}};
    QTest::newRow("once out of the middle and three times back: asked, the length taken")
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 92},
                       {QStringLiteral("width"), 500}}
        << "bottom|76|none|0|start|100|fixed|446|421|460" << "bottom|76|none|0|center|0|fixed|416|342|502"
        << 421 << "421-460"
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("center")}, {QStringLiteral("width"), 416}};
    QTest::newRow("the ruler moving the lower limit alone: asked, the length taken")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|440|420|440"
        << "bottom|76|none|0|start|150|fixed|430|430|440" << 420 << "420-440"
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 142},
                       {QStringLiteral("width"), 430}};
    QTest::newRow("back to the middle, the upper limit brought in at the screen's end: asked, the length taken")
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 92},
                       {QStringLiteral("width"), 500}}
        << "bottom|76|none|0|start|100|fixed|446|420|626" << "bottom|76|none|0|center|0|fixed|416|394|700"
        << 420 << "420-626"
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("center")}, {QStringLiteral("width"), 416}};

    // Plasma keeps the length limits apart for the top and bottom and for
    // the side edges, and reads them back on a move across: those of another
    // edge set no length. A move alone takes no length from a panel that fits
    // its content.
    QTest::newRow("fitting, moved across: not asked, Fit content stays")
        << fits << "bottom|76|none|0|center|8|fixed|600|600|600" << "left|76|none|0|center|0|fixed|300|300|300"
        << 600 << "" << QVariantMap{{QStringLiteral("edge"), QStringLiteral("left")}};
    QTest::newRow("set to a length, moved across: not asked, the length there taken")
        << QVariantMap{} << "bottom|76|none|0|center|8|fixed|600|600|600"
        << "left|76|none|0|center|0|fixed|300|300|300" << 600 << ""
        << QVariantMap{{QStringLiteral("edge"), QStringLiteral("left")}, {QStringLiteral("height"), 300},
                       {QStringLiteral("width"), 76}};
    QTest::newRow("fitting, moved along: Fit content stays")
        << QVariantMap{{QStringLiteral("dynamic"), true}, {QStringLiteral("width"), 500}}
        << "bottom|76|none|0|center|8|fixed|600|600|600" << "top|76|none|0|center|8|fixed|600|600|600" << 600
        << "" << QVariantMap{{QStringLiteral("edge"), QStringLiteral("top")}};
    QTest::newRow("set to a length, moved along: the length there taken")
        << studiosWidth << "bottom|76|none|0|center|8|fixed|600|600|600"
        << "top|76|none|0|center|8|fixed|600|600|600" << 600 << ""
        << QVariantMap{{QStringLiteral("edge"), QStringLiteral("top")}, {QStringLiteral("width"), 600}};

    // A panel that grows with its icons: Plasma's shorter limit is the
    // panel's own length (600 here), the longer one the room it may grow
    // into, and Plasma shows it as long as its icons need (900 here). Its
    // shorter limit dragged sets its length, also where nothing shown
    // changes until icons are removed, and dragged past the longer one, which
    // Plasma moves with it. Its longer limit dragged, under the icons too,
    // sets none: Arch Dock puts the room back. Moved to another edge, it
    // keeps its length. The ruler's own moves set none. Plasma is never asked
    // what it would show.
    const QVariantMap atTheStartGrowing{{QStringLiteral("alignment"), QStringLiteral("start")}};
    QTest::newRow("growing, its shorter limit dragged in: that length")
        << atTheStartGrowing << "bottom|76|none|0|start|8|fixed|900|600|1264"
        << "bottom|76|none|0|start|8|fixed|900|450|1264" << 900 << ""
        << QVariantMap{{QStringLiteral("width"), 450}};
    QTest::newRow("growing, its shorter limit dragged out, nothing shown changing: that length")
        << atTheStartGrowing << "bottom|76|none|0|start|8|fixed|900|600|1264"
        << "bottom|76|none|0|start|8|fixed|900|700|1264" << 900 << ""
        << QVariantMap{{QStringLiteral("width"), 700}};
    QTest::newRow("growing, its shorter limit dragged past the longer one: that length")
        << atTheStartGrowing << "bottom|76|none|0|start|8|fixed|900|600|1264"
        << "bottom|76|none|0|start|8|fixed|1300|1300|1300" << 900 << ""
        << QVariantMap{{QStringLiteral("width"), 1300}};
    QTest::newRow("growing, its longer limit dragged under the icons: no length set")
        << atTheStartGrowing << "bottom|76|none|0|start|8|fixed|900|600|1264"
        << "bottom|76|none|0|start|8|fixed|800|600|800" << 900 << "" << QVariantMap{};
    QTest::newRow("growing, moved to the top: its length kept")
        << atTheStartGrowing << "bottom|76|none|0|start|8|fixed|900|600|1264"
        << "top|76|none|0|start|8|fixed|900|600|1264" << 900 << ""
        << QVariantMap{{QStringLiteral("edge"), QStringLiteral("top")}};
    QTest::newRow("growing, the ruler taking it out of the middle: no length set")
        << QVariantMap{} << "bottom|76|none|0|center|8|fixed|930|600|1264"
        << "bottom|76|none|0|start|150|fixed|930|765|1097" << 900 << ""
        << QVariantMap{{QStringLiteral("alignment"), QStringLiteral("start")}, {QStringLiteral("offset"), 142}};
}

void PlasmaPanelAdapterTest::takesALengthOnlyWhereTheLimitsShowAnother()
{
    using namespace ArchDock;
    QFETCH(QVariantMap, own);
    QFETCH(QString, before);
    QFETCH(QString, after);
    QFETCH(int, shownBefore);
    QFETCH(QString, asked);
    QFETCH(QVariantMap, taken);

    QString askedWith;
    const auto shownWithin = [&askedWith, shownBefore](int least, int most) -> std::optional<int>
    {
        askedWith = QStringLiteral("%1-%2").arg(least).arg(most);
        return shownBefore > 0 ? std::optional<int>(shownBefore) : std::nullopt;
    };
    QCOMPARE(settingsFromPlasmaEdit(panelOnTheBottom(own), plasmaHolds(before), plasmaHolds(after),
                                    [](const QString &, const QString &) { return 8; },
                                    {QStringLiteral("always")}, 48, 4096,
                                    {}, {}, shownWithin),
             taken);
    QCOMPARE(askedWith, asked);
}

// The steps of Plasma's ruler and Alignment menu that the stand-in plays for
// the tests that edit a panel in Plasma, played on their own: each leaves
// Plasma's panel where Plasma 6.8.4's own ruler leaves it after the same
// steps, or is not played and leaves the panel as it was (what Plasma does
// with those steps is told at FakePlasmaHost's stepsNotFollowed). A panel
// along an 800 px top edge, 446 px
// long in Plasma's edit mode, its settings just opened. A step is "menu
// start|centre|end", "drag start|end <offset>", "snap" (the position
// handle dragged to the middle), "set offset|lower|upper <value>" (a
// script setting it, through Plasma's own setter) or "reopen" (edit mode
// closed and opened again, which makes Plasma's panel settings and their
// ruler anew); Plasma's panel after it is "alignment offset lower/upper", or
// "not followed".
void PlasmaPanelAdapterTest::plasmaStandInFollowsPlasmasRuler_data()
{
    QTest::addColumn<QString>("start");
    QTest::addColumn<QStringList>("steps");
    QTest::addColumn<QStringList>("plasma");

    // Before any drag, the menu sets the alignment alone.
    QTest::newRow("the menu before a drag: start") << "centre 0 420/600" << QStringList{"menu start"}
        << QStringList{"start 0 420/600"};
    QTest::newRow("the menu before a drag: end") << "centre 0 420/600" << QStringList{"menu end"}
        << QStringList{"end 0 420/600"};
    QTest::newRow("the menu before a drag: centre") << "start 8 420/600" << QStringList{"menu centre"}
        << QStringList{"centre 8 420/600"};
    // The alignment the panel already has changes nothing.
    QTest::newRow("the alignment it has, after a drag") << "start 8 420/600"
        << QStringList{"drag start 50", "menu start"} << QStringList{"start 50 420/600", "start 50 420/600"};
    QTest::newRow("centre for a centred panel, after a drag") << "centre 0 420/600"
        << QStringList{"snap", "menu centre"} << QStringList{"centre 0 420/600", "centre 0 420/600"};
    // After a drag, Start and End both take a centred panel to the end, and
    // the other end takes a panel at one end there: offset 0, the limits
    // kept.
    QTest::newRow("start for a centred panel, after a drag") << "centre 0 420/600"
        << QStringList{"snap", "menu start"} << QStringList{"centre 0 420/600", "end 0 420/600"};
    QTest::newRow("end for a centred panel, after a drag") << "centre 0 420/600"
        << QStringList{"snap", "menu end"} << QStringList{"centre 0 420/600", "end 0 420/600"};
    QTest::newRow("the other end, after a drag") << "start 8 420/600"
        << QStringList{"drag start 50", "menu end"} << QStringList{"start 50 420/600", "end 0 420/600"};
    // A drag out of the middle, to either end, halves the room between the
    // limits and the panel, the fraction dropped.
    QTest::newRow("a drag from the middle to the end") << "centre 0 420/600" << QStringList{"drag end 150"}
        << QStringList{"end 150 433/523"};
    // After a drag, the menu's Centre for a
    // panel at one end halves it again and leaves the panel there, the
    // ruler then out of step with it: only a drag to where the panel is, or
    // the alignment it has, is played. Plasma's own ruler then takes the
    // panel to centre 0 for Centre again and to start 0 for End, the limits
    // kept; its position handle, drawn at the ruler's start, takes the panel
    // wherever a person drags it (start 100 here), and a snap stops short.
    const QStringList halvedTwice{"start 150 433/523", "start 150 439/484"};
    QTest::newRow("centre at one end, then a drag to where it is") << "centre 0 420/600"
        << QStringList{"drag start 150", "menu centre", "drag start 150"}
        << halvedTwice + QStringList{"start 150 439/484"};
    QTest::newRow("centre at one end, then the alignment it has") << "centre 0 420/600"
        << QStringList{"drag start 150", "menu centre", "menu start"}
        << halvedTwice + QStringList{"start 150 439/484"};
    QTest::newRow("centre at one end, then a drag elsewhere") << "centre 0 420/600"
        << QStringList{"drag start 150", "menu centre", "drag start 100"} << halvedTwice + QStringList{"not followed"};
    QTest::newRow("centre at one end, then the middle") << "centre 0 420/600"
        << QStringList{"drag start 150", "menu centre", "snap"} << halvedTwice + QStringList{"not followed"};
    QTest::newRow("centre at one end, then centre again") << "centre 0 420/600"
        << QStringList{"drag start 150", "menu centre", "menu centre"} << halvedTwice + QStringList{"not followed"};
    QTest::newRow("centre at one end, then the other end") << "centre 0 420/600"
        << QStringList{"drag start 150", "menu centre", "menu end"} << halvedTwice + QStringList{"not followed"};
    QTest::newRow("centre at one end after a drag along it, then centre again") << "start 8 420/600"
        << QStringList{"drag start 50", "menu centre", "menu centre"}
        << QStringList{"start 50 420/600", "start 50 433/523", "not followed"};
    // Back to the middle the room is doubled, as far as the upper limit
    // reaching the screen's end; past it, the handle stops short of the
    // middle or Plasma brings the limit in by the way the handle went.
    QTest::newRow("the middle, the upper limit doubled to the screen's end") << "start 8 420/623"
        << QStringList{"snap"} << QStringList{"centre 0 394/800"};
    QTest::newRow("the middle from the end, the upper limit doubled to the screen's end") << "end 8 420/623"
        << QStringList{"snap"} << QStringList{"centre 0 394/800"};
    QTest::newRow("the middle, the upper limit doubled past the screen's end") << "start 8 420/624"
        << QStringList{"snap"} << QStringList{"not followed"};
    QTest::newRow("the middle, out of the handle's reach") << "start 8 420/628" << QStringList{"snap"}
        << QStringList{"not followed"};
    QTest::newRow("the middle from the end, out of the handle's reach") << "end 8 420/628"
        << QStringList{"snap"} << QStringList{"not followed"};
    // A centred panel's handle is in the middle already: a snap leaves the
    // panel as it is, however far its upper limit would double.
    QTest::newRow("the middle for a centred panel, a high upper limit") << "centre 0 420/700"
        << QStringList{"snap"} << QStringList{"centre 0 420/700"};
    // A script's step goes through Plasma's own setters (PanelView, Plasma
    // 6.8.4): an offset that would take the upper limit past the screen's
    // end sets that limit to the room past the offset it replaces (more than
    // it was, here), and a limit set past the other pushes it along.
    QTest::newRow("an offset past the upper limit's room") << "start 8 420/600" << QStringList{"set offset 300"}
        << QStringList{"start 300 420/792"};
    QTest::newRow("a lower limit past the upper one") << "start 8 420/600" << QStringList{"set lower 650"}
        << QStringList{"start 8 650/650"};
    QTest::newRow("an upper limit below the lower one") << "start 8 420/600" << QStringList{"set upper 400"}
        << QStringList{"start 8 400/400"};
    // Plasma makes its panel settings and their ruler anew each time edit
    // mode opens, so a drag, or the ruler out of step, in an earlier opening
    // counts no more: the menu sets the alignment alone again, and the
    // position handle takes the panel.
    QTest::newRow("opened again after a drag, the menu") << "centre 0 420/600"
        << QStringList{"drag start 150", "reopen", "menu end"}
        << QStringList{"start 150 433/523", "start 150 433/523", "end 150 433/523"};
    QTest::newRow("opened again out of step, a drag") << "centre 0 420/600"
        << QStringList{"drag start 150", "menu centre", "reopen", "drag start 100"}
        << QStringList{"start 150 433/523", "start 150 439/484", "start 150 439/484", "start 100 439/484"};
}

void PlasmaPanelAdapterTest::plasmaStandInFollowsPlasmasRuler()
{
    QFETCH(QString, start);
    QFETCH(QStringList, steps);
    QFETCH(QStringList, plasma);

    const QStringList alignments{QStringLiteral("start"), QStringLiteral("centre"), QStringLiteral("end")};
    const auto panel = [&alignments](const FakePlasmaHost &host)
    {
        return QStringLiteral("%1 %2 %3/%4")
            .arg(alignments.value(host.values.value(QStringLiteral("alignment"))))
            .arg(host.values.value(QStringLiteral("offset")))
            .arg(host.values.value(QStringLiteral("minimumLength")))
            .arg(host.values.value(QStringLiteral("maximumLength")));
    };
    const QRegularExpressionMatch begins =
        QRegularExpression(QStringLiteral("^(\\w+) (\\d+) (\\d+)/(\\d+)$")).match(start);
    QVERIFY(begins.hasMatch());
    FakePlasmaHost host;
    host.values.insert(QStringLiteral("edge"), 0);
    host.values.insert(QStringLiteral("alignment"), alignments.indexOf(begins.captured(1)));
    host.values.insert(QStringLiteral("offset"), begins.captured(2).toInt());
    host.values.insert(QStringLiteral("minimumLength"), begins.captured(3).toInt());
    host.values.insert(QStringLiteral("maximumLength"), begins.captured(4).toInt());
    host.values.insert(QStringLiteral("lengthMode"), 1);
    host.setEditMode(true);
    QCOMPARE(host.side(), 800);
    QCOMPARE(host.shown(), 446);

    for (qsizetype index = 0; index < steps.size(); ++index)
    {
        const QStringList step = steps.at(index).split(QLatin1Char(' '));
        const QString was = panel(host);
        const qsizetype notFollowed = host.stepsNotFollowed.size();
        if (step.first() == QLatin1String("menu"))
        {
            host.chooseAlignment(alignments.indexOf(step.at(1)));
        }
        else if (step.first() == QLatin1String("drag"))
        {
            host.dragPositionHandle(alignments.indexOf(step.at(1)), step.at(2).toInt());
        }
        else if (step.first() == QLatin1String("set"))
        {
            const int value = step.at(2).toInt();
            if (step.at(1) == QLatin1String("offset"))
            {
                host.setOffset(value);
            }
            else if (step.at(1) == QLatin1String("lower"))
            {
                host.setMinimumLength(value);
            }
            else
            {
                QCOMPARE(step.at(1), QStringLiteral("upper"));
                host.setMaximumLength(value);
            }
        }
        else if (step.first() == QLatin1String("reopen"))
        {
            host.setEditMode(false);
            host.setEditMode(true);
        }
        else
        {
            QCOMPARE(step.first(), QStringLiteral("snap"));
            host.snapToMiddle();
        }
        const bool followed = host.stepsNotFollowed.size() == notFollowed;
        const QString seen = followed ? panel(host) : QStringLiteral("not followed");
        QVERIFY2(seen == plasma.at(index),
                 qPrintable(QStringLiteral("after %1: %2, not %3").arg(steps.at(index), seen, plasma.at(index))));
        if (!followed)
        {
            QCOMPARE(panel(host), was);
        }
    }
}

// A lower length limit Plasma's ruler took below zero (its snap to the
// middle doubles the room between a limit and the panel) does not stop Arch
// Dock from putting the panel back: Plasma's limits are read as they are and
// set anew.
void PlasmaPanelAdapterTest::placesAPanelWhoseLowerLimitPlasmaTookBelowZero()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.fixedLength = 416;
    FakePlasmaHost host;
    host.values[QStringLiteral("minimumLength")] = -320;
    host.values[QStringLiteral("maximumLength")] = 7776;
    const PlasmaPanelPlacementApplyResult result = fixtureAdapter(&host).applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);
    QVERIFY2(result.success(), qPrintable(result.errorCode));
    QCOMPARE(host.values.value(QStringLiteral("minimumLength")), 416);
    QCOMPARE(host.values.value(QStringLiteral("maximumLength")), 416);
}

// An offset Plasma holds past the screen's corner (its ruler can leave one
// there: an arrow key on its position handle while the panel's upper length
// limit is longer than the screen) does not stop Arch Dock from putting the
// panel back either: the offset is read as it is and set anew.
void PlasmaPanelAdapterTest::placesAPanelPlasmaHeldPastTheCorner()
{
    using namespace ArchDock;
    NativePanelPlacement placement;
    placement.offset = 8;
    FakePlasmaHost host;
    host.values[QStringLiteral("offset")] = -2176;
    const PlasmaPanelPlacementApplyResult result = fixtureAdapter(&host).applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), placement);
    QVERIFY2(result.success(), qPrintable(result.errorCode));
    QCOMPARE(host.values.value(QStringLiteral("offset")), 8);
}

// An offset or a length limit Plasma holds among the numbers Arch Dock's
// scripts answer with when they fail (-1000 to -1005; Plasma's ruler can
// leave one there) is read as the next number past them, a value still,
// never a failure. The read scripts Arch Dock sends are run here as Plasma's
// scripting runs them.
void PlasmaPanelAdapterTest::readsAHeldValueAmongTheFailureAnswersAsAValue()
{
    using namespace ArchDock;
    FakePlasmaHost host;
    (void)fixtureAdapter(&host).applyPlacement(
        42, QStringLiteral("panel-1"), QStringLiteral("owner-1"), NativePanelPlacement{});
    for (const QString &property :
         {QStringLiteral("offset"), QStringLiteral("minimumLength"), QStringLiteral("maximumLength")})
    {
        QString script;
        for (const QString &sent : std::as_const(host.scripts))
        {
            if (sent.contains(QStringLiteral("typeof panel.%1 === 'undefined'").arg(property)) &&
                !sent.contains(QStringLiteral("panel.%1 = ").arg(property)))
            {
                script = sent;
                break;
            }
        }
        QVERIFY2(!script.isEmpty(), qPrintable(QStringLiteral("no script reads %1").arg(property)));
        for (int held = -1007; held <= -999; ++held)
        {
            QJSEngine engine;
            const QString plasma = QStringLiteral(
                "var printed = '';"
                "function print(text) { printed = String(text); }"
                "var screenCount = 1;"
                "function screenGeometry(screen) { return {x: 0, y: 0, width: 1920, height: 1080}; }"
                "var held = {location: 'bottom', lengthMode: 'custom', offset: 8, length: 400,"
                " minimumLength: 600, maximumLength: 600, floating: true, height: 76, screen: 0,"
                " alignment: 'left', readConfig: function(key, fallback) {"
                "  return key === 'ownerToken' ? 'owner-1' : key === 'panelId' ? 'panel-1' : fallback; }};"
                "held.%1 = %2;"
                "function panelById(id) { return id === 42 ? held : null; }")
                .arg(property)
                .arg(held);
            const QJSValue answer = engine.evaluate(plasma + script + QStringLiteral("\nprinted;"));
            QVERIFY2(!answer.isError(), qPrintable(answer.toString()));
            const int read = held >= -1005 && held <= -1000 ? -1006 : held;
            QCOMPARE(answer.toString(), QStringLiteral("ARCHDOCK_RESULT:%1").arg(read));
        }
    }
}

// Qt's script engine, which runs one of Arch Dock's scripts here, needs an
// application object.
QTEST_GUILESS_MAIN(PlasmaPanelAdapterTest)

#include "PlasmaPanelAdapterTest.moc"
