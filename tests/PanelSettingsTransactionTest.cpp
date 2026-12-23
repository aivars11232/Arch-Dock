#include "panel/PanelSettingsTransaction.h"
#include "model/PanelEdgeSize.h"

#include <QTest>

using ArchDock::PanelDefinition;
using ArchDock::PanelSettingsHostResult;
using ArchDock::PanelSettingsTransaction;
using ArchDock::PanelSettingsTransactionOutcome;
using ArchDock::PanelSettingsTransactionRequest;
using ArchDock::PanelSettingsTransactionStatus;

class PanelSettingsTransactionTest final : public QObject
{
    Q_OBJECT

private slots:
    void completeCandidateIsNormalizedAndRevisioned();
    void tileDraftPersistsWithoutChangingTheBaseline();
    void everyOfferedMagnificationReachIsKept();
    void invalidCandidateIsRejectedWithoutChangingSnapshot();
    void unknownAndHiddenCandidatesAreRejectedWithoutChangingSnapshot();
    void staleRevisionIsAConflict();
    void protectedRevisionCannotBeInjected();
    void capabilityValidationRunsAfterCandidateNormalization();
    void capabilityRejectionStopsBeforePersistenceAndHostApplication();
    void requiredHostFailuresAreAttachedAndFailTheOutcome();
    void movesAcrossKeepThicknessAndLength();
};

void PanelSettingsTransactionTest::completeCandidateIsNormalizedAndRevisioned()
{
    PanelDefinition current = PanelDefinition::defaults(
        QStringLiteral("bottom"),
        QStringLiteral("Bottom panel"),
        QStringLiteral("bottom"),
        true);
    current.settingsRevision = 7;
    const QVariantMap globals{{QStringLiteral("magnification"), 1.4}};
    const QVariantMap candidateGlobals{{QStringLiteral("magnification"), 1.8}};
    PanelSettingsTransactionRequest request{
        QStringLiteral("bottom"),
        7,
        {
            {QStringLiteral("iconSize"), 999},
            {QStringLiteral("opacity"), 0.75},
        },
        {{QStringLiteral("magnification"), 1.8}},
    };
    PanelSettingsTransactionOutcome outcome;

    const auto draft = PanelSettingsTransaction::prepare(
        current, globals, candidateGlobals, request, &outcome);

    QVERIFY(draft.has_value());
    QCOMPARE(outcome.status, PanelSettingsTransactionStatus::Prepared);
    QCOMPARE(draft->previousPanel, current);
    QCOMPARE(draft->previousPanel.iconStyle.size, 52);
    QCOMPARE(draft->candidatePanel.iconStyle.size, 128);
    QCOMPARE(draft->candidatePanel.surface.opacity, 0.75);
    QCOMPARE(draft->candidatePanel.settingsRevision, quint64{8});
    QCOMPARE(draft->previousGlobals, globals);
    QCOMPARE(draft->candidateGlobals, candidateGlobals);
}

void PanelSettingsTransactionTest::tileDraftPersistsWithoutChangingTheBaseline()
{
    const auto current = PanelDefinition::defaults("tiles", "Tiles", "free", false);
    PanelSettingsTransactionRequest request{"tiles", 0, {
        {"iconTilesEnabled", false}, {"iconTileMode", "custom"},
        {"iconShape", "hexagon"}, {"iconTileColor", "#FF22CC"},
        {"iconTileOpacity", 0.35}, {"iconTileBorderColor", "#80224466"},
        {"iconTileBorderWidth", 99.0}}, {}};
    PanelSettingsTransactionOutcome outcome;
    const auto draft = PanelSettingsTransaction::prepare(current, {}, {}, request, &outcome);
    QVERIFY(draft);
    QCOMPARE(current.iconStyle.tileMode, QStringLiteral("style"));
    QVERIFY(current.iconStyle.tilesEnabled);
    const auto restored = PanelDefinition::fromLegacyMap(draft->candidatePanel.toPersistedMap());
    QVERIFY(restored);
    QCOMPARE(restored->iconStyle, draft->candidatePanel.iconStyle);
    QVERIFY(!restored->iconStyle.tilesEnabled);
    QCOMPARE(restored->iconStyle.tileColor, QStringLiteral("#ff22cc"));
    QCOMPARE(restored->iconStyle.tileOpacity, 0.35);
    QCOMPARE(restored->iconStyle.tileBorderWidth, 8.0);
    QCOMPARE(restored->settingsRevision, quint64{1});
    request.panelValues.insert("iconTileColor", "invalid-color");
    const auto safe = PanelSettingsTransaction::prepare(current, {}, {}, request, &outcome);
    QVERIFY(safe);
    QCOMPARE(safe->candidatePanel.iconStyle.tileColor, QStringLiteral("#334155"));
}

