#!/usr/bin/env bash
# Arch Dock's own bars in a private KWin: the bar host (arch-dock-bars) shows
# the bars of a list - two side by side on the bottom edge, one holding Arch
# Dock's dock, and one on the left edge - each where the list puts it, with
# one strip per edge keeping a maximised window clear of them. When the list
# changes, the bars follow: a bar taken off the list goes with what it held,
# and a middle bar moves aside of a corner bar instead of covering it. A side
# bar stops at the bars and panels along the top and bottom. Bars that hide do
# so through KWin's own auto-hide edges: a dodging bar while a window covers
# it, an auto-hiding one unless the pointer is on it; pushing the pointer
# against the screen edge along a hidden bar brings it back. A floating hiding
# bar's window covers the gap between it and the screen's edge, so the bar
# knows the pointer that brought it back, and hides again when it goes. A
# hiding bar Panel Studio edits stays shown until the Studio, or Arch Dock
# stopping, lets it go, and so does one in edit mode or with its widget window
# open. A bar as long as what it holds gives a list of tasks the length it asks
# for.
set -euo pipefail

build_dir="${ARCHDOCK_BUILD_DIR:?ARCHDOCK_BUILD_DIR is required}"
source_dir="${ARCHDOCK_SOURCE_DIR:?ARCHDOCK_SOURCE_DIR is required}"

