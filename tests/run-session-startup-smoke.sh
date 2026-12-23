#!/usr/bin/env bash
# Runtime mode is sourced by the existing disposable Plasma lifecycle harness.
set -euo pipefail

run_startup_diagnostics() {
    local build_dir="${ARCHDOCK_BUILD_DIR:?ARCHDOCK_BUILD_DIR is required}"
    local root
    root="$(mktemp -d "${TMPDIR:-/tmp}/archdock-startup-diagnostics.XXXXXX")"
    trap "$(printf 'rm -rf -- %q' "$root")" EXIT
    local status=0
    env QT_QPA_PLATFORM=offscreen QT_FORCE_STDERR_LOGGING=1 \
        DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent/archdock-startup-test-bus \
        "$build_dir/arch-dock" >"$root/disconnected.log" 2>&1 || status=$?
    [[ "$status" == 1 ]] && \
        rg -q 'Arch Dock session D-Bus connection failed:' "$root/disconnected.log" || {
        cat "$root/disconnected.log" >&2
        printf 'A disconnected session bus did not produce a failure diagnostic.\n' >&2
        return 1
    }
    cmake --install "$build_dir" --prefix "$root/prefix with spaces" >"$root/install.log" 2>&1 || {
        cat "$root/install.log" >&2; return 1;
    }
    # A package's install runs the icon-cache hook on hicolor; a staged theme
    # without its index and cache is searched file by file on every lookup.
    if [[ -d "$root/prefix with spaces/share/icons/hicolor" ]]; then
        cp /usr/share/icons/hicolor/index.theme "$root/prefix with spaces/share/icons/hicolor/index.theme"
        gtk-update-icon-cache --force --quiet "$root/prefix with spaces/share/icons/hicolor"
    fi
    # Remove only this disposable installed executable; exercise native D-Bus
    # activation with the actual installed descriptor and its generated path.
    rm -- "$root/prefix with spaces/bin/arch-dock"
    status=0
    env XDG_DATA_HOME="$root/data" XDG_CONFIG_HOME="$root/config" \
        XDG_DATA_DIRS="$root/prefix with spaces/share:/usr/share" \
        dbus-run-session -- gdbus call --session --timeout=10 \
        --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
        --method org.freedesktop.DBus.StartServiceByName org.archdock.ArchDock 0 \
        >"$root/missing.log" 2>&1 || status=$?
    [[ "$status" != 0 ]] && \
        rg -q 'org.freedesktop.DBus.Error.Spawn.ExecFailed' "$root/missing.log" && \
        rg -q 'org.archdock.ArchDock: No such file or directory' "$root/missing.log" || {
        cat "$root/missing.log" >&2
        printf 'Missing executable activation did not identify the service and failure.\n' >&2
        return 1
    }
    local executable
    executable="$(sed -n 's/^Exec=//p' "$root/prefix with spaces/share/dbus-1/services/org.archdock.ArchDock.service")"
    [[ "$executable" == "\"$root/prefix with spaces/bin/arch-dock\" --dbus-activated" ]] || return 1
    printf 'Native activation refused the missing executable; installed Exec=%s\n' "$executable"
    # KWin grants the bar host its Wayland interfaces by an entry whose Exec
    # is the installed program itself.
    local bars
    bars="$(sed -n 's/^Exec=//p' "$root/prefix with spaces/share/applications/org.archdock.ArchDock.Bars.desktop")"
    [[ "$bars" == "\"$root/prefix with spaces/bin/arch-dock-bars\"" ]] || {
        printf 'The bar host entry names %s instead of the installed program.\n' "$bars" >&2
        return 1
    }
    printf 'The bar host entry names the installed program: Exec=%s\n' "$bars"
    rm -rf -- "$root"
    trap - EXIT
    printf 'Disconnected-bus and missing-installed-executable diagnostics PASS.\n'
}