void PanelSettingsTransactionTest::everyOfferedMagnificationReachIsKept()
{
    const auto current = PanelDefinition::defaults("reach", "Reach", "bottom", false);
    for (const double reach : {2.3, 2.4, 2.5})
    {
        PanelSettingsTransactionOutcome outcome;
        const auto draft = PanelSettingsTransaction::prepare(
            current, {}, {}, {"reach", 0, {{"magnificationRadius", reach}}, {}}, &outcome);
        QVERIFY(draft);
        QCOMPARE(draft->candidatePanel.motion.magnifyRadius, reach);
        const auto restored = PanelDefinition::fromLegacyMap(draft->candidatePanel.toPersistedMap());
        QVERIFY(restored);
        QCOMPARE(restored->motion.magnifyRadius, reach);
    }
}

void PanelSettingsTransactionTest::invalidCandidateIsRejectedWithoutChangingSnapshot()
{
    const PanelDefinition current = PanelDefinition::defaults(
        QStringLiteral("bottom"),
        QStringLiteral("Bottom panel"),
        QStringLiteral("bottom"),
        true);
    PanelSettingsTransactionRequest request{
        QStringLiteral("bottom"),
        0,
        {{QStringLiteral("hostKind"), QStringLiteral("free-desktop")}},
        {},
    };
    PanelSettingsTransactionOutcome outcome;

    const auto draft = PanelSettingsTransaction::prepare(
        current, {}, {}, request, &outcome);

    QVERIFY(!draft.has_value());
    QCOMPARE(outcome.status, PanelSettingsTransactionStatus::ValidationFailed);
    QCOMPARE(outcome.errorCode, QStringLiteral("protected-panel-field"));
    QCOMPARE(current.settingsRevision, quint64{0});
    QCOMPARE(current.placement.edge, QStringLiteral("bottom"));
}

void PanelSettingsTransactionTest::unknownAndHiddenCandidatesAreRejectedWithoutChangingSnapshot()
{
    const PanelDefinition current = PanelDefinition::defaults(
        QStringLiteral("bottom"),
        QStringLiteral("Bottom panel"),
        QStringLiteral("bottom"),
        true);
    const QVariantMap persistedBefore = current.toPersistedMap();

    const auto reject = [&current](const QString &key,
                                   const QVariant &value,
                                   const QString &expectedError)
    {
        PanelSettingsTransactionRequest request{
            QStringLiteral("bottom"),
            current.settingsRevision,
            {{key, value}},
            {},
        };
        PanelSettingsTransactionOutcome outcome;
        QVERIFY(!PanelSettingsTransaction::prepare(
            current, {}, {}, request, &outcome).has_value());
        QCOMPARE(outcome.status, PanelSettingsTransactionStatus::ValidationFailed);
        QCOMPARE(outcome.errorCode, expectedError);
        QCOMPARE(outcome.revision, current.settingsRevision);
    };

    reject(QStringLiteral("notASettingsField"), true,
           QStringLiteral("unknown-panel-field"));
    reject(QStringLiteral("physicsEnabled"), true,
           QStringLiteral("unavailable-panel-field"));
    reject(QStringLiteral("surface3D"),
           QVariantMap{{QStringLiteral("depth"), 12}},
           QStringLiteral("unavailable-panel-field"));
    reject(QStringLiteral("themeSource"), QStringLiteral("file:///forged"),
           QStringLiteral("unavailable-panel-field"));

    QCOMPARE(current.settingsRevision, quint64{0});
    QCOMPARE(current.toPersistedMap(), persistedBefore);
}

