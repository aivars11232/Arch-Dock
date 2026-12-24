#include "panel/PanelContentTransaction.h"
#include "model/PanelIconCapacity.h"

#include <QTest>

using ArchDock::PanelContent;
using ArchDock::PanelContentOperation;
using ArchDock::PanelContentOutcome;
using ArchDock::PanelContentRequest;
using ArchDock::PanelContentTransaction;
using ArchDock::PanelDefinition;

namespace
{

PanelDefinition freePanel()
{
    PanelDefinition definition = PanelDefinition::defaults(
        QStringLiteral("free-9"),
        QStringLiteral("Ring"),
        QStringLiteral("free"),
        false);
    definition.settingsRevision = 4;
    definition.content.type = QStringLiteral("launcher");
    definition.content.urls = {
        QStringLiteral("file:///tmp/a.desktop"),
        QStringLiteral("file:///tmp/Folder/"),
    };
    definition.content.applicationIds = {QStringLiteral("org.kde.kate")};
    definition.content.entryOrder = definition.content.canonicalEntryOrder();
    return definition.normalized();
}

const QString kA = PanelContent::urlEntryId(QStringLiteral("file:///tmp/a.desktop"));
const QString kFolder = PanelContent::urlEntryId(QStringLiteral("file:///tmp/Folder/"));
const QString kKate = QStringLiteral("org.kde.kate");

}

class PanelContentTransactionTest final : public QObject
{
    Q_OBJECT

private slots:
    void statusEntriesRemainInTheirOwnSegment()
    {
        auto panel = freePanel();
        auto status = panel.segments.first();
        status.id = "system"; status.source = "status"; status.order = 1;
        status.entryIds = {"status:cpu"};
        panel.segments.append(status);
        const QVariantList entries{QVariantMap{{"appId", kA}, {"pinned", true}},
            QVariantMap{{"appId", "status:cpu"}, {"isStatus", true}},
            QVariantMap{{"appId", "status:memory"}, {"isStatus", true}}};
        QString error;
        const auto rows = PanelContentTransaction::segmentEntries(panel, entries, &error, true);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(rows.size(), 2);
        QCOMPARE(rows.first().toMap().value("segmentId").toString(), "main");
        QCOMPARE(rows.last().toMap().value("segmentId").toString(), "system");
        QCOMPARE(rows.last().toMap().value("appId").toString(), "status:cpu");
        panel.segments.last().entryIds.clear();
        QCOMPARE(PanelContentTransaction::segmentEntries(panel, entries, &error, true).size(), 3);
        const QVariantList forged{QVariantMap{{"appId", "status:cpu"}, {"pinned", true}}};
        QVERIFY(PanelContentTransaction::segmentEntries(panel, forged, &error, true).isEmpty());
        QVERIFY(!error.isEmpty());
        // A panel being shown leaves out only the entry that is wrong.
        const QVariantList mixed{forged.first(), entries.at(0), entries.at(2)};
        QVERIFY(PanelContentTransaction::segmentEntries(panel, mixed, &error, true).isEmpty());
        QVERIFY(PanelContentTransaction::segmentEntries(panel, forged).isEmpty());
        const auto shown = PanelContentTransaction::segmentEntries(panel, mixed);
        QCOMPARE(shown.size(), 2);
        QCOMPARE(shown.first().toMap().value("appId").toString(), kA);
        QCOMPARE(shown.last().toMap().value("appId").toString(), "status:memory");
    }
    void canonicalOrderCoversEveryEntryExactlyOnce();
    void nativePanelsRefuseEveryOperation();
    void emptyEdgePanelsHoldTheirOwnEntries();
    void addAppendsNewUrlsAndSkipsDuplicates();
    void removeDropsExactlyOneEntry();
    void moveBeforeReordersDeterministically();
    void setOrderRequiresAPermutation();
    void everyChangeSpendsExactlyOneRevision();
    void segmentsPartitionEntriesWithoutStealing();
    void segmentClaimsFailClosed();
    void contentOperationsPreserveSegmentOwnership();
    void capacityFollowsTheShapeAndTheIconSize();
    void addStopsWhenTheShapeIsFull();
    void aHiltTakesItsRoomOffAnOpenPath();
};