# Runs JavaScript once in the private KWin and prints what it reported with
# report(). KWin numbers scripts by how many are loaded, so unloading one can
# give the next the number of another still loaded, and a run then reaches
# that one. Each snippet therefore has a name of its own, stays loaded, and
# counts only once its own end line appears; otherwise it is loaded anew.
run_kwin_snippet() {
    local body="$1" kwin_log="$ARCHDOCK_TEST_LOG_DIR/kwin.log"
    local serial script first_line reply script_id attempt try
    for ((try = 0; try < 3; ++try)); do
        serial="$(date +%s%N)$RANDOM"
        script="$XDG_RUNTIME_DIR/archdock-snippet-$serial.js"
        printf '%s\n' "const SERIAL = \"$serial\";" \
            'function report(text) { print("ARCHDOCK_SNIPPET_" + SERIAL + "|" + text); }' \
            "$body" 'print("ARCHDOCK_SNIPPET_END|" + SERIAL);' >"$script"
        first_line="$(( $(wc -l <"$kwin_log") + 1 ))"
        reply="$(gdbus call --session --dest org.kde.KWin --object-path /Scripting \
            --method org.kde.kwin.Scripting.loadScript "$script" "org.archdock.snippet$serial")"
        script_id="$(sed -n 's/^(\([0-9]\+\),)$/\1/p' <<<"$reply")"
        [[ "$script_id" =~ ^[0-9]+$ ]] || continue
        gdbus call --session --dest org.kde.KWin --object-path "/Scripting/Script$script_id" \
            --method org.kde.kwin.Script.run >/dev/null 2>&1 || true
        for ((attempt = 0; attempt < 30; ++attempt)); do
            if sed -n "${first_line},\$p" "$kwin_log" | grep -Fqx "js: ARCHDOCK_SNIPPET_END|$serial"; then
                sed -n "${first_line},\$p" "$kwin_log" | sed -n "s/^js: ARCHDOCK_SNIPPET_${serial}|//p"
                return 0
            fi
            sleep 0.1
        done
    done
    printf 'The private KWin did not run a script.\n' >&2
    return 1
}

# Panel Studio's windows as the private KWin reports them, one
# "hidden|active" line per window.
studio_windows() {
    run_kwin_snippet 'const windows = workspace.windowList();
for (let index = 0; index < windows.length; ++index)
    if (windows[index].resourceClass === "arch-dock"
            && windows[index].caption === "Arch Dock Panel Studio")
        report(windows[index].hidden + "|" + windows[index].active);'
}

# Exactly one Studio window, shown and active.
wait_for_studio_shown() {
    local phase="$1" attempt windows=''
    for ((attempt = 0; attempt < 50; ++attempt)); do
        windows="$(studio_windows)" || return 1
        [[ "$windows" == 'false|true' ]] && return 0
        sleep 0.2
    done
    printf 'Panel Studio was not shown in front after %s: %s\n' "$phase" \
        "$(tr '\n' ';' <<<"${windows:-no Studio window}")" >&2
    return 1
}

wait_for_studio_closed() {
    local phase="$1" attempt windows
    for ((attempt = 0; attempt < 50; ++attempt)); do
        windows="$(studio_windows)" || return 1
        [[ -z "$windows" ]] && return 0
        sleep 0.2
    done
    printf 'Panel Studio stayed open after %s.\n' "$phase" >&2
    return 1
}

# A start nobody asked to see must not open Studio, now or a moment later.
require_no_studio() {
    local phase="$1" sample windows
    for ((sample = 0; sample < 8; ++sample)); do
        windows="$(studio_windows)" || return 1
        [[ -z "$windows" ]] || {
            printf 'Panel Studio opened after %s, which must start Arch Dock in the background.\n' \
                "$phase" >&2
            return 1
        }
        sleep 0.25
    done
}

close_studio() {
    run_kwin_snippet 'const windows = workspace.windowList();
for (let index = 0; index < windows.length; ++index)
    if (windows[index].resourceClass === "arch-dock"
            && windows[index].caption === "Arch Dock Panel Studio")
        windows[index].closeWindow();' >/dev/null || return 1
    wait_for_studio_closed "$1"
}