void PanelSettingsTransactionTest::staleRevisionIsAConflict()
{
    PanelDefinition current = PanelDefinition::defaults(
        QStringLiteral("bottom"),
        QStringLiteral("Bottom panel"),
        QStringLiteral("bottom"),
        true);
    current.settingsRevision = 12;
    PanelSettingsTransactionRequest request{
        QStringLiteral("bottom"),
        11,
        {{QStringLiteral("opacity"), 0.5}},
        {},
    };
    PanelSettingsTransactionOutcome outcome;

    QVERIFY(!PanelSettingsTransaction::prepare(
        current, {}, {}, request, &outcome).has_value());
    QCOMPARE(outcome.status, PanelSettingsTransactionStatus::RevisionConflict);
    QCOMPARE(outcome.errorCode, QStringLiteral("stale-revision"));
    QCOMPARE(outcome.previousRevision, quint64{12});
}

void PanelSettingsTransactionTest::protectedRevisionCannotBeInjected()
{
    const PanelDefinition current = PanelDefinition::defaults(
        QStringLiteral("bottom"),
        QStringLiteral("Bottom panel"),
        QStringLiteral("bottom"),
        true);
    PanelSettingsTransactionRequest request{
        QStringLiteral("bottom"),
        0,
        {{QStringLiteral("settingsRevision"), 44}},
        {},
    };
    PanelSettingsTransactionOutcome outcome;

    QVERIFY(!PanelSettingsTransaction::prepare(
        current, {}, {}, request, &outcome).has_value());
    QCOMPARE(outcome.status, PanelSettingsTransactionStatus::ValidationFailed);
    QCOMPARE(outcome.errorCode, QStringLiteral("protected-panel-field"));
}

void PanelSettingsTransactionTest::capabilityValidationRunsAfterCandidateNormalization()
{
    PanelDefinition current = PanelDefinition::defaults(
        QStringLiteral("bottom"),
        QStringLiteral("Bottom panel"),
        QStringLiteral("bottom"),
        true);
    current.settingsRevision = 7;
    PanelSettingsTransactionRequest request{
        QStringLiteral("bottom"),
        7,
        {{QStringLiteral("iconSize"), 999}},
        {},
    };
    PanelSettingsTransactionOutcome outcome;
    int validatorCalls = 0;
    PanelDefinition observedCandidate;

    const auto draft = PanelSettingsTransaction::prepare(
        current,
        {},
        {},
        request,
        &outcome,
        [&validatorCalls, &observedCandidate](const PanelDefinition &candidate)
        {
            ++validatorCalls;
            observedCandidate = candidate;
            return ArchDock::PanelCapabilityResolver::resolve(
                candidate,
                ArchDock::PanelCapabilityResolver::productionHostProfile(
                    candidate.host.kind),
                ArchDock::PanelCapabilityResolver::proceduralThemeProfile(),
                ArchDock::PanelCapabilityResolver::productionRenderers(),
                ArchDock::PanelCapabilityResolver::productionPlatform());
        });

    QVERIFY(draft.has_value());
    QCOMPARE(validatorCalls, 1);
    QCOMPARE(observedCandidate.iconStyle.size, 128);
    QCOMPARE(observedCandidate.settingsRevision, quint64{8});
    QCOMPARE(outcome.status, PanelSettingsTransactionStatus::Prepared);
    QVERIFY(outcome.capabilityResolution.has_value());
    QVERIFY(outcome.capabilityResolution->available);
}