if [[ "${ARCHDOCK_BAR_SMOKE_INNER:-}" != 1 ]]; then
    for command in kwin_wayland dbus-run-session dbus-test-tool gdbus setpriv python3; do
        command -v "$command" >/dev/null || { printf 'bar-host-smoke needs %s.\n' "$command" >&2; exit 1; }
    done
    root="$(mktemp -d "${TMPDIR:-/tmp}/archdock-bars.XXXXXX")"
    # The desktop portal's document folder in there may take a moment to be
    # unmounted; a folder left over is no failure of the checks.
    trap "$(printf 'rm -rf -- %q || { sleep 2; rm -rf -- %q; } || true' "$root" "$root")" EXIT
    mkdir -p "$root"/{runtime,config,data,cache,logs}
    chmod 700 "$root/runtime"
    # Arch Dock's own packages, from the source tree.
    mkdir -p "$root/data/plasma/plasmoids" "$root/data/plasma/shells"
    # Arch Dock itself does not run here: the bar host reads its bars from a
    # file, and the computer's own Arch Dock, which the bus would start when a
    # dock widget calls it, stays out, its name left free for a stand-in.
    mkdir -p "$root/data/dbus-1/services"
    printf '[D-BUS Service]\nName=org.archdock.ArchDock\nExec=/bin/false\n' \
        >"$root/data/dbus-1/services/org.archdock.ArchDock.service"
    cp -a "$source_dir/plasma-dock-widget" "$root/data/plasma/plasmoids/org.archdock.dock"
    cp -a "$source_dir/plasma-bar-containment" "$root/data/plasma/plasmoids/org.archdock.bar"
    cp -a "$source_dir/plasma-bar-shell" "$root/data/plasma/shells/org.archdock.barshell"
    status=0
    env -i HOME="$root" USER="${USER:-tester}" PATH="/usr/local/bin:/usr/bin:/bin" LANG=C.UTF-8 \
        ARCHDOCK_BAR_SMOKE_INNER=1 ARCHDOCK_BUILD_DIR="$build_dir" ARCHDOCK_SOURCE_DIR="$source_dir" \
        ARCHDOCK_QML_TOOL="${ARCHDOCK_QML_TOOL:-qml}" ARCHDOCK_TEST_LOG_DIR="$root/logs" ROOT="$root" \
        XDG_RUNTIME_DIR="$root/runtime" XDG_CONFIG_HOME="$root/config" XDG_DATA_HOME="$root/data" \
        XDG_CACHE_HOME="$root/cache" XDG_DATA_DIRS="/usr/local/share:/usr/share" \
        WAYLAND_DISPLAY="archdock-bars-$$" QT_QPA_PLATFORM=wayland QT_FORCE_STDERR_LOGGING=1 \
        QML_IMPORT_PATH="${ARCHDOCK_QML_IMPORT_ROOT:-$build_dir/qml-imports}" \
        dbus-run-session -- bash "$0" || status=$?
    if [[ "$status" != 0 ]]; then
        for log in "$root"/logs/*.log; do
            [[ -f "$log" ]] || continue
            printf -- '--- %s\n' "$(basename "$log")" >&2
            tail -n 40 "$log" >&2
        done
    fi
    exit "$status"
fi

log_dir="$ARCHDOCK_TEST_LOG_DIR"
records="$ROOT/bars.json"
windows="$ROOT/windows.json"
printf '[]\n' > "$windows"
# run_kwin_snippet: JavaScript run once in the private KWin.
source "$source_dir/tests/run-session-startup-smoke.sh"

kwin_pid=''
host_pid=''
window_pid=''
backend_pid=''
mouse_pid=''
stop_all() {
    for pid in "$mouse_pid" "$backend_pid" "$window_pid" "$host_pid" "$kwin_pid"; do
        [[ -n "$pid" ]] && kill -TERM "$pid" 2>/dev/null || true
    done
}
trap stop_all EXIT

fail() { printf 'bar-host-smoke: %s\n' "$*" >&2; exit 1; }

# KWin feeds pointer motion to its screen edges only where it supports global
# shortcuts, so this one does (they stay on the private bus). Arch grants
# KWin a capability that hides its /proc identity, which the pointer helper
# checks; this test compositor needs none.
env QT_LOGGING_RULES='js.debug=true' setpriv --no-new-privs kwin_wayland --virtual --width 1280 --height 720 \
    --output-count 1 --socket "$WAYLAND_DISPLAY" --no-lockscreen >"$log_dir/kwin.log" 2>&1 &
kwin_pid=$!
for ((attempt = 0; attempt < 200; ++attempt)); do
    [[ -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]] && break
    kill -0 "$kwin_pid" 2>/dev/null || fail 'the private KWin exited before it was ready.'
    sleep 0.1
done
[[ -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]] || fail 'the private KWin did not start.'

# The bar host's windows as KWin has them, one "layer|x|y|width|height" line
# each, in order; and a window of the test's own by its title.
bar_windows() {
    run_kwin_snippet 'const windows = workspace.windowList();
for (let index = 0; index < windows.length; ++index) {
    const w = windows[index];
    if (w.resourceClass === "arch-dock-bars")
        report([w.layer, w.frameGeometry.x, w.frameGeometry.y, w.frameGeometry.width, w.frameGeometry.height].join("|"));
}' | sort
}
# Each bar's place along its edge and whether KWin hides it: "x|hidden".
bar_hiding() {
    run_kwin_snippet 'const windows = workspace.windowList();
for (let index = 0; index < windows.length; ++index) {
    const w = windows[index];
    if (w.resourceClass === "arch-dock-bars" && w.layer === 3)
        report(w.frameGeometry.x + "|" + w.hidden);
}' | sort -n
}
pointer() { ARCHDOCK_PRIVATE_KWIN_PID="$kwin_pid" python3 "$source_dir/tests/eis-pointer.py" "$@" >>"$log_dir/pointer.log" 2>&1; }
test_window() {
    run_kwin_snippet 'const windows = workspace.windowList();
for (let index = 0; index < windows.length; ++index) {
    const w = windows[index];
    if (w.caption === "bar-smoke-window")
        report([w.frameGeometry.x, w.frameGeometry.y, w.frameGeometry.width, w.frameGeometry.height].join("|"));
}'
}
# Waits until a listing is what is expected, or says what it was.
expect() {
    local what="$1" wanted="$2" lister="$3" seen='' attempt
    for ((attempt = 0; attempt < 60; ++attempt)); do
        seen="$("$lister")" || true
        [[ "$seen" == "$wanted" ]] && { printf 'PASS: %s\n' "$what"; return 0; }
        sleep 0.25
    done
    fail "$what: expected [$(tr '\n' ' ' <<<"$wanted")] but KWin has [$(tr '\n' ' ' <<<"$seen")]"
}
# Writes the list whole, so the bar host never reads half of it.
write_records() {
    printf '%s\n' "$1" >"$records.new"
    mv -f "$records.new" "$records"
}

write_records '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "start", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500},
  {"id": "bar-b", "type": "launcher", "edge": "bottom", "alignment": "end", "thickness": 76,
   "lengthMode": "fixed", "fixedLength": 400, "offset": 40},
  {"id": "bar-c", "type": "empty", "edge": "left", "alignment": "start", "thickness": 50,
   "lengthMode": "fixed", "fixedLength": 300, "offset": 20}
]'
start_host() {
    ARCHDOCK_BARS_RECORDS_FILE="$records" ARCHDOCK_BARS_WINDOWS_FILE="$windows" \
        "$ARCHDOCK_BUILD_DIR/arch-dock-bars" >>"$log_dir/bars.log" 2>&1 &
    host_pid=$!
}
# Asks the bar host to stop, which it does at once.
stop_host() {
    local attempt
    kill -TERM "$host_pid"
    for ((attempt = 0; attempt < 50; ++attempt)); do
        kill -0 "$host_pid" 2>/dev/null || break
        sleep 0.1
    done
    kill -0 "$host_pid" 2>/dev/null && fail 'the bar host did not stop when asked.'
    wait "$host_pid" || fail 'the bar host stopped with a failure.'
    host_pid=''
}
start_host

# Layer 1 is the bottom layer (the strips), 3 the top one (the bars). The
# bottom edge's bars stand side by side at its two ends, the second 40 px in
# from its corner; the left bar 20 px down from the top. KWin gives the
# strips their room in turn, so the left one stands in what the bottom one
# leaves.
expect 'three bars where the list puts them, a strip along each of their edges' "$(printf '%s\n' \
    '1|0|0|1|644' '1|0|719|1280|1' '3|0|20|50|300' '3|0|660|500|60' '3|840|644|400|76' | sort)" bar_windows

# A maximised window keeps clear of every bar: of the left one's 50 px and
# of the deepest bottom bar's 76 px.
printf 'import QtQuick\nimport QtQuick.Window\nWindow { title: "bar-smoke-window"; width: 300; height: 200; visible: true; visibility: Window.Maximized }\n' \
    >"$ROOT/window.qml"
"$ARCHDOCK_QML_TOOL" "$ROOT/window.qml" >"$log_dir/window.log" 2>&1 &
window_pid=$!
expect 'a maximised window stops at the bars' '50|0|1230|644' test_window

# Every bar holds Arch Dock's dock, told which panel it is and what it
# shows: an Empty bar's shows the bar's own items.
layout="$XDG_CONFIG_HOME/arch-dock-bars-appletsrc"
[[ "$(grep -c '^plugin=org.archdock.dock$' "$layout")" == 3 ]] \
    && grep -qx 'panelId=bar-b' "$layout" && grep -qx 'panelType=launcher' "$layout" \
    && grep -qx 'panelId=bar-a' "$layout" && grep -qx 'panelType=empty' "$layout" \
    || fail "the bars' layout does not hold a dock in each bar: $(tr '\n' ' ' <"$layout")"
printf 'PASS: a dock widget is in each bar, told its panel\n'

# Each bar's containment is told its screen, for the widgets that ask: Plasma's
# number for none is 4294967295.
bars_on_screen() { grep -c '^lastScreen=0$' "$layout"; }
expect 'each bar knows which screen it is on' '3' bars_on_screen

# The list changes: the left bar goes, and the first bar moves to the middle,
# where it would cover the end bar; it stands aside of it, a gap away.
write_records '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "center", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500},
  {"id": "bar-b", "type": "launcher", "edge": "bottom", "alignment": "end", "thickness": 76,
   "lengthMode": "fixed", "fixedLength": 400, "offset": 40}
]'
expect 'the bars follow their list' "$(printf '%s\n' '1|0|719|1280|1' '3|332|660|500|60' '3|840|644|400|76' | sort)" bar_windows
expect 'the maximised window takes the room the left bar left' '0|0|1280|644' test_window
removed_bar() { grep -c '^archDockBar=bar-c$' "$layout" || true; }
expect 'a bar taken off the list leaves the layout' '0' removed_bar

# Plasma's own widgets in a bar: made with the keys the list gives them, in
# the list's order (the containment's AppletOrder, as Plasma's panels keep
# theirs), moved and taken out as the list changes.
bar_b_holds() {
    python3 - "$layout" <<'PY'
import re, sys
groups, current = {}, None
for line in open(sys.argv[1], encoding="utf-8"):
    line = line.strip()
    if line.startswith("["):
        current = tuple(re.findall(r"\[([^\]]*)\]", line)); groups.setdefault(current, {})
    elif "=" in line and current is not None:
        key, value = line.split("=", 1); groups[current][key] = value
for group, values in groups.items():
    if len(group) == 2 and group[0] == "Containments" and values.get("archDockBar") == "bar-b":
        applets = {g[3]: v for g, v in groups.items() if len(g) == 4 and g[:3] == group + ("Applets",)}
        # A widget's own settings are its group's [Configuration].
        keys = {g[3]: v.get("archDockWidget", "-") for g, v in groups.items()
                if len(g) == 5 and g[:3] == group + ("Applets",) and g[4] == "Configuration"}
        order = next((v.get("AppletOrder", "") for g, v in groups.items()
                      if g[:2] == group and "AppletOrder" in v), "")
        print(",".join(applets[i].get("plugin", "?") + ":" + keys.get(i, "-")
                       for i in order.split(";") if i in applets))
PY
}
widgets='[{"key": "wclock", "plugin": "org.kde.plasma.digitalclock"}, {"key": "dock"}]'
write_records "[
  {\"id\": \"bar-a\", \"type\": \"empty\", \"edge\": \"bottom\", \"alignment\": \"center\", \"thickness\": 60,
   \"lengthMode\": \"fixed\", \"fixedLength\": 500},
  {\"id\": \"bar-b\", \"type\": \"launcher\", \"edge\": \"bottom\", \"alignment\": \"end\", \"thickness\": 76,
   \"lengthMode\": \"fixed\", \"fixedLength\": 400, \"offset\": 40, \"widgets\": $widgets}
]"
expect "a Plasma widget in a bar, before the dock as listed" \
    'org.kde.plasma.digitalclock:wclock,org.archdock.dock:-' bar_b_holds
write_records "[
  {\"id\": \"bar-a\", \"type\": \"empty\", \"edge\": \"bottom\", \"alignment\": \"center\", \"thickness\": 60,
   \"lengthMode\": \"fixed\", \"fixedLength\": 500},
  {\"id\": \"bar-b\", \"type\": \"launcher\", \"edge\": \"bottom\", \"alignment\": \"end\", \"thickness\": 76,
   \"lengthMode\": \"fixed\", \"fixedLength\": 400, \"offset\": 40,
   \"widgets\": [{\"key\": \"dock\"}, {\"key\": \"wclock\", \"plugin\": \"org.kde.plasma.digitalclock\"}]}
]"
expect 'the widget moved after the dock' 'org.archdock.dock:-,org.kde.plasma.digitalclock:wclock' bar_b_holds
# The system tray's icons are set to grow with the bar, once.
write_records '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "center", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500},
  {"id": "bar-b", "type": "launcher", "edge": "bottom", "alignment": "end", "thickness": 76,
   "lengthMode": "fixed", "fixedLength": 400, "offset": 40,
   "widgets": [{"key": "dock"}, {"key": "wtray", "plugin": "org.kde.plasma.systemtray"}]}
]'
tray_grows() { grep -cE '^(archDockTrayGrows|scaleIconsToFit)=true$' "$layout" || true; }
expect 'the system tray grows with its bar' '2' tray_grows
write_records '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "center", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500},
  {"id": "bar-b", "type": "launcher", "edge": "bottom", "alignment": "end", "thickness": 76,
   "lengthMode": "fixed", "fixedLength": 400, "offset": 40, "widgets": [{"key": "dock"}]}
]'
expect 'the widget taken off the list leaves the bar' 'org.archdock.dock:-' bar_b_holds

# A bar taken off the list and listed again (another profile, and back) has
# its widgets as they were, though the list says nothing of their settings;
# what the layout kept of it meanwhile is let go.
bar_d_clock() {
    python3 - "$layout" <<'PY'
import re, sys
groups, current = {}, None
for line in open(sys.argv[1], encoding="utf-8"):
    line = line.strip()
    if line.startswith("["):
        current = tuple(re.findall(r"\[([^\]]*)\]", line)); groups.setdefault(current, {})
    elif "=" in line and current is not None:
        key, value = line.split("=", 1); groups[current][key] = value
clock = []
for group, values in groups.items():
    if values.get("archDockWidget") == "wdclock":
        clock.append(("kept " if group[0] == "KeptBars" else "bar ") + groups.get(group + ("Appearance",), {}).get("showDate", "-"))
print(", ".join(sorted(clock)) or "none")
PY
}
two_bars='
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "center", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500},
  {"id": "bar-b", "type": "launcher", "edge": "bottom", "alignment": "end", "thickness": 76,
   "lengthMode": "fixed", "fixedLength": 400, "offset": 40}'
# A bar with one clock: its id, the clock's key and what else is said of it.
clock_bar() {
    printf '{"id": "%s", "type": "empty", "edge": "left", "alignment": "start", "thickness": 50, "lengthMode": "fixed", "fixedLength": 300, "widgets": [{"key": "dock"}, {"key": "%s", "plugin": "org.kde.plasma.digitalclock"%s}]}' "$1" "$2" "${3:-}"
}
write_records "[$two_bars, $(clock_bar bar-d wdclock ', "settings": {"Appearance": {"showDate": "false"}}')]"
expect 'a clock set not to show the date' 'bar false' bar_d_clock
write_records "[$two_bars]"
expect 'its bar gone, the clock'"'"'s settings are kept' 'kept false' bar_d_clock
write_records "[$two_bars, $(clock_bar bar-d wdclock)]"
expect 'its bar back, the clock is as it was' 'bar false' bar_d_clock

# A removed bar brought back in Panel Studio has its widgets' keys but a new
# id: it takes what was kept of the old one, how it was arranged as well.
# How a clock's bar stands arranged, its applet ids given as their widgets'
# keys, and whether the clock shows the date: "<id> <places> <gaps> <date>".
clock_bar_arranged() {
    python3 - "$layout" <<'PY'
import re, sys
groups, current = {}, None
for line in open(sys.argv[1], encoding="utf-8"):
    line = line.strip()
    if line.startswith("["):
        current = tuple(re.findall(r"\[([^\]]*)\]", line)); groups.setdefault(current, {})
    elif "=" in line and current is not None:
        key, value = line.split("=", 1); groups[current][key] = value
for group, values in groups.items():
    if len(group) != 2 or group[0] != "Containments" or values.get("archDockBar") not in ("bar-d", "bar-e", "bar-f", "bar-g", "bar-h", "bar-i"):
        continue
    keys = {g[3]: v["archDockWidget"] for g, v in groups.items()
            if len(g) == 5 and g[:3] == group + ("Applets",) and "archDockWidget" in v}
    arranged = next((v for g, v in groups.items() if g[:2] == group and "AppletOrder" in v), {})
    places = [keys.get(place, place) for place in arranged.get("Arrangement", "").split(";") if place]
    gaps = [gap.rsplit(":", 1) for gap in arranged.get("AppletGaps", "").split(";") if gap]
    dates = [groups.get(group + ("Applets", applet, "Configuration", "Appearance"), {}).get("showDate", "-")
             for applet in keys]
    print(values["archDockBar"], ";".join(places) or "-",
          ";".join(keys.get(place, place) + ":" + room for place, room in gaps) or "-", ";".join(dates))
PY
}
write_records "[$two_bars]"
expect 'the bar gone again' 'kept false' bar_d_clock
write_records "[$two_bars, $(clock_bar bar-g wother)]"
expect 'a bar with another clock takes nothing of it' 'bar-g - - -' clock_bar_arranged
expect 'what was kept is still there' 'kept false' bar_d_clock
write_records "[$two_bars, $(clock_bar bar-e wdclock)]"
expect 'the bar back under a new id, the clock is as it was' 'bar-e - - false' clock_bar_arranged
expect 'the old bar'"'"'s own copy stays, for a profile that holds it' 'bar false, kept false' bar_d_clock
# Arranged as by dragging, while the bar host is stopped: a bar, its clock's
# key, and its places and free room, the clock given as "@"; and a keyboard
# shortcut for the clock, which Plasma keeps in the widget's [Shortcuts].
arrange_bar() {
    python3 - "$layout" "$@" <<'PY'
import re, sys
wanted_bar, wanted_clock, places, gaps = sys.argv[2:6]
shortcut = sys.argv[6] if len(sys.argv) > 6 else ""
lines = open(sys.argv[1], encoding="utf-8").read().split("\n")
group, bar, clock = None, None, None
for line in lines:
    if line.startswith("["):
        group = re.findall(r"\[([^\]]*)\]", line)
    elif line == "archDockBar=" + wanted_bar:
        bar = group[1]
    elif line == "archDockWidget=" + wanted_clock and group[0] == "Containments":
        clock = group[3]
for index, line in enumerate(lines):
    if line.startswith("["):
        group = re.findall(r"\[([^\]]*)\]", line)
    elif line.startswith("AppletOrder=") and group[:2] == ["Containments", bar]:
        lines[index + 1:index + 1] = ["Arrangement=" + places.replace("@", clock), "AppletGaps=" + gaps.replace("@", clock),
                                      "ButtonHover=turn", "ButtonSpeed=1.5", "TrayOrder=b;a"]
        break
else:
    sys.exit("the bar's order is not in the layout")
if shortcut:
    lines += [f"[Containments][{bar}][Applets][{clock}][Shortcuts]", "global=" + shortcut, ""]
open(sys.argv[1], "w", encoding="utf-8").write("\n".join(lines))
PY
}
stop_host
arrange_bar bar-e wdclock 'group:main;@' 'group:main:12;@:34'
# The bar host started again finds the old bar in its layout only now, and
# the new one in its list.
write_records "[$two_bars, $(clock_bar bar-f wdclock)]"
start_host
expect 'back under a new id after a restart, the bar is as it was' \
    'bar-f group:main;wdclock group:main:12;wdclock:34 false' clock_bar_arranged
# The first bar under its own id again, as a profile lists it: it has what was
# kept of it, not what the bars made from it were given since.
write_records "[$two_bars, $(clock_bar bar-d wdclock)]"
expect 'the first bar is as it was itself' 'bar-d - - false' clock_bar_arranged
# One brought back says which id it had: it has what was kept of that bar, not
# of the one taken away last with the same clock.
write_records "[$two_bars, $(clock_bar bar-f wdclock)]"
expect 'the arranged bar again' 'bar-f group:main;wdclock group:main:12;wdclock:34 false' clock_bar_arranged
# How its buttons move is a choice of the bar's own, and comes back with it.
bar_f_settings() {
    python3 - "$layout" bar-f <<'PY'
import re, sys
groups, current = {}, None
for line in open(sys.argv[1], encoding="utf-8"):
    line = line.strip()
    if line.startswith("["):
        current = tuple(re.findall(r"\[([^\]]*)\]", line)); groups.setdefault(current, {})
    elif "=" in line and current is not None:
        key, value = line.split("=", 1); groups[current][key] = value
for group, values in groups.items():
    if len(group) == 2 and values.get("archDockBar") == sys.argv[2]:
        own = next((v for g, v in groups.items() if g[:2] == group and "AppletOrder" in v), {})
        print(own.get("ButtonHover", "-"), own.get("ButtonClick", "-"), own.get("ButtonSpeed", "-"), own.get("TrayOrder", "-"))
PY
}
expect 'and its buttons move as they did, its tray in the order it had' 'turn - 1.5 b;a' bar_f_settings
write_records "[$two_bars, $(clock_bar bar-h wdclock | sed 's/{"id": "bar-h"/&, "formerId": "bar-d"/')]"
expect 'back with the id it had, the bar is as that one was' 'bar-h - - false' clock_bar_arranged

# A bar both profiles hold, with another widget in each. Its dock's icons
# stand in two groups: bar-i with a clock's key and the groups' order.
bar_i() { clock_bar bar-i "$1" "${3:-}" | sed "s/{\"id\": \"bar-i\"/&, \"groups\": $2/"; }
# Whether its clock shows the date, whatever its places are called.
clock_bar_date() { clock_bar_arranged | awk '{print $1, $4}'; }
# The keyboard shortcut of its first clock, on the bar.
wiclock_shortcut() {
    python3 - "$layout" <<'PY'
import re, sys
groups, current = {}, None
for line in open(sys.argv[1], encoding="utf-8"):
    line = line.strip()
    if line.startswith("["):
        current = tuple(re.findall(r"\[([^\]]*)\]", line)); groups.setdefault(current, {})
    elif "=" in line and current is not None:
        key, value = line.split("=", 1); groups[current][key] = value
for group, values in groups.items():
    if group[0] == "Containments" and values.get("archDockWidget") == "wiclock":
        print(groups.get(group[:4] + ("Shortcuts",), {}).get("global", "-"))
PY
}
write_records "[$two_bars, $(bar_i wiclock '["a", "b"]' ', "settings": {"Appearance": {"showDate": "false"}}')]"
expect 'a bar with a clock set not to show the date' 'bar-i false' clock_bar_date
stop_host
arrange_bar bar-i wiclock 'group:a;@;group:b' '@:34' 'Meta+F7'
start_host
# Its segments change places in Panel Studio: so do the groups on the bar.
write_records "[$two_bars, $(bar_i wiclock '["b", "a"]')]"
expect 'the groups of an arranged bar follow the order of its segments' \
    'bar-i group:b;wiclock;group:a wiclock:34 false' clock_bar_arranged
write_records "[$two_bars, $(bar_i wiother '["b", "a"]')]"
expect 'another clock on that bar, new, has nothing of the first one' 'bar-i -' clock_bar_date
stop_host
start_host
write_records "[$two_bars, $(bar_i wiclock '["b", "a"]')]"
expect 'the first clock listed again is as it was and where it stood' \
    'bar-i group:b;wiclock;group:a wiclock:34 false' clock_bar_arranged
expect 'its keyboard shortcut is back too' 'Meta+F7' wiclock_shortcut
# The bar itself goes while it holds the other clock, and comes back.
write_records "[$two_bars, $(bar_i wiother '["b", "a"]')]"
expect 'the other clock again' 'bar-i -' clock_bar_date
write_records "[$two_bars]"
expect 'the bar with the other clock gone' '' clock_bar_date
write_records "[$two_bars, $(bar_i wiclock '["b", "a"]')]"
expect 'the bar back with the first clock, that is as it was' 'bar-i - - false' clock_bar_arranged
write_records "[$two_bars]"
expect 'the bar with the first clock gone' '' clock_bar_date
write_records "[$two_bars, $(bar_i wiclock '["b", "a"]')]"
expect 'back with its bar, the clock is as it was' 'bar-i - - false' clock_bar_arranged
expect 'its keyboard shortcut came with it' 'Meta+F7' wiclock_shortcut

# A widget taken off the computer keeps its settings and its place on the bar
# for when it is back, whether the bar host is started anew or the list changes.
passing="$XDG_DATA_HOME/plasma/plasmoids/org.archdock.passing"
mkdir -p "$passing/contents/ui"
printf '{"KPlugin": {"Id": "org.archdock.passing", "Name": "Passing"}, "KPackageStructure": "Plasma/Applet", "X-Plasma-API-Minimum-Version": "6.0"}\n' \
    >"$passing/metadata.json"
printf 'import QtQuick\nimport org.kde.plasma.plasmoid\nPlasmoidItem { Component.onCompleted: console.warn("passing is shown") }\n' \
    >"$passing/contents/ui/main.qml"
passing_shown() { grep -c 'passing is shown' "$log_dir/bars.log"; }
bar_passing() { bar_i wpassing "$1" "${2:-}" | sed 's/org.kde.plasma.digitalclock/org.archdock.passing/'; }
write_records "[$two_bars, $(bar_passing '["a", "b"]' ', "settings": {"Appearance": {"showDate": "false"}}')]"
expect 'a bar with a widget that will be gone' 'bar-i false' clock_bar_date
stop_host
arrange_bar bar-i wpassing 'group:a;@;group:b' '@:34'
mv "$passing" "$ROOT/passing"
start_host
write_records "[$two_bars, $(bar_passing '["b", "a"]')]"
expect 'gone, its settings and its place are kept' 'bar-i group:b;wpassing;group:a wpassing:34 false' clock_bar_arranged
write_records "[$two_bars, $(bar_passing '["a", "b"]')]"
expect 'and once more when the list changes' 'bar-i group:a;wpassing;group:b wpassing:34 false' clock_bar_arranged
stop_host
mv "$ROOT/passing" "$passing"
start_host
write_records "[$two_bars, $(bar_passing '["b", "a"]')]"
expect 'back again, it is as it was' 'bar-i group:b;wpassing;group:a wpassing:34 false' clock_bar_arranged
# Installed again while the bars run, it is there with the bar's next change.
stop_host
mv "$passing" "$ROOT/passing"
start_host
write_records "[$two_bars, $(bar_passing '["a", "b"]')]"
expect 'gone a second time' 'bar-i group:a;wpassing;group:b wpassing:34 false' clock_bar_arranged
shown="$(passing_shown)"
mv "$ROOT/passing" "$passing"
write_records "[$two_bars, $(bar_passing '["b", "a"]')]"
expect 'installed again while the bars run, it is shown' "$((shown + 1))" passing_shown
expect 'and is as it was' 'bar-i group:b;wpassing;group:a wpassing:34 false' clock_bar_arranged
# Taken off the bar while it is gone, Plasma's sign for it goes too, for good.
stop_host
mv "$passing" "$ROOT/passing"
start_host
write_records "[$two_bars, $(bar_passing '["a", "b"]')]"
expect 'gone a third time' 'bar-i group:a;wpassing;group:b wpassing:34 false' clock_bar_arranged
bar_i_widgets() { clock_bar_arranged | awk '$1 == "bar-i" {print $1, split($4, each, ";")}'; }
write_records "[$two_bars, $(bar_i wiclock '["a", "b"]')]"
expect 'a clock in its place, and no sign' 'bar-i 1' bar_i_widgets
stop_host
start_host
write_records "[$two_bars, $(bar_i wiclock '["b", "a"]')]"
expect 'nor when the bar host starts anew' 'bar-i 1' bar_i_widgets
write_records "[$two_bars, $(bar_passing '["a", "b"]')]"
expect 'listed again it is as it was' 'bar-i group:a;wpassing;group:b wpassing:34 false' clock_bar_arranged
mv "$ROOT/passing" "$passing"

# A widget that asks to be hidden, as Plasma's Global Menu does beside a window
# without a menu, takes no room on a bar until it asks to be seen again.
signs="$ROOT/signs"
mkdir -p "$signs" "$XDG_DATA_HOME/plasma/plasmoids/org.archdock.shy/contents/ui"
printf '{"KPlugin": {"Id": "org.archdock.shy", "Name": "Shy"}, "KPackageStructure": "Plasma/Applet", "X-Plasma-API-Minimum-Version": "6.0"}\n' \
    >"$XDG_DATA_HOME/plasma/plasmoids/org.archdock.shy/metadata.json"
cat >"$XDG_DATA_HOME/plasma/plasmoids/org.archdock.shy/contents/ui/main.qml" <<QML
import QtQuick
import QtQuick.Layouts
import Qt.labs.folderlistmodel
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
PlasmoidItem {
    preferredRepresentation: fullRepresentation
    fullRepresentation: Item { Layout.minimumWidth: 200 }
    Plasmoid.status: hidden.count > 0 ? PlasmaCore.Types.HiddenStatus : PlasmaCore.Types.ActiveStatus
    FolderListModel { id: hidden; folder: "file://$signs"; nameFilters: ["hide"]; showDirs: false }
}
QML
# Whether the bar along the top is long enough for that widget.
shy_bar() {
    run_kwin_snippet 'const windows = workspace.windowList();
for (let index = 0; index < windows.length; ++index) {
    const w = windows[index];
    if (w.resourceClass === "arch-dock-bars" && w.layer === 3 && w.frameGeometry.y === 0 && w.frameGeometry.height === 60)
        report(w.frameGeometry.width >= 200 ? "long" : "short");
}'
}
write_records "[$two_bars, {\"id\": \"bar-s\", \"type\": \"empty\", \"edge\": \"top\", \"alignment\": \"center\", \"thickness\": 60,
   \"lengthMode\": \"fit\", \"widgets\": [{\"key\": \"dock\"}, {\"key\": \"wshy\", \"plugin\": \"org.archdock.shy\"}]}]"
expect 'a bar as long as its widget' 'long' shy_bar
touch "$signs/hide"
expect 'the widget asks to be hidden: it takes no room' 'short' shy_bar
rm "$signs/hide"
expect 'and is back when it asks to be seen' 'long' shy_bar
write_records "[$two_bars]"
expect 'its bar gone' '' shy_bar

# A widget that takes the bar's free room and asks for a length, as Plasma's
# list of tasks does: a bar as long as what it holds gives it that length
# beside its 100 px for icons, one set to a length keeps it, and a spacer
# beside it takes nothing of it.
mkdir -p "$XDG_DATA_HOME/plasma/plasmoids/org.archdock.tasks/contents/ui"
printf '{"KPlugin": {"Id": "org.archdock.tasks", "Name": "Tasks"}, "KPackageStructure": "Plasma/Applet", "X-Plasma-API-Minimum-Version": "6.0"}\n' \
    >"$XDG_DATA_HOME/plasma/plasmoids/org.archdock.tasks/metadata.json"
cat >"$XDG_DATA_HOME/plasma/plasmoids/org.archdock.tasks/contents/ui/main.qml" <<QML
import QtQuick
import QtQuick.Layouts
import Qt.labs.folderlistmodel
import org.kde.plasma.plasmoid
PlasmoidItem {
    preferredRepresentation: fullRepresentation
    fullRepresentation: Item {
        Layout.fillWidth: true
        Layout.minimumWidth: 40
        Layout.preferredWidth: more.count > 0 ? 700 : 400
    }
    FolderListModel { id: more; folder: "file://$signs"; nameFilters: ["more"]; showDirs: false }
}
QML
# How long the bar along the top is, to the next hundred below.
tasks_bar() {
    run_kwin_snippet 'const windows = workspace.windowList();
for (let index = 0; index < windows.length; ++index) {
    const w = windows[index];
    if (w.resourceClass === "arch-dock-bars" && w.layer === 3 && w.frameGeometry.y === 0 && w.frameGeometry.height === 60)
        report(Math.floor(w.frameGeometry.width / 100) * 100);
}'
}
bar_with_tasks() {
    printf '{"id": "bar-t", "type": "empty", "edge": "top", "alignment": "center", "thickness": 60, %s,
   "widgets": [{"key": "dock"}, {"key": "wtasks", "plugin": "org.archdock.tasks"}%s]}' "$1" "$2"
}
write_records "[$two_bars, $(bar_with_tasks '"lengthMode": "fit"' '')]"
expect 'a list of tasks has the length it asks for on a bar that fits' '500' tasks_bar
touch "$signs/more"
expect 'and more as it asks for more' '800' tasks_bar
write_records "[$two_bars, $(bar_with_tasks '"lengthMode": "fit", "maximumLength": 600' '')]"
expect 'but no more than the bar may have' '600' tasks_bar
rm "$signs/more"
write_records "[$two_bars, $(bar_with_tasks '"lengthMode": "fit"' ', {"key": "wspace", "plugin": "org.kde.plasma.panelspacer"}')]"
expect 'a spacer beside it makes the bar no longer' '500' tasks_bar
write_records "[$two_bars, $(bar_with_tasks '"lengthMode": "fixed", "fixedLength": 300' '')]"
expect 'a bar set to a length keeps it' '300' tasks_bar
write_records "[$two_bars]"
expect 'its bar gone too' '' tasks_bar

# Asked to stop while it is still making its bars, it stops as it does later.
starts() { grep -c "^Arch Dock's bars .* start\.$" "$log_dir/bars.log"; }
stop_host
before="$(starts)"
start_host
for ((attempt = 0; attempt < 500; ++attempt)); do
    [[ "$(starts)" -gt "$before" ]] && break
    sleep 0.01
done
stop_host
printf 'PASS: stopped as it starts, without a failure\n'
start_host

# A deeper bar: its edge's strip reserves its depth, and the maximised window
# makes room for it.
write_records '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "center", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500},
  {"id": "bar-b", "type": "launcher", "edge": "bottom", "alignment": "end", "thickness": 90,
   "lengthMode": "fixed", "fixedLength": 400, "offset": 40}
]'
expect 'a deeper bar' "$(printf '%s\n' '1|0|719|1280|1' '3|332|660|500|60' '3|840|630|400|90' | sort)" bar_windows
expect 'the maximised window makes room for the deeper bar' '0|0|1280|630' test_window

# A left bar as long as its edge, a bottom bar at the same corner and a
# Plasma panel along the top: the left bar stands between the two, covering
# neither. A bottom bar that hides takes nothing from it.
bars_alone() { bar_windows | grep '^3'; }
corner_bars() {
    printf '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "start", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500, "visibilityMode": "%s"},
  {"id": "bar-c", "type": "empty", "edge": "left", "alignment": "center", "thickness": 50, "lengthMode": "fill"}
]' "$1"
}
printf '[{"x": 0, "y": 0, "width": 1280, "height": 40, "plasmaSide": true}]\n' > "$windows.new"
mv -f "$windows.new" "$windows"
write_records "$(corner_bars always)"
expect 'a filling left bar stops at the bottom bar and at the panel above' \
    "$(printf '%s\n' '3|0|40|50|620' '3|0|660|500|60' | sort)" bars_alone
write_records "$(corner_bars auto-hide)"
expect 'the bottom bar hiding, the left one reaches the bottom' \
    "$(printf '%s\n' '3|0|40|50|680' '3|0|660|500|60' | sort)" bars_alone
printf '[]\n' > "$windows.new"
mv -f "$windows.new" "$windows"

# Bars that hide: the left one dodges windows, the right one hides itself.
# One mouse stays plugged in meanwhile, as on a desk. With only the ones the
# pointer calls bring and take away, a bar that has not yet noticed the next
# one is not told that the pointer has left it.
ARCHDOCK_PRIVATE_KWIN_PID="$kwin_pid" python3 "$source_dir/tests/eis-pointer.py" hold >"$log_dir/mouse.log" 2>&1 &
mouse_pid=$!
for ((attempt = 0; attempt < 100; ++attempt)); do
    grep -q '^held$' "$log_dir/mouse.log" && break
    kill -0 "$mouse_pid" 2>/dev/null || break
    sleep 0.1
done
grep -q '^held$' "$log_dir/mouse.log" || fail 'the private KWin took no mouse.'
pointer 640 300
write_records '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "start", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500, "visibilityMode": "dodge"},
  {"id": "bar-b", "type": "empty", "edge": "bottom", "alignment": "end", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 400, "visibilityMode": "auto-hide"}
]'
expect 'a dodging bar shows while nothing covers it; an auto-hiding one hides' "$(printf '%s\n' '0|false' '880|true')" bar_hiding
# Windows that hide nothing: one elsewhere, one only touching the bar.
printf '[{"x": 600, "y": 100, "width": 400, "height": 300}, {"x": 0, "y": 360, "width": 500, "height": 300}]\n' > "$windows.new"
mv -f "$windows.new" "$windows"
expect 'windows not over the bar leave it shown' "$(printf '%s\n' '0|false' '880|true')" bar_hiding
printf '[{"x": 100, "y": 400, "width": 500, "height": 300}]\n' > "$windows.new"
mv -f "$windows.new" "$windows"
expect 'a window over the dodging bar hides it' "$(printf '%s\n' '0|true' '880|true')" bar_hiding
# Pushing against the screen edge under it, as a hand pushes a mouse.
pointer push 200 715 0 3 6
expect 'the edge brings the hidden bar back over the window' "$(printf '%s\n' '0|false' '880|true')" bar_hiding
pointer 640 300
expect 'the pointer gone, the covered bar hides again' "$(printf '%s\n' '0|true' '880|true')" bar_hiding
printf '[]\n' > "$windows.new"
mv -f "$windows.new" "$windows"
expect 'uncovered, the dodging bar is back' "$(printf '%s\n' '0|false' '880|true')" bar_hiding
pointer push 1000 715 0 3 6
expect 'the edge brings the auto-hiding bar back' "$(printf '%s\n' '0|false' '880|false')" bar_hiding
pointer 640 300
expect 'the pointer gone, it hides again' "$(printf '%s\n' '0|false' '880|true')" bar_hiding

# In edit mode, and while its widget window is open, a bar that hides stays
# shown with the pointer away from it. (In edit mode its window reaches 40 px
# further, for its +.) A widget on it stands for the bar's own menu and window.
mkdir -p "$XDG_DATA_HOME/plasma/plasmoids/org.archdock.signs/contents/ui"
printf '{"KPlugin": {"Id": "org.archdock.signs", "Name": "Signs"}, "KPackageStructure": "Plasma/Applet", "X-Plasma-API-Minimum-Version": "6.0"}\n' \
    >"$XDG_DATA_HOME/plasma/plasmoids/org.archdock.signs/metadata.json"
cat >"$XDG_DATA_HOME/plasma/plasmoids/org.archdock.signs/contents/ui/main.qml" <<QML
import QtQuick
import QtQuick.Layouts
import Qt.labs.folderlistmodel
import org.kde.plasma.plasmoid
PlasmoidItem {
    preferredRepresentation: fullRepresentation
    fullRepresentation: Item { Layout.minimumWidth: 60 }
    readonly property bool editing: edit.count > 0
    onEditingChanged: Plasmoid.containment.corona.editMode = editing
    readonly property bool adding: add.count > 0
    onAddingChanged: Plasmoid.containment.corona.setWidgetWindow(Plasmoid.containment,
        adding ? Qt.rect(0, 0, 300, 100) : Qt.rect(0, 0, 0, 0))
    FolderListModel { id: edit; folder: "file://$signs"; nameFilters: ["edit"]; showDirs: false }
    FolderListModel { id: add; folder: "file://$signs"; nameFilters: ["add"]; showDirs: false }
}
QML
write_records '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "start", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500, "visibilityMode": "dodge"},
  {"id": "bar-b", "type": "empty", "edge": "bottom", "alignment": "end", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 400, "visibilityMode": "auto-hide",
   "widgets": [{"key": "dock"}, {"key": "wsigns", "plugin": "org.archdock.signs"}]}
]'
expect 'with a widget it hides as before' "$(printf '%s\n' '0|false' '880|true')" bar_hiding
touch "$signs/edit"
expect 'in edit mode the auto-hiding bar stays shown' "$(printf '%s\n' '0|false' '840|false')" bar_hiding
rm "$signs/edit"
expect 'edit mode left, it hides again' "$(printf '%s\n' '0|false' '880|true')" bar_hiding
# With every bar switched off no menu is left to end the edit mode: it ends,
# and the bars switched on again are not in it.
signs_bars() {
    printf '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "start", "thickness": 60, "visible": %s,
   "lengthMode": "fixed", "fixedLength": 500, "visibilityMode": "dodge"},
  {"id": "bar-b", "type": "empty", "edge": "bottom", "alignment": "end", "thickness": 60, "visible": %s,
   "lengthMode": "fixed", "fixedLength": 400, "visibilityMode": "auto-hide",
   "widgets": [{"key": "dock"}, {"key": "wsigns", "plugin": "org.archdock.signs"}]}
]' "$1" "$1"
}
touch "$signs/edit"
expect 'in edit mode again' "$(printf '%s\n' '0|false' '840|false')" bar_hiding
write_records "$(signs_bars false)"
expect 'both bars switched off' '' bars_alone
write_records "$(signs_bars true)"
expect 'on again they are in no edit mode' "$(printf '%s\n' '0|false' '880|true')" bar_hiding
rm "$signs/edit"
touch "$signs/add"
expect 'its widget window open, it stays shown' "$(printf '%s\n' '0|false' '880|false')" bar_hiding
rm "$signs/add"
expect 'the window closed, it hides again' "$(printf '%s\n' '0|false' '880|true')" bar_hiding

# The auto-hiding bar floats 8 px off the screen's edge. Its window covers
# that gap as well, so the pointer that brings it back at the edge is in it.
write_records '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "start", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500, "visibilityMode": "dodge"},
  {"id": "bar-b", "type": "empty", "edge": "bottom", "alignment": "end", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 400, "visibilityMode": "auto-hide", "floatingMargin": 8}
]'
# The floating bar's window across its edge: "y|height".
floating_bar() {
    run_kwin_snippet 'const windows = workspace.windowList();
for (let index = 0; index < windows.length; ++index) {
    const w = windows[index];
    if (w.resourceClass === "arch-dock-bars" && w.layer === 3 && w.frameGeometry.x === 880)
        report(w.frameGeometry.y + "|" + w.frameGeometry.height);
}'
}
expect 'the floating bar'"'"'s window reaches down over its gap to the edge' '652|68' floating_bar
expect 'the floating bar hides' "$(printf '%s\n' '0|false' '880|true')" bar_hiding
pointer push 1000 715 0 3 6
expect 'the edge brings the floating bar back' "$(printf '%s\n' '0|false' '880|false')" bar_hiding
pointer 640 300
expect 'the pointer gone, the floating bar hides again' "$(printf '%s\n' '0|false' '880|true')" bar_hiding

# A bar Panel Studio edits stays shown with the pointer away, so its changes
# can be seen, and hides again once the Studio lets it go.
write_records '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "start", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500, "visibilityMode": "dodge"},
  {"id": "bar-b", "type": "empty", "edge": "bottom", "alignment": "end", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 400, "visibilityMode": "auto-hide", "floatingMargin": 8,
   "heldShown": true}
]'
expect 'the bar Panel Studio edits stays shown' "$(printf '%s\n' '0|false' '880|false')" bar_hiding
write_records '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "start", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500, "visibilityMode": "dodge"},
  {"id": "bar-b", "type": "empty", "edge": "bottom", "alignment": "end", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 400, "visibilityMode": "auto-hide", "floatingMargin": 8}
]'
expect 'let go by the Studio, it hides again' "$(printf '%s\n' '0|false' '880|true')" bar_hiding

# Arch Dock stopping lets go of a bar its Panel Studio held shown, though the
# last list it gave still holds it: a stand-in takes Arch Dock's name on the
# bus, and goes.
name_owned() {
    gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
        --method org.freedesktop.DBus.NameHasOwner org.archdock.ArchDock 2>/dev/null | grep -q true
}
name_owned && fail "something already holds Arch Dock's name on the private bus."
dbus-test-tool black-hole --name=org.archdock.ArchDock >"$log_dir/backend-stand-in.log" 2>&1 &
backend_pid=$!
for ((attempt = 0; attempt < 50; ++attempt)); do
    name_owned && break
    sleep 0.1
done
name_owned || fail "the stand-in did not take Arch Dock's name."
write_records '[
  {"id": "bar-a", "type": "empty", "edge": "bottom", "alignment": "start", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 500, "visibilityMode": "dodge"},
  {"id": "bar-b", "type": "empty", "edge": "bottom", "alignment": "end", "thickness": 60,
   "lengthMode": "fixed", "fixedLength": 400, "visibilityMode": "auto-hide", "floatingMargin": 8,
   "heldShown": true}
]'
expect 'held by the Studio again, the bar stays shown' "$(printf '%s\n' '0|false' '880|false')" bar_hiding
kill -TERM "$backend_pid"
wait "$backend_pid" 2>/dev/null || true
backend_pid=''
expect 'Arch Dock gone, the bar it held hides again' "$(printf '%s\n' '0|false' '880|true')" bar_hiding

# Asked to stop, the bar host stops at once.
stop_host
printf 'PASS: the bar host stops when asked\n'
