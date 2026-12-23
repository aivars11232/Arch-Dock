#include "panel/FreeGeometrySettle.h"

#include <QTest>

class FreeGeometrySettleTest final : public QObject
{
    Q_OBJECT

private slots:
    // Three equal readings of the right size end the wait when nothing moves;
    // a move ends it only once Plasma shows the place asked for, or after the
    // widget has had its moment (a place Plasma keeps the panel from).
    void waitsForAMoveToLand()
    {
        using ArchDock::freeGeometrySettled;
        constexpr auto own = ArchDock::FreePanelSize::ItsOwn;
        QVERIFY(!freeGeometrySettled(2, true, own, false, false, 1000));
        QVERIFY(freeGeometrySettled(3, true, own, false, false, 0));
        QVERIFY(!freeGeometrySettled(3, true, own, true, false, 75));
        QVERIFY(!freeGeometrySettled(3, true, own, true, false, ArchDock::kFreeMoveSettleMs - 1));
        QVERIFY(freeGeometrySettled(3, true, own, true, true, 75));
        QVERIFY(freeGeometrySettled(3, true, own, true, false, ArchDock::kFreeMoveSettleMs));
    }

    // Another size than the one asked for ends the wait once the widget has
    // had its moment to grow to what it draws; a panel put back as it stood
    // is waited for until it has its size again.
    void waitsForTheSizeAPanelHad()
    {
        using ArchDock::freeGeometrySettled;
        constexpr auto own = ArchDock::FreePanelSize::ItsOwn;
        constexpr auto kept = ArchDock::FreePanelSize::Kept;
        QVERIFY(!freeGeometrySettled(3, false, own, true, true, ArchDock::kFreeMoveSettleMs - 1));
        QVERIFY(freeGeometrySettled(3, false, own, true, true, ArchDock::kFreeMoveSettleMs));
        QVERIFY(!freeGeometrySettled(2, false, own, true, true, ArchDock::kFreeMoveSettleMs));
        QVERIFY(!freeGeometrySettled(3, false, kept, true, true, 10 * ArchDock::kFreeMoveSettleMs));
        QVERIFY(freeGeometrySettled(3, true, kept, true, true, 75));
    }
};

QTEST_APPLESS_MAIN(FreeGeometrySettleTest)

#include "FreeGeometrySettleTest.moc"