void PanelSettingsTransactionTest::capabilityRejectionStopsBeforePersistenceAndHostApplication()
{
    PanelDefinition current = PanelDefinition::defaults(
        QStringLiteral("bottom"),
        QStringLiteral("Bottom panel"),
        QStringLiteral("bottom"),
        true);
    current.settingsRevision = 9;
    const PanelDefinition original = current;
    const QVariantMap savedDefinition = current.toPersistedMap();
    PanelSettingsTransactionRequest request{
        QStringLiteral("bottom"),
        9,
        {{QStringLiteral("layout"), QStringLiteral("ring")}},
        {},
    };
    PanelSettingsTransactionOutcome outcome;
    int validatorCalls = 0;
    int persistenceCalls = 0;
    int hostCalls = 0;
    PanelDefinition observedCandidate;

    const auto draft = PanelSettingsTransaction::prepare(
        current,
        {},
        {},
        request,
        &outcome,
        [&validatorCalls, &observedCandidate](const PanelDefinition &candidate)
        {
            ++validatorCalls;
            observedCandidate = candidate;
            return ArchDock::PanelCapabilityResolver::resolve(
                candidate,
                ArchDock::PanelCapabilityResolver::productionHostProfile(
                    candidate.host.kind),
                ArchDock::PanelCapabilityResolver::proceduralThemeProfile(),
                ArchDock::PanelCapabilityResolver::productionRenderers(),
                ArchDock::PanelCapabilityResolver::productionPlatform());
        });
    if (draft.has_value())
    {
        ++persistenceCalls;
        ++hostCalls;
    }

    QVERIFY(!draft.has_value());
    QCOMPARE(validatorCalls, 1);
    QCOMPARE(observedCandidate.layout.pathType, QStringLiteral("ring"));
    QCOMPARE(observedCandidate.settingsRevision, quint64{10});
    QCOMPARE(persistenceCalls, 0);
    QCOMPARE(hostCalls, 0);
    QCOMPARE(current, original);
    QCOMPARE(current.toPersistedMap(), savedDefinition);
    QCOMPARE(current.settingsRevision, quint64{9});
    QCOMPARE(outcome.previousRevision, quint64{9});
    QCOMPARE(outcome.revision, quint64{9});
    QCOMPARE(outcome.status, PanelSettingsTransactionStatus::ValidationFailed);
    QCOMPARE(outcome.errorCode, QStringLiteral("capability-unavailable"));
    QCOMPARE(outcome.errorMessage, QStringLiteral("host-layout-unsupported"));
    QVERIFY(outcome.capabilityResolution.has_value());
    QVERIFY(!outcome.capabilityResolution->available);
    QCOMPARE(outcome.capabilityResolution->reason,
             ArchDock::CapabilityReasonCode::HostLayoutUnsupported);
    QVERIFY(outcome.hostResults.isEmpty());

    const QVariantMap serialized = outcome.toVariantMap();
    QCOMPARE(serialized.value(QStringLiteral("errorCode")).toString(),
             QStringLiteral("capability-unavailable"));
    QCOMPARE(serialized.value(QStringLiteral("revision")).toULongLong(),
             quint64{9});
    QCOMPARE(serialized.value(QStringLiteral("capabilityResolution"))
                 .toMap()
                 .value(QStringLiteral("reasonCode"))
                 .toString(),
             QStringLiteral("host-layout-unsupported"));
}