// A shape holds its length in slots of an icon and a 16 pixel gap; bigger
// icons fit fewer, a row has no limit.
void PanelContentTransactionTest::capacityFollowsTheShapeAndTheIconSize()
{
    using ArchDock::panelIconCapacity;
    QCOMPARE(panelIconCapacity(QStringLiteral("circular"), 150, 52, 6), std::optional<int>(13));
    QCOMPARE(panelIconCapacity(QStringLiteral("ring"), 150, 84, 6), std::optional<int>(9));
    QCOMPARE(panelIconCapacity(QStringLiteral("hexagon"), 150, 52, 6), std::optional<int>(13));
    // An open arc holds one more than its slots: one at each end.
    QCOMPARE(panelIconCapacity(QStringLiteral("arc"), 150, 52, 6), std::optional<int>(6));
    // An ellipse is drawn 0.62 as tall as it is wide, so its outline is
    // shorter than a ring's (tst_DockGeometry counts the same).
    const struct { int radius; int icon; int room; } ellipses[] = {
        {100, 32, 10}, {100, 52, 7}, {100, 96, 4}, {150, 32, 16}, {150, 52, 11}, {150, 96, 6},
        {250, 32, 26}, {250, 52, 18}, {250, 96, 11}, {400, 32, 42}, {400, 52, 30}, {400, 96, 18}};
    for (const auto &ellipse : ellipses)
        QCOMPARE(panelIconCapacity(QStringLiteral("ellipse"), ellipse.radius, ellipse.icon, 6),
                 std::optional<int>(ellipse.room));
    QCOMPARE(ArchDock::panelMinimumRadius(QStringLiteral("ellipse"), 11, 52, 6), std::optional<int>(145));
    QCOMPARE(ArchDock::panelMaximumIconSize(QStringLiteral("ellipse"), 11, 150, 6), std::optional<int>(54));
    // A star is drawn with six points and its notches at 1 / √3 of the
    // radius, whatever number of corners is saved with it.
    for (const int savedSides : {3, 5, 6, 8, 12})
    {
        QCOMPARE(panelIconCapacity(QStringLiteral("star"), 150, 52, savedSides), std::optional<int>(15));
        QCOMPARE(ArchDock::panelMinimumRadius(QStringLiteral("star"), 15, 52, savedSides), std::optional<int>(148));
        QCOMPARE(ArchDock::panelMaximumIconSize(QStringLiteral("star"), 15, 150, savedSides), std::optional<int>(53));
    }
    // A Möbius band holds its length in slots less the two gaps where its
    // loops cross, a little less round its tight loop ends: at radius 150,
    // 12 to a ring's 13; ten need a radius of 125.
    QCOMPARE(panelIconCapacity(QStringLiteral("mobius"), 150, 52, 6), std::optional<int>(12));
    QCOMPARE(panelIconCapacity(QStringLiteral("mobius"), 200, 52, 6), std::optional<int>(17));
    QCOMPARE(ArchDock::panelMinimumRadius(QStringLiteral("mobius"), 10, 52, 6).value(), 125);
    QCOMPARE(panelIconCapacity(QStringLiteral("mobius"), 125, 52, 6), std::optional<int>(10));
    // Seen tilted, half its track is left to its icons: half as many fit.
    QCOMPARE(panelIconCapacity(QStringLiteral("circular"), 150, 52, 6, 1.0, 1.0, 0.5), std::optional<int>(6));
    QCOMPARE(ArchDock::panelMinimumRadius(QStringLiteral("circular"), 13, 52, 6, 1.0, 1.0, 0.5).value(), 282);
    // A 3D panel squeezed sideways holds fewer: its track is an ellipse of
    // radii 75 and 150, its icons as large as before.
    QCOMPARE(panelIconCapacity(QStringLiteral("circular"), 150, 52, 6, 0.5, 1.0), std::optional<int>(10));
    QVERIFY(!panelIconCapacity(QStringLiteral("horizontal"), 150, 52, 6).has_value());
    QVERIFY(!panelIconCapacity(QStringLiteral("grid"), 150, 52, 6).has_value());
    // The least radius and the largest icon that still hold them.
    QCOMPARE(ArchDock::panelMinimumRadius(QStringLiteral("circular"), 13, 52, 6), std::optional<int>(141));
    QCOMPARE(panelIconCapacity(QStringLiteral("circular"), 141, 52, 6), std::optional<int>(13));
    QCOMPARE(panelIconCapacity(QStringLiteral("circular"), 140, 52, 6), std::optional<int>(12));
    QCOMPARE(ArchDock::panelMaximumIconSize(QStringLiteral("circular"), 13, 150, 6), std::optional<int>(56));
    QCOMPARE(panelIconCapacity(QStringLiteral("circular"), 150, 57, 6), std::optional<int>(12));
    // On a small panel very large icons fit again, as the outline grows with
    // them; the largest size is the one before the first that does not fit.
    const struct { const char *layout; int radius; int count; int size; } small[] = {
        {"square", 64, 4, 74}, {"square", 48, 4, 51}, {"hexagon", 64, 4, 80}, {"star", 64, 5, 72},
        {"ring", 48, 4, 59}, {"semicircle", 60, 3, 78}};
    for (const auto &panel : small)
    {
        const QString layout = QString::fromLatin1(panel.layout);
        QCOMPARE(ArchDock::panelMaximumIconSize(layout, panel.count, panel.radius, 6), std::optional<int>(panel.size));
        QVERIFY(panelIconCapacity(layout, panel.radius, panel.size, 6).value() >= panel.count);
        QVERIFY(panelIconCapacity(layout, panel.radius, panel.size + 1, 6).value() < panel.count);
        QVERIFY(panelIconCapacity(layout, panel.radius, 512, 6).value() >= panel.count);
    }
    QCOMPARE(ArchDock::panelMinimumRadius(QStringLiteral("arc"), 6, 52, 6), std::optional<int>(150));
    QVERIFY(!ArchDock::panelMinimumRadius(QStringLiteral("horizontal"), 40, 52, 6).has_value());
}

