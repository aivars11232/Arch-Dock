#include "PanelPlacement.h"

#include <QTest>

#include <algorithm>

namespace
{
bool hasIssue(const ArchDock::NativePanelPlacementResult &result,
              ArchDock::NativePlacementField field,
              ArchDock::NativePlacementIssueKind kind,
              ArchDock::NativePlacementIssueCode code)
{
    return std::any_of(
        result.issues.cbegin(),
        result.issues.cend(),
        [field, kind, code](const ArchDock::NativePlacementIssue &issue)
        {
            return issue.field == field && issue.kind == kind && issue.code == code;
        });
}

ArchDock::EdgeEnd endNamed(const QString &name)
{
    return name == QLatin1String("first") ? ArchDock::EdgeEnd::First
        : name == QLatin1String("last")   ? ArchDock::EdgeEnd::Last
                                          : ArchDock::EdgeEnd::Middle;
}

QString endName(ArchDock::EdgeEnd end)
{
    return end == ArchDock::EdgeEnd::First ? QStringLiteral("first")
        : end == ArchDock::EdgeEnd::Last   ? QStringLiteral("last")
                                           : QStringLiteral("middle");
}

// A panel as a row of an edge's plan writes it: "id end grows|stands
// length[/wanted]", its end first, last or middle, the length set for it
// and the length its icons need; then, where the row gives them,
// "own=<its own Offset>", "depth=<its size across the edge>" (48 where not
// given), "past=<how far from the screen's edge KWin shows it>",
// "shown=<the length it shows>", "frame=<start>+<length>" (where
// KWin shows it along the edge) and "written=<end>:<offset>" (where Plasma
// was last asked to stand it).
ArchDock::EdgePlanPanel planPanel(const QString &text)
{
    using namespace ArchDock;
    const QStringList part = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    EdgePlanPanel panel;
    panel.id = part.value(0);
    panel.end = endNamed(part.value(1));
    panel.grows = part.value(2) == QLatin1String("grows");
    panel.setLength = part.value(3).section(QLatin1Char('/'), 0, 0).toInt();
    panel.wantedLength = part.value(3).section(QLatin1Char('/'), 1, 1).toInt();
    panel.depth = 48;
    for (const QString &more : part.mid(4))
    {
        const QString key = more.section(QLatin1Char('='), 0, 0);
        const QString value = more.section(QLatin1Char('='), 1);
        if (key == QLatin1String("own"))
            panel.ownOffset = value.toInt();
        else if (key == QLatin1String("depth"))
            panel.depth = value.toInt();
        else if (key == QLatin1String("past"))
            panel.clearance = value.toInt();
        else if (key == QLatin1String("shown"))
            panel.shownLength = value.toInt();
        else if (key == QLatin1String("frame"))
            panel.frame = EdgeSpan{value.section(QLatin1Char('+'), 0, 0).toInt(),
                                   value.section(QLatin1Char('+'), 1).toInt()};
        else if (key == QLatin1String("written"))
            panel.written = EdgeWritten{endNamed(value.section(QLatin1Char(':'), 0, 0)),
                                        value.section(QLatin1Char(':'), 1).toInt()};
    }
    return panel;
}

// Another panel's window in the strip along the edge, "start+length
// clearance[..reach]": where it stands along the edge, and how far from the
// screen's edge it begins and, where given, ends.
ArchDock::EdgeWall planWall(const QString &text)
{
    const QString along = text.section(QLatin1Char(' '), 0, 0);
    const QString across = text.section(QLatin1Char(' '), 1);
    ArchDock::EdgeWall wall{
        {along.section(QLatin1Char('+'), 0, 0).toInt(), along.section(QLatin1Char('+'), 1).toInt()},
        across.section(QStringLiteral(".."), 0, 0).toInt()};
    if (across.contains(QStringLiteral("..")))
        wall.reach = across.section(QStringLiteral(".."), 1).toInt();
    return wall;
}

// The plan as a row reads it: for a panel that grows, "id end offset
// lower..upper start+length", the corner its offset counts from (middle for
// a panel in the middle), the offset, Plasma's two length limits and where it
// is planned to stand; for one that does not, "id stands start+length".
QString planText(const QList<ArchDock::EdgePlanEntry> &plan)
{
    QStringList entries;
    for (const ArchDock::EdgePlanEntry &entry : plan)
    {
        entries.append(entry.grows
                           ? QStringLiteral("%1 %2 %3 %4..%5 %6+%7")
                                 .arg(entry.id, endName(entry.at))
                                 .arg(entry.offset)
                                 .arg(entry.minimumLength)
                                 .arg(entry.maximumLength)
                                 .arg(entry.span.start)
                                 .arg(entry.span.length)
                           : QStringLiteral("%1 stands %2+%3")
                                 .arg(entry.id)
                                 .arg(entry.span.start)
                                 .arg(entry.span.length));
    }
    return entries.join(QStringLiteral(", "));
}
}