void PanelSettingsTransactionTest::requiredHostFailuresAreAttachedAndFailTheOutcome()
{
    const QList<PanelSettingsHostResult> results{
        {
            QStringLiteral("native-placement"),
            true,
            true,
            QStringLiteral("applied"),
            {},
            {{QStringLiteral("verified"), true}},
        },
        {
            QStringLiteral("native-visibility"),
            true,
            false,
            QStringLiteral("failed"),
            QStringLiteral("readback-mismatch"),
            {{QStringLiteral("rollbackSucceeded"), true}},
        },
    };
    QVERIFY(!PanelSettingsTransaction::requiredHostsSucceeded(results));

    PanelSettingsTransactionOutcome outcome;
    outcome.status = PanelSettingsTransactionStatus::HostFailed;
    outcome.panelId = QStringLiteral("bottom");
    outcome.expectedRevision = 3;
    outcome.previousRevision = 3;
    outcome.revision = 4;
    outcome.rollbackRevision = 5;
    outcome.rolledBack = true;
    outcome.errorCode = QStringLiteral("required-host-apply-failed");
    outcome.hostResults = results;
    const QVariantMap serialized = outcome.toVariantMap();

    QVERIFY(!serialized.value(QStringLiteral("success")).toBool());
    QCOMPARE(serialized.value(QStringLiteral("status")).toString(),
             QStringLiteral("host-failed"));
    QCOMPARE(serialized.value(QStringLiteral("rollbackRevision")).toULongLong(),
             quint64{5});
    QCOMPARE(serialized.value(QStringLiteral("hostResults")).toList().size(), 2);
}