// Icons are added only while the panel's shape has room for them side by
// side; the refusal says how many fit.
void PanelContentTransactionTest::addStopsWhenTheShapeIsFull()
{
    // A star that holds more icons than it has room for keeps them all: it
    // takes no more, and one can still be taken off.
    PanelDefinition star = freePanel();
    star.layout.pathType = QStringLiteral("star");
    star.layout.polygonSides = 12;
    star.layout.radius = 60;
    star.iconStyle.size = 52;
    for (int index = 0; index < 7; ++index)
        star.content.urls.append(QStringLiteral("file:///tmp/more-%1.desktop").arg(index));
    star.content.entryOrder = star.content.canonicalEntryOrder();
    QCOMPARE(ArchDock::panelIconCapacity(star), std::optional<int>(6));
    QCOMPARE(ArchDock::panelIconCount(star), 10);
    QVERIFY(!ArchDock::panelIconRoomRefusal(star, star).has_value());
    PanelContentOutcome starOutcome;
    PanelContentRequest starRequest;
    starRequest.operation = PanelContentOperation::Add;
    starRequest.urls = {QStringLiteral("file:///tmp/another.desktop")};
    QVERIFY(!PanelContentTransaction::prepare(star, starRequest, &starOutcome).has_value());
    QCOMPARE(starOutcome.errorCode, QStringLiteral("panel-full"));
    starRequest = PanelContentRequest();
    starRequest.operation = PanelContentOperation::Remove;
    starRequest.entryId = kKate;
    const auto fewer = PanelContentTransaction::prepare(star, starRequest, &starOutcome);
    QVERIFY2(fewer.has_value(), qPrintable(starOutcome.errorMessage));
    QCOMPARE(ArchDock::panelIconCount(*fewer), 9);

    PanelDefinition ring = freePanel();
    ring.layout.pathType = QStringLiteral("circular");
    ring.layout.radius = 60;
    ring.iconStyle.size = 52;
    QCOMPARE(ArchDock::panelIconCapacity(ring), std::optional<int>(5));
    QCOMPARE(ArchDock::panelIconCount(ring), 3);
    PanelContentRequest request;
    request.operation = PanelContentOperation::Add;
    request.urls = {QStringLiteral("file:///tmp/b.desktop"), QStringLiteral("file:///tmp/c.desktop")};
    PanelContentOutcome outcome;
    const auto filled = PanelContentTransaction::prepare(ring, request, &outcome);
    QVERIFY2(filled.has_value(), qPrintable(outcome.errorMessage));
    QCOMPARE(ArchDock::panelIconCount(*filled), 5);
    request.urls = {QStringLiteral("file:///tmp/d.desktop")};
    QVERIFY(!PanelContentTransaction::prepare(*filled, request, &outcome).has_value());
    QVERIFY(!outcome.success);
    QCOMPARE(outcome.errorCode, QStringLiteral("panel-full"));
    QVERIFY(outcome.errorMessage.contains(QStringLiteral("5 icons")));
    // A row grows with its icons.
    PanelDefinition row = *filled;
    row.layout.pathType = QStringLiteral("horizontal");
    QVERIFY(PanelContentTransaction::prepare(row, request, &outcome).has_value());

    // The icon in the seat of a free flat panel's decoration takes no place in
    // the row: a full ring takes a sixth icon, or one on its way to the seat.
    PanelDefinition seated = *filled;
    seated.surface.parameters3D.insert(QStringLiteral("panelDecoration"), QStringLiteral("raptor-hull"));
    PanelDefinition freeSeat = seated;
    seated.surface.parameters3D.insert(QStringLiteral("panelDecorationSeat"), kKate);
    QCOMPARE(ArchDock::panelIconCount(seated), 4);
    const auto six = PanelContentTransaction::prepare(seated, request, &outcome);
    QVERIFY2(six.has_value(), qPrintable(outcome.errorMessage));
    QCOMPARE(six->content.canonicalEntryOrder().size(), 6);
    QCOMPARE(ArchDock::panelIconCount(*six), 5);
    PanelContentRequest next = request;
    next.urls = {QStringLiteral("file:///tmp/e.desktop")};
    QVERIFY(!PanelContentTransaction::prepare(*six, next, &outcome).has_value());
    QCOMPARE(outcome.errorCode, QStringLiteral("panel-full"));
    QVERIFY(!PanelContentTransaction::prepare(freeSeat, request, &outcome).has_value());
    PanelContentRequest toSeat = request;
    toSeat.forSeat = true;
    QVERIFY(PanelContentTransaction::prepare(freeSeat, toSeat, &outcome).has_value());
    // In a seat that is taken, the icon there would go back to a full row.
    toSeat.urls = next.urls;
    QVERIFY(!PanelContentTransaction::prepare(*six, toSeat, &outcome).has_value());
    QCOMPARE(outcome.errorCode, QStringLiteral("panel-full"));
    // Out of the seat, or the seat gone with the decoration or in 3D, the six
    // need a larger ring.
    PanelDefinition freed = *six;
    freed.surface.parameters3D.insert(QStringLiteral("panelDecorationSeat"), QString());
    QVERIFY(ArchDock::panelIconRoomRefusal(*six, freed).has_value());
    ArchDock::growPanelToFitIcons(*six, freed);
    QCOMPARE(freed.layout.radius, ArchDock::panelMinimumRadius(QStringLiteral("circular"), 6, 52, 6).value());
    PanelDefinition seatless = *six;
    seatless.surface.parameters3D.insert(QStringLiteral("panelDecoration"), QStringLiteral("oak-branch"));
    QCOMPARE(ArchDock::panelIconCount(seatless), 6);
    QVERIFY(ArchDock::panelIconRoomRefusal(*six, seatless).has_value());
    PanelDefinition solid = *six;
    solid.surface.rendererTier = QStringLiteral("true3d");
    QCOMPARE(ArchDock::panelIconCount(solid), 6);
    // An edge panel's limit counts every icon.
    PanelDefinition edge = PanelDefinition::defaults(
        QStringLiteral("panel-top"), QStringLiteral("Top"), QStringLiteral("top"), false);
    edge.content = six->content;
    edge.surface.parameters3D = six->surface.parameters3D;
    QCOMPARE(ArchDock::panelIconCount(edge), 6);

    // Squeezing a full 3D ring sideways leaves its five icons too little
    // room; widening it, or squeezing a panel that has room, does not.
    PanelDefinition flat = *filled;
    flat.surface.rendererTier = QStringLiteral("true3d");
    PanelDefinition squeezed = flat;
    squeezed.surface.parameters3D.insert(QStringLiteral("scaleX"), 0.6);
    const auto refusal = ArchDock::panelIconRoomRefusal(flat, squeezed);
    QVERIFY(refusal.has_value());
    QVERIFY2(refusal->contains(QStringLiteral("its 5 icons fit only")), qPrintable(*refusal));
    PanelDefinition wider = flat;
    wider.surface.parameters3D.insert(QStringLiteral("scaleX"), 1.5);
    QVERIFY(!ArchDock::panelIconRoomRefusal(flat, wider).has_value());
    // A panel already holding more than it has room for keeps its icons
    // while a change gives them no less room.
    QVERIFY(!ArchDock::panelIconRoomRefusal(squeezed, squeezed).has_value());
    PanelDefinition roomy = ring;
    roomy.surface.rendererTier = QStringLiteral("true3d");
    PanelDefinition roomySqueezed = roomy;
    roomySqueezed.surface.parameters3D.insert(QStringLiteral("scaleX"), 0.6);
    QVERIFY(!ArchDock::panelIconRoomRefusal(roomy, roomySqueezed).has_value());

    // A look with bigger icons grows the full ring to the least radius its
    // five icons fit at; one that leaves them room changes nothing.
    PanelDefinition bigger = *filled;
    bigger.iconStyle.size = 84;
    ArchDock::growPanelToFitIcons(*filled, bigger);
    QCOMPARE(bigger.layout.radius, ArchDock::panelMinimumRadius(QStringLiteral("circular"), 5, 84, 6).value());
    QVERIFY(!ArchDock::panelIconRoomRefusal(*filled, bigger).has_value());
    PanelDefinition smaller = *filled;
    smaller.iconStyle.size = 32;
    ArchDock::growPanelToFitIcons(*filled, smaller);
    QCOMPARE(smaller.layout.radius, 60);
}