# This private session's processes started with --settings, other than the
# Arch Dock that owns the service: the second starts handing a request over.
menu_forwarders() {
    local owner pid
    owner="$(arch_dock_service_pid)" || owner=''
    for pid in $(pgrep -f -- '/bin/arch-dock --settings'); do
        [[ "$pid" != "$owner" ]] && tr '\0' '\n' <"/proc/$pid/environ" 2>/dev/null |
            grep -Fqx "XDG_RUNTIME_DIR=$XDG_RUNTIME_DIR" && printf '%s\n' "$pid"
    done
    return 0
}

# Activate the installed application entry the way Plasma's application menu
# does: the desktop service through KDE's application launcher. A running
# Arch Dock gets the request from a second start, which must hand it over,
# get its answer and exit.
launch_from_menu() {
    local phase="$1" log="$ARCHDOCK_TEST_LOG_DIR/menu-launch.log" failures started=$SECONDS
    touch "$log"
    failures="$(grep -c 'could not forward' "$log" || true)"
    kstart --application org.archdock.ArchDock >>"$log" 2>&1 || {
        tail -n 20 "$log" >&2
        printf 'The Arch Dock application entry could not be activated %s.\n' "$phase" >&2
        return 1
    }
    until [[ -z "$(menu_forwarders)" ]]; do
        ((SECONDS - started < 20)) || {
            printf 'The menu entry'"'"'s second start did not finish %s.\n' "$phase" >&2; return 1;
        }
        sleep 0.1
    done
    [[ "$(grep -c 'could not forward' "$log" || true)" == "$failures" ]] || {
        tail -n 5 "$log" >&2
        printf 'The menu entry could not hand its request to Arch Dock %s.\n' "$phase" >&2
        return 1
    }
    printf 'Menu entry %s handed over in %s s.\n' "$phase" "$((SECONDS - started))"
}

# A stopped Arch Dock started from the menu: a new owner started by the
# entry's own command line, the stop cleared, and Panel Studio in front.
require_menu_start() {
    local phase="$1" stop_file="$XDG_RUNTIME_DIR/arch-dock-intentional-stop.json" pid
    launch_from_menu "$phase"
    pid="$(wait_for_arch_dock_owner '' "$phase")"
    tr '\0' ' ' <"/proc/$pid/cmdline" | rg -q -- '--settings' || {
        printf 'The menu entry started Arch Dock without opening Studio: %s\n' \
            "$(tr '\0' ' ' <"/proc/$pid/cmdline")" >&2
        return 1
    }
    [[ ! -e "$stop_file" ]] || { printf 'The menu start kept the stop.\n' >&2; return 1; }
    ARCHDOCK_SESSION_ARCH_DOCK_PID="$pid"
    wait_for_kwin_script_state org.archdock.windowwatcher.runtime true "$phase"
    wait_for_studio_shown "the menu entry $phase"
}