class PanelPlacementTest final : public QObject
{
    Q_OBJECT

private slots:
    void defaultsAreCanonical();
    void normalizesObservedAliases();
    void mapsAlignmentAliasesByOrientation();
    void keepsLengthModesDistinct();
    void acceptsDimensionBoundaries();
    void rejectsInvalidValues();
    void rejectsInvalidLengthCombinations();
    void reportsUnsupportedRequests();
    void preservesStableScreenIdWithFallback();
    void edgePlanGivesEachPanelItsRoom_data();
    void edgePlanGivesEachPanelItsRoom();
    void edgePlanTellsEachPanelsUsualPlace();
};

void PanelPlacementTest::defaultsAreCanonical()
{
    using namespace ArchDock;

    const NativePanelPlacement defaults = defaultNativePanelPlacement();
    QCOMPARE(defaults.screen.stableId, QString{});
    QCOMPARE(defaults.screen.fallbackIndex, 0);
    QCOMPARE(defaults.edge, NativePanelEdge::Bottom);
    QCOMPARE(defaults.alignment, NativePanelAlignment::Center);
    QCOMPARE(defaults.offset, 0);
    QCOMPARE(defaults.thickness, 76);
    QCOMPARE(defaults.lengthMode, NativePanelLengthMode::Fixed);
    QCOMPARE(defaults.minimumLength, kNativePanelMinimumDimension);
    QCOMPARE(defaults.maximumLength, kNativePanelFitLimit);
    QCOMPARE(defaults.fixedLength, 720);
    QCOMPARE(defaults.floatingMargin, 0);
    QCOMPARE(defaults.visibilityMode, NativePanelVisibilityMode::Always);
    QCOMPARE(defaults.reservedSpace, NativePanelReservedSpace::Automatic);

    const NativePanelPlacementResult result = normalizeNativePanelPlacement({});
    QVERIFY(result.isValid());
    QVERIFY(result.isSupported());
    QVERIFY(result.issues.isEmpty());
    QVERIFY(result.placement.has_value());
    QCOMPARE(result.placement->edge, defaults.edge);
    QCOMPARE(result.placement->lengthMode, defaults.lengthMode);
}

void PanelPlacementTest::normalizesObservedAliases()
{
    using namespace ArchDock;

    NativePanelPlacementRequest request;
    request.screenStableId = QStringLiteral("  output:DP-1  ");
    request.edge = QStringLiteral(" Top_Edge ");
    request.alignment = QStringLiteral("left");
    request.lengthMode = QStringLiteral("custom");
    request.visibilityMode = QStringLiteral("auto_hide");
    request.reservedSpace = QStringLiteral("windows-go-below");

    NativePlacementCapabilities capabilities;
    capabilities.supportsReservedSpace = true;
    const NativePanelPlacementResult result = normalizeNativePanelPlacement(
        request, capabilities);

    QVERIFY(result.isValid());
    QVERIFY(result.isSupported());
    QVERIFY(result.placement.has_value());
    QCOMPARE(result.placement->screen.stableId, QStringLiteral("output:DP-1"));
    QCOMPARE(result.placement->edge, NativePanelEdge::Top);
    QCOMPARE(result.placement->alignment, NativePanelAlignment::Start);
    QCOMPARE(result.placement->lengthMode, NativePanelLengthMode::Fixed);
    QCOMPARE(result.placement->visibilityMode, NativePanelVisibilityMode::AutoHide);
    QCOMPARE(result.placement->reservedSpace, NativePanelReservedSpace::DoNotReserve);
}