// A blade's hilt in the middle of an open path leaves its icons the path either
// side of it: the panel takes no more than stand there, and Panel Studio's
// limits follow.
void PanelContentTransactionTest::aHiltTakesItsRoomOffAnOpenPath()
{
    PanelDefinition fan = freePanel();
    fan.layout.pathType = QStringLiteral("fan");
    fan.layout.radius = 150;
    fan.iconStyle.size = 52;
    fan.iconStyle.spacing = 8;
    const auto blade = [](PanelDefinition panel) {
        panel.surface.parameters3D.insert(QStringLiteral("panelDecoration"), QStringLiteral("twin-plasma-blade"));
        return panel;
    };
    const auto capacity = [&](const char *layout, int radius, int size) {
        PanelDefinition panel = fan;
        panel.layout.pathType = QString::fromLatin1(layout);
        panel.layout.radius = radius;
        panel.iconStyle.size = size;
        return std::pair(ArchDock::panelIconCapacity(panel).value(), ArchDock::panelIconCapacity(blade(panel)).value());
    };
    QCOMPARE(capacity("fan", 150, 52), std::pair(5, 4));
    QCOMPARE(capacity("fan", 190, 48), std::pair(7, 6));
    QCOMPARE(capacity("arc", 150, 52), std::pair(6, 4));
    QCOMPARE(capacity("semicircle", 150, 52), std::pair(7, 6));
    QCOMPARE(capacity("radial", 150, 52), std::pair(12, 12));
    QCOMPARE(capacity("ring", 150, 52), std::pair(13, 13));
    // Too short for the hilt itself, it holds none.
    QCOMPARE(capacity("fan", 93, 52), std::pair(3, 0));
    QCOMPARE(capacity("fan", 94, 52), std::pair(3, 2));
    // A skin wears no decoration.
    PanelDefinition skin = blade(fan);
    skin.surface.rendererTier = QStringLiteral("skinned2d");
    QCOMPARE(ArchDock::panelIconCapacity(skin), std::optional<int>(5));

    PanelContentRequest request;
    request.operation = PanelContentOperation::Add;
    request.urls = {QStringLiteral("file:///tmp/b.desktop")};
    PanelContentOutcome outcome;
    const auto four = PanelContentTransaction::prepare(blade(fan), request, &outcome);
    QVERIFY2(four.has_value(), qPrintable(outcome.errorMessage));
    QCOMPARE(ArchDock::panelMinimumRadius(*four), std::optional<int>(145));
    QCOMPARE(ArchDock::panelMaximumIconSize(*four), std::optional<int>(54));
    request.urls = {QStringLiteral("file:///tmp/c.desktop")};
    QVERIFY(!PanelContentTransaction::prepare(*four, request, &outcome).has_value());
    QCOMPARE(outcome.errorCode, QStringLiteral("panel-full"));

    // Five fill it without the hilt: the decoration is refused, or a look
    // that brings it makes the panel larger.
    request.urls = {QStringLiteral("file:///tmp/b.desktop"), QStringLiteral("file:///tmp/c.desktop")};
    const auto five = PanelContentTransaction::prepare(fan, request, &outcome);
    QVERIFY2(five.has_value(), qPrintable(outcome.errorMessage));
    PanelDefinition crowded = blade(*five);
    const auto refusal = ArchDock::panelIconRoomRefusal(*five, crowded);
    QVERIFY(refusal.has_value());
    QVERIFY2(refusal->contains(QStringLiteral("its 5 icons fit only 4 here")), qPrintable(*refusal));
    // One that wears it already keeps them, and may be made larger.
    QVERIFY(!ArchDock::panelIconRoomRefusal(crowded, crowded).has_value());
    PanelDefinition larger = crowded;
    larger.layout.radius = 170;
    QVERIFY(!ArchDock::panelIconRoomRefusal(crowded, larger).has_value());
    ArchDock::growPanelToFitIcons(*five, crowded);
    QCOMPARE(crowded.layout.radius, 196);
    QVERIFY(ArchDock::panelIconCapacity(crowded).value() >= 5);
    // Nor is it taken where it costs a single place.
    PanelDefinition half = fan;
    half.layout.pathType = QStringLiteral("semicircle");
    half.layout.radius = 190;
    QCOMPARE(ArchDock::panelIconCapacity(half), std::optional<int>(9));
    QCOMPARE(ArchDock::panelIconCapacity(blade(half)), std::optional<int>(8));
    request.urls.clear();
    for (int index = 0; index < 6; ++index)
        request.urls.append(QStringLiteral("file:///tmp/n%1.desktop").arg(index));
    const auto nine = PanelContentTransaction::prepare(half, request, &outcome);
    QVERIFY2(nine.has_value(), qPrintable(outcome.errorMessage));
    QCOMPARE(ArchDock::panelIconCount(*nine), 9);
    QVERIFY(ArchDock::panelIconRoomRefusal(*nine, blade(*nine)).has_value());

    // A 3D panel's stretch takes the hilt with it and leaves the icons their
    // size: a small one still holds icons, and a long one no more than its
    // layout, which is not stretched, shows.
    const auto stretched = [&](double stretch) {
        PanelDefinition solid = blade(fan);
        solid.surface.rendererTier = QStringLiteral("true3d");
        solid.layout.pathType = QStringLiteral("radial");
        solid.layout.radius = 100;
        solid.surface.parameters3D.insert(QStringLiteral("scaleX"), stretch);
        solid.surface.parameters3D.insert(QStringLiteral("scaleY"), stretch);
        return ArchDock::panelIconCapacity(solid).value();
    };
    QCOMPARE(stretched(1), 8);
    QCOMPARE(stretched(0.4), 4);
    QCOMPARE(stretched(0.3), 2);
    QCOMPARE(stretched(2), 8);
}

