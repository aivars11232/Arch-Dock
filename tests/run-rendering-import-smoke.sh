#!/usr/bin/env bash

set -euo pipefail

readonly ARCHDOCK_RENDERING_SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
readonly ARCHDOCK_RENDERING_PROJECT_ROOT="$(cd -- "$ARCHDOCK_RENDERING_SCRIPT_DIR/.." && pwd)"

ARCHDOCK_RENDERING_STATE_ROOT=''
ARCHDOCK_RENDERING_KWIN_PID=''
ARCHDOCK_RENDERING_SERVICE_PID=''
ARCHDOCK_RENDERING_LAUNCH_PID=''
ARCHDOCK_RENDERING_PLASMASHELL_PID=''
ARCHDOCK_RENDERING_BUS_TRACE_PID=''

require_command() {
    command -v "$1" >/dev/null 2>&1 || {
        printf 'Required command is unavailable: %s\n' "$1" >&2
        exit 1
    }
}

# A failed run's whole log, kept where ARCHDOCK_RENDERING_KEEP_DIR says: the
# backtrace of a crash is printed above its memory map, which the tail shown
# on failure cuts off.
keep_full_log() {
    if [[ -n "${ARCHDOCK_RENDERING_KEEP_DIR:-}" ]]; then
        mkdir -p -- "$ARCHDOCK_RENDERING_KEEP_DIR"
        cp -- "$1" "$ARCHDOCK_RENDERING_KEEP_DIR/" || true
    fi
}

stop_process() {
    local process_id="${1:-}"
    local initial_signal="${2:-TERM}"
    if [[ -n "$process_id" ]] && kill -0 "$process_id" 2>/dev/null; then
        kill -"$initial_signal" "$process_id" 2>/dev/null || true
        local attempt
        for ((attempt = 0; attempt < 50; ++attempt)); do
            if ! kill -0 "$process_id" 2>/dev/null; then
                wait "$process_id" 2>/dev/null || true
                return
            fi
            sleep 0.1
        done
        kill -KILL "$process_id" 2>/dev/null || true
        wait "$process_id" 2>/dev/null || true
    fi
}


# The launcher may forward --settings to a D-Bus-activated instance and exit.
# Pin the actual owner's identity; never accept a replacement during assertions.
private_service_owner() {
    python3 - "$1" <<'PY_OWNER'
import json
import os
from pathlib import Path
import re
import select
import signal
import subprocess
import sys

mode = sys.argv[1]
root = Path(os.environ['ARCHDOCK_RENDERING_SESSION_ROOT']).resolve(strict=True)
assert root.parent == Path('/tmp') and root.name.startswith('archdock-rendering-import.')
assert root.stat().st_uid == os.getuid()
address = os.environ['DBUS_SESSION_BUS_ADDRESS']
assert address and address != os.environ.get('ARCHDOCK_RENDERING_PARENT_BUS'), 'not a private bus'
private_dirs = {'HOME': 'home', 'XDG_RUNTIME_DIR': 'runtime', 'XDG_CONFIG_HOME': 'config',
                'XDG_CONFIG_DIRS': 'config-dirs', 'XDG_DATA_HOME': 'data',
                'XDG_CACHE_HOME': 'cache', 'XDG_STATE_HOME': 'state'}
for key, directory in private_dirs.items():
    assert Path(os.environ[key]).resolve(strict=True) == root / directory, key
binary = (root / 'stage/bin/arch-dock').resolve(strict=True)
assert Path(os.environ['ARCHDOCK_RENDERING_STAGED_BINARY']).resolve(strict=True) == binary
record_path = root / 'logs/service-owner.json'

if mode == 'auxiliary-cleanup':
    # KDE's activation waiters may survive the private bus and retain CTest's
    # output pipe. Signal only waiters belonging to this exact fixture.
    for proc in Path('/proc').iterdir():
        if not proc.name.isdecimal():
            continue
        fd = None
        try:
            fd = os.pidfd_open(int(proc.name))
            if proc.stat().st_uid != os.getuid():
                continue
            if (proc / 'exe').resolve(strict=True) != Path('/usr/bin/plasma_waitforname'):
                continue
            env = dict(item.split(b'=', 1) for item in (proc / 'environ').read_bytes().split(b'\0')
                       if b'=' in item)
            if env.get(b'DBUS_SESSION_BUS_ADDRESS') != address.encode():
                continue
            if any(env.get(key.encode()) != os.environ[key].encode() for key in private_dirs):
                continue
            signal.pidfd_send_signal(fd, signal.SIGTERM)
            if not select.select([fd], [], [], 1)[0]:
                signal.pidfd_send_signal(fd, signal.SIGKILL)
                assert select.select([fd], [], [], 5)[0], 'private waiter survived cleanup'
            print('Private activation waiter cleaned:', proc.name)
        except (FileNotFoundError, PermissionError, ProcessLookupError):
            continue
        finally:
            if fd is not None:
                os.close(fd)
    sys.exit(0)

def bus(method, *args):
    return subprocess.check_output([
        'gdbus', 'call', '--address', address, '--timeout=5',
        '--dest', 'org.freedesktop.DBus', '--object-path', '/org/freedesktop/DBus',
        '--method', 'org.freedesktop.DBus.' + method, *args
    ], text=True, timeout=6, stderr=subprocess.PIPE).strip()

def owner():
    if bus('NameHasOwner', 'org.archdock.ArchDock') == '(false,)':
        return None
    try:
        unique = re.fullmatch(r"\('(:[0-9]+\.[0-9]+)',\)",
                             bus('GetNameOwner', 'org.archdock.ArchDock')).group(1)
        pid = int(re.fullmatch(r'\(uint32 ([0-9]+),\)',
                              bus('GetConnectionUnixProcessID', unique)).group(1))
    except subprocess.CalledProcessError as error:
        # Shutdown may remove the name between the two bus queries. Accept
        # only that exact race during cleanup, and confirm no replacement.
        if (mode == 'cleanup'
                and 'org.freedesktop.DBus.Error.NameHasNoOwner:' in (error.stderr or '')
                and bus('NameHasOwner', 'org.archdock.ArchDock') == '(false,)'):
            return None
        raise
    return {'unique': unique, 'pid': pid}

def identify(record):
    # pidfd protects signalling against PID reuse; the birth time and unique
    # bus name additionally bind later checks to the originally accepted owner.
    fd = os.pidfd_open(record['pid'])
    try:
        if select.select([fd], [], [], 0)[0]:
            raise ProcessLookupError('service owner exited')
        proc = Path('/proc') / str(record['pid'])
        assert proc.stat().st_uid == os.getuid(), 'wrong service user'
        assert (proc / 'exe').resolve(strict=True) == binary, 'wrong service executable'
        env = dict(item.split(b'=', 1) for item in (proc / 'environ').read_bytes().split(b'\0')
                   if b'=' in item)
        for key in (*private_dirs, 'DBUS_SESSION_BUS_ADDRESS', 'QML_IMPORT_PATH'):
            assert env.get(key.encode()) == os.environ[key].encode(), 'wrong service environment: ' + key
        start = (proc / 'stat').read_text().rsplit(')', 1)[1].split()[19]
        assert record.get('startTicks', start) == start, 'service PID reused'
        return fd, dict(record, startTicks=start)
    except BaseException as error:
        # /proc may disappear during shutdown after pidfd_open succeeded.
        # Accept that race only in cleanup, after the pinned process exits.
        exited = (mode == 'cleanup'
                  and isinstance(error, (FileNotFoundError, ProcessLookupError))
                  and bool(select.select([fd], [], [], 5)[0]))
        os.close(fd)
        if exited:
            raise ProcessLookupError('service owner exited during cleanup') from error
        raise

if mode in ('capture', 'check'):
    current = owner()
    assert current, 'private Arch Dock has no D-Bus owner'
    if mode == 'check':
        expected = json.loads(record_path.read_text())
        assert all(current[key] == expected[key] for key in ('unique', 'pid')), 'service owner changed'
        current = expected
    fd, current = identify(current)
    os.close(fd)
    if mode == 'capture':
        record_path.write_text(json.dumps(current))
        print(current['pid'])
        print('Private staged service owner:', json.dumps(current), file=sys.stderr)
elif mode in ('cleanup', 'restart'):
    # Hosts are stopped first, so window/app-let events cannot reactivate it.
    # Also handle activation before the explicit launch or an early test failure.
    current = owner()
    records = [json.loads(record_path.read_text())] if record_path.exists() else []
    if mode == 'restart':
        assert current and len(records) == 1, 'missing restart owner'
        assert all(current[key] == records[0][key] for key in ('unique', 'pid')), 'restart owner changed'
    elif current and not any(r['pid'] == current['pid'] for r in records):
        records.append(current)
    for record in records:
        try:
            fd, verified = identify(record)
        except ProcessLookupError:
            continue  # Already exited during private host shutdown.
        try:
            signal.pidfd_send_signal(fd, signal.SIGTERM)
            if not select.select([fd], [], [], 5)[0]:
                signal.pidfd_send_signal(fd, signal.SIGKILL)
                assert select.select([fd], [], [], 5)[0], 'private service did not exit'
        except ProcessLookupError:
            assert select.select([fd], [], [], 5)[0], 'service signal failed before exit'
        finally:
            os.close(fd)
        print('Private staged service cleaned:', verified['pid'], file=sys.stderr)
    if mode == 'cleanup':
        assert owner() is None, 'private service name survived cleanup'
else:
    raise AssertionError('unknown owner operation: ' + mode)
PY_OWNER
}

cleanup_session() {
    local exit_status=$?
    if ((exit_status != 0)) && [[ -n "${ARCHDOCK_RENDERING_LOG_DIR:-}" ]]; then
        local log_file
        for log_file in "$ARCHDOCK_RENDERING_LOG_DIR/service.log" \
                        "$ARCHDOCK_RENDERING_LOG_DIR/plasmashell.log" \
                        "$ARCHDOCK_RENDERING_LOG_DIR/kwin.log"; do
            if [[ -r "$log_file" ]]; then
                printf '%s\n' "--- ${log_file##*/} (failure tail) ---" >&2
                tail -n 160 "$log_file" >&2
            fi
        done
    fi
    # Final disposal saves no private shell state. Reuse the lifecycle
    # harness's shutdown path to avoid Mesa worker faults during GUI teardown.
    stop_process "$ARCHDOCK_RENDERING_PLASMASHELL_PID" KILL
    stop_process "$ARCHDOCK_RENDERING_KWIN_PID"
    local cleanup_status=0
    private_service_owner cleanup || cleanup_status=$?
    private_service_owner auxiliary-cleanup || cleanup_status=$?
    stop_process "$ARCHDOCK_RENDERING_BUS_TRACE_PID"
    if ((exit_status == 0)); then
        return "$cleanup_status"
    fi
    return "$exit_status"
}

cleanup_outer() {
    if [[ -n "$ARCHDOCK_RENDERING_STATE_ROOT" &&
          "$ARCHDOCK_RENDERING_STATE_ROOT" == /tmp/archdock-rendering-import.* ]]; then
        if [[ -n "${ARCHDOCK_SCENE_EVIDENCE_DIR:-}" ]]; then
            mkdir -p "$ARCHDOCK_SCENE_EVIDENCE_DIR/native-logs"
            cp -a "$ARCHDOCK_RENDERING_STATE_ROOT/logs/." "$ARCHDOCK_SCENE_EVIDENCE_DIR/native-logs/"
        fi
        cmake -E remove_directory "$ARCHDOCK_RENDERING_STATE_ROOT"
    fi
}

gvariant_string() {
    sed -n "s/^('\([^']*\)',)$/\1/p"
}

plasma_script() {
    gdbus call \
        --session \
        --timeout=5 \
        --dest org.kde.plasmashell \
        --object-path /PlasmaShell \
        --method org.kde.PlasmaShell.evaluateScript \
        "$1"
}


# desktopForScreen() can manufacture a metadata-free "null" containment while
# Plasma is still loading its activities. Observe existing desktops instead,
# then bind creation to the verified desktop ID without invoking that fallback.
wait_for_private_desktop() {
    local snapshot=''
    local attempt
    for ((attempt = 0; attempt < 100; ++attempt)); do
        snapshot="$(plasma_script "var activity = currentActivity(); var candidates = desktops().filter(function(d) { return Number(d.screen) === 0 && String(d.type).length > 0 && String(d.type) !== 'null'; }); if (activity && activity !== '00000000-0000-0000-0000-000000000000' && candidates.length === 1) { print(String(candidates[0].id) + '|' + String(candidates[0].type)); } else { print('pending|' + String(activity) + '|' + JSON.stringify(desktops().map(function(d) { return {id:d.id,type:d.type,screen:d.screen}; }))); }" | gvariant_string)"
        if [[ "$snapshot" =~ ^[0-9]+\|[a-zA-Z0-9_.-]+$ ]]; then
            printf 'Private desktop ready: %s\n' "$snapshot" >&2
            printf '%s\n' "${snapshot%%|*}"
            return 0
        fi
        kill -0 "$ARCHDOCK_RENDERING_PLASMASHELL_PID"
        sleep 0.1
    done
    printf 'Private Plasma did not initialize one valid desktop on screen 0: %s\n' \
        "$snapshot" >&2
    return 1
}

# The panel's own revision from a dockConfiguration reply: the field at the
# reply's top level. The reply nests whole records (the panel's snapshot, the
# global settings), each with a revision of its own, so a pattern that takes
# the last one in the text reads the wrong record.
reply_revision() {
    python3 -c '
import re, sys
depth = 0
for match in re.finditer(r"\x27settingsRevision\x27: <uint64 (\d+)>|\x27(?:[^\x27\\\\]|\\\\.)*\x27|[{}]", sys.stdin.read()):
    if match.group(1) is not None:
        if depth == 1:
            print(match.group(1))
            break
    elif match.group(0) == "{":
        depth += 1
    elif match.group(0) == "}":
        depth -= 1
'
}

panel_call() {
    local method="$1"
    shift
    gdbus call \
        --session \
        --timeout=5 \
        --dest org.archdock.ArchDock \
        --object-path /Control \
        --method "local.PanelWindow.$method" \
        "$@"
}