run_session_startup_smoke() {
    [[ "${ARCHDOCK_PLASMA_LIFECYCLE_SESSION:-}" == 1 && \
       "$XDG_CURRENT_DESKTOP" == archdock-test ]] || return 2
    source "$ARCHDOCK_PRESET_MATRIX_SCRIPT"
    trap record_session_result EXIT
    [[ ! -e "$ARCHDOCK_STARTUP_SOURCE_ROOT/CMakeLists.txt" &&
       ! -e "$ARCHDOCK_STARTUP_SOURCE_ROOT/assets" &&
       ! -e "$ARCHDOCK_STARTUP_SOURCE_ROOT/qml" ]] || {
        printf 'The source checkout is still visible to the installed runtime.\n' >&2; return 1;
    }
    if [[ "${ARCHDOCK_STARTUP_WITHOUT_QUICK3D:-0}" == 1 ]]; then
        [[ ! -e /usr/lib/qt6/qml/QtQuick3D/qmldir ]] || return 1
        log_session_phase 'TASK-0043 optional Qt Quick 3D runtime module absent'
    fi
    log_session_phase 'TASK-0043 installed activation private startup'
    start_compositor
    start_plasmashell plasmashell.log
    # The stage's bin directory is absent from PATH. KDE's native activation
    # environment update is confined to this private bus.
    export PATH="$ARCHDOCK_STARTUP_ORIGINAL_PATH"
    export WAYLAND_DISPLAY="${WAYLAND_DISPLAY:-wayland-0}"
    dbus-update-activation-environment PATH WAYLAND_DISPLAY QT_QPA_PLATFORM \
        QML_IMPORT_PATH XDG_DATA_HOME XDG_DATA_DIRS XDG_CONFIG_HOME XDG_CACHE_HOME
    start_signal_monitor nativePanelRecoveryFinished
    local reply
    reply="$(gdbus call --session --timeout=30 --dest org.freedesktop.DBus \
        --object-path /org/freedesktop/DBus --method org.freedesktop.DBus.StartServiceByName \
        org.archdock.ArchDock 0)"
    # Plasma's native DBusServiceWatcher can activate the installed backend
    # before this explicit request. Both native routes must converge on it.
    [[ "$reply" == '(uint32 1,)' || "$reply" == '(uint32 2,)' ]] || return 1
    ARCHDOCK_SESSION_ARCH_DOCK_PID="$(arch_dock_service_pid)"
    [[ "$(readlink -f "/proc/$ARCHDOCK_SESSION_ARCH_DOCK_PID/exe")" == \
       "$(readlink -f "$ARCHDOCK_STARTUP_STAGED_BINARY")" ]] || {
        printf 'Activation did not start the installed executable.\n' >&2; return 1;
    }
    [[ "$(sha256sum "/proc/$ARCHDOCK_SESSION_ARCH_DOCK_PID/exe" | cut -d ' ' -f 1)" == \
       "$ARCHDOCK_STARTUP_EXPECTED_SHA256" ]] || {
        printf 'Activated executable bytes differ from the installed payload.\n' >&2; return 1;
    }
    wait_for_kwin_script_state org.archdock.windowwatcher.runtime true 'installed activation'
    # Name acquisition and watcher registration precede native host recovery.
    # Observe its completion before the independent Plasma fixture mutation.
    wait_for_signal_monitor nativePanelRecoveryFinished
    PRESET_UNRELATED_ID="$(create_unrelated_panel_fixture)"
    wait_for_native_panel_screen "$PRESET_UNRELATED_ID" 0
    PRESET_UNRELATED_SNAPSHOT="$(unrelated_panel_snapshot "$PRESET_UNRELATED_ID")"
    local fixture
    fixture="$(create_unrelated_free_host_sentinel)"
    PRESET_FREE_DESKTOP="${fixture%%|*}"; PRESET_FREE_APPLET="${fixture#*|}"
    PRESET_FREE_SNAPSHOT="$(wait_for_free_host_snapshot_stable "$PRESET_FREE_DESKTOP" "$PRESET_FREE_APPLET" fixture)"
    # Plasma's own panel stands at the bottom, so the first one of a new
    # installation is made on the top edge and Plasma's stays as it is.
    wait_for_owned_panel top
    local host ids owner
    host="$(owned_panel_record top)"; host="${host%%|*}"
    wait_for_panel_registry_value top nativePanelId "$host"
    [[ "$(plasma_panels_on_edge 0 top)" == 1 && "$(plasma_panels_on_edge 0 bottom)" == 1 && \
       "$(owned_panel_record bottom)" == '-1|' ]] || {
        printf 'The first panel does not stand on the edge Plasma leaves free.\n' >&2; return 1;
    }
    require_visual_dock "$host" top hybrid
    local renderer
    renderer="$(preset_renderer top)"
    jq -e --arg root "$(dirname -- "$(dirname -- "$ARCHDOCK_STARTUP_STAGED_BINARY")")/share/arch-dock" \
        '.iconStyleDefinition.sourceRoot | startswith($root + "/icon-styles/")' \
        <<<"$renderer" >/dev/null
    ids="$(panel_ids)"
    owner="$ARCHDOCK_SESSION_ARCH_DOCK_PID"
    # Background starts never show Panel Studio.
    require_no_studio 'on-demand D-Bus activation'
    "$ARCHDOCK_STARTUP_STAGED_BINARY" >"$ARCHDOCK_TEST_LOG_DIR/repeated-launch.log" 2>&1
    require_no_studio 'a repeated plain start'
    "$ARCHDOCK_STARTUP_STAGED_BINARY" --settings >"$ARCHDOCK_TEST_LOG_DIR/forward-settings.log" 2>&1
    wait_for_studio_shown 'a forwarded --settings'
    close_studio 'closing the forwarded Studio'
    reply="$(gdbus call --session --dest org.freedesktop.DBus \
        --object-path /org/freedesktop/DBus --method org.freedesktop.DBus.StartServiceByName \
        org.archdock.ArchDock 0)"
    [[ "$reply" == '(uint32 2,)' && "$(arch_dock_service_pid)" == "$owner" && \
       "$(panel_ids)" == "$ids" ]] || {
        printf 'Repeated launch changed the service owner or managed panel set.\n' >&2; return 1;
    }
    preset_unrelated_unchanged 'installed activation and repeated launch'
    [[ "$(rg -c "Successfully activated service 'org.archdock.ArchDock'" \
        "$ARCHDOCK_TEST_LOG_DIR/session.log")" == 1 ]] || {
        printf 'Expected exactly one successful native D-Bus activation.\n' >&2; return 1;
    }
    if rg -n 'module "ArchDock.Rendering" is not installed|error when loading applet "org.archdock.dock"|ReferenceError:|TypeError:' \
        "$ARCHDOCK_TEST_LOG_DIR"/*.log; then
        printf 'Installed startup produced a runtime resource error.\n' >&2; return 1
    fi
    log_session_phase 'TASK-0043 installed activation, single owner and hidden source PASS'
    run_menu_entry_matrix "$owner"
    run_intentional_quit_smoke "$owner"
}

# Activating the application entry always shows Panel
# Studio. Here Arch Dock runs; the stopped states follow the Quit smoke.
run_menu_entry_matrix() {
    local owner="$1"
    log_session_phase 'ADREP-TASK-001 the application entry opens Panel Studio'
    launch_from_menu 'while Arch Dock runs'
    wait_for_studio_shown 'the menu entry while Arch Dock runs'
    close_studio 'closing Studio'
    launch_from_menu 'after Studio was closed'
    wait_for_studio_shown 'the menu entry after Studio was closed'
    launch_from_menu 'while Studio is open'
    wait_for_studio_shown 'the menu entry while Studio is open'
    [[ "$(arch_dock_service_pid)" == "$owner" ]] || {
        printf 'The application entry replaced the running Arch Dock.\n' >&2; return 1;
    }
    close_studio 'closing Studio again'
    log_session_phase 'ADREP-TASK-001 running, Studio closed earlier and Studio open PASS'
}

wait_for_arch_dock_owner() {
    local previous="$1" phase="$2" pid attempt
    for ((attempt = 0; attempt < 300; ++attempt)); do
        if pid="$(arch_dock_service_pid)" && [[ "$pid" != "$previous" ]]; then
            printf '%s\n' "$pid"; return 0
        fi
        sleep 0.1
    done
    printf 'Arch Dock did not start during %s.\n' "$phase" >&2
    return 1
}

wait_for_no_arch_dock_owner() {
    local phase="$1" attempt
    for ((attempt = 0; attempt < 150; ++attempt)); do
        arch_dock_service_pid >/dev/null || [[ $? != 1 ]] || return 0
        sleep 0.1
    done
    printf 'Arch Dock kept its D-Bus name after %s.\n' "$phase" >&2
    return 1
}

# A stopped Arch Dock must not come back while new Plasma windows report to
# the KWin watcher and freshly loaded applets look for their backend.
hold_stopped() {
    local phase="$1" until=$((SECONDS + 6)) reply
    while ((SECONDS < until)); do
        if arch_dock_service_pid >/dev/null; then
            printf 'Arch Dock started again after %s.\n' "$phase" >&2; return 1
        fi
        sleep 0.2
    done
    if reply="$(gdbus call --session --timeout=10 --dest org.freedesktop.DBus \
        --object-path /org/freedesktop/DBus --method org.freedesktop.DBus.StartServiceByName \
        org.archdock.ArchDock 0 2>&1)"; then
        printf 'On-demand activation started a stopped Arch Dock: %s\n' "$reply" >&2; return 1
    fi
    [[ "$reply" == *org.freedesktop.DBus.Error.Spawn.ChildExited*'status 75'* ]] || {
        printf 'Unexpected refusal of on-demand activation: %s\n' "$reply" >&2; return 1;
    }
}

run_intentional_quit_smoke() {
    local owner="$1" stop_file="$XDG_RUNTIME_DIR/arch-dock-intentional-stop.json" pid reply
    log_session_phase 'ADFIX-TASK-001 a killed or terminated backend recovers; Quit stays stopped'
    # KILL runs nothing in the process, so it is a crash: the KWin watcher's
    # next report or an applet's request activates the backend again.
    # The watcher usually reports before a plasmashell restart could: the name
    # may never be seen free, only owned by a new process.
    kill -KILL "$owner"
    restart_plasmashell
    pid="$(wait_for_arch_dock_owner "$owner" 'crash recovery')"
    ARCHDOCK_SESSION_ARCH_DOCK_PID="$pid"
    [[ ! -e "$stop_file" ]] || { printf 'A killed backend recorded a stop.\n' >&2; return 1; }
    wait_for_kwin_script_state org.archdock.windowwatcher.runtime true 'crash recovery'
    require_no_studio 'crash recovery through the watcher and applets'
    log_session_phase "ADFIX-TASK-001 KILL recovered through activation: $owner -> $pid"

    "$ARCHDOCK_STARTUP_STAGED_BINARY" --quit >"$ARCHDOCK_TEST_LOG_DIR/quit.log" 2>&1 || {
        cat "$ARCHDOCK_TEST_LOG_DIR/quit.log" >&2; return 1;
    }
    wait_for_no_arch_dock_owner 'Quit'
    ARCHDOCK_SESSION_ARCH_DOCK_PID=''
    jq -e '.reason == "quit"' "$stop_file" >/dev/null
    wait_for_kwin_script_state org.archdock.windowwatcher.runtime false 'Quit'
    restart_plasmashell
    hold_stopped 'Quit'
    log_session_phase 'ADFIX-TASK-001 Quit stayed stopped through a Plasma restart and activation'

    # Starting it explicitly ends the stop and restores normal activation.
    "$ARCHDOCK_STARTUP_STAGED_BINARY" >"$ARCHDOCK_TEST_LOG_DIR/explicit-start.log" 2>&1 &
    ARCHDOCK_SESSION_ARCH_DOCK_PID=$!
    pid="$(wait_for_arch_dock_owner '' 'explicit start')"
    [[ "$pid" == "$ARCHDOCK_SESSION_ARCH_DOCK_PID" && ! -e "$stop_file" ]] || {
        printf 'An explicit start did not clear the stop.\n' >&2; return 1;
    }
    wait_for_kwin_script_state org.archdock.windowwatcher.runtime true 'explicit start'
    # The user unit's plain command line starts Arch Dock in the background.
    require_no_studio 'a plain explicit start'
    reply="$(gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
        --method org.freedesktop.DBus.StartServiceByName org.archdock.ArchDock 0)"
    [[ "$reply" == '(uint32 2,)' ]]

    # TERM, which System Monitor and pkill send, stops Arch Dock for now: no
    # stop is kept and the KWin watcher stays, so the next activation request
    # starts it again, as after a crash.
    kill -TERM "$pid"
    wait "$pid" 2>/dev/null || true
    ARCHDOCK_SESSION_ARCH_DOCK_PID=''
    [[ ! -e "$stop_file" ]] || { printf 'TERM kept Arch Dock stopped.\n' >&2; return 1; }
    restart_plasmashell
    owner="$pid"
    pid="$(wait_for_arch_dock_owner "$owner" 'TERM recovery')"
    ARCHDOCK_SESSION_ARCH_DOCK_PID="$pid"
    [[ ! -e "$stop_file" ]] || { printf 'A terminated backend recorded a stop.\n' >&2; return 1; }
    wait_for_kwin_script_state org.archdock.windowwatcher.runtime true 'TERM recovery'
    require_no_studio 'TERM recovery through the watcher and applets'
    log_session_phase "TERM stopped Arch Dock for now; it came back through activation: $owner -> $pid"

    # From the menu a stopped Arch Dock starts with Panel Studio in front,
    # also after Quit, whose stop the start clears.
    log_session_phase 'ADREP-TASK-001 the application entry starts a stopped Arch Dock'
    "$ARCHDOCK_STARTUP_STAGED_BINARY" --quit >>"$ARCHDOCK_TEST_LOG_DIR/quit.log" 2>&1 || {
        cat "$ARCHDOCK_TEST_LOG_DIR/quit.log" >&2; return 1;
    }
    wait_for_no_arch_dock_owner 'the Quit before the first menu start'
    ARCHDOCK_SESSION_ARCH_DOCK_PID=''
    require_menu_start 'while Arch Dock is stopped'
    "$ARCHDOCK_STARTUP_STAGED_BINARY" --quit >>"$ARCHDOCK_TEST_LOG_DIR/quit.log" 2>&1 || {
        cat "$ARCHDOCK_TEST_LOG_DIR/quit.log" >&2; return 1;
    }
    wait_for_no_arch_dock_owner 'the second Quit'
    ARCHDOCK_SESSION_ARCH_DOCK_PID=''
    jq -e '.reason == "quit"' "$stop_file" >/dev/null
    wait_for_kwin_script_state org.archdock.windowwatcher.runtime false 'the second Quit'
    require_menu_start 'after Quit Arch Dock'
    log_session_phase 'ADREP-TASK-001 stopped and after Quit PASS'
    if rg -n 'module "ArchDock.Rendering" is not installed|error when loading applet "org.archdock.dock"|ReferenceError:|TypeError:' \
        "$ARCHDOCK_TEST_LOG_DIR"/*.log; then
        printf 'Quit or crash recovery produced a runtime error.\n' >&2; return 1
    fi
    log_session_phase 'ADFIX-TASK-001 intentional Quit versus crash PASS'
    # A panel's Start: --resume ends a Quit and asks the session bus to start
    # Arch Dock, which starts it in the background (no Studio).
    "$ARCHDOCK_STARTUP_STAGED_BINARY" --quit >>"$ARCHDOCK_TEST_LOG_DIR/quit.log" 2>&1 || {
        cat "$ARCHDOCK_TEST_LOG_DIR/quit.log" >&2; return 1;
    }
    wait_for_no_arch_dock_owner 'the Quit before Resume'
    ARCHDOCK_SESSION_ARCH_DOCK_PID=''
    [[ -e "$stop_file" ]] || { printf 'Quit left no stop to resume.\n' >&2; return 1; }
    "$ARCHDOCK_STARTUP_STAGED_BINARY" --resume || { printf 'Resume failed.\n' >&2; return 1; }
    [[ ! -e "$stop_file" ]] || { printf 'Resume did not end the stop.\n' >&2; return 1; }
    pid="$(wait_for_arch_dock_owner '' 'a panel Start')"
    ARCHDOCK_SESSION_ARCH_DOCK_PID="$pid"
    require_no_studio 'a panel Start'
    log_session_phase 'A panel Start resumes a stopped Arch Dock and starts it PASS'
}

if [[ "${BASH_SOURCE[0]}" == "$0" ]]; then
    case "${1:-runtime}" in
        diagnostics) run_startup_diagnostics ;;
        runtime)
            script_root="$(cd -- "$(dirname -- "$0")" && pwd)"
            exec env ARCHDOCK_STARTUP_SMOKE=1 bash "$script_root/run-plasma-lifecycle.sh"
            ;;
        *) printf 'Unsupported startup smoke mode.\n' >&2; exit 2 ;;
    esac
fi