void PanelContentTransactionTest::canonicalOrderCoversEveryEntryExactlyOnce()
{
    PanelContent content;
    content.applicationIds = {kKate, QStringLiteral(" "), kKate};
    content.urls = {
        QStringLiteral("file:///tmp/a.desktop"),
        QStringLiteral("file:///tmp/Folder/"),
        QStringLiteral("file:///tmp/a.desktop"),
    };
    // A stored order may reference unknown ids, repeat ids, or omit some.
    content.entryOrder = {kFolder, QStringLiteral("bogus"), kFolder, kKate};

    QCOMPARE(content.canonicalEntryOrder(), QStringList({kFolder, kKate, kA}));
    QVERIFY(PanelContent::isUrlEntryId(kA));
    QVERIFY(!PanelContent::isUrlEntryId(kKate));
    QCOMPARE(PanelContent::urlFromEntryId(kFolder),
             QStringLiteral("file:///tmp/Folder/"));
    QVERIFY(PanelContent::urlFromEntryId(kKate).isEmpty());
    QVERIFY(PanelContent::urlEntryId(QString{}).isEmpty());

    // A space that ends a file's name belongs to it; around any other
    // address, and at a line's end, there is nothing to keep.
    using namespace Qt::StringLiterals;
    QCOMPARE(PanelContent::trimmedAddress(u" file:///tmp/My Notes \r\n"_s), u"file:///tmp/My Notes%20"_s);
    QCOMPARE(PanelContent::trimmedAddress(u"/tmp/My Notes  "_s), u"file:///tmp/My Notes%20%20"_s);
    QCOMPARE(PanelContent::trimmedAddress(u" /tmp/My Notes\n"_s), u"/tmp/My Notes"_s);
    QCOMPARE(PanelContent::trimmedAddress(u"file:///tmp/My Notes%20"_s), u"file:///tmp/My Notes%20"_s);
    QCOMPARE(PanelContent::trimmedAddress(u" https://example.org/a "_s), u"https://example.org/a"_s);
    QCOMPARE(PanelContent::trimmedAddress(u"org.kde.kate "_s), u"org.kde.kate"_s);
    QVERIFY(PanelContent::trimmedAddress(u"  "_s).isEmpty());
    const QString spacedId = PanelContent::urlEntryId(u"file:///tmp/My Notes "_s);
    QCOMPARE(spacedId, u"free-url:file:///tmp/My%20Notes%20"_s);
    QCOMPARE(PanelContent::urlFromEntryId(spacedId), u"file:///tmp/My Notes%20"_s);
    PanelDefinition spaced = freePanel();
    spaced.content.urls = {PanelContent::urlFromEntryId(spacedId), u"file:///tmp/My Notes"_s};
    spaced.content.entryOrder = spaced.content.canonicalEntryOrder();
    const auto reread = PanelDefinition::fromLegacyMap(spaced.toLegacyMap());
    QVERIFY(reread.has_value());
    QCOMPARE(reread->content.urls, spaced.content.urls);
    QVERIFY(reread->content.entryOrder.contains(spacedId));

    // The legacy map carries the canonical order and a round trip is stable.
    PanelDefinition definition = freePanel();
    definition.content.entryOrder = {kFolder, QStringLiteral("bogus")};
    const QVariantMap flat = definition.toLegacyMap();
    QCOMPARE(flat.value(QStringLiteral("contentOrder")).toStringList(),
             QStringList({kFolder, kKate, kA}));
    const auto parsed = PanelDefinition::fromLegacyMap(flat);
    QVERIFY(parsed.has_value());
    QCOMPARE(parsed->content.entryOrder, QStringList({kFolder, kKate, kA}));
    QCOMPARE(parsed->normalized().content.entryOrder, parsed->content.entryOrder);
}