void PanelPlacementTest::mapsAlignmentAliasesByOrientation()
{
    using namespace ArchDock;

    NativePanelPlacementRequest verticalStart;
    verticalStart.edge = QStringLiteral("left");
    verticalStart.alignment = QStringLiteral("right");
    const NativePanelPlacementResult startResult = normalizeNativePanelPlacement(
        verticalStart);
    QVERIFY(startResult.isSupported());
    QCOMPARE(startResult.placement->alignment, NativePanelAlignment::Start);

    NativePanelPlacementRequest verticalEnd = verticalStart;
    verticalEnd.alignment = QStringLiteral("left");
    const NativePanelPlacementResult endResult = normalizeNativePanelPlacement(verticalEnd);
    QVERIFY(endResult.isSupported());
    QCOMPARE(endResult.placement->alignment, NativePanelAlignment::End);

    NativePanelPlacementRequest currentVerticalAlias = verticalStart;
    currentVerticalAlias.alignment = QStringLiteral("top");
    const NativePanelPlacementResult topResult = normalizeNativePanelPlacement(
        currentVerticalAlias);
    QVERIFY(topResult.isSupported());
    QCOMPARE(topResult.placement->alignment, NativePanelAlignment::Start);
}

void PanelPlacementTest::keepsLengthModesDistinct()
{
    using namespace ArchDock;

    NativePanelPlacementRequest fit;
    fit.lengthMode = QStringLiteral("fit");
    const NativePanelPlacementResult fitResult = normalizeNativePanelPlacement(fit);
    QVERIFY(fitResult.isSupported());
    QCOMPARE(fitResult.placement->lengthMode, NativePanelLengthMode::Fit);

    NativePanelPlacementRequest fixed;
    fixed.lengthMode = QStringLiteral("fixed");
    const NativePanelPlacementResult fixedResult = normalizeNativePanelPlacement(fixed);
    QVERIFY(fixedResult.isSupported());
    QCOMPARE(fixedResult.placement->lengthMode, NativePanelLengthMode::Fixed);

    NativePanelPlacementRequest fill;
    fill.lengthMode = QStringLiteral("fill");
    const NativePanelPlacementResult fillResult = normalizeNativePanelPlacement(fill);
    QVERIFY(fillResult.isSupported());
    QCOMPARE(fillResult.placement->lengthMode, NativePanelLengthMode::Fill);

    NativePanelPlacementRequest dynamic;
    dynamic.dynamicLength = true;
    const NativePanelPlacementResult dynamicResult = normalizeNativePanelPlacement(dynamic);
    QVERIFY(dynamicResult.isSupported());
    QCOMPARE(dynamicResult.placement->lengthMode, NativePanelLengthMode::Fit);
}

void PanelPlacementTest::acceptsDimensionBoundaries()
{
    using namespace ArchDock;

    NativePanelPlacementRequest minimum;
    minimum.thickness = kNativePanelMinimumDimension;
    minimum.minimumLength = kNativePanelMinimumDimension;
    minimum.maximumLength = kNativePanelMinimumDimension;
    minimum.fixedLength = kNativePanelMinimumDimension;
    const NativePanelPlacementResult minimumResult = normalizeNativePanelPlacement(minimum);
    QVERIFY(minimumResult.isSupported());

    NativePanelPlacementRequest maximum;
    maximum.screenFallbackIndex = 9;
    maximum.offset = kNativePanelMaximumDimension;
    maximum.thickness = kNativePanelMaximumDimension;
    maximum.minimumLength = kNativePanelMaximumDimension;
    maximum.maximumLength = kNativePanelMaximumDimension;
    maximum.fixedLength = kNativePanelMaximumDimension;
    maximum.floatingMargin = 1;
    NativePlacementCapabilities capabilities;
    capabilities.supportsFloatingMargin = true;
    const NativePanelPlacementResult maximumResult = normalizeNativePanelPlacement(
        maximum, capabilities);
    QVERIFY(maximumResult.isSupported());
    QCOMPARE(maximumResult.placement->screen.fallbackIndex, 9);
    QCOMPARE(maximumResult.placement->thickness, kNativePanelMaximumDimension);
}

