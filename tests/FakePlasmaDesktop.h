#pragma once

#include <QJSEngine>
#include <QRect>
#include <QSize>
#include <QString>
#include <optional>

namespace ArchDockTest
{
// Plasma's desktop played for Arch Dock's free panels: the scripts Arch Dock
// sends plasmashell run here as they are, on a desktop (number 1, on the
// first screen) that holds widgets only. A widget behaves as the dock's does
// where Arch Dock depends on it: one just made starts at the size asked for
// and grows to what its panel draws a moment later, it takes the place given
// in its auditionRestoreGeometry setting, and Plasma keeps two widgets off
// one place. In Plasma's edit mode it tells a widget's place as drawn then, on
// a smaller desktop, and while another activity shows, on a desktop that waits
// a screen's width to the left and is on no screen. A second desktop (number
// 2) holds what its owner drags onto another screen. It has no Plasma panels.
class FakePlasmaDesktop final
{
public:
    FakePlasmaDesktop()
    {
        const QJSValue made = m_engine.evaluate(QStringLiteral(R"JS(
var gridUnit = 20;
var knownWidgetTypes = ['org.archdock.dock'];
var printed = '';
function print(text) { printed = String(text); }
var looks = {};
var widgets = [];
var leaving = [];
var nextId = 70;
var editing = false;
var beside = 0;
function keepOff(widget) {
    for (const other of widgets) {
        if (other === widget || other.going || other.desktop !== widget.desktop) continue;
        if (widget.x < other.x + other.w && other.x < widget.x + widget.w &&
            widget.y < other.y + other.h && other.y < widget.y + widget.h) {
            widget.x = other.x + other.w;
            keepOff(widget);
            return;
        }
    }
}
function makeWidget(type, x, y, w, h) {
    const groups = {};
    let group = 'General';
    let seen = false;
    const widget = { id: nextId++, type: type, x: x, y: y, w: w, h: h, going: false, desktop: 1 };
    widget.values = function() { return groups[group] || (groups[group] = {}); };
    widget.look = function() { return looks[String((groups.General || {}).panelId || '')] || { w: 0, h: 0 }; };
    widget.grow = function() {
        const look = widget.look();
        if (widget.w >= look.w && widget.h >= look.h) return;
        widget.w = Math.max(widget.w, look.w);
        widget.h = Math.max(widget.h, look.h);
        keepOff(widget);
    };
    Object.defineProperty(widget, 'currentConfigGroup', {
        get: function() { return [group]; },
        set: function(path) { group = String(path[0]); }
    });
    Object.defineProperty(widget, 'geometry', { get: function() {
        const now = editing
            ? { x: 64 + 0.9 * widget.x, y: 36 + 0.9 * widget.y, width: 0.9 * widget.w, height: 0.9 * widget.h }
            : { x: widget.x, y: widget.y, width: widget.w, height: widget.h };
        if (widget.desktop === 1) now.x += beside;
        if (seen) return now;
        seen = true;
        widget.grow();
        return now;
    } });
    widget.readConfig = function(key, fallback) {
        const values = widget.values();
        return key in values ? values[key] : fallback;
    };
    widget.writeConfig = function(key, value) {
        widget.values()[key] = value;
        if (key !== 'auditionRestoreGeometry' || value === '') return;
        const asked = JSON.parse(value);
        widget.x = asked.x;
        widget.y = asked.y;
        widget.w = asked.width;
        widget.h = asked.height;
        widget.grow();
        keepOff(widget);
    };
    widget.reloadConfig = function() {};
    // Plasma takes a widget away once, not again while it is going, and only
    // after the script that removes it: until then the script still finds it.
    widget.remove = function() { if (!widget.going) leaving.push(widget.id); };
    widgets.push(widget);
    keepOff(widget);
    return widget;
}
function takeAway(id) { widgets = widgets.filter(function(widget) { return widget.id !== id; }); }
function find(id) { return widgets.find(function(widget) { return widget.id === Number(id); }) || null; }
function makeDesktop(id, screen) {
    return {
        id: id, screen: screen,
        widgets: function(type) {
            return widgets.filter(function(widget) { return widget.type === type && widget.desktop === id; });
        },
        widgetById: function(widget) { const found = find(widget); return found && found.desktop === id ? found : null; },
        addWidget: makeWidget
    };
}
// (A const would be gone in the next script.)
var desktop = makeDesktop(1, 0), otherDesktop = makeDesktop(2, 1);
function desktops() {
    return widgets.some(function(widget) { return widget.desktop === 2; }) ? [desktop, otherDesktop] : [desktop];
}
function desktopById(id) { return desktops().find(function(one) { return one.id === Number(id); }) || null; }
function desktopForScreen(screen) { return Number(screen) === 0 ? desktop : null; }
var panelList = [];
function panels() { return panelList; }
function panelById(id) { return panelList.find(function(panel) { return panel.id === Number(id); }) || null; }
function makePanel(id, mark, held) {
    const keeps = function(thing, groups) {
        let group = 'General';
        Object.defineProperty(thing, 'currentConfigGroup', { set: function(path) { group = String(path[0]); } });
        thing.readConfig = function(key, fallback) {
            const values = groups[group] || {};
            return key in values ? values[key] : fallback;
        };
        return thing;
    };
    const panel = keeps({ id: id, screen: 0 }, { ArchDock: mark });
    let inside = held.map(function(one) {
        const widget = keeps({ id: one.id, type: one.type }, { General: one });
        widget.remove = function() { inside = inside.filter(function(other) { return other !== widget; }); };
        return widget;
    });
    panel.widgets = function(type) {
        return inside.filter(function(widget) { return type === undefined || widget.type === type; });
    };
    panel.widgetById = function(id) { return inside.find(function(widget) { return widget.id === id; }) || null; };
    panel.remove = function() { panelList = panelList.filter(function(other) { return other !== panel; }); };
    panelList.push(panel);
}
function standing(panelId) {
    return widgets.filter(function(widget) {
        widget.currentConfigGroup = ['General'];
        return !widget.going && widget.readConfig('panelId', '') === panelId;
    });
}
)JS"));
        m_error = made.isError() ? made.toString() : QString{};
    }

    // What went wrong in the desktop itself or in a script it ran.
    QString error() const { return m_error; }

    // A panel of Plasma's, with Arch Dock's marks on it and the widgets it
    // holds, both as JSON: [{ id, type, and the widget's settings }].
    void addPanel(int id, const QString &mark, const QString &widgets)
    {
        run(QStringLiteral("makePanel(%1, %2, %3);").arg(QString::number(id), mark, widgets));
        m_holdsPanels = true;
    }
    // How many widgets a panel of Plasma's holds; -1 when it is gone.
    int panelWidgets(int id)
    {
        return run(QStringLiteral("panelById(%1) ? panelById(%1).widgets().length : -1").arg(id)).toInt();
    }

    // Plasma's answer, for a script about desktops, or about the panels
    // added here.
    std::optional<QString> answer(const QString &script)
    {
        // The scripts that look for a panel of Plasma's ask for the desktops
        // only to tell whether Plasma has loaded its layout.
        const bool looksForPanel = script.contains(QStringLiteral("(desktops().length > 0 ? 0 : -1)")) ||
            script.contains(QStringLiteral("if (matches === 0 && desktops().length === 0)"));
        if (!(m_holdsPanels && script.contains(QStringLiteral("panelById("))) &&
            (looksForPanel || !script.contains(QStringLiteral("desktops()"))) &&
            !script.contains(QStringLiteral("desktopById(")) && !script.contains(QStringLiteral("desktopForScreen(")))
        {
            return std::nullopt;
        }
        run(QStringLiteral("printed = ''; (function() {\n%1\n})();").arg(script));
        run(QStringLiteral("leaving.splice(0).forEach(takeAway);"));
        return run(QStringLiteral("printed")).toString();
    }

    // The size the panel draws, which its widget grows to.
    void setLook(const QString &panelId, const QSize &size)
    {
        run(QStringLiteral("looks['%1'] = { w: %2, h: %3 };").arg(panelId).arg(size.width()).arg(size.height()));
    }

    // The panel's widget put on the desktop, grown already: its number.
    int add(const QString &panelId, const QString &token, const QPoint &place)
    {
        return run(QStringLiteral(R"JS((function() {
    const widget = makeWidget('org.archdock.dock', %3, %4, 16, 16);
    widget.writeConfig('panelId', '%1');
    widget.writeConfig('ownerToken', '%2');
    widget.writeConfig('panelType', 'empty');
    widget.writeConfig('bootstrapFreeDock', false);
    widget.grow();
    return widget.id;
})();)JS").arg(panelId, token).arg(place.x()).arg(place.y())).toInt();
    }