void PanelContentTransactionTest::nativePanelsRefuseEveryOperation()
{
    const PanelDefinition native = PanelDefinition::defaults(
        QStringLiteral("bottom"),
        QStringLiteral("Bottom"),
        QStringLiteral("bottom"),
        true);
    for (PanelContentOperation operation : {
             PanelContentOperation::Add,
             PanelContentOperation::Remove,
             PanelContentOperation::MoveBefore,
             PanelContentOperation::SetOrder})
    {
        PanelContentRequest request;
        request.operation = operation;
        request.urls = {QStringLiteral("file:///tmp/a.desktop")};
        request.entryId = kA;
        PanelContentOutcome outcome;
        QVERIFY(!PanelContentTransaction::prepare(native, request, &outcome).has_value());
        QVERIFY(!outcome.success);
        QCOMPARE(outcome.errorCode, QStringLiteral("native-content-unsupported"));
    }
}

// An Empty panel along an edge holds the folders, files and applications
// added to it, as a free panel does, and so does an Empty bar, beside its
// Plasma widgets.
void PanelContentTransactionTest::emptyEdgePanelsHoldTheirOwnEntries()
{
    PanelDefinition empty = PanelDefinition::defaults(
        QStringLiteral("panel-top"), QStringLiteral("Top"), QStringLiteral("top"), false);
    empty.content.type = QStringLiteral("empty");
    PanelContentRequest request;
    request.operation = PanelContentOperation::Add;
    request.urls = {QStringLiteral("file:///tmp/a.desktop"), QStringLiteral("file:///tmp/notes.txt")};
    PanelContentOutcome outcome;
    const auto candidate = PanelContentTransaction::prepare(empty, request, &outcome);
    QVERIFY(candidate.has_value());
    QVERIFY(outcome.success);
    QCOMPARE(candidate->content.canonicalEntryOrder().size(), 2);

    PanelDefinition bar = empty;
    bar.host.edgeHost = QStringLiteral("bar");
    PanelContentOutcome barOutcome;
    const auto barCandidate = PanelContentTransaction::prepare(bar, request, &barOutcome);
    QVERIFY(barCandidate.has_value());
    QVERIFY(barOutcome.success);
    QCOMPARE(barCandidate->content.canonicalEntryOrder().size(), 2);
}

void PanelContentTransactionTest::addAppendsNewUrlsAndSkipsDuplicates()
{
    const PanelDefinition current = freePanel();
    PanelContentRequest request;
    request.operation = PanelContentOperation::Add;
    request.urls = {
        QStringLiteral("file:///tmp/a.desktop"),
        QStringLiteral("file:///tmp/new.txt"),
    };
    PanelContentOutcome outcome;
    const auto candidate = PanelContentTransaction::prepare(current, request, &outcome);
    QVERIFY(candidate.has_value());
    QVERIFY(outcome.success);
    QVERIFY(outcome.changed);
    const QString kNew = PanelContent::urlEntryId(QStringLiteral("file:///tmp/new.txt"));
    QCOMPARE(candidate->content.entryOrder, QStringList({kKate, kA, kFolder, kNew}));
    QCOMPARE(candidate->content.urls.size(), 3);
    QCOMPARE(candidate->content.urls.last(), QStringLiteral("file:///tmp/new.txt"));
    // The rest of the definition is untouched.
    QCOMPARE(candidate->content.type, current.content.type);
    QCOMPARE(candidate->layout, current.layout);

    // Only duplicates: valid, but nothing to persist.
    request.urls = {QStringLiteral("file:///tmp/a.desktop")};
    QVERIFY(!PanelContentTransaction::prepare(current, request, &outcome).has_value());
    QVERIFY(outcome.success);
    QVERIFY(!outcome.changed);
    QCOMPARE(outcome.entryOrder, current.content.entryOrder);

    // An unparsable URL is a precise error.
    request.urls = {QString{}};
    QVERIFY(!PanelContentTransaction::prepare(current, request, &outcome).has_value());
    QVERIFY(!outcome.success);
    QCOMPARE(outcome.errorCode, QStringLiteral("invalid-url"));
}