void PanelPlacementTest::rejectsInvalidValues()
{
    using namespace ArchDock;

    NativePanelPlacementRequest request;
    request.screenFallbackIndex = -1;
    request.edge = QStringLiteral("free");
    request.alignment = QStringLiteral("diagonal");
    request.offset = -1;
    request.thickness = kNativePanelMinimumDimension - 1;
    request.minimumLength = kNativePanelMinimumDimension - 1;
    request.maximumLength = kNativePanelMaximumDimension + 1;
    request.fixedLength = kNativePanelMinimumDimension - 1;
    request.floatingMargin = -1;
    request.lengthMode = QStringLiteral("stretch");
    request.visibilityMode = QStringLiteral("sometimes");
    request.reservedSpace = QStringLiteral("maybe");

    const NativePanelPlacementResult result = normalizeNativePanelPlacement(request);
    QVERIFY(!result.isValid());
    QVERIFY(!result.isSupported());
    QVERIFY(!result.placement.has_value());
    QVERIFY(hasIssue(result,
                     NativePlacementField::ScreenFallbackIndex,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::OutOfRange));
    QVERIFY(hasIssue(result,
                     NativePlacementField::Edge,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::UnknownAlias));
    QVERIFY(hasIssue(result,
                     NativePlacementField::Alignment,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::UnknownAlias));
    QVERIFY(hasIssue(result,
                     NativePlacementField::Offset,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::OutOfRange));
    QVERIFY(hasIssue(result,
                     NativePlacementField::Thickness,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::OutOfRange));
    QVERIFY(hasIssue(result,
                     NativePlacementField::LengthMode,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::UnknownAlias));
    QVERIFY(hasIssue(result,
                     NativePlacementField::MinimumLength,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::OutOfRange));
    QVERIFY(hasIssue(result,
                     NativePlacementField::MaximumLength,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::OutOfRange));
    QVERIFY(hasIssue(result,
                     NativePlacementField::FixedLength,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::OutOfRange));
    QVERIFY(hasIssue(result,
                     NativePlacementField::FloatingMargin,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::OutOfRange));
    QVERIFY(hasIssue(result,
                     NativePlacementField::VisibilityMode,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::UnknownAlias));
    QVERIFY(hasIssue(result,
                     NativePlacementField::ReservedSpace,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::UnknownAlias));
}

void PanelPlacementTest::rejectsInvalidLengthCombinations()
{
    using namespace ArchDock;

    NativePanelPlacementRequest inverted;
    inverted.minimumLength = 800;
    inverted.maximumLength = 700;
    inverted.fixedLength = 750;
    const NativePanelPlacementResult invertedResult = normalizeNativePanelPlacement(inverted);
    QVERIFY(!invertedResult.isValid());
    QVERIFY(hasIssue(invertedResult,
                     NativePlacementField::MaximumLength,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::MinimumExceedsMaximum));

    NativePanelPlacementRequest fixedOutsideRange;
    fixedOutsideRange.minimumLength = 100;
    fixedOutsideRange.maximumLength = 200;
    fixedOutsideRange.fixedLength = 300;
    const NativePanelPlacementResult fixedResult = normalizeNativePanelPlacement(
        fixedOutsideRange);
    QVERIFY(!fixedResult.isValid());
    QVERIFY(hasIssue(fixedResult,
                     NativePlacementField::FixedLength,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::FixedLengthOutsideRange));

    NativePanelPlacementRequest conflictingMode;
    conflictingMode.lengthMode = QStringLiteral("fill");
    conflictingMode.dynamicLength = false;
    const NativePanelPlacementResult conflictResult = normalizeNativePanelPlacement(
        conflictingMode);
    QVERIFY(!conflictResult.isValid());
    QVERIFY(hasIssue(conflictResult,
                     NativePlacementField::LengthMode,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::ConflictingValues));
}