# Observe the real applet, after this mutation's log offset. Backend selection
# alone cannot establish that the applet created a scene or rendered a frame.
wait_for_mesh_renderer() {
    local panel="$1" applet="$2" tier="$3" quality="$4" offset="$5"
    local observation attempt
    for ((attempt = 0; attempt < 100; ++attempt)); do
        if observation="$(python3 - "$ARCHDOCK_RENDERING_LOG_DIR/plasmashell.log" \
            "$panel" "$applet" "$tier" "$quality" "$offset" <<'PY_RENDERER'
import json
import sys
path, panel, applet, tier, quality, offset = sys.argv[1:]
with open(path, encoding='utf-8', errors='replace') as stream:
    stream.seek(int(offset))
    lines = stream.readlines()
for line in reversed(lines):
    if 'ArchDockRenderer ' not in line:
        continue
    try:
        value = json.loads(line.split('ArchDockRenderer ', 1)[1])
    except json.JSONDecodeError:
        continue
    if value.get('panelId') != panel or value.get('appletId') != int(applet):
        continue
    if value.get('requested') != 'true3d' or value.get('effective') != tier:
        continue
    if tier == 'true3d':
        state = value.get('quality', {})
        if (not value.get('frameRendered') or value.get('triangles', 0) < 96
            or state.get('quality') != quality
            or not 0 < state.get('targetWidth', 0) <= 2048
            or not 0 < state.get('targetHeight', 0) <= 2048):
            continue
    print(json.dumps(value, sort_keys=True))
    sys.exit(0)
sys.exit(1)
PY_RENDERER
        )"; then
            printf 'Actual private applet renderer: %s\n' "$observation"
            return 0
        fi
        kill -0 "$ARCHDOCK_RENDERING_PLASMASHELL_PID"
        sleep 0.1
    done
    printf 'No fresh %s renderer observation for applet %s quality %s.\n' "$tier" "$applet" "$quality" >&2
    return 1
}

# Waits until the live applet for one panel reports the expected resting
# surface state while the host still shows it. The report comes from the
# applet's own presentation controller, so this observes the real scene rather
# than the saved intent.
wait_for_presentation_state() {
    local panel="$1"
    local expected="$2"
    local attempt
    local state=''
    for ((attempt = 0; attempt < 100; ++attempt)); do
        state="$(panel_call panelPresentationState "$panel")"
        if [[ "$state" == *"'reported': <true>"* &&
              "$state" == *"'surfaceState': <'$expected'>"* &&
              "$state" == *"'transitionState': <'idle'>"* &&
              "$state" == *"'hostPhase': <'revealed'>"* ]]; then
            return 0
        fi
        sleep 0.1
    done
    printf 'The live %s host did not report the %s presentation state: %s\n' \
        "$panel" "$expected" "${state:-unavailable}" >&2
    return 1
}

# Resident memory of the private PlasmaShell, in kilobytes. Used to show that
# repeatedly swapping large perspective platforms does not accumulate textures.
plasmashell_rss_kb() {
    local status_file="/proc/$ARCHDOCK_RENDERING_PLASMASHELL_PID/status"
    [[ -r "$status_file" ]] || {
        printf 'unavailable\n'
        return 1
    }
    sed -n 's/^VmRSS:[[:space:]]*\([0-9][0-9]*\) kB$/\1/p' "$status_file"
}

# The lowest resident memory over a quiet interval of the given seconds. The
# shell frees replaced textures, decoded images and script objects over the
# seconds after a change, so a single reading taken at once is a peak.
plasmashell_settled_rss_kb() {
    local seconds="$1"
    local lowest=''
    local sample
    local value
    for ((sample = 0; sample <= seconds; ++sample)); do
        if (( sample > 0 )); then
            sleep 1
        fi
        value="$(plasmashell_rss_kb)" || return 1
        [[ "$value" =~ ^[0-9]+$ ]] || return 1
        if [[ -z "$lowest" ]] || (( value < lowest )); then
            lowest="$value"
        fi
    done
    printf '%s\n' "$lowest"
}

wait_for_wayland_socket() {
    local socket_path="$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY"
    local attempt
    for ((attempt = 0; attempt < 200; ++attempt)); do
        [[ -S "$socket_path" ]] && return
        if ! kill -0 "$ARCHDOCK_RENDERING_KWIN_PID" 2>/dev/null; then
            printf 'Private KWin exited before creating %s.\n' "$socket_path" >&2
            return 1
        fi
        sleep 0.1
    done
    printf 'Timed out waiting for private KWin socket: %s\n' "$socket_path" >&2
    return 1
}

require_no_import_errors() {
    local log_file
    for log_file in "$ARCHDOCK_RENDERING_LOG_DIR/service.log" \
                    "$ARCHDOCK_RENDERING_LOG_DIR/plasmashell.log"; do
        if rg -n -i \
            'error when loading applet "org\.archdock\.dock"|module "ArchDock\.Rendering" is not installed|RenderingModuleProbe[^[:cntrl:]]*(not a type|unavailable)|Panel(Scene|SurfaceLoader|Procedural2D|Skin2D|SkinLayer2D|Baked25D)[^[:cntrl:]]*(not a type|unavailable|not installed)|AlphaHitMask[^[:cntrl:]]*(not a type|unavailable|not installed)|(IconScene|RunningIndicator|LivePanelPreview)[^[:cntrl:]]*(not a type|unavailable|not installed)|(SettingsPopup|StudioForm|IconProperties|IconPropertiesWindow)\.qml:[0-9]+:[0-9]+:[^[:cntrl:]]*(error|unavailable|not installed|not a type|typeerror|referenceerror|cannot assign|unable to assign|binding loop)|org\.archdock\.dock/contents/ui/(main|DockEntry|WindowPreviewHost|NameTipHost|EdgeAttachLine|FolderExpansionHost|FolderTrackHost|IconVisual|RunningIndicator)\.qml:[0-9]+:[0-9]+:[^[:cntrl:]]*(error|unavailable|not installed|not a type|typeerror|referenceerror|cannot assign|unable to assign|binding loop)|ArchDock/Rendering/(optional3d/PanelScene3D|optional3d/IconStyle3D|PanelScene|PanelSegment|PanelSurfaceLoader|renderers/PanelSkin2D|renderers/PanelSkinLayer2D|renderers/PanelBaked25D|inputs/AlphaHitMask|inputs/GeometryHitRegion|FolderExpansion|FolderTrack|IconScene|RunningIndicator|renderers/PanelDecoration2D|renderers/StandPiece2D|optional3d/StandDecoration3D|previews/LivePanelPreview|previews/WindowPreviewPopup)\.qml:[0-9]+:[0-9]+:[^[:cntrl:]]*(typeerror|referenceerror|cannot assign|unable to assign|binding loop)|Error loading QML file[^[:cntrl:]]*org\.archdock\.dock' \
            "$log_file"; then
            printf 'Staged rendering import failed; relevant QML errors were logged in %s.\n' \
                "$log_file" >&2
            return 1
        fi
    done
}