void PanelContentTransactionTest::removeDropsExactlyOneEntry()
{
    const PanelDefinition current = freePanel();
    PanelContentRequest request;
    request.operation = PanelContentOperation::Remove;
    request.entryId = kA;
    PanelContentOutcome outcome;
    auto candidate = PanelContentTransaction::prepare(current, request, &outcome);
    QVERIFY(candidate.has_value());
    QCOMPARE(candidate->content.entryOrder, QStringList({kKate, kFolder}));
    QCOMPARE(candidate->content.urls, QStringList({QStringLiteral("file:///tmp/Folder/")}));
    QCOMPARE(candidate->content.applicationIds, current.content.applicationIds);

    request.entryId = kKate;
    candidate = PanelContentTransaction::prepare(current, request, &outcome);
    QVERIFY(candidate.has_value());
    QCOMPARE(candidate->content.entryOrder, QStringList({kA, kFolder}));
    QVERIFY(candidate->content.applicationIds.isEmpty());
    QCOMPARE(candidate->content.urls, current.content.urls);

    request.entryId = QStringLiteral("free-url:file:///tmp/missing");
    QVERIFY(!PanelContentTransaction::prepare(current, request, &outcome).has_value());
    QCOMPARE(outcome.errorCode, QStringLiteral("unknown-entry"));
}

void PanelContentTransactionTest::moveBeforeReordersDeterministically()
{
    const PanelDefinition current = freePanel();
    QCOMPARE(current.content.entryOrder, QStringList({kKate, kA, kFolder}));

    PanelContentRequest request;
    request.operation = PanelContentOperation::MoveBefore;
    request.entryId = kFolder;
    request.beforeEntryId = kKate;
    PanelContentOutcome outcome;
    auto candidate = PanelContentTransaction::prepare(current, request, &outcome);
    QVERIFY(candidate.has_value());
    QCOMPARE(candidate->content.entryOrder, QStringList({kFolder, kKate, kA}));

    // Empty target moves to the end.
    request.entryId = kKate;
    request.beforeEntryId.clear();
    candidate = PanelContentTransaction::prepare(current, request, &outcome);
    QVERIFY(candidate.has_value());
    QCOMPARE(candidate->content.entryOrder, QStringList({kA, kFolder, kKate}));

    // Moving an entry before itself, or to where it already is, changes nothing.
    request.entryId = kA;
    request.beforeEntryId = kA;
    QVERIFY(!PanelContentTransaction::prepare(current, request, &outcome).has_value());
    QVERIFY(outcome.success);
    QVERIFY(!outcome.changed);
    request.entryId = kKate;
    request.beforeEntryId = kA;
    QVERIFY(!PanelContentTransaction::prepare(current, request, &outcome).has_value());
    QVERIFY(outcome.success);
    QVERIFY(!outcome.changed);

    // Unknown ids on either side are refused.
    request.entryId = kA;
    request.beforeEntryId = QStringLiteral("org.kde.unknown");
    QVERIFY(!PanelContentTransaction::prepare(current, request, &outcome).has_value());
    QCOMPARE(outcome.errorCode, QStringLiteral("unknown-entry"));
}

void PanelContentTransactionTest::setOrderRequiresAPermutation()
{
    const PanelDefinition current = freePanel();
    PanelContentRequest request;
    request.operation = PanelContentOperation::SetOrder;
    PanelContentOutcome outcome;

    request.order = {kFolder, kA, kKate};
    auto candidate = PanelContentTransaction::prepare(current, request, &outcome);
    QVERIFY(candidate.has_value());
    QCOMPARE(candidate->content.entryOrder, request.order);

    for (const QStringList &invalid : {
             QStringList{kFolder, kA},
             QStringList{kFolder, kA, kKate, kKate},
             QStringList{kFolder, kA, QStringLiteral("org.kde.other")}})
    {
        request.order = invalid;
        QVERIFY(!PanelContentTransaction::prepare(current, request, &outcome).has_value());
        QVERIFY(!outcome.success);
        QCOMPARE(outcome.errorCode, QStringLiteral("order-mismatch"));
    }

    request.order = current.content.entryOrder;
    QVERIFY(!PanelContentTransaction::prepare(current, request, &outcome).has_value());
    QVERIFY(outcome.success);
    QVERIFY(!outcome.changed);
}

void PanelContentTransactionTest::everyChangeSpendsExactlyOneRevision()
{
    const PanelDefinition current = freePanel();
    PanelContentRequest request;
    request.operation = PanelContentOperation::Remove;
    request.entryId = kFolder;
    PanelContentOutcome outcome;
    const auto candidate = PanelContentTransaction::prepare(current, request, &outcome);
    QVERIFY(candidate.has_value());
    QCOMPARE(candidate->settingsRevision, current.settingsRevision + 1);
    QCOMPARE(candidate->identity, current.identity);
    QCOMPARE(candidate->host, current.host);
    QCOMPARE(outcome.entryOrder, candidate->content.entryOrder);
    QCOMPARE(outcome.toVariantMap().value(QStringLiteral("changed")).toBool(), true);
}

