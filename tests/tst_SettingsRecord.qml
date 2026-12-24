import QtQuick
import QtTest
import ArchDock.Input 1.0

// A panel's settings that tell of each change alone (SettingsRecord): what
// reads one setting is asked again when that one changes, and not else.
TestCase {
    id: testCase
    name: "SettingsRecord"

    Component {
        id: readerComponent
        QtObject {
            property SettingsRecord record: SettingsRecord {}
            // Counted in a plain object: counting is no change of its own.
            readonly property var reads: ({ size: 0, tile: 0 })
            readonly property real size: { ++reads.size; return Number(record.values.iconSize || 0); }
            readonly property var tile: { ++reads.tile; return record.values.tile; }
            readonly property var later: record.values.later
        }
    }

    function reader(settings) {
        const made = createTemporaryObject(readerComponent, testCase);
        verify(made);
        made.record.source = settings;
        made.reads.size = 0;
        made.reads.tile = 0;
        return made;
    }

    function test_oneChangeAsksForThatSettingAlone() {
        const panel = reader({ iconSize: 48, tile: { shape: "round" }, name: "Panel" });
        compare(panel.size, 48);
        panel.record.source = { iconSize: 52, tile: { shape: "round" }, name: "Panel" };
        compare(panel.size, 52);
        compare(panel.reads.size, 1);
        compare(panel.reads.tile, 0);
        // The same settings in another object: nothing is asked again.
        panel.record.source = { iconSize: 52, tile: { shape: "round" }, name: "Panel" };
        compare(panel.reads.size, 1);
        compare(panel.reads.tile, 0);
    }

    function test_aMapChangesWithWhatIsInIt() {
        const panel = reader({ iconSize: 48, tile: { shape: "round" } });
        const tile = panel.tile;
        panel.record.source = { iconSize: 48, tile: { shape: "round" } };
        verify(panel.tile === tile);
        panel.record.source = { iconSize: 48, tile: { shape: "square" } };
        compare(panel.tile.shape, "square");
        compare(panel.reads.tile, 1);
        compare(panel.reads.size, 0);
    }

    function test_aSettingComesAndGoes() {
        const panel = reader({ iconSize: 48 });
        compare(panel.later, undefined);
        panel.record.source = { iconSize: 48, later: "now" };
        compare(panel.later, "now");
        panel.record.source = { iconSize: 48 };
        compare(panel.later, undefined);
        panel.record.source = { iconSize: 48, later: "again" };
        compare(panel.later, "again");
        panel.record.source = {};
        compare(panel.size, 0);
        panel.record.source = undefined;
        compare(panel.later, undefined);
    }

    // Another look changes many settings: what reads several is asked once.
    function test_manyChangesAreToldAtOnce() {
        const names = Array.from({ length: 30 }, function(unused, index) { return "part" + index; });
        const all = function(value) {
            return names.reduce(function(made, name) { made[name] = value; return made; }, { iconSize: 48 });
        };
        const panel = createTemporaryObject(sumComponent, testCase, { names: names });
        verify(panel);
        panel.record.source = all(1);
        compare(panel.sum, 30);
        panel.reads.sum = 0;
        panel.record.source = all(2);
        compare(panel.sum, 60);
        compare(panel.reads.sum, 1);
        panel.record.source = Object.assign(all(2), { part3: 5 });
        compare(panel.sum, 63);
        compare(panel.reads.sum, 2);
    }

    Component {
        id: sumComponent
        QtObject {
            property SettingsRecord record: SettingsRecord {}
            property var names: []
            readonly property var reads: ({ sum: 0 })
            readonly property real sum: {
                ++reads.sum;
                return names.reduce(function(total, name) { return total + Number(record.values[name] || 0); }, 0);
            }
        }
    }

    // A setting whose name a QML property cannot have is kept in the source
    // and does not take the others with it.
    function test_oddNamesStayInTheSource() {
        const panel = reader({ iconSize: 48, "default": 1, id: "panel", objectName: "x", "a/b": 2, Upper: 3 });
        compare(panel.size, 48);
        compare(panel.record.source["a/b"], 2);
        panel.record.source = { iconSize: 50, "default": 2, id: "other", objectName: "y", "a/b": 3, Upper: 4 };
        compare(panel.size, 50);
        compare(panel.reads.size, 1);
        compare(panel.record.source.id, "other");
    }

    // While an object is being made, what reads the settings is worked out
    // once, with the settings and not before them.
    function test_theSettingsAreThereFromTheStart() {
        const panel = createTemporaryObject(earlyComponent, testCase, { definition: { iconSize: 48 } });
        verify(panel);
        compare(panel.size, 48);
        compare(panel.reads.size, 1);
    }

    Component {
        id: earlyComponent
        Item {
            id: early
            property var definition: ({})
            readonly property var reads: ({ size: 0 })
            readonly property real size: { ++reads.size; return Number(settings.iconSize || 0); }
            readonly property QtObject settings: { earlyRecord.source; return earlyRecord.values }
            SettingsRecord { id: earlyRecord; source: early.definition }
        }
    }

    function test_theSourceStaysAPlainObject() {
        const panel = reader({ iconSize: 48, name: "Panel" });
        compare(Object.keys(panel.record.source).sort(), ["iconSize", "name"]);
        compare(Object.assign({}, panel.record.source, { iconSize: 20 }).name, "Panel");
    }
}