void PanelPlacementTest::reportsUnsupportedRequests()
{
    using namespace ArchDock;

    NativePanelPlacementRequest request;
    request.floatingMargin = 8;
    request.reservedSpace = QStringLiteral("reserve");

    const NativePanelPlacementResult unsupported = normalizeNativePanelPlacement(request);
    QVERIFY(unsupported.isValid());
    QVERIFY(!unsupported.isSupported());
    QVERIFY(unsupported.placement.has_value());
    QVERIFY(hasIssue(unsupported,
                     NativePlacementField::FloatingMargin,
                     NativePlacementIssueKind::UnsupportedRequest,
                     NativePlacementIssueCode::CapabilityUnavailable));
    QVERIFY(hasIssue(unsupported,
                     NativePlacementField::ReservedSpace,
                     NativePlacementIssueKind::UnsupportedRequest,
                     NativePlacementIssueCode::CapabilityUnavailable));

    NativePlacementCapabilities capabilities;
    capabilities.supportsFloatingMargin = true;
    capabilities.supportsReservedSpace = true;
    const NativePanelPlacementResult supported = normalizeNativePanelPlacement(
        request, capabilities);
    QVERIFY(supported.isValid());
    QVERIFY(supported.isSupported());
    QVERIFY(supported.issues.isEmpty());
}

void PanelPlacementTest::preservesStableScreenIdWithFallback()
{
    using namespace ArchDock;

    NativePanelPlacementRequest request;
    request.screenStableId = QStringLiteral("  output:missing  ");
    request.screenFallbackIndex = 3;

    const NativePanelPlacementResult result = normalizeNativePanelPlacement(request);
    QVERIFY(result.isSupported());
    QVERIFY(result.placement.has_value());
    QCOMPARE(result.placement->screen.stableId, QStringLiteral("output:missing"));
    QCOMPARE(result.placement->screen.fallbackIndex, 3);
}

