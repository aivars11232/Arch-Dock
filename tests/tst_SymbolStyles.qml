import QtQuick
import QtTest
import ArchDock.Rendering 1.0
import org.kde.kirigami as Kirigami
import "../qml/runtime" as Runtime
import "../qml/runtime/StudioThemes.js" as StudioThemes

// The letters and symbols a bar's clock, tray and other widgets can be drawn
// in: which symbol an icon is, colours that can be read, the style that goes
// with each look, and a widget dressed in one and as it was again.
TestCase {
    id: test
    name: "SymbolStyles"
    when: windowShown
    width: 400
    height: 120
    visible: true

    function test_symbolsOfIcons_data() {
        return [
            ["audio-volume-muted-symbolic", "volume-0"], ["audio-volume-low", "volume-1"], ["audio-volume-medium-symbolic", "volume-2"],
            ["audio-volume-high", "volume-3"], ["audio-input-microphone-muted-symbolic", "mic-off"], ["audio-input-microphone-high", "mic"],
            ["network-unavailable-symbolic", "wifi-off"], ["network-wireless-signal-none", "wifi-0"], ["network-wireless-connected-25", "wifi-1"],
            ["network-wireless-60-symbolic", "wifi-3"], ["network-wireless-available", "wifi-0"], ["network-wireless-available-symbolic", "wifi-0"],
            ["network-wireless-100-limited", ""], ["network-wireless-100-limited-symbolic", ""], ["network-wired-activated-limited", ""],
            ["network-wired-available", "wired-off"], ["network-mobile-available", "mobile-0"], ["network-mobile-off", "mobile-0"], ["network-wireless-on", "wifi-4"],
            ["network-wireless-100-locked", "wifi-4"], ["network-wired-activated-symbolic", "wired"],
            ["network-wired-unavailable", "wired-off"], ["network-mobile-60-lte", "mobile-3"], ["network-flightmode-on", "flight"], ["network-vpn", "vpn"],
            ["network-bluetooth", "bluetooth"], ["network-bluetooth-activated", "bluetooth-on"], ["network-bluetooth-inactive-symbolic", "bluetooth-off"],
            ["battery-000", "battery-0"], ["battery-060-symbolic", "battery-6"], ["battery-060-charging-symbolic", "charging-6"],
            ["battery-100-profile-performance-symbolic", "battery-10"], ["battery-full-charging", "charging-10"], ["battery-missing-symbolic", "battery-none"],
            ["notification-inactive-symbolic", "bell"], ["notification-active", "bell-on"], ["notification-disabled-symbolic", "bell-off"],
            ["klipper-symbolic", "clipboard"], ["video-display-brightness-symbolic", "brightness"], ["redshift-status-on", "night"], ["redshift-status-day", "sun"],
            ["arrow-up-symbolic", "up"], ["arrow-down-symbolic", "down"], ["go-previous", "left"], ["device-notifier-symbolic", "drive"],
            ["weather-clear", "sun"], ["weather-clear-night", "moon"], ["weather-few-clouds", "sun-cloud"], ["weather-clouds-night", "cloud"],
            ["weather-showers-scattered-day", "rain"], ["weather-storm", "storm"], ["media-playback-playing-symbolic", "play"],
            ["system-lock-screen", "lock"], ["system-shutdown-symbolic", "power"], ["system-reboot", "restart"], ["system-reboot-symbolic", "restart"],
            ["system-log-out-symbolic", "leave"], ["system-switch-user", "user"], ["system-suspend", "sleep"], ["system-suspend-hibernate", "hibernate"],
            ["camera-on-symbolic", "camera"], ["input-keyboard-symbolic", "keyboard"], ["input-touchpad-on", "touchpad"],
            // Plasma's own icon tells these from the ones above.
            ["camera-off-symbolic", ""], ["camera-ready-symbolic", ""], ["input-caps-on-symbolic", ""], ["input-num-on-symbolic", ""],
            ["input-combo-on-symbolic", ""], ["input-keyboard-virtual-off-symbolic", ""], ["input-keyboard-virtual-show-symbolic", ""],
            ["input-touchpad-off", ""],
            // No style has these: they stay what they are.
            ["firefox", ""], ["org.kde.dolphin", ""], ["battery-profile-performance-symbolic", ""], ["", ""]
        ].map(function(row) { return { tag: row[0] || "none", icon: row[0], symbol: row[1] } })
    }
    function test_symbolsOfIcons(data) {
        compare(SymbolStyles.symbolFor(data.icon), data.symbol)
        if (data.symbol.length > 0) verify(SymbolStyles.codes(data.symbol).front.length === 1)
    }

    // On anything a bubble may be, in any colours, letters can be read.
    function test_colouredLettersCanBeRead_data() {
        return SymbolStyles.catalogue.map(function(style) { return { tag: style.id } })
    }
    function test_colouredLettersCanBeRead(data) {
        const finishes = ["own", "panel", "porcelain", "colours", "glass", "chrome", "gold", "candy", "ember", "custom"], wrong = []
        const panel = { worn: { family: "branches", own: { id: "oak-branch" } }, material: "", lamp: null, tone: { r: 0.3, g: 0.22, b: 0.15 } }
        for (const finish of finishes) for (const light of [false, true]) for (const bright of light ? [0.55, 0.95] : [0.04, 0.45]) for (const symbol of ["", "wifi-3", "battery-5", "bell"]) {
            const dress = SymbolStyles.dress({ style: data.tag, finish: finish, colour: "#7a1010", strength: 0.5 }, panel)
            const ground = { r: bright, g: bright, b: bright }, own = SymbolStyles.worn(dress, symbol, light, ground)
            for (const part of ["upper", "lower"])
                if (!(SymbolStyles.contrast(SymbolStyles.parsed(own[part]), ground) >= 3.3)) wrong.push([finish, bright, symbol, part].join(" "))
        }
        compare(wrong.join(", "), "")
    }

    // Every look and every material has a style of its own to go with it.
    function test_everyLookHasItsStyle() {
        const wrong = []
        for (const own of DecorationCatalogue.decorations) {
            const worn = { family: own.family, own: own }
            if (!SymbolStyles.style(SymbolStyles.styleLike(worn, ""))) wrong.push(own.id)
            const look = SymbolStyles.lookLike(worn, "", WidgetGlassRules.lampOf(own, ""), null)
            if (!SymbolStyles.parsed(look.upper) || !SymbolStyles.parsed(look.lower)) wrong.push(own.id + " colours")
        }
        compare(wrong.join(", "), "")
        const used = {}
        for (const own of DecorationCatalogue.decorations) used[SymbolStyles.styleLike({ family: own.family, own: own }, "")] = true
        verify(Object.keys(used).length >= 20, Object.keys(used).length + " styles used")
    }
    function test_plainIsPlasmasOwn() {
        compare(SymbolStyles.dress({ style: "plain" }, null), null)
        compare(SymbolStyles.dress({}, null), null)
        compare(SymbolStyles.dress({ style: "own" }, null).family, "")
        verify(SymbolStyles.catalogue.length >= 20)
    }

    Component {
        id: face
        FontLoader { }
    }
    // Each style's own letters and symbols are there, none from another font.
    function test_fontsHaveEveryLetter_data() { return test_colouredLettersCanBeRead_data() }
    function test_fontsHaveEveryLetter(data) {
        const own = createTemporaryObject(face, test, { source: Qt.resolvedUrl("../qml/ArchDock/Rendering/" + SymbolStyles.fontFile(data.tag)) })
        tryCompare(own, "status", FontLoader.Ready)
        compare(own.name, SymbolStyles.familyOf(data.tag))
    }

    Component {
        id: widget
        Row {
            property alias clock: clock
            property alias sign: sign
            property alias app: app
            property string time: "15:42"
            spacing: 4
            Text { id: clock; text: parent.time; font.pixelSize: 20; color: "#fcfcfc" }
            Kirigami.Icon { id: sign; width: 22; height: 22; source: "audio-volume-high-symbolic" }
            Kirigami.Icon { id: app; width: 22; height: 22; source: "org.kde.dolphin" }
        }
    }
    Component {
        id: dresser
        SymbolDresser { }
    }
    function test_dressedAndAsItWas() {
        const own = createTemporaryObject(widget, test), usual = own.clock.font.family, wide = own.clock.implicitWidth
        const worn = createTemporaryObject(dresser, test, { widget: own, dress: SymbolStyles.dress({ style: "wide" }, null) })
        tryCompare(own.clock.font, "family", "Arch Dock Wide")
        verify(own.clock.implicitWidth > 1.1 * wide, "its own letters")
        const drawn = GraphicsInfo.api !== GraphicsInfo.Software
        compare(own.clock.layer.enabled, drawn)
        compare(own.sign.layer.enabled, drawn)
        compare(own.app.layer.enabled, false, "an app's own picture stays")
        // Another time, another style, an item that comes later.
        own.time = "15:43"
        compare(own.clock.text, "15:43")
        worn.dress = SymbolStyles.dress({ style: "tower" }, null)
        tryCompare(own.clock.font, "family", "Arch Dock Tower")
        const late = Qt.createQmlObject("import QtQuick; Text { text: 'late' }", own)
        tryCompare(late.font, "family", "Arch Dock Tower")
        // Without one all is as it was.
        worn.dress = null
        tryCompare(own.clock.font, "family", usual)
        compare(own.clock.layer.enabled, false)
        compare(own.sign.layer.enabled, false)
        compare(own.clock.implicitWidth > 1.1 * wide, false)
    }
    // What a dress draws in an icon's place keeps that symbol's own colours: it
    // is not dressed as a letter itself.
    function test_symbolsKeepTheirColours() {
        if (GraphicsInfo.api === GraphicsInfo.Software) skip("drawn flat in software")
        const own = createTemporaryObject(widget, test), dress = SymbolStyles.dress({ style: "flow" }, null)
        const worn = createTemporaryObject(dresser, test, { widget: own, dress: dress })
        tryCompare(own.clock.font, "family", "Arch Dock Flow")
        tryCompare(own.sign.layer, "enabled", true)
        wait(100)
        compare(worn.dressed.size, 3, "the clock and the two icons, nothing drawn in them")
        const wifi = SymbolStyles.worn(dress, "wifi-3", false, null), letters = SymbolStyles.worn(dress, "", false, null)
        verify(wifi.lower !== letters.lower)
    }
    // Signs drawn with a font of the widget's own keep that font, and little
    // pictures in a text keep their colours.
    function test_signsAndPicturesInATextStay() {
        const own = createTemporaryObject(widget, test), usual = own.clock.font.family
        createTemporaryObject(dresser, test, { widget: own, dress: SymbolStyles.dress({ style: "flow" }, null) })
        tryCompare(own.clock.font, "family", "Arch Dock Flow")
        own.time = "\ue050"
        tryCompare(own.clock.font, "family", usual)
        own.time = "15:42 \ud83d\ude00"
        tryCompare(own.clock.font, "family", "Arch Dock Flow")
        compare(own.clock.layer.enabled, false)
        own.time = "15:42"
        tryCompare(own.clock.layer, "enabled", GraphicsInfo.api !== GraphicsInfo.Software)
        for (const [text, font, signs] of [["15:42", "Noto Sans", false], ["\uf00d", "Weather", true], ["volume_up", "Material Icons", true], ["\udb80\udc01", "", true]])
            compare(SymbolStyles.holdsSigns(text, font), signs, text)
    }
    // An icon with a number or a badge on it keeps both.
    function test_badgesStay() {
        const own = createTemporaryObject(widget, test)
        const badge = Qt.createQmlObject("import QtQuick; Rectangle { width: 8; height: 8 }", own.sign)
        const worn = createTemporaryObject(dresser, test, { widget: own, dress: SymbolStyles.dress({ style: "flow" }, null) })
        tryCompare(own.clock.font, "family", "Arch Dock Flow")
        compare(own.sign.layer.enabled, false)
        badge.visible = false
        compare(own.sign.layer.enabled, GraphicsInfo.api !== GraphicsInfo.Software)
    }

    // A widget's own badge keeps its letters and colours, made to be read on
    // each other; one that shows later too.
    function test_aBadgeIsNotDressed() {
        const own = createTemporaryObject(widget, test)
        const badge = Qt.createQmlObject("import QtQuick; import org.kde.kirigami as Kirigami; Kirigami.Badge { text: '7' }", own)
        const worn = createTemporaryObject(dresser, test, { widget: own, dress: SymbolStyles.dress({ style: "flow" }, null) })
        tryCompare(own.clock.font, "family", "Arch Dock Flow")
        compare(worn.dressed.size, 3)
        const late = Qt.createQmlObject("import QtQuick; import org.kde.kirigami as Kirigami; Kirigami.Badge { text: '8' }", own)
        const text = Qt.createQmlObject("import QtQuick; Text { text: 'late' }", own)
        tryCompare(text.font, "family", "Arch Dock Flow")
        compare(worn.dressed.size, 4)
        verify(badge.width > 0 && late.width > 0)
    }

    Component { id: gallery; Runtime.SymbolStyleGallery { theme: StudioThemes.theme("classic") } }
    // Panel Studio's cards of the styles: a group of five stands in one row at
    // the window's usual width, none wider than its place in a narrow one.
    function test_theStylesStandInRows() {
        const page = createTemporaryObject(gallery, test, { width: 780 })
        const at = function(id) {
            const card = findChild(page, "studio-symbols-" + id)
            verify(card !== null, id)
            return { card: card, place: card.mapToItem(page, 0, 0) }
        }
        tryVerify(function() { return at("chisel").place.x > at("slab").place.x })
        compare(at("chisel").place.y, at("editorial").place.y)
        verify(at("chisel").place.x + at("chisel").card.width <= 780)
        page.width = 320
        tryVerify(function() { return at("flare").place.y > at("editorial").place.y })
        verify(at("velvet").place.x + at("velvet").card.width <= 320)
    }
}