run_private_session() {
    trap cleanup_session EXIT
    trap 'printf "Native renderer gate failed at line %s: %s\n" "$LINENO" "$BASH_COMMAND" >&2' ERR

    [[ -r "$ARCHDOCK_RENDERING_STAGED_THEME_MANIFEST" ]] || {
        printf 'The staged renderer smoke theme manifest is unavailable: %s\n' \
            "$ARCHDOCK_RENDERING_STAGED_THEME_MANIFEST" >&2
        return 1
    }
    [[ -d "$ARCHDOCK_RENDERING_STAGED_THEME_ROOT" ]] || {
        printf 'The staged renderer smoke theme root is unavailable: %s\n' \
            "$ARCHDOCK_RENDERING_STAGED_THEME_ROOT" >&2
        return 1
    }
    [[ -x "$ARCHDOCK_RENDERING_QMLTESTRUNNER" ]] || {
        printf 'The Qt 6 qmltestrunner is unavailable in the private session: %s\n' \
            "$ARCHDOCK_RENDERING_QMLTESTRUNNER" >&2
        return 1
    }
    [[ -x "$ARCHDOCK_RENDERING_ICON_PROPERTIES_INTERACTION_TEST" ]] || {
        printf 'The Icon Properties interaction test is unavailable: %s\n' \
            "$ARCHDOCK_RENDERING_ICON_PROPERTIES_INTERACTION_TEST" >&2
        return 1
    }
    [[ -r "$ARCHDOCK_RENDERING_PANEL_SKIN_TEST" ]] || {
        printf 'The PanelSkin2D pixel test is unavailable: %s\n' \
            "$ARCHDOCK_RENDERING_PANEL_SKIN_TEST" >&2
        return 1
    }
    [[ -r "$ARCHDOCK_RENDERING_PANEL_SURFACE_TEST" ]] || {
        printf 'The presentation join test is unavailable: %s\n' \
            "$ARCHDOCK_RENDERING_PANEL_SURFACE_TEST" >&2
        return 1
    }
    [[ -d "$ARCHDOCK_RENDERING_STAGED_ICON_STYLE_ROOT" ]] || {
        printf 'The staged icon-style root is unavailable: %s\n' \
            "$ARCHDOCK_RENDERING_STAGED_ICON_STYLE_ROOT" >&2
        return 1
    }

    local -a compositor_command=(kwin_wayland)
    if [[ "${ARCHDOCK_RENDERING_INTERACTIONS:-}" == '1' ]]; then
        # Arch grants KWin cap_sys_nice, which restricts /proc identity reads.
        # This virtual test compositor needs no scheduling privilege. Keep the
        # strict input-driver identity checks; suppress file privilege gain.
        require_command setpriv
        export GDK_BACKEND=wayland
        compositor_command=(setpriv --no-new-privs kwin_wayland)
    fi
    "${compositor_command[@]}" \
        --virtual \
        --width "${ARCHDOCK_RENDERING_SCREEN_WIDTH:-1280}" \
        --height "${ARCHDOCK_RENDERING_SCREEN_HEIGHT:-720}" \
        --output-count 1 \
        --socket "$WAYLAND_DISPLAY" \
        --no-global-shortcuts \
        --no-lockscreen >"$ARCHDOCK_RENDERING_LOG_DIR/kwin.log" 2>&1 &
    ARCHDOCK_RENDERING_KWIN_PID=$!
    wait_for_wayland_socket

    if [[ "${ARCHDOCK_RENDERING_DECORATIONS:-}" == '1' ]]; then
        printf 'Checking panel decorations standing as solids on 3D panels under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_DECORATIONS=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" decorationsStandAsSolids \
                >"$ARCHDOCK_RENDERING_LOG_DIR/decoration-3d.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/decoration-3d.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/decoration-3d.log"
        printf 'Checking holograms drawn as light on 3D panels under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_DECORATIONS=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" hologramsDrawAsLight \
                >"$ARCHDOCK_RENDERING_LOG_DIR/hologram-3d.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/hologram-3d.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/hologram-3d.log"
        printf 'Checking flat holograms keeping their size under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_DECORATIONS=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" flatHologramsKeepTheirSize \
                >"$ARCHDOCK_RENDERING_LOG_DIR/hologram-flat.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/hologram-flat.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/hologram-flat.log"
        printf 'Checking 3D icons drawn as 3D holograms on flat panels under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_DECORATIONS=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" threeDHologramsOnFlatPanels \
                >"$ARCHDOCK_RENDERING_LOG_DIR/hologram-flat-3d.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/hologram-flat-3d.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/hologram-flat-3d.log"
        printf 'Checking a 3D panel turned with the wheel keeping its layout under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_DECORATIONS=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" turningPanelKeepsItsLayout \
                >"$ARCHDOCK_RENDERING_LOG_DIR/turning-3d.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/turning-3d.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/turning-3d.log"
        printf 'Checking a free 3D panel'"'"'s icons keeping the pointer as their animation moves them under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_DECORATIONS=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" freePanelIconsKeepThePointerAsTheyMove \
                >"$ARCHDOCK_RENDERING_LOG_DIR/moving-icons-3d.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/moving-icons-3d.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/moving-icons-3d.log"
        printf 'Checking a free 3D panel'"'"'s icons standing upright and its stands level at every tilt under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_DECORATIONS=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" freeIconsStandUprightOnEveryTilt \
                >"$ARCHDOCK_RENDERING_LOG_DIR/upright-3d.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/upright-3d.log" >&2
                    return 1
                }
        sed -n '/Upright:/p;/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/upright-3d.log"
        printf 'Checking 3D stands wearing their looks under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_DECORATIONS=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" standsWearTheirLook \
                >"$ARCHDOCK_RENDERING_LOG_DIR/stand-looks-3d.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/stand-looks-3d.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/stand-looks-3d.log"
        printf 'Checking 3D stands wearing the panel decoration under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_DECORATIONS=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" standsWearThePanelsDecoration \
                >"$ARCHDOCK_RENDERING_LOG_DIR/stand-decoration-3d.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/stand-decoration-3d.log" >&2
                    return 1
                }
        sed -n '/Stand decoration:/p;/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/stand-decoration-3d.log"
        printf 'Checking the hologram light'"'"'s glow following its setting under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_DECORATIONS=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" hologramLightGlowFollowsItsSetting \
                >"$ARCHDOCK_RENDERING_LOG_DIR/light-glow-3d.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/light-glow-3d.log" >&2
                    return 1
                }
        sed -n '/Light glow:/p;/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/light-glow-3d.log"
        printf 'Checking hologram icons on 3D edge panels floating away from the screen edge under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_DECORATIONS=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" edgeHologramsFloatAwayFromTheEdge \
                >"$ARCHDOCK_RENDERING_LOG_DIR/hologram-edge-3d.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/hologram-edge-3d.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/hologram-edge-3d.log"
        printf 'Checking a decoration on 3D edge panels keeping its size under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_DECORATIONS=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" edgeDecorationsKeepTheirSize \
                >"$ARCHDOCK_RENDERING_LOG_DIR/decoration-edge-3d.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/decoration-edge-3d.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/decoration-edge-3d.log"
        return 0
    fi

    if [[ "${ARCHDOCK_RENDERING_WINDOW_MOVES:-}" == '1' ]]; then
        # 3D views are never carried into another window but made anew
        # there, and 3D switched off in place lets go in two steps; with
        # freed memory overwritten, a texture reading a freed layer crashes.
        printf 'Checking that 3D views are made anew in a new window and let go in two steps under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_WINDOW_MOVES=1 MALLOC_PERTURB_=165 GLIBC_TUNABLES=glibc.malloc.tcache_count=0 \
        ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" threeDViewsNeverEnterANewWindow threeDPanelLetsGoInTwoSteps \
                >"$ARCHDOCK_RENDERING_LOG_DIR/window-moves.log" 2>&1 || {
                    keep_full_log "$ARCHDOCK_RENDERING_LOG_DIR/window-moves.log"
                    tail -n 160 "$ARCHDOCK_RENDERING_LOG_DIR/window-moves.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/window-moves.log"
        # Plasma's crash when a screen came back: a 3D scene carried from a
        # busy window into a new one, tried at every count of the new
        # window's numbering up to the limit.
        printf 'Checking a 3D scene moved into a new window at every count under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_CARRIED_VIEWS="${ARCHDOCK_RENDERING_CARRIED_COUNTS:-24}" \
        ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" newWindowNeverReadsAnotherWindowsNodes \
                >"$ARCHDOCK_RENDERING_LOG_DIR/carried-views.log" 2>&1 || {
                    keep_full_log "$ARCHDOCK_RENDERING_LOG_DIR/carried-views.log"
                    tail -n 160 "$ARCHDOCK_RENDERING_LOG_DIR/carried-views.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/carried-views.log"
        return 0
    fi

    if [[ "${ARCHDOCK_RENDERING_EDGE_3D:-}" == '1' ]]; then
        # 3D edge panels and bars on all four edges: icons keep the pointer as
        # their animation turns or moves them (a bar, stands and a long panel
        # too, each part in its own row), stands stand under their icons,
        # icons are seen straight on, and the edge icon materials light them
        # as the built-in ones do.
        printf 'Checking 3D edge panels'"'"' and bars'"'"' icons keeping the pointer as their animation moves them under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_EDGE_3D=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" edgePanelIconsKeepThePointerAsTheyMove \
                >"$ARCHDOCK_RENDERING_LOG_DIR/moving-icons-edge-3d.log" 2>&1 || {
                    keep_full_log "$ARCHDOCK_RENDERING_LOG_DIR/moving-icons-edge-3d.log"
                    tail -n 160 "$ARCHDOCK_RENDERING_LOG_DIR/moving-icons-edge-3d.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/moving-icons-edge-3d.log"
        printf 'Checking stands on 3D edge panels standing under their icons under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_EDGE_3D=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" edgeStandsStandUnderTheirIcons \
                >"$ARCHDOCK_RENDERING_LOG_DIR/stand-edge-3d.log" 2>&1 || {
                    keep_full_log "$ARCHDOCK_RENDERING_LOG_DIR/stand-edge-3d.log"
                    tail -n 160 "$ARCHDOCK_RENDERING_LOG_DIR/stand-edge-3d.log" >&2
                    return 1
                }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/stand-edge-3d.log"
        printf 'Checking icons on 3D edge panels seen straight on under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_EDGE_3D=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" edgeIconsAreSeenStraightOn \
                >"$ARCHDOCK_RENDERING_LOG_DIR/straight-on-edge-3d.log" 2>&1 || {
                    keep_full_log "$ARCHDOCK_RENDERING_LOG_DIR/straight-on-edge-3d.log"
                    tail -n 160 "$ARCHDOCK_RENDERING_LOG_DIR/straight-on-edge-3d.log" >&2
                    return 1
                }
        sed -n '/Straight on light:/p;/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/straight-on-edge-3d.log"
        printf 'Checking the edge icon materials against the built-in ones under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_EDGE_3D=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" edgeIconMaterialsMatchTheBuiltInLook \
                >"$ARCHDOCK_RENDERING_LOG_DIR/edge-materials-3d.log" 2>&1 || {
                    keep_full_log "$ARCHDOCK_RENDERING_LOG_DIR/edge-materials-3d.log"
                    tail -n 160 "$ARCHDOCK_RENDERING_LOG_DIR/edge-materials-3d.log" >&2
                    return 1
                }
        sed -n '/Edge materials:/p;/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/edge-materials-3d.log"
        printf 'Checking edge panels'"'"' glow fading before a window it cannot pass, and 3D glows counted as the view draws them, under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_EDGE_3D=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" edgeGlowFadesWhereNoWindowReaches edgePanelGlowAgreesWithTheView \
                >"$ARCHDOCK_RENDERING_LOG_DIR/glow-fade-edge.log" 2>&1 || {
                    keep_full_log "$ARCHDOCK_RENDERING_LOG_DIR/glow-fade-edge.log"
                    tail -n 160 "$ARCHDOCK_RENDERING_LOG_DIR/glow-fade-edge.log" >&2
                    return 1
                }
        sed -n '/Edge glow fade/p;/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/glow-fade-edge.log"
        printf 'Checking 3D edge panels drawn at their render quality, wearing their panelpaper, and their reflections and hologram light under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_TEST_EDGE_3D=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" edgePanelDrawsAtItsRenderQuality edgePlateWearsItsPanelpaper \
            reflectionsAreOnOrOff projectorLightOnlyAddsLight hologramGlowRisesWithItsSetting \
                >"$ARCHDOCK_RENDERING_LOG_DIR/quality-edge-3d.log" 2>&1 || {
                    keep_full_log "$ARCHDOCK_RENDERING_LOG_DIR/quality-edge-3d.log"
                    tail -n 160 "$ARCHDOCK_RENDERING_LOG_DIR/quality-edge-3d.log" >&2
                    return 1
                }
        sed -n '/Edge render quality/p;/Edge plate panelpaper/p;/^Totals:/p' \
            "$ARCHDOCK_RENDERING_LOG_DIR/quality-edge-3d.log"
        # Panel Studio drawn with real graphics: a 3D edge panel's 3D page
        # and the preview's hovered icon in 3D.
        printf 'Checking Panel Studio'"'"'s 3D page and hover preview of a 3D edge panel under private KWin.\n'
        ARCHDOCK_TEST_EDGE_3D=1 \
            "$ARCHDOCK_RENDERING_ICON_PROPERTIES_INTERACTION_TEST" \
                studioEdge3DPageOffersRenderQuality studioEdge3DPreviewPlaysHoverAnimations \
                studioEdge3DPreviewStandsOnItsOwnEdge \
                >"$ARCHDOCK_RENDERING_LOG_DIR/studio-edge-3d.log" 2>&1 || {
                    keep_full_log "$ARCHDOCK_RENDERING_LOG_DIR/studio-edge-3d.log"
                    tail -n 160 "$ARCHDOCK_RENDERING_LOG_DIR/studio-edge-3d.log" >&2
                    return 1
                }
        # A build without Qt Quick 3D skips them as having no 3D; without the
        # private session's setting they would skip as drawn elsewhere.
        if rg -q '^SKIP.*Drawn with real graphics' "$ARCHDOCK_RENDERING_LOG_DIR/studio-edge-3d.log"; then
            printf 'A Panel Studio check of the 3D edge panel was skipped.\n' >&2
            tail -n 40 "$ARCHDOCK_RENDERING_LOG_DIR/studio-edge-3d.log" >&2
            return 1
        fi
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/studio-edge-3d.log"
        return 0
    fi

    if [[ "${ARCHDOCK_RENDERING_TILES:-}" == '1' ]]; then
        printf 'Running ADREP-TASK-005 tile pixels, solid depth and upright orbit under private KWin.\n'
        ARCHDOCK_TEST_RHI=1 ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
            "$ARCHDOCK_RENDERING_CAPABILITY_TEST" tileBubblesPlacementAndOrbitRenderUnderRhi \
                >"$ARCHDOCK_RENDERING_LOG_DIR/tile-3d.log" 2>&1 || {
                    tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/tile-3d.log" >&2
                    return 1
                }
        (
            cd "$ARCHDOCK_RENDERING_LOG_DIR"
            QML_XHR_ALLOW_FILE_READ=1 "$ARCHDOCK_RENDERING_QMLTESTRUNNER" \
                -import "$QML_IMPORT_PATH" -input "$ARCHDOCK_RENDERING_SCRIPT_DIR/tst_IconTiles.qml" \
                >"$ARCHDOCK_RENDERING_LOG_DIR/tile-2d.log" 2>&1
        ) || {
            tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/tile-2d.log" >&2
            return 1
        }
        (
            cd "$ARCHDOCK_RENDERING_LOG_DIR"
            QML_XHR_ALLOW_FILE_READ=1 "$ARCHDOCK_RENDERING_QMLTESTRUNNER" \
                -import "$QML_IMPORT_PATH" -input "$ARCHDOCK_RENDERING_SCRIPT_DIR/tst_IconStyleVisual.qml" \
                IconStyleVisual::test_realApplicationLogosRetainContrastAtNormalSize \
                >"$ARCHDOCK_RENDERING_LOG_DIR/icon-readability.log" 2>&1
        ) || {
            tail -n 100 "$ARCHDOCK_RENDERING_LOG_DIR/icon-readability.log" >&2
            return 1
        }
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/tile-3d.log" "$ARCHDOCK_RENDERING_LOG_DIR/tile-2d.log" \
            "$ARCHDOCK_RENDERING_LOG_DIR/icon-readability.log"
        return 0
    fi

    if [[ "${ARCHDOCK_RENDERING_TRUTH_MATRIX:-}" == '1' ]]; then
        # The Studio truth matrix drawn with this private
        # compositor's real graphics backend. The offscreen run draws with Qt
        # Quick's software renderer, which has no shader effects and no 3D;
        # here every shown field must change the drawn panel or its documented
        # runtime property, shader-drawn and 3D effects included.
        printf 'Running the Studio truth matrix against the private Wayland graphics backend.\n'
        if ! ARCHDOCK_TRUTH_MATRIX_OUTPUT="$ARCHDOCK_RENDERING_LOG_DIR/truth-matrix" \
            "$ARCHDOCK_RENDERING_ICON_PROPERTIES_INTERACTION_TEST" \
                studioTruthMatrixHarnessIsTheApplet studioTruthMatrix \
                >"$ARCHDOCK_RENDERING_LOG_DIR/truth-matrix.log" 2>&1; then
            keep_full_log "$ARCHDOCK_RENDERING_LOG_DIR/truth-matrix.log"
            tail -n 160 "$ARCHDOCK_RENDERING_LOG_DIR/truth-matrix.log" >&2
            return 1
        fi
        if rg -l 'drawn by a shader' "$ARCHDOCK_RENDERING_LOG_DIR/truth-matrix"; then
            printf 'A shader-drawn effect was left unproved with the real graphics backend.\n' >&2
            return 1
        fi
        sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/truth-matrix.log"
        return 0
    fi

    # Negative mask fixtures stay in their own log. Exercise recovery in the
    # same scene against this staged/installed module and the real RHI backend.
    if ! "$ARCHDOCK_RENDERING_QMLTESTRUNNER" \
        -import "$QML_IMPORT_PATH" \
        -input "$ARCHDOCK_RENDERING_SCRIPT_DIR/tst_IconScene.qml" \
        IconScene::test_maskFailureFollowsCurrentSource \
        >"$ARCHDOCK_RENDERING_LOG_DIR/mask-recovery.log" 2>&1; then
        cat "$ARCHDOCK_RENDERING_LOG_DIR/mask-recovery.log" >&2
        return 1
    fi
    if rg -n -i 'TypeError|ReferenceError|binding loop|texture.*(fail|error)|MultiEffect.*(fail|error)|ShaderEffect.*(fail|error)|shader.*(compilation|preparation).*fail|module .*not installed|not a type' \
            "$ARCHDOCK_RENDERING_LOG_DIR/mask-recovery.log"; then
        printf 'Unexpected QML error in native mask recovery regression.\n' >&2
        return 1
    fi
    printf 'Native same-scene missing/corrupt-mask recovery PASS.\n'
    sed -n '/^Totals:/p' "$ARCHDOCK_RENDERING_LOG_DIR/mask-recovery.log"

    if [[ "${ARCHDOCK_RENDERING_INTERACTIONS:-}" != '1' ]]; then
    printf 'Checking staged renderer capability against the private Wayland graphics backend.\n'
    ARCHDOCK_TEST_RHI=1 \
    ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
        "$ARCHDOCK_RENDERING_CAPABILITY_TEST"

    # A 3D texture reading an icon layer that was already freed only crashes
    # once the memory is reused; glibc overwrites freed memory here (and
    # skips its per-thread cache, which would not), so it always does.
    printf 'Checking that a 3D preview lets go of its icons when it switches or goes.\n'
    ARCHDOCK_TEST_RHI=1 MALLOC_PERTURB_=165 GLIBC_TUNABLES=glibc.malloc.tcache_count=0 \
    ARCHDOCK_RENDERING_IMPORT_ROOT="$QML_IMPORT_PATH" \
        "$ARCHDOCK_RENDERING_CAPABILITY_TEST" previewSwitchFromTrue3DToAnEdgePanel

    printf 'Checking grouped windows through the live KWin watcher and action bridge.\n'
    ARCHDOCK_PRIVATE_INTERACTION_TEST=1 \
        "$ARCHDOCK_RENDERING_ICON_PROPERTIES_INTERACTION_TEST" \
        groupedWindowsFollowLiveKWinUpdates

    printf 'Checking the window preview popup and its presentation guard under private Wayland.\n'
    "$ARCHDOCK_RENDERING_QMLTESTRUNNER" \
        -import "$QML_IMPORT_PATH" \
        -input "$ARCHDOCK_RENDERING_WINDOW_PREVIEW_TEST"

    printf 'Driving live DockEntry Icon Properties Apply, Cancel, and Reset under private Wayland.\n'
    ARCHDOCK_PRIVATE_INTERACTION_TEST=1 \
        "$ARCHDOCK_RENDERING_ICON_PROPERTIES_INTERACTION_TEST" \
        iconPropertiesPublicInteractionIsTransactional \
        meshSceneEditorIsGatedAndTransactional \
        segmentsUseRevisionedTransactionsAndHostAuthority \
        contentProvidersUseTransactionsAndVisibility

    "$ARCHDOCK_RENDERING_QMLTESTRUNNER" \
        -import "$QML_IMPORT_PATH" \
        -input "$ARCHDOCK_RENDERING_SCRIPT_DIR/tst_ContentOverlays.qml"

    printf 'Running the staged PanelSkin2D energy pixel test under private KWin.\n'
    "$ARCHDOCK_RENDERING_QMLTESTRUNNER" \
        -import "$QML_IMPORT_PATH" \
        -input "$ARCHDOCK_RENDERING_PANEL_SKIN_TEST" \
        PanelSkin2D::test_waylandEnergyEffectPixels

    printf 'Running the presentation join test against the staged module under private KWin.\n'
    "$ARCHDOCK_RENDERING_QMLTESTRUNNER" \
        -import "$QML_IMPORT_PATH" \
        -input "$ARCHDOCK_RENDERING_PANEL_SURFACE_TEST"
    fi

    "$ARCHDOCK_RENDERING_STAGED_BINARY" --settings \
        >"$ARCHDOCK_RENDERING_LOG_DIR/service.log" 2>&1 &
    ARCHDOCK_RENDERING_LAUNCH_PID=$!
    gdbus wait --session --timeout=20 org.archdock.ArchDock
    ARCHDOCK_RENDERING_SERVICE_PID="$(private_service_owner capture)"
    if [[ "$ARCHDOCK_RENDERING_LAUNCH_PID" != "$ARCHDOCK_RENDERING_SERVICE_PID" ]]; then
        wait "$ARCHDOCK_RENDERING_LAUNCH_PID"
        printf 'Settings forwarder %s exited successfully; service owner is %s.\n' \
            "$ARCHDOCK_RENDERING_LAUNCH_PID" "$ARCHDOCK_RENDERING_SERVICE_PID"
    fi
    private_service_owner check

    # Exercise the same startup boundary without running the later renderer
    # scenarios. A second invocation must forward while the owner stays alive.
    if [[ "${ARCHDOCK_RENDERING_OWNERSHIP_ONLY:-}" == '1' ]]; then
        "$ARCHDOCK_RENDERING_STAGED_BINARY" --settings \
            >>"$ARCHDOCK_RENDERING_LOG_DIR/service.log" 2>&1 &
        local forwarding_pid=$!
        wait "$forwarding_pid"
        private_service_owner check
        printf 'Private ownership check passed: owner=%s, second forwarder=%s exited 0.\n' \
            "$ARCHDOCK_RENDERING_SERVICE_PID" "$forwarding_pid"
        return 0
    fi

    # Qt routes messages to journald when stderr is not a console, which had
    # left plasmashell.log empty and the applet-error check below vacuous.
    # Forcing stderr logging for the applet host makes that check observe the
    # real applet. The service keeps its default routing: Panel Studio has a
    # known pre-existing binding loop (SettingsPopup.qml `rows`) owned by the
    # the diagnostics cleanup, and this smoke asserts the applet, not
    # Studio internals.
    QT_FORCE_STDERR_LOGGING=1 QT_LOGGING_RULES="${ARCHDOCK_RENDERING_QT_INPUT_TRACE:-org.archdock.rendering.debug=true}" plasmashell --no-respawn \
        >"$ARCHDOCK_RENDERING_LOG_DIR/plasmashell.log" 2>&1 &
    ARCHDOCK_RENDERING_PLASMASHELL_PID=$!
    gdbus wait --session --timeout=20 org.kde.plasmashell
    local ready_desktop_id
    ready_desktop_id="$(wait_for_private_desktop)"

    [[ -r "$ARCHDOCK_RENDERING_SMOKE_DESKTOP_FILE" ]] || {
        printf 'The staged smoke-test desktop entry is unavailable: %s\n' \
            "$ARCHDOCK_RENDERING_SMOKE_DESKTOP_FILE" >&2
        return 1
    }
    local smoke_desktop_url="file://$ARCHDOCK_RENDERING_SMOKE_DESKTOP_FILE"
    local pin_reply
    pin_reply="$(panel_call pinDockUrls "['$smoke_desktop_url']")"
    [[ "$pin_reply" == '(true,)' ]] || {
        printf 'Could not seed a deterministic renderer smoke entry: %s\n' \
            "$pin_reply" >&2
        return 1
    }

    # Wait for the service's normal startup recovery to commit its native host.
    # A manually added, unregistered panel races that association; invoking
    # creation before Plasma initializes panel views fails screen readback.
    local native_configuration
    local native_ready_attempt
    for ((native_ready_attempt = 0; native_ready_attempt < 100; ++native_ready_attempt)); do
        native_configuration="$(panel_call dockConfiguration bottom)"
        [[ "$native_configuration" == *"'nativeRecoveryState': <'ready'>"* ]] && break
        kill -0 "$ARCHDOCK_RENDERING_PLASMASHELL_PID"
        sleep 0.1
    done
    local panel_id
    local native_applet_id
    local native_token
    panel_id="$(sed -n "s/.*'nativePanelId': <\\([0-9][0-9]*\\)>.*/\\1/p" <<<"$native_configuration")"
    native_applet_id="$(sed -n "s/.*'nativeDockAppletId': <\\([0-9][0-9]*\\)>.*/\\1/p" <<<"$native_configuration")"
    native_token="$(sed -n "s/.*'nativeOwnershipToken': <'\\([0-9a-f-]*\\)'>.*/\\1/p" <<<"$native_configuration")"
    [[ "$panel_id" =~ ^[0-9]+$ && "$native_applet_id" =~ ^[0-9]+$ &&
       "$native_token" =~ ^[0-9a-f-]{36}$ &&
       "$native_configuration" == *"'nativeRecoveryState': <'ready'>"* ]] || {
        printf 'Private native host association is not ready: %s\n' "$native_configuration" >&2
        return 1
    }
    printf 'Private native association ready: panel=%s applet=%s.\n' "$panel_id" "$native_applet_id"

    local host_ids
    host_ids="$(plasma_script \
        "var result = (function() { var panel = null; var freeWidget = null; try { panel = panelById($panel_id); if (!panel) { return 'missing-native-panel'; } panel.currentConfigGroup = ['ArchDock']; if (panel.readConfig('ownerToken', '') !== '$native_token' || panel.readConfig('panelId', '') !== 'bottom') { return 'native-owner-mismatch'; } var nativeWidget = panel.widgetById($native_applet_id); if (!nativeWidget || String(nativeWidget.type) !== 'org.archdock.dock') { return 'missing-native-widget'; } var desktop = desktopById($ready_desktop_id); if (!desktop || Number(desktop.screen) !== 0 || !String(desktop.type)) { panel.remove(); return 'missing-desktop'; } freeWidget = desktop.addWidget('org.archdock.dock', Math.round(gridUnit * 2), Math.round(gridUnit * 2), Math.round(gridUnit * 20), Math.round(gridUnit * 10)); if (!freeWidget || String(freeWidget.type) !== 'org.archdock.dock') { panel.remove(); return 'missing-free-widget:' + String(freeWidget); } freeWidget.currentConfigGroup = ['General']; freeWidget.writeConfig('panelId', ''); freeWidget.writeConfig('panelType', 'hybrid'); freeWidget.writeConfig('bootstrapFreeDock', true); freeWidget.reloadConfig(); return [String(panel.id), String(nativeWidget.id), String(desktop.id), String(freeWidget.id)].join('|'); } catch (error) { if (freeWidget && typeof freeWidget.remove === 'function') { freeWidget.remove(); } if (panel && typeof panel.remove === 'function') { panel.remove(); } return 'exception:' + String(error); } })(); print(result);" | gvariant_string)"

    [[ "$host_ids" =~ ^[0-9]+\|[0-9]+\|[0-9]+\|[0-9]+$ ]] || {
        printf 'Private PlasmaShell did not create native and free Arch Dock hosts: %s\n' \
            "${host_ids:-unavailable}" >&2
        return 1
    }

    local desktop_id=''
    local free_applet_id=''
    IFS='|' read -r panel_id native_applet_id desktop_id free_applet_id \
        <<<"$host_ids"
    local attempt
    local native_snapshot=''
    local free_snapshot=''
    local free_panel_id=''
    for ((attempt = 0; attempt < 50; ++attempt)); do
        native_snapshot="$(plasma_script \
            "var panel = panelById($panel_id); var widget = panel ? panel.widgetById($native_applet_id) : null; if (!widget) { print('missing'); } else { widget.currentConfigGroup = ['General']; var geometry = widget.geometry; print([String(widget.type), String(widget.readConfig('panelId', '')), String(widget.readConfig('panelType', '')), String(Number(geometry.width)), String(Number(geometry.height))].join('|')); }" | gvariant_string)"
        free_snapshot="$(plasma_script \
            "var desktop = desktopById($desktop_id); var widget = desktop ? desktop.widgetById($free_applet_id) : null; if (!widget) { print('missing'); } else { widget.currentConfigGroup = ['General']; var geometry = widget.geometry; print([String(widget.type), String(widget.readConfig('panelId', '')), String(widget.readConfig('panelType', '')), String(widget.readConfig('bootstrapFreeDock', true)), String(Number(geometry.width)), String(Number(geometry.height))].join('|')); }" | gvariant_string)"
        if [[ "$native_snapshot" =~ ^org\.archdock\.dock\|bottom\|hybrid\|[1-9][0-9]*([.][0-9]+)?\|[1-9][0-9]*([.][0-9]+)?$ &&
              "$free_snapshot" =~ ^org\.archdock\.dock\|free-[1-9][0-9]*\|empty\|(false|0)\|[1-9][0-9]*([.][0-9]+)?\|[1-9][0-9]*([.][0-9]+)?$ ]]; then
            break
        fi
        sleep 0.1
    done
    [[ "$native_snapshot" =~ ^org\.archdock\.dock\|bottom\|hybrid\|[1-9][0-9]*([.][0-9]+)?\|[1-9][0-9]*([.][0-9]+)?$ ]] || {
        printf 'The staged native PanelScene host was not ready: %s\n' \
            "$native_snapshot" >&2
        return 1
    }
    [[ "$free_snapshot" =~ ^org\.archdock\.dock\|free-[1-9][0-9]*\|empty\|(false|0)\|[1-9][0-9]*([.][0-9]+)?\|[1-9][0-9]*([.][0-9]+)?$ ]] || {
        printf 'The staged free PanelScene host was not ready: %s\n' \
            "$free_snapshot" >&2
        return 1
    }

    IFS='|' read -r _ free_panel_id _ _ _ _ <<<"$free_snapshot"
    if [[ "${ARCHDOCK_RENDERING_INTERACTIONS:-}" == '1' ]]; then
        if [[ "${ARCHDOCK_RENDERING_TRACE_BUS:-}" == '1' ]]; then
            require_command dbus-monitor
            dbus-monitor --session \
                >"$ARCHDOCK_RENDERING_LOG_DIR/dbus-input-trace.log" 2>&1 &
            ARCHDOCK_RENDERING_BUS_TRACE_PID=$!
        fi
        ARCHDOCK_RENDERING_KWIN_PID="$ARCHDOCK_RENDERING_KWIN_PID" \
            python3 "$ARCHDOCK_RENDERING_SCRIPT_DIR/visibility-window.py" \
                --interaction-matrix "$free_panel_id"
        require_no_import_errors
        printf 'Private native/free applet interaction matrix passed (folders=%s).\n' "${ARCHDOCK_RENDERING_FOLDERS:-0}"
        return 0
    fi
    local free_configuration
    local native_revision
    local free_revision

    local energy_theme_id
    local energy_tint
    local energy_manifest
    local energy_values
    local native_theme_reply
    local free_theme_reply
    local energy_native_renderer=''
    local energy_free_renderer=''
    for energy_theme_id in energy-frame-green energy-frame-orange \
                           energy-frame-purple energy-frame-cyan; do
        case "$energy_theme_id" in
            energy-frame-green) energy_tint='#4ee68a' ;;
            energy-frame-orange) energy_tint='#ff873c' ;;
            energy-frame-purple) energy_tint='#b96cff' ;;
            energy-frame-cyan) energy_tint='#44ddea' ;;
        esac
        energy_manifest="$ARCHDOCK_RENDERING_STAGED_THEME_ROOT/$energy_theme_id/archdock-theme.json"
        [[ -r "$energy_manifest" ]] || {
            printf 'The staged live-smoke energy theme is unavailable: %s\n' \
                "$energy_manifest" >&2
            return 1
        }

        native_configuration="$(panel_call dockConfiguration bottom)"
        free_configuration="$(panel_call dockConfiguration "$free_panel_id")"
        native_revision="$(reply_revision <<<"$native_configuration")"
        free_revision="$(reply_revision <<<"$free_configuration")"
        [[ "$native_revision" =~ ^[0-9]+$ &&
           "$free_revision" =~ ^[0-9]+$ ]] || {
            printf 'Could not read revisions before selecting %s: native=%s free=%s\n' \
                "$energy_theme_id" "$native_revision" "$free_revision" >&2
            return 1
        }

        # The edge host's row follows its edge, so it offers no Dock layout
        #; the free host is made a horizontal row.
        energy_values="{'rendererTier': <'skinned2d'>, 'panelThemeId': <'$energy_theme_id'>, 'completeThemeId': <'$energy_theme_id'>, 'color': <'$energy_tint'>, 'glowIntensity': <1.15>}"
        printf 'Selecting staged energy theme %s on the private native and free hosts.\n' \
            "$energy_theme_id"
        native_theme_reply="$(panel_call applyPanelSettingsTransaction \
            bottom "uint64 $native_revision" "$energy_values" '{}')"
        free_theme_reply="$(panel_call applyPanelSettingsTransaction \
            "$free_panel_id" "uint64 $free_revision" "{'layout': <'horizontal'>, ${energy_values#\{}" '{}')"
        [[ "$native_theme_reply" == *"'success': <true>"* &&
           "$native_theme_reply" == *"'status': <'succeeded'>"* &&
           "$free_theme_reply" == *"'success': <true>"* &&
           "$free_theme_reply" == *"'status': <'succeeded'>"* ]] || {
            printf 'Could not select energy theme %s: native=%s free=%s\n' \
                "$energy_theme_id" "$native_theme_reply" "$free_theme_reply" >&2
            return 1
        }

        energy_native_renderer=''
        energy_free_renderer=''
        for ((attempt = 0; attempt < 50; ++attempt)); do
            energy_native_renderer="$(panel_call panelRendererConfiguration bottom)"
            energy_free_renderer="$(panel_call panelRendererConfiguration "$free_panel_id")"
            if [[ "$energy_native_renderer" == *"'effectiveRendererTier': <'skinned2d'>"* &&
                  "$energy_native_renderer" == *"'themeProjectionStatus': <'ready'>"* &&
                  "$energy_native_renderer" == *"'id': <'$energy_theme_id'>"* &&
                  "$energy_native_renderer" == *"'dynamic-glow'"* &&
                  "$energy_native_renderer" == *"'manifestPath': <'$energy_manifest'>"* &&
                  "$energy_free_renderer" == *"'effectiveRendererTier': <'skinned2d'>"* &&
                  "$energy_free_renderer" == *"'themeProjectionStatus': <'ready'>"* &&
                  "$energy_free_renderer" == *"'id': <'$energy_theme_id'>"* &&
                  "$energy_free_renderer" == *"'dynamic-glow'"* &&
                  "$energy_free_renderer" == *"'manifestPath': <'$energy_manifest'>"* ]]; then
                break
            fi
            sleep 0.1
        done
        [[ "$energy_native_renderer" == *"'effectiveRendererTier': <'skinned2d'>"* &&
           "$energy_native_renderer" == *"'themeProjectionStatus': <'ready'>"* &&
           "$energy_native_renderer" == *"'id': <'$energy_theme_id'>"* &&
           "$energy_native_renderer" == *"'dynamic-glow'"* &&
           "$energy_native_renderer" == *"'manifestPath': <'$energy_manifest'>"* ]] || {
            printf 'The native host did not resolve energy theme %s: %s\n' \
                "$energy_theme_id" "$energy_native_renderer" >&2
            return 1
        }
        [[ "$energy_free_renderer" == *"'effectiveRendererTier': <'skinned2d'>"* &&
           "$energy_free_renderer" == *"'themeProjectionStatus': <'ready'>"* &&
           "$energy_free_renderer" == *"'id': <'$energy_theme_id'>"* &&
           "$energy_free_renderer" == *"'dynamic-glow'"* &&
           "$energy_free_renderer" == *"'manifestPath': <'$energy_manifest'>"* ]] || {
            printf 'The free host did not resolve energy theme %s: %s\n' \
                "$energy_theme_id" "$energy_free_renderer" >&2
            return 1
        }
        private_service_owner check
        kill -0 "$ARCHDOCK_RENDERING_PLASMASHELL_PID"
        require_no_import_errors
    done

    # Baked 2.5D is a free-desktop tier: a perspective platform needs a
    # surface that is not a fixed rectangle. Each family is selected on the
    # private free host through the ordinary settings transaction and must
    # resolve to the baked renderer with its own package.
    local perspective_theme_id
    local perspective_layout
    local perspective_tint
    local perspective_manifest
    local perspective_reply
    local perspective_renderer=''
    for perspective_theme_id in ring-platform-blue octagon-platform-steel \
                                arc-platform-orange; do
        case "$perspective_theme_id" in
            ring-platform-blue)
                perspective_layout='ring'; perspective_tint='#58c8f0' ;;
            octagon-platform-steel)
                perspective_layout='octagon'; perspective_tint='#9fb0be' ;;
            arc-platform-orange)
                perspective_layout='arc'; perspective_tint='#ff8f47' ;;
        esac
        perspective_manifest="$ARCHDOCK_RENDERING_STAGED_THEME_ROOT/$perspective_theme_id/archdock-theme.json"
        [[ -r "$perspective_manifest" ]] || {
            printf 'The staged perspective theme is unavailable: %s\n' \
                "$perspective_manifest" >&2
            return 1
        }

        free_configuration="$(panel_call dockConfiguration "$free_panel_id")"
        free_revision="$(sed -n \
            "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
            <<<"$free_configuration")"
        [[ "$free_revision" =~ ^[0-9]+$ ]] || {
            printf 'Could not read the free revision before selecting %s: %s\n' \
                "$perspective_theme_id" "$free_revision" >&2
            return 1
        }

        printf 'Selecting staged perspective theme %s on the private free host.\n' \
            "$perspective_theme_id"
        perspective_reply="$(panel_call applyPanelSettingsTransaction \
            "$free_panel_id" "uint64 $free_revision" \
            "{'layout': <'$perspective_layout'>, 'rendererTier': <'baked2.5d'>, 'panelThemeId': <'$perspective_theme_id'>, 'completeThemeId': <'$perspective_theme_id'>, 'color': <'$perspective_tint'>, 'layoutRadius': <int32 300>}" \
            '{}')"
        [[ "$perspective_reply" == *"'success': <true>"* &&
           "$perspective_reply" == *"'status': <'succeeded'>"* ]] || {
            printf 'Could not select perspective theme %s: %s\n' \
                "$perspective_theme_id" "$perspective_reply" >&2
            return 1
        }

        perspective_renderer=''
        for ((attempt = 0; attempt < 50; ++attempt)); do
            perspective_renderer="$(panel_call panelRendererConfiguration "$free_panel_id")"
            if [[ "$perspective_renderer" == *"'effectiveRendererTier': <'baked2.5d'>"* &&
                  "$perspective_renderer" == *"'themeProjectionStatus': <'ready'>"* &&
                  "$perspective_renderer" == *"'id': <'$perspective_theme_id'>"* &&
                  "$perspective_renderer" == *"'manifestPath': <'$perspective_manifest'>"* ]]; then
                break
            fi
            sleep 0.1
        done
        [[ "$perspective_renderer" == *"'effectiveRendererTier': <'baked2.5d'>"* &&
           "$perspective_renderer" == *"'themeProjectionStatus': <'ready'>"* &&
           "$perspective_renderer" == *"'id': <'$perspective_theme_id'>"* &&
           "$perspective_renderer" == *"'manifestPath': <'$perspective_manifest'>"* ]] || {
            printf 'The free host did not resolve perspective theme %s: %s\n' \
                "$perspective_theme_id" "$perspective_renderer" >&2
            return 1
        }
        private_service_owner check
        kill -0 "$ARCHDOCK_RENDERING_PLASMASHELL_PID"
        require_no_import_errors
    done

    local mesh_tier='procedural2d'
    local mesh_quality=''
    local mesh_offset mesh_reply mesh_values
    local mesh_qualities=('unavailable')
    if [[ -r "$QML_IMPORT_PATH/ArchDock/Rendering/optional3d/PanelScene3D.qml" ]]; then
        mesh_tier='true3d'
        mesh_qualities=(low high low)
    fi
    for mesh_quality in "${mesh_qualities[@]}"; do
        free_configuration="$(panel_call dockConfiguration "$free_panel_id")"
        free_revision="$(sed -n "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" <<<"$free_configuration")"
        [[ "$free_revision" =~ ^[0-9]+$ ]]
        mesh_values="{'layout': <'ring'>, 'rendererTier': <'true3d'>, 'panelThemeId': <'mesh-platform-cyan'>, 'completeThemeId': <'mesh-platform-cyan'>}"
        if [[ "$mesh_tier" == 'true3d' ]]; then
            mesh_values="${mesh_values%\}}, 'scene3DQuality': <'$mesh_quality'>}"
        fi
        mesh_offset="$(stat -c %s "$ARCHDOCK_RENDERING_LOG_DIR/plasmashell.log")"
        mesh_reply="$(panel_call applyPanelSettingsTransaction "$free_panel_id" "uint64 $free_revision" "$mesh_values" '{}')"
        [[ "$mesh_reply" == *"'success': <true>"* ]] || {
            printf 'Mesh theme/quality transaction failed: %s\n' "$mesh_reply" >&2
            return 1
        }
        wait_for_mesh_renderer "$free_panel_id" "$free_applet_id" "$mesh_tier" "$mesh_quality" "$mesh_offset"
        private_service_owner check
        require_no_import_errors
    done

    # Reuse the verified process identity and live ownership queries. Applets
    # may activate the replacement before the explicit launcher reaches it.
    local old_service_pid="$ARCHDOCK_RENDERING_SERVICE_PID"
    local free_token recovered_hosts
    free_configuration="$(panel_call dockConfiguration "$free_panel_id")"
    free_token="$(sed -n "s/.*'freeOwnershipToken': <'\\([^']*\\)'>.*/\\1/p" <<<"$free_configuration")"
    [[ "$free_token" =~ ^archdock-free-[0-9a-f-]{36}$ ]]
    printf 'Restarting the private service with saved 3D intent on %s.\n' "$free_panel_id"
    private_service_owner restart
    "$ARCHDOCK_RENDERING_STAGED_BINARY" \
        >>"$ARCHDOCK_RENDERING_LOG_DIR/service.log" 2>&1 &
    ARCHDOCK_RENDERING_LAUNCH_PID=$!
    gdbus wait --session --timeout=20 org.archdock.ArchDock
    ARCHDOCK_RENDERING_SERVICE_PID="$(private_service_owner capture)"
    [[ "$ARCHDOCK_RENDERING_SERVICE_PID" != "$old_service_pid" ]]
    if [[ "$ARCHDOCK_RENDERING_LAUNCH_PID" != "$ARCHDOCK_RENDERING_SERVICE_PID" ]]; then
        wait "$ARCHDOCK_RENDERING_LAUNCH_PID"
    fi
    wait_for_presentation_state "$free_panel_id" open
    free_configuration="$(panel_call dockConfiguration "$free_panel_id")"
    [[ "$free_configuration" == *"'rendererTier': <'true3d'>"* &&
       "$free_configuration" == *"'effectiveRendererTier': <'$mesh_tier'>"* &&
       "$free_configuration" == *"'freeOwnershipToken': <'$free_token'>"* &&
       "$free_configuration" == *"'freeDesktopContainmentId': <$desktop_id>"* &&
       "$free_configuration" == *"'freeDockAppletId': <$free_applet_id>"* ]] || {
        printf 'Free host or saved renderer changed after restart: %s\n' "$free_configuration" >&2
        return 1
    }
    native_configuration="$(panel_call dockConfiguration bottom)"
    [[ "$native_configuration" == *"'nativePanelId': <$panel_id>"* &&
       "$native_configuration" == *"'nativeDockAppletId': <$native_applet_id>"* &&
       "$native_configuration" == *"'nativeOwnershipToken': <'$native_token'>"* ]] || {
        printf 'Native host changed after restart: %s\n' "$native_configuration" >&2
        return 1
    }
    recovered_hosts="$(plasma_script \
        "var matches = []; var all = desktops(); for (var index = 0; index < all.length; ++index) { var desktop = all[index]; var docks = desktop.widgets('org.archdock.dock'); for (var dockIndex = 0; dockIndex < docks.length; ++dockIndex) { var dock = desktop.widgetById(docks[dockIndex].id); if (!dock || dock.type !== 'org.archdock.dock') { continue; } dock.currentConfigGroup = ['General']; if (String(dock.readConfig('panelId', '')) === '$free_panel_id' && String(dock.readConfig('ownerToken', '')) === '$free_token') { matches.push(String(desktop.id) + '|' + String(dock.id)); } } } print(matches.join(','));" | gvariant_string)"
    [[ "$recovered_hosts" == "$desktop_id|$free_applet_id" ]] || {
        printf 'Free host was lost or duplicated after restart: %s\n' "$recovered_hosts" >&2
        return 1
    }
    if [[ "$mesh_tier" == 'true3d' ]]; then
        [[ "$free_configuration" == *"'scene3DQuality': <'low'>"* ]]
        for mesh_quality in high low; do
            free_revision="$(sed -n "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
                <<<"$(panel_call dockConfiguration "$free_panel_id")")"
            [[ "$free_revision" =~ ^[0-9]+$ ]]
            mesh_offset="$(stat -c %s "$ARCHDOCK_RENDERING_LOG_DIR/plasmashell.log")"
            mesh_reply="$(panel_call applyPanelSettingsTransaction "$free_panel_id" "uint64 $free_revision" \
                "{'scene3DQuality': <'$mesh_quality'>}" '{}')"
            [[ "$mesh_reply" == *"'success': <true>"* ]]
            wait_for_mesh_renderer "$free_panel_id" "$free_applet_id" "$mesh_tier" "$mesh_quality" "$mesh_offset"
        done
    fi
    private_service_owner check
    require_no_import_errors
    printf 'Private service restart preserved 3D intent and the same unique native/free hosts.\n'

    # Repeated theme changes must release the previous platform's textures.
    # A warm-up pass loads each family once; from then on the shell keeps a
    # bounded working set, which it may or may not hand back to the system.
    # Four further passes over three large perspective families plus the
    # energy skin must not add to it: memory that is never released grows
    # with every pass. Both readings are settled ones.
    local rss_before
    local rss_after
    local rss_growth
    local cycle
    printf 'Cycling perspective families for resource behaviour.\n'
    for ((cycle = 0; cycle < 5; ++cycle)); do
        if (( cycle == 1 )); then
            rss_before="$(plasmashell_settled_rss_kb 10)" || {
                printf 'Could not read the private PlasmaShell resident memory.\n' >&2
                return 1
            }
            printf 'PlasmaShell resident memory after the warm-up pass: %s kB settled.\n' \
                "$rss_before"
        fi
        for perspective_theme_id in ring-platform-blue octagon-platform-steel \
                                    arc-platform-orange energy-frame-cyan; do
            case "$perspective_theme_id" in
                ring-platform-blue)
                    perspective_layout='ring'; perspective_tint='#58c8f0' ;;
                octagon-platform-steel)
                    perspective_layout='octagon'; perspective_tint='#9fb0be' ;;
                arc-platform-orange)
                    perspective_layout='arc'; perspective_tint='#ff8f47' ;;
                energy-frame-cyan)
                    perspective_layout='horizontal'; perspective_tint='#44ddea' ;;
            esac
            free_configuration="$(panel_call dockConfiguration "$free_panel_id")"
            free_revision="$(sed -n \
                "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
                <<<"$free_configuration")"
            [[ "$free_revision" =~ ^[0-9]+$ ]] || {
                printf 'Could not read the free revision during cycle %s\n' \
                    "$cycle" >&2
                return 1
            }
            if [[ "$perspective_theme_id" == 'energy-frame-cyan' ]]; then
                perspective_reply="$(panel_call applyPanelSettingsTransaction \
                    "$free_panel_id" "uint64 $free_revision" \
                    "{'layout': <'horizontal'>, 'rendererTier': <'skinned2d'>, 'panelThemeId': <'$perspective_theme_id'>, 'completeThemeId': <'$perspective_theme_id'>, 'color': <'$perspective_tint'>, 'glowIntensity': <1.15>}" \
                    '{}')"
            else
                perspective_reply="$(panel_call applyPanelSettingsTransaction \
                    "$free_panel_id" "uint64 $free_revision" \
                    "{'layout': <'$perspective_layout'>, 'rendererTier': <'baked2.5d'>, 'panelThemeId': <'$perspective_theme_id'>, 'completeThemeId': <'$perspective_theme_id'>, 'color': <'$perspective_tint'>, 'layoutRadius': <int32 300>}" \
                    '{}')"
            fi
            [[ "$perspective_reply" == *"'success': <true>"* ]] || {
                printf 'Theme cycle %s failed on %s: %s\n' \
                    "$cycle" "$perspective_theme_id" "$perspective_reply" >&2
                return 1
            }
        done
        private_service_owner check
        kill -0 "$ARCHDOCK_RENDERING_PLASMASHELL_PID"
    done
    require_no_import_errors
    rss_after="$(plasmashell_settled_rss_kb 10)" || {
        printf 'Could not re-read the private PlasmaShell resident memory.\n' >&2
        return 1
    }
    rss_growth=$((rss_after - rss_before))
    printf 'PlasmaShell resident memory after 16 further theme changes: %s kB settled (growth %s kB).\n' \
        "$rss_after" "$rss_growth"
    (( rss_growth < 131072 )) || {
        printf 'Repeated theme changes grew resident memory by %s kB.\n' \
            "$rss_growth" >&2
        return 1
    }

    # Restore the deterministic cyan energy free host the later checks expect.
    free_configuration="$(panel_call dockConfiguration "$free_panel_id")"
    free_revision="$(sed -n \
        "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
        <<<"$free_configuration")"
    perspective_reply="$(panel_call applyPanelSettingsTransaction \
        "$free_panel_id" "uint64 $free_revision" \
        "{'layout': <'horizontal'>, 'rendererTier': <'skinned2d'>, 'panelThemeId': <'energy-frame-cyan'>, 'completeThemeId': <'energy-frame-cyan'>, 'color': <'#44ddea'>, 'glowIntensity': <1.15>}" \
        '{}')"
    [[ "$perspective_reply" == *"'success': <true>"* ]] || {
        printf 'Could not restore the cyan energy free host: %s\n' \
            "$perspective_reply" >&2
        return 1
    }

    local free_pin_reply
    free_pin_reply="$(panel_call pinPanelUrls "$free_panel_id" "['$smoke_desktop_url']")"
    [[ "$free_pin_reply" == '(true,)' ]] || {
        printf 'Could not seed the free renderer smoke entry: %s\n' \
            "$free_pin_reply" >&2
        return 1
    }

    local style_id
    local style_manifest
    local style_values
    local native_style_reply
    local free_style_reply
    local native_renderer=''
    local free_renderer=''
    local live_style_ids=(
        metallic-blue
        metallic-red
        neon-green
        neon-orange
        dark-orb
    )
    for style_id in "${live_style_ids[@]}"; do
        style_manifest="$ARCHDOCK_RENDERING_STAGED_ICON_STYLE_ROOT/$style_id/archdock-icon-style.json"
        [[ -r "$style_manifest" ]] || {
            printf 'The staged live-smoke icon style is unavailable: %s\n' \
                "$style_manifest" >&2
            return 1
        }

        native_configuration="$(panel_call dockConfiguration bottom)"
        free_configuration="$(panel_call dockConfiguration "$free_panel_id")"
        native_revision="$(reply_revision <<<"$native_configuration")"
        free_revision="$(reply_revision <<<"$free_configuration")"
        [[ "$native_revision" =~ ^[0-9]+$ &&
           "$free_revision" =~ ^[0-9]+$ ]] || {
            printf 'Could not read revisions before selecting %s: native=%s free=%s\n' \
                "$style_id" "$native_revision" "$free_revision" >&2
            return 1
        }

        style_values="{'iconStyle': <'$style_id'>}"
        printf 'Selecting staged icon style %s on the private native and free hosts.\n' \
            "$style_id"
        native_style_reply="$(panel_call applyPanelSettingsTransaction \
            bottom "uint64 $native_revision" "$style_values" '{}')"
        free_style_reply="$(panel_call applyPanelSettingsTransaction \
            "$free_panel_id" "uint64 $free_revision" "$style_values" '{}')"
        [[ "$native_style_reply" == *"'success': <true>"* &&
           "$native_style_reply" == *"'status': <'succeeded'>"* &&
           "$free_style_reply" == *"'success': <true>"* &&
           "$free_style_reply" == *"'status': <'succeeded'>"* ]] || {
            printf 'Could not select icon style %s: native=%s free=%s\n' \
                "$style_id" "$native_style_reply" "$free_style_reply" >&2
            return 1
        }

        native_renderer=''
        free_renderer=''
        for ((attempt = 0; attempt < 50; ++attempt)); do
            native_renderer="$(panel_call panelRendererConfiguration bottom)"
            free_renderer="$(panel_call panelRendererConfiguration "$free_panel_id")"
            if [[ "$native_renderer" == *"'iconStyle': <'$style_id'>"* &&
                  "$native_renderer" == *"'iconStyleProjectionStatus': <'ready'>"* &&
                  "$native_renderer" == *"'manifestPath': <'$style_manifest'>"* &&
                  "$native_renderer" == *"'mode': <'original'>"* &&
                  "$free_renderer" == *"'iconStyle': <'$style_id'>"* &&
                  "$free_renderer" == *"'iconStyleProjectionStatus': <'ready'>"* &&
                  "$free_renderer" == *"'manifestPath': <'$style_manifest'>"* &&
                  "$free_renderer" == *"'mode': <'original'>"* ]]; then
                break
            fi
            sleep 0.1
        done
        [[ "$native_renderer" == *"'iconStyle': <'$style_id'>"* &&
           "$native_renderer" == *"'iconStyleProjectionStatus': <'ready'>"* &&
           "$native_renderer" == *"'manifestPath': <'$style_manifest'>"* &&
           "$native_renderer" == *"'mode': <'original'>"* ]] || {
            printf 'The native live host did not resolve icon style %s: %s\n' \
                "$style_id" "$native_renderer" >&2
            return 1
        }
        [[ "$free_renderer" == *"'iconStyle': <'$style_id'>"* &&
           "$free_renderer" == *"'iconStyleProjectionStatus': <'ready'>"* &&
           "$free_renderer" == *"'manifestPath': <'$style_manifest'>"* &&
           "$free_renderer" == *"'mode': <'original'>"* ]] || {
            printf 'The free live host did not resolve icon style %s: %s\n' \
                "$style_id" "$free_renderer" >&2
            return 1
        }
        private_service_owner check
        kill -0 "$ARCHDOCK_RENDERING_PLASMASHELL_PID"
        require_no_import_errors
    done

    local smoke_identity='desktop.org.archdock.archdock.desktop'
    local icon_properties_reply
    local icon_override_reply
    local icon_reset_reply
    local icon_entries=''
    native_configuration="$(panel_call dockConfiguration bottom)"
    native_revision="$(sed -n \
        "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
        <<<"$native_configuration")"
    [[ "$native_revision" =~ ^[0-9]+$ ]] || {
        printf 'Could not read the revision before the live Icon Properties smoke: %s\n' \
            "$native_configuration" >&2
        return 1
    }

    printf 'Opening Icon Properties for the stable private native entry.\n'
    icon_properties_reply="$(panel_call showIconProperties \
        bottom "$smoke_identity")"
    [[ "$icon_properties_reply" == *"'success': <true>"* &&
       "$icon_properties_reply" == *"'status': <'opened'>"* &&
       "$icon_properties_reply" == *"'entryIdentity': <'$smoke_identity'>"* &&
       "$icon_properties_reply" == *"'editorVisible': <true>"* ]] || {
        printf 'The live Icon Properties window did not open for the stable entry: %s\n' \
            "$icon_properties_reply" >&2
        return 1
    }

    printf 'Applying one stable-identity override through the staged backend path for live-scene refresh evidence.\n'
    icon_override_reply="$(panel_call applyIconOverrideTransaction \
        bottom "uint64 $native_revision" "$smoke_identity" \
        "{'customLabel': <'Private live override'>, 'tileEnabled': <false>, 'styleReference': <'metallic-blue'>}")"
    [[ "$icon_override_reply" == *"'success': <true>"* &&
       "$icon_override_reply" == *"'status': <'succeeded'>"* &&
       "$icon_override_reply" == *"'entryIdentity': <'$smoke_identity'>"* ]] || {
        printf 'The live Icon Properties apply transaction failed: %s\n' \
            "$icon_override_reply" >&2
        return 1
    }

    for ((attempt = 0; attempt < 50; ++attempt)); do
        icon_entries="$(panel_call dockEntriesForPanel bottom hybrid)"
        if [[ "$icon_entries" == *"'stableIdentity': <'$smoke_identity'>"* &&
              "$icon_entries" == *"'iconPropertiesSupported': <true>"* &&
              "$icon_entries" == *"'iconOverrideApplied': <true>"* &&
              "$icon_entries" == *"'displayName': <'Private live override'>"* &&
              "$icon_entries" == *"'tileEnabled': <false>"* &&
              "$icon_entries" == *"'id': <'metallic-blue'>"* ]]; then
            break
        fi
        sleep 0.1
    done
    [[ "$icon_entries" == *"'stableIdentity': <'$smoke_identity'>"* &&
       "$icon_entries" == *"'iconPropertiesSupported': <true>"* &&
       "$icon_entries" == *"'iconOverrideApplied': <true>"* &&
       "$icon_entries" == *"'displayName': <'Private live override'>"* &&
       "$icon_entries" == *"'tileEnabled': <false>"* &&
       "$icon_entries" == *"'id': <'metallic-blue'>"* ]] || {
        printf 'The live scene did not expose the committed icon override: %s\n' \
            "$icon_entries" >&2
        return 1
    }

    native_configuration="$(panel_call dockConfiguration bottom)"
    native_revision="$(sed -n \
        "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
        <<<"$native_configuration")"
    [[ "$native_revision" =~ ^[0-9]+$ ]] || {
        printf 'Could not read the revision before the live Icon Properties reset: %s\n' \
            "$native_configuration" >&2
        return 1
    }
    printf 'Resetting the staged entry through the backend path for live-scene refresh evidence.\n'
    icon_reset_reply="$(panel_call resetIconOverrideTransaction \
        bottom "uint64 $native_revision" "$smoke_identity")"
    [[ "$icon_reset_reply" == *"'success': <true>"* &&
       "$icon_reset_reply" == *"'status': <'succeeded'>"* &&
       "$icon_reset_reply" == *"'reset': <true>"* ]] || {
        printf 'The live Icon Properties reset transaction failed: %s\n' \
            "$icon_reset_reply" >&2
        return 1
    }

    icon_entries=''
    for ((attempt = 0; attempt < 50; ++attempt)); do
        icon_entries="$(panel_call dockEntriesForPanel bottom hybrid)"
        if [[ "$icon_entries" == *"'stableIdentity': <'$smoke_identity'>"* &&
              "$icon_entries" == *"'iconOverrideApplied': <false>"* &&
              "$icon_entries" == *"'displayName': <'Arch Dock'>"* &&
              "$icon_entries" == *"'id': <'dark-orb'>"* ]]; then
            break
        fi
        sleep 0.1
    done
    [[ "$icon_entries" == *"'stableIdentity': <'$smoke_identity'>"* &&
       "$icon_entries" == *"'iconOverrideApplied': <false>"* &&
       "$icon_entries" == *"'displayName': <'Arch Dock'>"* &&
       "$icon_entries" == *"'id': <'dark-orb'>"* ]] || {
        printf 'The live scene did not return to panel defaults after reset: %s\n' \
            "$icon_entries" >&2
        return 1
    }
    require_no_import_errors

    native_renderer=''
    free_renderer=''
    for ((attempt = 0; attempt < 50; ++attempt)); do
        native_renderer="$(panel_call panelRendererConfiguration bottom)"
        free_renderer="$(panel_call panelRendererConfiguration "$free_panel_id")"
        if [[ "$native_renderer" == *"'effectiveRendererTier': <'skinned2d'>"* &&
              "$native_renderer" == *"'themeProjectionStatus': <'ready'>"* &&
              "$native_renderer" == *"'id': <'energy-frame-cyan'>"* &&
              "$native_renderer" == *"'dynamic-glow'"* &&
              "$native_renderer" == *"'manifestPath': <'$ARCHDOCK_RENDERING_STAGED_THEME_MANIFEST'>"* &&
              "$free_renderer" == *"'effectiveRendererTier': <'skinned2d'>"* &&
              "$free_renderer" == *"'themeProjectionStatus': <'ready'>"* &&
              "$free_renderer" == *"'id': <'energy-frame-cyan'>"* &&
              "$free_renderer" == *"'dynamic-glow'"* &&
              "$free_renderer" == *"'manifestPath': <'$ARCHDOCK_RENDERING_STAGED_THEME_MANIFEST'>"* ]]; then
            break
        fi
        sleep 0.1
    done
    [[ "$native_renderer" == *"'effectiveRendererTier': <'skinned2d'>"* &&
       "$native_renderer" == *"'themeProjectionStatus': <'ready'>"* &&
       "$native_renderer" == *"'id': <'energy-frame-cyan'>"* &&
       "$native_renderer" == *"'dynamic-glow'"* &&
       "$native_renderer" == *"'manifestPath': <'$ARCHDOCK_RENDERING_STAGED_THEME_MANIFEST'>"* ]] || {
        printf 'The native live host did not resolve the cyan energy renderer: %s\n' \
            "$native_renderer" >&2
        return 1
    }
    [[ "$free_renderer" == *"'effectiveRendererTier': <'skinned2d'>"* &&
       "$free_renderer" == *"'themeProjectionStatus': <'ready'>"* &&
       "$free_renderer" == *"'id': <'energy-frame-cyan'>"* &&
       "$free_renderer" == *"'dynamic-glow'"* &&
       "$free_renderer" == *"'manifestPath': <'$ARCHDOCK_RENDERING_STAGED_THEME_MANIFEST'>"* ]] || {
        printf 'The free live host did not resolve the cyan energy renderer: %s\n' \
            "$free_renderer" >&2
        return 1
    }
    sleep 1
    private_service_owner check
    kill -0 "$ARCHDOCK_RENDERING_PLASMASHELL_PID"
    require_no_import_errors

    # Live evidence. The real edge host is switched to a
    # collapsed manual shell through the settings transaction; its own applet
    # must report that it rests collapsed while the host still shows it. An
    # explicit request then opens it and another collapses it again, which is
    # the producer the manual trigger relies on. It is restored to an open
    # hover panel afterwards.
    #
    # A free panel has
    # no opening or closing mechanism. The same collapse is refused for the
    # free host, which stays open.
    local presentation_panel
    local presentation_revision
    local presentation_reply
    local presentation_values="{'presentationMode': <'collapsed'>, 'collapseMechanism': <'collapse-horizontal'>, 'collapseAxis': <'horizontal'>, 'presentationTrigger': <'manual'>}"
    wait_for_presentation_state "$free_panel_id" open || return 1
    presentation_revision="$(sed -n \
        "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
        <<<"$(panel_call dockConfiguration "$free_panel_id")")"
    [[ "$presentation_revision" =~ ^[0-9]+$ ]] || {
        printf 'Could not read the revision of the free host.\n' >&2
        return 1
    }
    presentation_reply="$(panel_call applyPanelSettingsTransaction \
        "$free_panel_id" "uint64 $presentation_revision" \
        "$presentation_values" '{}')"
    # The free host offers no mechanism, so the resolver refuses it.
    [[ "$presentation_reply" == *"'success': <false>"* &&
       "$presentation_reply" == *"'errorCode': <'capability-unavailable'>"* &&
       "$presentation_reply" == *"'errorMessage': <'presentation-mechanism-unavailable'>"* ]] || {
        printf 'The free host accepted a collapsed presentation: %s\n' \
            "$presentation_reply" >&2
        return 1
    }
    wait_for_presentation_state "$free_panel_id" open || return 1
    printf 'The free host refused to collapse and stays open.\n'
    for presentation_panel in bottom; do
        wait_for_presentation_state "$presentation_panel" open || return 1

        presentation_revision="$(sed -n \
            "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
            <<<"$(panel_call dockConfiguration "$presentation_panel")")"
        [[ "$presentation_revision" =~ ^[0-9]+$ ]] || {
            printf 'Could not read the revision before collapsing %s.\n' \
                "$presentation_panel" >&2
            return 1
        }
        printf 'Collapsing the private %s host into a manual shell through the settings transaction.\n' \
            "$presentation_panel"
        presentation_reply="$(panel_call applyPanelSettingsTransaction \
            "$presentation_panel" "uint64 $presentation_revision" \
            "$presentation_values" '{}')"
        [[ "$presentation_reply" == *"'success': <true>"* &&
           "$presentation_reply" == *"'status': <'succeeded'>"* ]] || {
            printf 'Could not collapse %s: %s\n' \
                "$presentation_panel" "$presentation_reply" >&2
            return 1
        }
        wait_for_presentation_state "$presentation_panel" collapsed || return 1

        printf 'Opening the private %s host through an explicit request.\n' \
            "$presentation_panel"
        [[ "$(panel_call requestPanelPresentation "$presentation_panel" open)" == '(true,)' ]] || {
            printf 'The explicit open request for %s was refused.\n' \
                "$presentation_panel" >&2
            return 1
        }
        wait_for_presentation_state "$presentation_panel" open || return 1

        [[ "$(panel_call requestPanelPresentation "$presentation_panel" collapse)" == '(true,)' ]] || {
            printf 'The explicit collapse request for %s was refused.\n' \
                "$presentation_panel" >&2
            return 1
        }
        wait_for_presentation_state "$presentation_panel" collapsed || return 1

        presentation_revision="$(sed -n \
            "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
            <<<"$(panel_call dockConfiguration "$presentation_panel")")"
        [[ "$presentation_revision" =~ ^[0-9]+$ ]] || {
            printf 'Could not read the revision before restoring %s.\n' \
                "$presentation_panel" >&2
            return 1
        }
        # "Opens on" is offered only while the panel can close, so
        # it goes back to hover first and the panel is then opened.
        local restore_presentation_values
        for restore_presentation_values in \
            "{'presentationTrigger': <'hover'>}" \
            "{'presentationMode': <'open'>, 'collapseMechanism': <'open'>}"; do
            presentation_revision="$(sed -n \
                "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
                <<<"$(panel_call dockConfiguration "$presentation_panel")")"
            [[ "$presentation_revision" =~ ^[0-9]+$ ]] || {
                printf 'Could not read the revision before restoring %s.\n' \
                    "$presentation_panel" >&2
                return 1
            }
            presentation_reply="$(panel_call applyPanelSettingsTransaction \
                "$presentation_panel" "uint64 $presentation_revision" \
                "$restore_presentation_values" '{}')"
            [[ "$presentation_reply" == *"'success': <true>"* &&
               "$presentation_reply" == *"'status': <'succeeded'>"* ]] || {
                printf 'Could not restore the open presentation on %s: %s\n' \
                    "$presentation_panel" "$presentation_reply" >&2
                return 1
            }
        done
        wait_for_presentation_state "$presentation_panel" open || return 1
    done
    private_service_owner check
    kill -0 "$ARCHDOCK_RENDERING_PLASMASHELL_PID"
    require_no_import_errors

    # Live evidence. The private free host is switched to a
    # procedural ring with clockwise rotation through the ordinary settings
    # transaction; the backend must publish the rotation with the capability
    # available, and the live applet must keep running without QML errors while
    # its scene turns. The host is then restored to the cyan energy panel.
    local rotation_revision
    local rotation_reply
    local rotation_renderer=''
    rotation_revision="$(sed -n \
        "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
        <<<"$(panel_call dockConfiguration "$free_panel_id")")"
    [[ "$rotation_revision" =~ ^[0-9]+$ ]] || {
        printf 'Could not read the revision before rotating the free host.\n' >&2
        return 1
    }
    printf 'Turning the private free host into a rotating procedural ring.\n'
    rotation_reply="$(panel_call applyPanelSettingsTransaction \
        "$free_panel_id" "uint64 $rotation_revision" \
        "{'layout': <'ring'>, 'rendererTier': <'procedural2d'>, 'panelThemeId': <'holographic-ring'>, 'completeThemeId': <'holographic-ring'>, 'panelRotationMode': <'clockwise'>, 'panelRotationSpeed': <60.0>, 'panelRotationTrigger': <'idle'>}" \
        '{}')"
    [[ "$rotation_reply" == *"'success': <true>"* &&
       "$rotation_reply" == *"'status': <'succeeded'>"* ]] || {
        printf 'Could not configure free rotation: %s\n' "$rotation_reply" >&2
        return 1
    }
    for ((attempt = 0; attempt < 50; ++attempt)); do
        rotation_renderer="$(panel_call panelRendererConfiguration "$free_panel_id")"
        if [[ "$rotation_renderer" == *"'panelRotationMode': <'clockwise'>"* &&
              "$rotation_renderer" == *"'layout': <'ring'>"* &&
              "$rotation_renderer" == *"'effectiveRendererTier': <'procedural2d'>"* ]]; then
            break
        fi
        sleep 0.1
    done
    [[ "$rotation_renderer" == *"'panelRotationMode': <'clockwise'>"* &&
       "$rotation_renderer" == *"'layout': <'ring'>"* &&
       "$rotation_renderer" == *"'effectiveRendererTier': <'procedural2d'>"* ]] || {
        printf 'The free host did not publish the rotating ring configuration: %s\n' \
            "$rotation_renderer" >&2
        return 1
    }
    [[ "$rotation_renderer" == *"'rotation': <{'available': <true>"* ]] || {
        printf 'The free host did not resolve whole-panel rotation as available: %s\n' \
            "$rotation_renderer" >&2
        return 1
    }
    sleep 1
    private_service_owner check
    kill -0 "$ARCHDOCK_RENDERING_PLASMASHELL_PID"
    require_no_import_errors

    # Rotation is switched off while the layout is still radial: the
    # transaction rightly refuses a rotation field on a candidate whose linear
    # layout hides that control, so the restore is two revisions.
    rotation_revision="$(sed -n \
        "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
        <<<"$(panel_call dockConfiguration "$free_panel_id")")"
    rotation_reply="$(panel_call applyPanelSettingsTransaction \
        "$free_panel_id" "uint64 $rotation_revision" \
        "{'panelRotationMode': <'none'>}" '{}')"
    [[ "$rotation_reply" == *"'success': <true>"* ]] || {
        printf 'Could not switch free rotation off: %s\n' "$rotation_reply" >&2
        return 1
    }
    rotation_revision="$(sed -n \
        "s/.*'settingsRevision': <uint64 \\([0-9][0-9]*\\)>.*/\\1/p" \
        <<<"$(panel_call dockConfiguration "$free_panel_id")")"
    rotation_reply="$(panel_call applyPanelSettingsTransaction \
        "$free_panel_id" "uint64 $rotation_revision" \
        "{'layout': <'horizontal'>, 'rendererTier': <'skinned2d'>, 'panelThemeId': <'energy-frame-cyan'>, 'completeThemeId': <'energy-frame-cyan'>}" \
        '{}')"
    [[ "$rotation_reply" == *"'success': <true>"* ]] || {
        printf 'Could not restore the cyan energy free host after rotation: %s\n' \
            "$rotation_reply" >&2
        return 1
    }
    for ((attempt = 0; attempt < 50; ++attempt)); do
        rotation_renderer="$(panel_call panelRendererConfiguration "$free_panel_id")"
        [[ "$rotation_renderer" == *"'id': <'energy-frame-cyan'>"* &&
           "$rotation_renderer" == *"'panelRotationMode': <'none'>"* ]] && break
        sleep 0.1
    done
    [[ "$rotation_renderer" == *"'id': <'energy-frame-cyan'>"* ]] || {
        printf 'The free host did not return to the cyan energy panel: %s\n' \
            "$rotation_renderer" >&2
        return 1
    }
    require_no_import_errors

    plasma_script \
        "var desktop = desktopById($desktop_id); var freeWidget = desktop ? desktop.widgetById($free_applet_id) : null; if (freeWidget) { freeWidget.remove(); } var panel = panelById($panel_id); if (panel) { panel.remove(); } print('removed');" \
        >/dev/null

    printf 'Private-Wayland Icon Properties UI interaction plus staged service/Studio and native/free skinned PanelScene hosts succeeded with all energy themes and production icon styles.\n'
}