// Where Arch Dock asks Plasma to stand each of its panels along one edge of a
// screen, and how long Plasma may make it. A panel that grows with its icons
// gets the length set for it as Plasma's shorter limit and, as the longer
// one, the free room ahead of it, so Plasma makes it as long as its icons
// need. It stands at its own spot: 8 px in from its corner, past the panels
// listed before it there, and its own Offset further. Where its icons need
// more room than lies ahead, it moves back along the edge into the free room
// behind it, as far as it needs; with no free room left, it is as long as the
// room (its icons drawn smaller). It keeps 8 px from the screen's far end and
// from every other panel. A panel listed after it keeps the room for the
// length set for it; one after it at the same corner moves along past it. A
// panel in the middle that cannot stay there for a panel beside it leaves the
// middle and is asked for at the first corner, with an offset. Another
// panel's window counts where it stands in the panel's strip along the edge;
// one that ends before the strip does not. Where KWin shows the panel tells
// where its offset counts from: from the end of a side panel's window that
// KWin laid it beside, but never from where a window report not yet up to
// date puts it. A panel that does not grow stands where it stands, counted by
// the length it shows. The edge is 800 px long unless a row says otherwise.
void PanelPlacementTest::edgePlanGivesEachPanelItsRoom_data()
{
    QTest::addColumn<int>("side");
    QTest::addColumn<QStringList>("panels");
    QTest::addColumn<QStringList>("walls");
    QTest::addColumn<QString>("expected");

    const QStringList none;
    QTest::newRow("alone at the start") << 800 << QStringList{"a first grows 300"} << none
                                        << "a first 8 300..784 8+300";
    QTest::newRow("alone at the start, its icons needing more") << 800 << QStringList{"a first grows 300/500"} << none
                                                                << "a first 8 300..784 8+500";
    QTest::newRow("alone at the end") << 800 << QStringList{"a last grows 300/500"} << none
                                      << "a last 8 300..784 292+500";
    QTest::newRow("alone in the middle") << 800 << QStringList{"a middle grows 300/500"} << none
                                         << "a middle 8 300..784 150+500";
    QTest::newRow("its Offset past the room it needs: moved back") << 800
        << QStringList{"a first grows 300/600 own=300"} << none << "a first 192 300..600 192+600";
    QTest::newRow("its icons needing less again: back at its spot") << 800
        << QStringList{"a first grows 300/400 own=300"} << none << "a first 308 300..484 308+400";
    QTest::newRow("needing more than the whole edge: as long as the room") << 800
        << QStringList{"a first grows 300/2000"} << none << "a first 8 300..784 8+784";
    QTest::newRow("an Offset below zero: at its corner") << 800 << QStringList{"a first grows 300 own=-8"} << none
                                                         << "a first 0 300..792 0+300";
    QTest::newRow("as long as its side: the whole side") << 800 << QStringList{"a first grows 800"} << none
                                                         << "a first 0 800..800 0+800";
    QTest::newRow("on a very wide screen: its whole side") << 6000 << QStringList{"a first grows 300"} << none
                                                           << "a first 8 300..5984 8+300";
    QTest::newRow("on a screen wider than the longest panel") << 20000 << QStringList{"a first grows 300"} << none
                                                              << "a first 8 300..16384 8+300";
    QTest::newRow("two at one corner: the second past the first") << 800
        << QStringList{"a first grows 300/400", "b first grows 200"} << none
        << "a first 8 300..400 8+400, b first 416 200..376 416+200";
    QTest::newRow("two at one corner: the first takes what the second leaves") << 800
        << QStringList{"a first grows 300/700", "b first grows 200"} << none
        << "a first 8 300..576 8+576, b first 592 200..200 592+200";
    QTest::newRow("a panel listed after it at the other corner keeps its room") << 800
        << QStringList{"a first grows 300/700", "b last grows 200"} << none
        << "a first 8 300..576 8+576, b last 8 200..200 592+200";
    QTest::newRow("listed first at the other corner, it moves back up to the later panel") << 800
        << QStringList{"b last grows 200/700", "a first grows 300"} << none
        << "b last 8 200..476 316+476, a first 8 300..300 8+300";
    QTest::newRow("in the middle, a panel beside it: it leaves the middle") << 800
        << QStringList{"a middle grows 300/500"} << QStringList{"600+200 0"} << "a first 92 300..500 92+500";
    QTest::newRow("a Plasma panel along the edge ahead of it") << 800 << QStringList{"a first grows 300/500"}
                                                               << QStringList{"350+100 0"} << "a first 8 300..334 8+334";
    QTest::newRow("a side panel running down into its strip") << 800 << QStringList{"a first grows 300"}
                                                              << QStringList{"0+60 0"} << "a first 68 300..724 68+300";
    QTest::newRow("a side panel ending above its strip") << 800 << QStringList{"a first grows 300"}
                                                         << QStringList{"0+60 48"} << "a first 8 300..784 8+300";
    QTest::newRow("the same side panel over a deeper panel") << 800 << QStringList{"a first grows 300 depth=76"}
                                                             << QStringList{"0+60 48"}
                                                             << "a first 68 300..724 68+300";
    // KWin stands a panel in front of another along the same edge that keeps
    // room there: that one is not in its way, and it grows and moves as if
    // alone. A side panel reaching down past the other one still is.
    QTest::newRow("in front of a panel filling the edge") << 800
        << QStringList{"a middle grows 300/500 depth=76 past=56"} << QStringList{"0+800 0..56"}
        << "a middle 8 300..784 150+500";
    QTest::newRow("in front of a panel filling the edge, too little room ahead") << 800
        << QStringList{"a first grows 300/600 own=300 past=56"} << QStringList{"0+800 0..56"}
        << "a first 192 300..600 192+600";
    QTest::newRow("in front of a panel filling the edge, beside a side panel") << 800
        << QStringList{"a first grows 300 past=56"} << QStringList{"0+800 0..56", "0+60 56..800"}
        << "a first 68 300..724 68+300";
    QTest::newRow("over a panel filling the edge that keeps no room") << 800
        << QStringList{"a first grows 300"} << QStringList{"0+800 0..56"} << "a first 8 300..784 8+300";
    QTest::newRow("laid by KWin beside a side panel: its offset counts from there") << 800
        << QStringList{"a first grows 300 frame=68+300 written=first:8"} << QStringList{"0+60 0"}
        << "a first 8 300..724 68+300";
    QTest::newRow("at the end, laid by KWin beside a side panel") << 800
        << QStringList{"a last grows 300 frame=432+300 written=last:8"} << QStringList{"740+60 0"}
        << "a last 8 300..724 432+300";
    QTest::newRow("a window report not yet up to date moves nothing") << 800
        << QStringList{"a first grows 300 frame=8+300 written=first:68"} << QStringList{"0+60 0"}
        << "a first 68 300..724 68+300";
    QTest::newRow("a panel that does not grow, by the length KWin shows") << 800
        << QStringList{"f first stands 300 frame=8+500", "a first grows 200"} << none
        << "f stands 8+500, a first 516 200..276 516+200";
    QTest::newRow("a panel that does not grow, by the length it shows") << 800
        << QStringList{"f first stands 300 shown=500", "a first grows 200"} << none
        << "f stands 8+500, a first 516 200..276 516+200";
    // Set longer than the free room past what stands at its corner: it never
    // runs past the screen's end, standing over what is in its way as little
    // as it can.
    QTest::newRow("set longer than its free room: on the screen") << 800 << QStringList{"a first grows 720"}
                                                                   << QStringList{"8+76 0"}
                                                                   << "a first 72 720..720 72+720";
    QTest::newRow("centred, set longer than its free room: on the screen") << 800
        << QStringList{"a middle grows 720"} << QStringList{"8+76 0"} << "a first 72 720..720 72+720";
    QTest::newRow("at the end, set longer than its free room: on the screen") << 800
        << QStringList{"a last grows 720"} << QStringList{"716+76 0"} << "a last 72 720..720 8+720";
}