void PanelContentTransactionTest::segmentsPartitionEntriesWithoutStealing()
{
    auto panel = freePanel();
    auto custom = panel.segments.first();
    custom.id = QStringLiteral("files");
    custom.source = QStringLiteral("custom");
    custom.entryIds = {kFolder};
    custom.order = 0;
    auto launcher = panel.segments.first();
    launcher.id = QStringLiteral("launchers");
    launcher.source = QStringLiteral("launcher");
    launcher.order = 1;
    auto tasks = launcher;
    tasks.id = QStringLiteral("tasks");
    tasks.source = QStringLiteral("tasks");
    tasks.order = 2;
    panel.segments = {tasks, custom, launcher};
    const QVariantList entries{
        QVariantMap{{"appId", kA}, {"pinned", true}, {"running", true}},
        QVariantMap{{"appId", kFolder}, {"pinned", true}},
        QVariantMap{{"appId", kKate}, {"running", true}},
    };
    QString error;
    const auto projected = PanelContentTransaction::segmentEntries(panel, entries, &error, true);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(projected.size(), 3);
    QCOMPARE(projected.at(0).toMap().value("appId").toString(), kFolder);
    QCOMPARE(projected.at(0).toMap().value("segmentId").toString(), QStringLiteral("files"));
    QCOMPARE(projected.at(1).toMap().value("appId").toString(), kA);
    QCOMPARE(projected.at(1).toMap().value("segmentId").toString(), QStringLiteral("launchers"));
    QCOMPARE(projected.at(2).toMap().value("appId").toString(), kKate);
    QCOMPARE(projected.at(2).toMap().value("segmentId").toString(), QStringLiteral("tasks"));
}

void PanelContentTransactionTest::segmentClaimsFailClosed()
{
    auto panel = freePanel();
    panel.segments.first().source = QStringLiteral("custom");
    panel.segments.first().entryIds = {kKate};
    const QVariantList entries{QVariantMap{{"appId", kA}, {"pinned", true}}};
    QString error;
    QVERIFY(PanelContentTransaction::segmentEntries(panel, entries, &error, true).isEmpty());
    QVERIFY(error.contains(QStringLiteral("foreign or unavailable")));
    // A window disappearing between snapshots does not transfer its claim.
    QVERIFY(PanelContentTransaction::segmentEntries(panel, entries, &error).isEmpty());
    QVERIFY(error.isEmpty());
    auto other = panel.segments.first();
    other.id = QStringLiteral("other");
    other.order = 1;
    panel.segments.append(other);
    QVERIFY(PanelContentTransaction::segmentEntries(panel, entries, &error, true).isEmpty());
    QVERIFY(!error.isEmpty());
    panel.segments = {ArchDock::PanelSegmentDefinition{}};
    other.entryIds.clear();
    other.source = QStringLiteral("inherited");
    panel.segments.append(other);
    QVERIFY(PanelContentTransaction::segmentEntries(panel, entries, &error, true).isEmpty());
    QVERIFY(error.contains(QStringLiteral("one automatic")));
    panel.segments = {ArchDock::PanelSegmentDefinition{}};
    panel.segments.first().source = QStringLiteral("launcher");
    panel.segments.first().entryIds = {kA};
    other.source = QStringLiteral("tasks");
    panel.segments.append(other);
    const QVariantList unpinned{QVariantMap{{"appId", kA}, {"running", true}, {"pinned", false}}};
    QVERIFY(PanelContentTransaction::segmentEntries(panel, unpinned, &error).isEmpty());
    QVERIFY(error.isEmpty());
    panel.segments = {ArchDock::PanelSegmentDefinition{}};
    panel.segments.first().source = QStringLiteral("status");
    QVERIFY(PanelContentTransaction::segmentEntries(panel, entries, &error, true).isEmpty());
    QVERIFY(error.contains(QStringLiteral("no segment status provider")));
}

void PanelContentTransactionTest::contentOperationsPreserveSegmentOwnership()
{
    auto panel = freePanel();
    auto custom = panel.segments.first();
    custom.id = QStringLiteral("folder");
    custom.source = QStringLiteral("custom");
    custom.order = 1;
    custom.entryIds = {kFolder};
    panel.segments.append(custom);
    const auto before = panel.toPersistedMap();
    PanelContentRequest request;
    request.operation = PanelContentOperation::MoveBefore;
    request.entryId = kFolder;
    request.beforeEntryId = kA;
    PanelContentOutcome outcome;
    QVERIFY(!PanelContentTransaction::prepare(panel, request, &outcome));
    QCOMPARE(outcome.errorCode, QStringLiteral("cross-segment-move"));
    request.operation = PanelContentOperation::SetOrder;
    request.order = {kFolder, kA, kKate};
    QVERIFY(!PanelContentTransaction::prepare(panel, request, &outcome));
    QCOMPARE(outcome.errorCode, QStringLiteral("cross-segment-move"));
    QCOMPARE(panel.toPersistedMap(), before);
    request.operation = PanelContentOperation::Remove;
    const auto removed = PanelContentTransaction::prepare(panel, request, &outcome);
    QVERIFY(removed);
    QVERIFY(removed->segments.last().entryIds.isEmpty());
    QCOMPARE(removed->segments.first(), panel.segments.first());
}

QTEST_GUILESS_MAIN(PanelContentTransactionTest)

#include "PanelContentTransactionTest.moc"