run_outer() {
    # The private session's own limit; the Studio truth matrix draws every
    # field of 21 panels and the travel matrix twelve
    # layouts step by step, so they need longer.
    # A slow machine without a graphics card takes some 280 s.
    local session_seconds=600
    if [[ "${ARCHDOCK_RENDERING_TRUTH_MATRIX:-}" == '1' ]]; then
        session_seconds=900
    elif [[ "${ARCHDOCK_RENDERING_WINDOW_MOVES:-}" == '1' ]]; then
        # A 3D scene made anew at every count of a new window's numbering.
        session_seconds=420
    elif [[ "${ARCHDOCK_RENDERING_EDGE_3D:-}" == '1' ]]; then
        # The tests of 3D edge panels, most over all four edges, and Panel
        # Studio's pages of one.
        session_seconds=420
    elif [[ "${ARCHDOCK_RENDERING_TRAVEL:-}" == '1' ]]; then
        session_seconds=420
    elif [[ "${ARCHDOCK_RENDERING_FOLDER_ANCHORS:-}" == '1' ]]; then
        # Every folder layout at five places on three renderers.
        session_seconds=720
    elif [[ "${ARCHDOCK_RENDERING_FOLDER_LAYOUTS:-}" == '1' ]]; then
        # Every folder layout, three folder sizes,
        # five folder positions.
        session_seconds=1200
    elif [[ "${ARCHDOCK_RENDERING_FOLDERS:-}" == '1' ]]; then
        # Ten folder layouts, each also with Expand folders on click off,
        # then the steps on the edge panel Plasma holds.
        session_seconds=420
    fi
    require_command cmake
    require_command dbus-run-session
    require_command gdbus
    require_command kwin_wayland
    require_command plasmashell
    require_command qmake6
    require_command rg
    require_command timeout
    require_command python3
    if [[ "${ARCHDOCK_RENDERING_INTERACTIONS:-}" == '1' ]]; then
        require_command setpriv
        # The interaction script also reads the pictures it takes (PySide6).
        python3 -c 'import ctypes, gi; gi.require_version("Gtk", "4.0"); from gi.repository import Gtk, Gio; ctypes.CDLL("libei.so.1"); import PySide6.QtGui' \
            || { echo "The interaction smokes need python3 with PyGObject, libei and PySide6 (python3 on PATH)." >&2; exit 1; }
    fi

    local build_dir="${ARCHDOCK_BUILD_DIR:-$ARCHDOCK_RENDERING_PROJECT_ROOT/build}"
    local qml_install_dir="${ARCHDOCK_QML_INSTALL_DIR:-lib/qt6/qml}"
    local qmltestrunner_binary="${ARCHDOCK_QMLTESTRUNNER:-}"
    if [[ -z "$qmltestrunner_binary" ]]; then
        qmltestrunner_binary="$(qmake6 -query QT_INSTALL_BINS)/qmltestrunner"
    fi
    if [[ "$qml_install_dir" == /* || "$qml_install_dir" == *..* ]]; then
        printf 'ARCHDOCK_QML_INSTALL_DIR must be a safe relative install path: %s\n' \
            "$qml_install_dir" >&2
        return 1
    fi
    [[ -x "$build_dir/arch-dock" ]] || {
        printf 'Build Arch Dock first or set ARCHDOCK_BUILD_DIR: %s\n' \
            "$build_dir/arch-dock" >&2
        return 1
    }
    [[ -x "$build_dir/panel-window-capability-test" ]] || {
        printf 'Build the Icon Properties interaction target first: %s\n' \
            "$build_dir/panel-window-capability-test" >&2
        return 1
    }
    [[ -x "$qmltestrunner_binary" ]] || {
        printf 'The Qt 6 qmltestrunner is unavailable: %s\n' \
            "$qmltestrunner_binary" >&2
        return 1
    }
    ARCHDOCK_RENDERING_STATE_ROOT="$(mktemp -d /tmp/archdock-rendering-import.XXXXXX)"
    trap cleanup_outer EXIT

    local stage_root="$ARCHDOCK_RENDERING_STATE_ROOT/stage"
    local import_root="$stage_root/$qml_install_dir"
    local module_root="$import_root/ArchDock/Rendering"
    local theme_root="$stage_root/share/arch-dock/themes"
    local icon_style_root="$stage_root/share/arch-dock/icon-styles"
    local log_dir="$ARCHDOCK_RENDERING_STATE_ROOT/logs"
    mkdir -p \
        "$ARCHDOCK_RENDERING_STATE_ROOT/home/Desktop" \
        "$ARCHDOCK_RENDERING_STATE_ROOT/cache" \
        "$ARCHDOCK_RENDERING_STATE_ROOT/config" \
        "$ARCHDOCK_RENDERING_STATE_ROOT/config-dirs" \
        "$ARCHDOCK_RENDERING_STATE_ROOT/data" \
        "$log_dir" \
        "$ARCHDOCK_RENDERING_STATE_ROOT/runtime" \
        "$ARCHDOCK_RENDERING_STATE_ROOT/state"
    chmod 700 "$ARCHDOCK_RENDERING_STATE_ROOT/runtime"
    # The checks work with the panel at the bottom, beside Plasma's own.
    mkdir -p "$ARCHDOCK_RENDERING_STATE_ROOT/config/Arch Dock"
    printf '[dock]\nposition=bottom\n' \
        >"$ARCHDOCK_RENDERING_STATE_ROOT/config/Arch Dock/Arch Dock.conf"

    if [[ -n "${ARCHDOCK_RENDERING_INSTALL_ROOT:-}" ]]; then
        local installed_root
        installed_root="$(realpath -e -- "$ARCHDOCK_RENDERING_INSTALL_ROOT")"
        [[ -x "$installed_root/bin/arch-dock" &&
           -r "$installed_root/$qml_install_dir/ArchDock/Rendering/qmldir" ]] || {
            printf 'The supplied installed Arch Dock prefix is incomplete.\n' >&2
            return 1
        }
        mkdir -p "$stage_root"
        cp -a "$installed_root/." "$stage_root/"
        printf 'Checking supplied installed payload from %s.\n' "$installed_root"
    else
        cmake --install "$build_dir" --prefix "$stage_root"
    fi
    # A package's install runs the icon-cache hook on hicolor. A staged theme
    # without its index and cache is searched file by file on every icon
    # lookup, which made each Panel Studio window take seconds to appear.
    if [[ -d "$stage_root/share/icons/hicolor" ]]; then
        cp /usr/share/icons/hicolor/index.theme "$stage_root/share/icons/hicolor/index.theme"
        gtk-update-icon-cache --force --quiet "$stage_root/share/icons/hicolor"
    fi
    if [[ "${ARCHDOCK_RENDERING_INTERACTIONS:-}" == '1' ]]; then
        python3 "$ARCHDOCK_RENDERING_SCRIPT_DIR/visibility-window.py" \
            --instrument-interaction-stage "$stage_root"
    fi
    [[ -r "$module_root/qmldir" &&
       -r "$module_root/RendererBuildConfig.qml" &&
       -r "$module_root/RendererCapabilityProbe.qml" &&
       -r "$module_root/RenderingModuleProbe.qml" &&
       -r "$module_root/LayoutEngine.js" &&
       -r "$module_root/IconStyleResolver.js" &&
       -r "$module_root/IconScene.qml" &&
       -r "$module_root/PanelScene.qml" &&
       -r "$module_root/PanelSurfaceLoader.qml" &&
       -r "$module_root/RunningIndicator.qml" &&
       -r "$module_root/previews/LivePanelPreview.qml" &&
       -r "$module_root/renderers/PanelProcedural2D.qml" &&
       -r "$module_root/renderers/PanelSkin2D.qml" &&
       -r "$module_root/renderers/PanelSkinLayer2D.qml" &&
       -r "$module_root/renderers/PanelBaked25D.qml" &&
       -r "$module_root/ThemeStateSelection.js" &&
       -r "$module_root/renderers/IconStyle2D.qml" &&
       -r "$module_root/inputs/AlphaHitMask.qml" ]] || {
        printf 'The staged ArchDock.Rendering module is incomplete: %s\n' \
            "$module_root" >&2
        return 1
    }
    [[ -r "$stage_root/share/plasma/plasmoids/org.archdock.dock/metadata.json" ]] || {
        printf 'The staged Arch Dock applet package is unavailable.\n' >&2
        return 1
    }
    [[ ! -e "$stage_root/share/plasma/plasmoids/org.archdock.dock/contents/ui/IconVisual.qml" &&
       ! -e "$stage_root/share/plasma/plasmoids/org.archdock.dock/contents/ui/RunningIndicator.qml" ]] || {
        printf 'The staged applet still contains an obsolete local icon renderer.\n' >&2
        return 1
    }
    [[ -r "$theme_root/builtin-themes.json" ]] || {
        printf 'The staged built-in theme catalog is unavailable.\n' >&2
        return 1
    }
    [[ -r "$icon_style_root/builtin-icon-styles.json" ]] || {
        printf 'The staged built-in icon-style catalog is unavailable.\n' >&2
        return 1
    }
    local icon_style_id
    for icon_style_id in plain-original metallic-blue metallic-red \
                         neon-green neon-orange dark-orb; do
        [[ -r "$icon_style_root/$icon_style_id/archdock-icon-style.json" &&
           -r "$icon_style_root/$icon_style_id/metadata/production-record.json" &&
           -r "$icon_style_root/$icon_style_id/metadata/visual-review.json" ]] || {
            printf 'The staged icon-style package is incomplete: %s\n' \
                "$icon_style_id" >&2
            return 1
        }
    done
    local theme_id
    for theme_id in sci-fi-chassis-dark sci-fi-chassis-red sci-fi-chassis-blue; do
        [[ -r "$theme_root/$theme_id/archdock-theme.json" &&
           -r "$theme_root/$theme_id/assets/surface.svg" &&
           -r "$theme_root/$theme_id/assets/glow.svg" &&
           -r "$theme_root/$theme_id/masks/input.svg" &&
           -r "$theme_root/$theme_id/metadata/production-record.json" &&
           -r "$theme_root/$theme_id/metadata/visual-review.json" ]] || {
            printf 'The staged chassis package is incomplete: %s\n' "$theme_id" >&2
            return 1
        }
    done
    for theme_id in energy-frame-cyan energy-frame-green \
                    energy-frame-orange energy-frame-purple; do
        [[ -r "$theme_root/$theme_id/archdock-theme.json" &&
           -r "$theme_root/$theme_id/assets/surface.svg" &&
           -r "$theme_root/$theme_id/assets/frame-mask.svg" &&
           -r "$theme_root/$theme_id/assets/glow-mask.svg" &&
           -r "$theme_root/$theme_id/assets/energy-overlay-mask.svg" &&
           -r "$theme_root/$theme_id/assets/highlight-mask.svg" &&
           -r "$theme_root/$theme_id/masks/input.svg" &&
           -r "$theme_root/$theme_id/metadata/production-record.json" &&
           -r "$theme_root/$theme_id/metadata/visual-review.json" ]] || {
            printf 'The staged energy package is incomplete: %s\n' "$theme_id" >&2
            return 1
        }
    done
    for theme_id in ring-platform-blue octagon-platform-steel \
                    arc-platform-orange; do
        [[ -r "$theme_root/$theme_id/archdock-theme.json" &&
           -r "$theme_root/$theme_id/assets/platform-rear.svg" &&
           -r "$theme_root/$theme_id/assets/platform-front.svg" &&
           -r "$theme_root/$theme_id/assets/platform-shadow.svg" &&
           -r "$theme_root/$theme_id/assets/platform-reflection.svg" &&
           -r "$theme_root/$theme_id/assets/glow-mask.svg" &&
           -r "$theme_root/$theme_id/masks/input.svg" &&
           -r "$theme_root/$theme_id/metadata/production-record.json" &&
           -r "$theme_root/$theme_id/metadata/visual-review.json" ]] || {
            printf 'The staged perspective package is incomplete: %s\n' \
                "$theme_id" >&2
            return 1
        }
    done

    local forbidden_reference
    forbidden_reference="$(find "$stage_root" -type f \
        \( -iname 'Screenshot_*' -o -path '*/source-samples/*' \) \
        -print -quit)"
    [[ -z "$forbidden_reference" ]] || {
        printf 'A reference-only source asset entered the staged install: %s\n' \
            "$forbidden_reference" >&2
        return 1
    }

    QT_QPA_PLATFORM=offscreen \
    QT_QUICK_BACKEND=software \
    ARCHDOCK_RENDERING_IMPORT_ROOT="$import_root" \
        "$build_dir/renderer-capability-test"

    QT_QPA_PLATFORM=offscreen \
    QML_IMPORT_PATH="$import_root" \
    QML2_IMPORT_PATH="$import_root" \
        "$qmltestrunner_binary" \
            -import "$import_root" \
            -input "$ARCHDOCK_RENDERING_SCRIPT_DIR/tst_RenderingModuleImport.qml"

    QT_QPA_PLATFORM=offscreen \
    QML_IMPORT_PATH="$import_root" \
    QML2_IMPORT_PATH="$import_root" \
        "$qmltestrunner_binary" \
            -import "$import_root" \
            -input "$ARCHDOCK_RENDERING_SCRIPT_DIR/tst_LivePanelPreview.qml"

    QT_QPA_PLATFORM=offscreen \
    QML_IMPORT_PATH="$import_root" \
    QML2_IMPORT_PATH="$import_root" \
        "$qmltestrunner_binary" \
            -import "$import_root" \
            -input "$ARCHDOCK_RENDERING_SCRIPT_DIR/tst_RendererParity.qml"

    # No AI models in the private session, wherever they are installed: a
    # 3D icon set to Modelled keeps its picture's relief, and the suite never
    # starts the AI maker.
    env \
        HOME="$ARCHDOCK_RENDERING_STATE_ROOT/home" \
        ARCHDOCK_RENDERING_PARENT_BUS="${DBUS_SESSION_BUS_ADDRESS:-}" \
        ARCHDOCK_RENDERING_SESSION_ROOT="$ARCHDOCK_RENDERING_STATE_ROOT" \
        ARCHDOCK_RENDERING_IMPORT_SESSION=1 \
        ARCHDOCK_RENDERING_LOG_DIR="$log_dir" \
        ARCHDOCK_RENDERING_CAPABILITY_TEST="$build_dir/renderer-capability-test" \
        ARCHDOCK_RENDERING_ICON_PROPERTIES_INTERACTION_TEST="$build_dir/panel-window-capability-test" \
        ARCHDOCK_RENDERING_PANEL_SKIN_TEST="$ARCHDOCK_RENDERING_SCRIPT_DIR/tst_PanelSkin2D.qml" \
        ARCHDOCK_RENDERING_PANEL_SURFACE_TEST="$ARCHDOCK_RENDERING_SCRIPT_DIR/tst_PanelSurfaceIntegration.qml" \
        ARCHDOCK_RENDERING_WINDOW_PREVIEW_TEST="$ARCHDOCK_RENDERING_SCRIPT_DIR/tst_WindowPreviewPopup.qml" \
        ARCHDOCK_RENDERING_QMLTESTRUNNER="$qmltestrunner_binary" \
        ARCHDOCK_RENDERING_SMOKE_DESKTOP_FILE="$stage_root/share/applications/org.archdock.ArchDock.desktop" \
        ARCHDOCK_RENDERING_STAGED_ICON_STYLE_ROOT="$icon_style_root" \
        ARCHDOCK_RENDERING_STAGED_THEME_ROOT="$theme_root" \
        ARCHDOCK_RENDERING_STAGED_THEME_MANIFEST="$theme_root/energy-frame-cyan/archdock-theme.json" \
        ARCHDOCK_RENDERING_STAGED_BINARY="$stage_root/bin/arch-dock" \
        DESKTOP_SESSION=archdock-rendering-test \
        KDE_FULL_SESSION=true \
        ARCHDOCK_ICON_OBJECT_MODELS=/nonexistent \
        PATH="$stage_root/bin:$PATH" \
        QML_IMPORT_PATH="$import_root" \
        QML2_IMPORT_PATH="$import_root" \
        QT_QPA_PLATFORM=wayland \
        WAYLAND_DISPLAY=archdock-rendering-test-0 \
        XDG_CACHE_HOME="$ARCHDOCK_RENDERING_STATE_ROOT/cache" \
        XDG_CONFIG_HOME="$ARCHDOCK_RENDERING_STATE_ROOT/config" \
        XDG_CONFIG_DIRS="$ARCHDOCK_RENDERING_STATE_ROOT/config-dirs" \
        XDG_CURRENT_DESKTOP=archdock-rendering-test \
        XDG_DATA_HOME="$ARCHDOCK_RENDERING_STATE_ROOT/data" \
        XDG_DATA_DIRS="$stage_root/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}" \
        XDG_RUNTIME_DIR="$ARCHDOCK_RENDERING_STATE_ROOT/runtime" \
        XDG_SESSION_DESKTOP=archdock-rendering-test \
        XDG_SESSION_TYPE=wayland \
        XDG_STATE_HOME="$ARCHDOCK_RENDERING_STATE_ROOT/state" \
        dbus-run-session -- \
        timeout --kill-after=10s "${session_seconds}s" bash "$0"

    printf 'ArchDock.Rendering staged import smoke succeeded.\n'
}

if [[ "${ARCHDOCK_RENDERING_IMPORT_SESSION:-}" == '1' ]]; then
    run_private_session
else
    run_outer
fi