void PanelPlacementTest::edgePlanGivesEachPanelItsRoom()
{
    QFETCH(int, side);
    QFETCH(QStringList, panels);
    QFETCH(QStringList, walls);
    QFETCH(QString, expected);

    QList<ArchDock::EdgePlanPanel> planned;
    for (const QString &panel : panels)
        planned.append(planPanel(panel));
    QList<ArchDock::EdgeWall> windows;
    for (const QString &wall : walls)
        windows.append(planWall(wall));
    QCOMPARE(planText(ArchDock::planEdge(side, planned, windows)), expected);
}

// A panel's usual place counts the panels before it at its corner by the
// length they are planned at, grown ones too, and not its own Offset.
void PanelPlacementTest::edgePlanTellsEachPanelsUsualPlace()
{
    const QList<ArchDock::EdgePlanEntry> plan = ArchDock::planEdge(
        1200,
        {planPanel(QStringLiteral("a first grows 300/500")), planPanel(QStringLiteral("b last grows 100")),
         planPanel(QStringLiteral("c first grows 200 own=50")), planPanel(QStringLiteral("d first stands 100 shown=120")),
         planPanel(QStringLiteral("e first grows 60"))},
        {});
    QList<int> usual;
    for (const ArchDock::EdgePlanEntry &entry : plan)
        usual.append(entry.usual);
    QCOMPARE(usual, QList<int>({8, 8, 516, 724, 852}));
    QCOMPARE(plan.at(2).offset, 566);
    QCOMPARE(ArchDock::planEdge(800, {planPanel(QStringLiteral("a middle grows 300 own=50"))}, {}).constFirst().usual, 8);
}

QTEST_APPLESS_MAIN(PanelPlacementTest)

#include "PanelPlacementTest.moc"