    // Its owner moves the panel's widget.
    void move(const QString &panelId, const QPoint &place)
    {
        run(QStringLiteral("(function(widget) { widget.x = %2; widget.y = %3; })(find(%1));")
                .arg(widgetOf(panelId)).arg(place.x()).arg(place.y()));
    }

    // Its owner drags the panel's widget onto the other screen's desktop.
    void dragToOtherScreen(const QString &panelId, const QPoint &place)
    {
        run(QStringLiteral("find(%1).desktop = 2;").arg(widgetOf(panelId)));
        move(panelId, place);
    }

    // Plasma's edit mode, opened or left.
    void setEditMode(bool on) { run(QStringLiteral("editing = %1;").arg(on ? QStringLiteral("true") : QStringLiteral("false"))); }

    // The desktop's activity, left for another one (its desktop stands `beside`
    // the screen's start then) or gone back to.
    void setActivityLeft(bool left, int beside = -800)
    {
        run(QStringLiteral("beside = %1; desktop.screen = %2;").arg(left ? beside : 0).arg(left ? -1 : 0));
    }

    // Its owner removes a widget: it no longer shows, and Plasma keeps it
    // until the removal can no longer be undone.
    void startRemoval(int widget) { run(QStringLiteral("find(%1).going = true;").arg(widget)); }
    void finishRemoval(int widget) { run(QStringLiteral("takeAway(%1);").arg(widget)); }

    // How many widgets stand on the desktop.
    int widgets() { return run(QStringLiteral("widgets.length")).toInt(); }

    // The widget that shows the panel, or -1 for none or more than one, and
    // where it stands.
    int widgetOf(const QString &panelId)
    {
        return run(QStringLiteral("standing('%1').length === 1 ? standing('%1')[0].id : -1").arg(panelId)).toInt();
    }
    QRect place(const QString &panelId)
    {
        const int widget = widgetOf(panelId);
        if (widget < 0)
        {
            return {};
        }
        const auto value = [this, widget](const char *name)
        { return run(QStringLiteral("find(%1).%2").arg(widget).arg(QLatin1String(name))).toInt(); };
        return {value("x"), value("y"), value("w"), value("h")};
    }

private:
    QJSValue run(const QString &code)
    {
        const QJSValue result = m_engine.evaluate(code);
        if (result.isError() && m_error.isEmpty())
        {
            m_error = result.toString();
        }
        return result;
    }

    QJSEngine m_engine;
    bool m_holdsPanels = false;
    QString m_error;
};
}