// A panel moved between a top or bottom edge and a side edge keeps its
// thickness and length: its width and height trade places. A size set anew
// in the same change stays as set.
void PanelSettingsTransactionTest::movesAcrossKeepThicknessAndLength()
{
    const QVariantMap top{{"edge", "top"}, {"width", 720}, {"height", 76}};
    QVariantMap change{{"edge", "left"}};
    QCOMPARE(ArchDock::keepThicknessAcrossEdges(top, &change), (QStringList{"width", "height"}));
    QCOMPARE(change.value("width").toInt(), 76);
    QCOMPARE(change.value("height").toInt(), 720);
    // Panel Studio's whole draft carries the sizes as saved: the same.
    change = {{"edge", "right"}, {"width", 720}, {"height", 76}, {"opacity", 0.5}};
    ArchDock::keepThicknessAcrossEdges(top, &change);
    QCOMPARE(change.value("width").toInt(), 76);
    QCOMPARE(change.value("height").toInt(), 720);
    QCOMPARE(change.value("opacity").toDouble(), 0.5);
    // A size set anew stays as set; the other is carried over.
    change = {{"edge", "left"}, {"width", 60}};
    QCOMPARE(ArchDock::keepThicknessAcrossEdges(top, &change), QStringList{"height"});
    QCOMPARE(change.value("width").toInt(), 60);
    QCOMPARE(change.value("height").toInt(), 720);
    change = {{"edge", "left"}, {"width", 92}, {"height", 600}};
    QVERIFY(ArchDock::keepThicknessAcrossEdges(top, &change).isEmpty());
    QCOMPARE(change.value("width").toInt(), 92);
    QCOMPARE(change.value("height").toInt(), 600);
    // Both sizes given, either set anew: both stay as given, as Panel Studio
    // turns its own draft (a length set equal to the old thickness too).
    change = {{"edge", "left"}, {"width", 76}, {"height", 76}};
    QVERIFY(ArchDock::keepThicknessAcrossEdges(top, &change).isEmpty());
    QCOMPARE(change.value("width").toInt(), 76);
    QCOMPARE(change.value("height").toInt(), 76);
    // Sizes already for the edge the panel goes to, as Arch Dock reads them
    // from Plasma's own settings: each one given stays as given, even one
    // equal to a size as it was, and only one left out is carried over. A
    // thickness as large as the old length is the panel's own there, though
    // read the usual way it looks sent as it was.
    const QVariantMap shortTop{{"edge", "top"}, {"width", 300}, {"height", 76}};
    change = {{"edge", "left"}, {"width", 300}};
    QCOMPARE(ArchDock::keepThicknessAcrossEdges(shortTop, &change, true), QStringList{"height"});
    QCOMPARE(change.value("width").toInt(), 300);
    QCOMPARE(change.value("height").toInt(), 300);
    change = {{"edge", "left"}, {"width", 300}};
    ArchDock::keepThicknessAcrossEdges(shortTop, &change);
    QCOMPARE(change.value("width").toInt(), 76);
    // Both given, each equal to the size it was: both stay as given.
    const QVariantMap wideTop{{"edge", "top"}, {"width", 150}, {"height", 76}};
    change = {{"edge", "left"}, {"width", 150}, {"height", 76}};
    QVERIFY(ArchDock::keepThicknessAcrossEdges(wideTop, &change, true).isEmpty());
    QCOMPARE(change.value("width").toInt(), 150);
    QCOMPARE(change.value("height").toInt(), 76);
    // None given: both carried over, as for any move across.
    change = {{"edge", "left"}};
    QCOMPARE(ArchDock::keepThicknessAcrossEdges(shortTop, &change, true),
             (QStringList{"width", "height"}));
    QCOMPARE(change.value("width").toInt(), 76);
    QCOMPARE(change.value("height").toInt(), 300);
    // And back to the bottom.
    const QVariantMap left{{"edge", "left"}, {"width", 76}, {"height", 720}};
    change = {{"edge", "bottom"}};
    ArchDock::keepThicknessAcrossEdges(left, &change);
    QCOMPARE(change.value("width").toInt(), 720);
    QCOMPARE(change.value("height").toInt(), 76);
    // Sizes saved before this rule, a side panel as thick as it was long,
    // are left as they are: moving such a panel back puts it right.
    const QVariantMap neverTurned{{"edge", "left"}, {"width", 720}, {"height", 76}};
    change = {{"edge", "top"}};
    QVERIFY(ArchDock::keepThicknessAcrossEdges(neverTurned, &change).isEmpty());
    QCOMPARE(change, (QVariantMap{{"edge", "top"}}));
    QVERIFY(ArchDock::sizesNeverTurned(neverTurned));
    QVERIFY(ArchDock::sizesNeverTurned({{"edge", "top"}, {"width", 76}, {"height", 420}}));
    QVERIFY(!ArchDock::sizesNeverTurned(top));
    QVERIFY(!ArchDock::sizesNeverTurned(left));
    // Sizes read from Plasma's own settings are never taken for such sizes:
    // Plasma lets a side panel be as thick as half the screen's width, so a
    // left panel 300 thick and 200 long, moved back to the top in Plasma,
    // keeps its thickness and its length there.
    const QVariantMap thickSide{{"edge", "left"}, {"width", 300}, {"height", 200}};
    QVERIFY(ArchDock::sizesNeverTurned(thickSide));
    change = {{"edge", "top"}};
    QCOMPARE(ArchDock::keepThicknessAcrossEdges(thickSide, &change, true), (QStringList{"width", "height"}));
    QCOMPARE(change.value("width").toInt(), 200);
    QCOMPARE(change.value("height").toInt(), 300);
    // Up to 256 thick a panel may be meant thicker than long: its sizes are
    // taken as they are and turned.
    const QVariantMap thickShort{{"edge", "left"}, {"width", 240}, {"height", 60}};
    QVERIFY(!ArchDock::sizesNeverTurned(thickShort));
    change = {{"edge", "bottom"}};
    QCOMPARE(ArchDock::keepThicknessAcrossEdges(thickShort, &change), (QStringList{"width", "height"}));
    QCOMPARE(change.value("width").toInt(), 60);
    QCOMPARE(change.value("height").toInt(), 240);
    // Same kind of edge, a free panel, or no edge in the change: nothing turns.
    for (const QVariantMap &same : {QVariantMap{{"edge", "bottom"}}, QVariantMap{{"edge", "free"}},
                                    QVariantMap{{"opacity", 0.5}}})
    {
        change = same;
        QVERIFY(ArchDock::keepThicknessAcrossEdges(top, &change).isEmpty());
        QCOMPARE(change, same);
    }
    QVERIFY(ArchDock::edgeTurnsAcross(" TOP", "Left"));
    QVERIFY(!ArchDock::edgeTurnsAcross("free", "left"));
    QVERIFY(!ArchDock::edgeTurnsAcross("left", "right"));
}

QTEST_MAIN(PanelSettingsTransactionTest)

#include "PanelSettingsTransactionTest.moc"
