#!/usr/bin/env bash
# Sourced by the existing disposable Plasma lifecycle harness. Each group owns
# one private session; this file never connects to the personal session.
set -euo pipefail

preset_variant_json() {
    # The reply travels on its own descriptor. A draft reply carries every
    # theme candidate and can exceed what the kernel allows one argument.
    python - 3<<<"$1" <<'PY'
import ast, json, os, re, sys
text = os.fdopen(3).read()
pattern = re.compile(r'''\s*(@[a-zA-Z0-9{}()]+|'(?:\\.|[^'\\])*'|"(?:\\.|[^"\\])*"|[-+]?(?:0x[0-9a-fA-F]+|[0-9]+(?:\.[0-9]*)?(?:[eE][-+]?[0-9]+)?)|[a-zA-Z][a-zA-Z0-9]*|[<>()\[\]{},:])''')
tokens = []
position = 0
while position < len(text):
    match = pattern.match(text, position)
    if not match:
        if text[position:].strip(): raise ValueError('invalid GVariant at ' + str(position))
        break
    tokens.append(match[1]); position = match.end()
index = 0
def take(expected=None):
    global index
    value = tokens[index]; index += 1
    if expected is not None and value != expected: raise ValueError((expected, value))
    return value
def parse():
    token = take()
    if token.startswith('@') or token in ('uint64', 'uint32', 'uint16', 'int64', 'int32', 'int16', 'byte', 'double', 'handle'):
        return parse()
    if token == '<':
        value = parse(); take('>'); return value
    if token == '{':
        result = {}
        while tokens[index] != '}':
            key = parse(); take(':'); result[key] = parse()
            if tokens[index] == ',': take(',')
            elif tokens[index] != '}': raise ValueError('missing dictionary separator')
        take('}'); return result
    if token in ('[', '('):
        end = ']' if token == '[' else ')'; result = []
        while tokens[index] != end:
            result.append(parse())
            if tokens[index] == ',': take(',')
            elif tokens[index] != end: raise ValueError('missing sequence separator')
        take(end); return result
    if token in ('true', 'false'): return token == 'true'
    if token.startswith(("'", '"')): return ast.literal_eval(token)
    return float(token) if any(c in token for c in '.eE') else int(token, 0) if token.startswith('0x') else int(token)
value = parse()
if index != len(tokens) or not isinstance(value, list) or len(value) != 1:
    raise ValueError('expected one D-Bus result')
print(json.dumps(value[0], sort_keys=True, separators=(',', ':')))
PY
}

preset_call() {
    local method="$1"; shift
    local reply
    reply="$(gdbus call --session --timeout=30 --dest org.archdock.ArchDock \
        --object-path /PresetAudition --method "org.archdock.PresetAudition.$method" "$@")"
    preset_variant_json "$reply"
}
preset_ok() {
    local reply
    reply="$(preset_call "$@")"
    jq -e '.success == true' <<<"$reply" >/dev/null || {
        printf 'Preset action %s failed: %s\n' "$1" "$(jq -c '{state,errorCode,panelId,temporary,committed}' <<<"$reply")" >&2
        if [[ -f "$(preset_journal_path)" ]] && [[ "$(jq -r '.record.hostKind' "$(preset_journal_path)")" == free-desktop ]]; then
            local pending_id pending_token
            pending_id="$(jq -r '.record.panelId' "$(preset_journal_path)")"
            pending_token="$(jq -r '.record.previewToken' "$(preset_journal_path)")"
            printf 'Remaining preview-owned free hosts after refusal: %s\n' \
                "$(free_host_match_count "$pending_id" "$pending_token")" >&2
        fi
        return 1;
    }
    printf '%s\n' "$reply"
}
preset_begin() {
    preset_ok beginPreview "{'kind': <'$1'>, 'presetId': <'$2'>, 'panelId': <'${4:-bottom}'>, 'newPanel': <$3>, 'useRecommendedIcons': <false>}"
}
preset_renderer() { preset_variant_json "$(panel_call panelRendererConfiguration "$1")"; }
preset_capture() {
    local id="$1" label="$2" request="$ARCHDOCK_TEST_LOG_DIR/preset-capture-request.json"
    local receipt="$ARCHDOCK_TEST_LOG_DIR/$label.json" attempt
    preset_renderer "$id" | jq --arg id "$id" --arg label "$label" \
        '{panel:$id,label:$label,style:.iconStyle,pedestal:.iconPedestalEnabled,speed:.animationSpeed}' >"$request.new"
    mv "$request.new" "$request"
    for ((attempt=0; attempt<100; ++attempt)); do
        python - "$ARCHDOCK_TEST_LOG_DIR/plasmashell.log" "$label" "$receipt" <<'PY_CAPTURE'
import json, sys
from pathlib import Path
log, label, receipt = sys.argv[1:]
for line in Path(log).read_text(errors="replace").splitlines():
    marker = "ArchDockPresetCapture "
    if marker not in line: continue
    try: value = json.loads(line.split(marker, 1)[1])
    except ValueError: continue
    if value.get("label") == label:
        Path(receipt).write_text(json.dumps(value, indent=2) + "\n")
        break
PY_CAPTURE
        if [[ -s "$receipt" ]]; then
            jq -e '.saved and .entries>0 and .authoritative and .width>0 and .height>0' "$receipt" >/dev/null
            [[ -s "$ARCHDOCK_TEST_LOG_DIR/$label.png" ]]
            return
        fi
        sleep 0.1
    done
    printf 'Native preset capture did not complete: %s\n' "$label" >&2; return 1
}

preset_require_equal() {
    [[ "$1" == "$2" ]] || { printf 'Preset matrix mismatch: %s\nexpected=%s\nactual=%s\n' "$3" "$1" "$2" >&2; return 1; }
}
preset_journal_path() {
    printf '%s/Arch Dock/Arch Dock/preset-preview-journal.json\n' "$XDG_DATA_HOME"
}
preset_wait_idle() {
    local attempt reply
    for ((attempt=0; attempt<100; ++attempt)); do
        reply="$(preset_call getStatus)"
        [[ "$(jq -r '.state' <<<"$reply")" == IDLE ]] && return
        sleep 0.1
    done
    printf 'Preview did not recover to IDLE: %s\n' "$reply" >&2; return 1
}
preset_no_orphans() {
    [[ ! -e "$(preset_journal_path)" ]] || { printf 'Preview journal remains.\n' >&2; return 1; }
    local count
    count="$(plasma_script "var count = 0; var all = panels().concat(desktops()); for (var i = 0; i < all.length; ++i) { var c = all[i]; c.currentConfigGroup = ['ArchDock']; if (String(c.readConfig('ownerToken', '')).indexOf('archdock-preview-') === 0) ++count; var ws = c.widgets(); for (var j = 0; j < ws.length; ++j) { var w = c.widgetById(ws[j].id); w.currentConfigGroup = ['General']; if (String(w.readConfig('ownerToken', '')).indexOf('archdock-preview-') === 0) ++count; } } print(count);" | gvariant_string)"
    preset_require_equal 0 "$count" 'preview ownership tokens after cleanup'
    # A kept trial panel owns its Plasma host; a kept trial bar has none.
    panel_registry_json | jq -e 'all(.[]; (.id | test("^(free|panel)-x[0-9a-f]{8}$") | not) or (.edgeHost == "bar" and (.nativeOwnershipToken // "") == "") or (.freeOwnershipToken // .nativeOwnershipToken | startswith("archdock-managed-")))' >/dev/null
}
preset_bar_ids() { panel_call barHostRecordsJson | gvariant_string | jq -c 'map(.id)'; }
preset_unrelated_unchanged() {
    require_unrelated_panel_unchanged "$PRESET_UNRELATED_ID" "$PRESET_UNRELATED_SNAPSHOT" "$1"
    preset_require_equal "$PRESET_FREE_SNAPSHOT" \
        "$(free_host_snapshot "$PRESET_FREE_DESKTOP" "$PRESET_FREE_APPLET")" "unrelated free applet: $1"
}
preset_host_snapshot() {
    printf '%s;%s\n' "$(native_panel_placement_snapshot "$1")" "$(native_panel_geometry_snapshot "$1")"
}
preset_crash_service() {
    # The service may have been started anew since it was remembered (an
    # earlier phase crashed it and D-Bus activated it again): crash the
    # process that owns the name now.
    local current_pid
    if current_pid="$(arch_dock_service_pid 2>/dev/null)" && [[ "$current_pid" =~ ^[0-9]+$ ]]; then
        ARCHDOCK_SESSION_ARCH_DOCK_PID="$current_pid"
    fi
    kill -KILL "$ARCHDOCK_SESSION_ARCH_DOCK_PID" 2>/dev/null || true
    wait "$ARCHDOCK_SESSION_ARCH_DOCK_PID" 2>/dev/null || true
    ARCHDOCK_SESSION_ARCH_DOCK_PID=''
    unload_kwin_script org.archdock.windowwatcher.runtime
    start_arch_dock "arch-dock-recovery-$1.log"
    preset_wait_idle
}

preset_existing_group() {
    local registry renderer host reply revision saved_id builtin_hash
    registry="$(panel_registry_json)"; renderer="$(preset_renderer bottom)"
    host="$(preset_host_snapshot "$PRESET_BOTTOM_HOST")"
    log_session_phase 'S1 existing owned panel Preview / Cancel'
    reply="$(preset_begin panel obsidian-glass-dock false)"
    jq -e '.state == "ACTIVE" and .temporary == false' <<<"$reply" >/dev/null
    preset_require_equal obsidian-glass "$(preset_renderer bottom | jq -r '.completeThemeId')" 'live preview theme'
    preset_require_equal "$registry" "$(panel_registry_json)" 'S1 no registry write'
    preset_ok cancel >/dev/null
    preset_require_equal "$renderer" "$(preset_renderer bottom)" 'S1 renderer restored'
    preset_require_equal "$host" "$(preset_host_snapshot "$PRESET_BOTTOM_HOST")" 'S1 host restored'
    preset_unrelated_unchanged S1

    log_session_phase 'S2 streamed placement / Revert'
    builtin_hash="$(sha256sum "$ARCHDOCK_PRESET_BUILTIN_ROOT/panels/obsidian-glass-dock.json")"
    preset_begin panel obsidian-glass-dock false >/dev/null
    preset_ok updateDraft "{'width': <640>}" >/dev/null
    [[ "$(preset_host_snapshot "$PRESET_BOTTOM_HOST")" != "$host" ]]
    preset_require_equal "$registry" "$(panel_registry_json)" 'S2 no registry write'
    reply="$(preset_ok saveAsCustomPreset 'Private panel snapshot')"
    saved_id="$(jq -r '.presetId' <<<"$reply")"
    [[ "$saved_id" == user-* ]]
    preset_ok revert >/dev/null
    preset_require_equal "$host" "$(preset_host_snapshot "$PRESET_BOTTOM_HOST")" 'S2 exact host rollback'
    preset_require_equal "$renderer" "$(preset_renderer bottom)" 'S2 renderer rollback'
    preset_unrelated_unchanged S2
    log_session_phase 'S10 reusable custom Panel Preset / immutable built-in'
    preset_begin panel "$saved_id" false >/dev/null
    preset_require_equal 640 "$(preset_renderer bottom | jq -r '.width')" 'S10 panel snapshot restored'
    preset_ok cancel >/dev/null
    preset_require_equal "$registry" "$(panel_registry_json)" 'S10 saved copy never activates itself'
    preset_require_equal "$builtin_hash" "$(sha256sum "$ARCHDOCK_PRESET_BUILTIN_ROOT/panels/obsidian-glass-dock.json")" 'S10 built-in bytes unchanged'

    log_session_phase 'S3 Apply exactly one revision'
    revision="$(panel_registry_value bottom settingsRevision)"
    preset_begin panel obsidian-glass-dock false >/dev/null
    preset_ok applyAsActive >/dev/null
    preset_require_equal "$((revision+1))" "$(panel_registry_value bottom settingsRevision)" 'S3 revision'
    preset_require_equal obsidian-glass-dock "$(panel_registry_json | jq -r '.[] | select(.id=="bottom") | .presetOrigin.panelPresetId')" 'S3 lineage'
    preset_require_equal IDLE "$(preset_call getStatus | jq -r '.state')" 'S3 idle'
    preset_unrelated_unchanged S3
    preset_no_orphans
}

preset_temporary_group() {
    local registry count reply id token record defaults theme_values theme_variant
    registry="$(panel_registry_json)"; count="$(panel_count)"
    defaults="$(preset_call defaultSelection)"
    log_session_phase 'S4 free-only incompatible host Preview / Cancel'
    reply="$(preset_begin panel circular-blue-ring false)"; id="$(jq -r '.panelId' <<<"$reply")"
    jq -e '.state=="ACTIVE" and .temporary==true' <<<"$reply" >/dev/null
    record="$(jq -c '.record' "$(preset_journal_path)")"; token="$(jq -r '.previewToken' <<<"$record")"
    preset_require_equal 1 "$(free_host_match_count "$id" "$token")" 'S4 one temporary free host'
    log_session_phase 'S4 theme customization targets the temporary free draft'
    jq -e '.editorProjection.themeCandidates["arc-platform-orange"].success==true' <<<"$reply" >/dev/null
    theme_values="$(jq -c '.editorProjection.themeCandidates["arc-platform-orange"].values' <<<"$reply")"
    jq -e 'has("completeThemeId") and (has("opacity")|not) and all(.[]; type=="string" or type=="number" or type=="boolean")' <<<"$theme_values" >/dev/null
    theme_variant="$(jq -r 'to_entries|map((.key|tojson)+": <"+(.value|tojson)+">")|"{"+join(", ")+"}"' <<<"$theme_values")"
    preset_ok updateDraft "$theme_variant" >/dev/null
    preset_require_equal arc-platform-orange "$(preset_renderer "$id" | jq -r '.completeThemeId')" 'S4 live temporary theme changed'
    preset_require_equal "$registry" "$(panel_registry_json)" 'S4 no registry write'
    preset_ok cancel >/dev/null
    preset_require_equal 0 "$(free_host_match_count "$id" "$token")" 'S4 removed host'
    preset_require_equal "$registry" "$(panel_registry_json)" 'S4 registry restored'
    preset_require_equal "$defaults" "$(preset_call defaultSelection)" 'S4 defaults unchanged'
    preset_no_orphans; preset_unrelated_unchanged S4

    log_session_phase 'S5 free preview converted to exactly one managed panel'
    reply="$(preset_begin panel circular-blue-ring false)"; id="$(jq -r '.panelId' <<<"$reply")"
    record="$(jq -c '.record' "$(preset_journal_path)")"; token="$(jq -r '.previewToken' <<<"$record")"
    preset_ok applyAsActive >/dev/null
    preset_require_equal "$(($(jq 'length' <<<"$registry")+1))" "$(panel_registry_json | jq 'length')" 'S5 one new record'
    preset_require_equal 0 "$(free_host_match_count "$id" "$token")" 'S5 old token gone'
    token="$(panel_registry_value "$id" freeOwnershipToken)"
    [[ "$token" == archdock-managed-* ]]
    preset_require_equal 1 "$(free_host_match_count "$id" "$token")" 'S5 one converted host'
    # The new record is revision 1; saving the place Plasma gave the panel makes it 2.
    preset_free_place_settled "$(panel_registry_value "$id" freeDesktopContainmentId)" "$(panel_registry_value "$id" freeDockAppletId)"
    [[ "$(panel_registry_value "$id" settingsRevision)" == [12] ]] || { printf 'S5 revision: %s\n' "$(panel_registry_value "$id" settingsRevision)" >&2; return 1; }
    preset_unrelated_unchanged S5; preset_no_orphans

    # A new edge panel is one of Arch Dock's own bars: nothing is made in
    # Plasma, and the bar host is given the trial bar until it is cancelled.
    log_session_phase 'S6 new edge preview is a bar / Cancel'
    registry="$(panel_registry_json)"
    reply="$(preset_begin panel obsidian-glass-dock true)"
    jq -e '.temporary==true and (.panelId|startswith("panel-x"))' <<<"$reply" >/dev/null
    id="$(jq -r '.panelId' <<<"$reply")"
    preset_require_equal "$count" "$(panel_count)" 'S6 nothing made in Plasma'
    preset_require_equal "[\"$id\"]" "$(preset_bar_ids)" 'S6 the trial bar listed for the bar host'
    preset_ok cancel >/dev/null
    preset_require_equal '[]' "$(preset_bar_ids)" 'S6 the trial bar gone'
    preset_require_equal "$count" "$(panel_count)" 'S6 still nothing in Plasma'
    preset_require_equal "$registry" "$(panel_registry_json)" 'S6 registry unchanged'
    preset_no_orphans; preset_unrelated_unchanged S6
}

preset_icons_group() {
    local registry renderer host before after saved_id package_digest
    registry="$(panel_registry_json)"; renderer="$(preset_renderer bottom)"
    host="$(preset_host_snapshot "$PRESET_BOTTOM_HOST")"
    log_session_phase 'S7 icon-only Preview / Cancel / Apply and reusable custom copy'
    preset_begin icon glass-tile false >/dev/null
    before="$(jq -cS 'del(.animationProfile,.iconStyle,.iconThemeId,.themeId,.iconStyleDefinition,.iconGlobalDefaults,.iconAnimation,.animationTrigger,.animationSpeed,.animationIntensity,.magnificationRadius,.magnificationFalloff,.presetOrigin,.settingsRevision,.iconShape,.iconDiameter,.iconLogoSize,.iconOutlineWidth,.iconBodyColor,.iconOutlineColor,.iconGlowColor,.iconPedestalEnabled,.iconPedestalHeight,.iconPedestalColor,.iconTilesEnabled,.iconTileMode,.iconTileColor,.iconTileOpacity,.iconTileBorderColor,.iconTileBorderWidth,.iconTileTexture,.iconTileThickness,.iconTileIconOffsetX,.iconTileIconOffsetY,.iconTileIconScale,.iconTileBevel,.iconTileMaterial,.iconTileElevation,.iconTileForm)' <<<"$renderer")"
    after="$(preset_renderer bottom | jq -cS 'del(.animationProfile,.iconStyle,.iconThemeId,.themeId,.iconStyleDefinition,.iconGlobalDefaults,.iconAnimation,.animationTrigger,.animationSpeed,.animationIntensity,.magnificationRadius,.magnificationFalloff,.presetOrigin,.settingsRevision,.iconShape,.iconDiameter,.iconLogoSize,.iconOutlineWidth,.iconBodyColor,.iconOutlineColor,.iconGlowColor,.iconPedestalEnabled,.iconPedestalHeight,.iconPedestalColor,.iconTilesEnabled,.iconTileMode,.iconTileColor,.iconTileOpacity,.iconTileBorderColor,.iconTileBorderWidth,.iconTileTexture,.iconTileThickness,.iconTileIconOffsetX,.iconTileIconOffsetY,.iconTileIconScale,.iconTileBevel,.iconTileMaterial,.iconTileElevation,.iconTileForm)')"
    preset_require_equal "$before" "$after" 'S7 preview preserves all panel values'
    preset_require_equal "$host" "$(preset_host_snapshot "$PRESET_BOTTOM_HOST")" 'S7 host unchanged'
    preset_require_equal "$registry" "$(panel_registry_json)" 'S7 preview no registry write'
    preset_ok cancel >/dev/null
    preset_require_equal "$renderer" "$(preset_renderer bottom)" 'S7 Cancel exact renderer'
    preset_begin icon glass-tile false >/dev/null
    package_digest="$(sha256sum "$ARCHDOCK_PRESET_BUILTIN_ROOT/icons/glass-tile.json")"
    preset_ok updateDraft "{'animationSpeed': <1.4>}" >/dev/null
    saved_id="$(preset_ok saveAsCustomPreset 'Matrix custom icons' | jq -r '.presetId')"
    [[ "$saved_id" == user-* ]]
    preset_require_equal "$package_digest" "$(sha256sum "$ARCHDOCK_PRESET_BUILTIN_ROOT/icons/glass-tile.json")" 'S7 immutable built-in bytes'
    preset_require_equal "$registry" "$(panel_registry_json)" 'S7 custom save does not Apply'
    preset_ok cancel >/dev/null
    preset_begin icon "$saved_id" false >/dev/null
    preset_require_equal 1.4 "$(preset_renderer bottom | jq -r '.animationSpeed')" 'S7 saved snapshot reusable'
    preset_ok restoreBuiltInDefaults >/dev/null
    preset_require_equal glass-tile "$(preset_call getStatus | jq -r '.presetId')" 'S7 Restore built-in lineage'
    preset_ok applyAsActive >/dev/null
    before="$(jq -cS 'map(del(.animationProfile,.iconStyle,.iconThemeId,.themeId,.iconStyleDefinition,.iconGlobalDefaults,.iconAnimation,.animationTrigger,.animationSpeed,.animationIntensity,.magnificationRadius,.magnificationFalloff,.presetOrigin,.settingsRevision,.iconShape,.iconDiameter,.iconLogoSize,.iconOutlineWidth,.iconBodyColor,.iconOutlineColor,.iconGlowColor,.iconPedestalEnabled,.iconPedestalHeight,.iconPedestalColor,.iconTilesEnabled,.iconTileMode,.iconTileColor,.iconTileOpacity,.iconTileBorderColor,.iconTileBorderWidth,.iconTileTexture,.iconTileThickness,.iconTileIconOffsetX,.iconTileIconOffsetY,.iconTileIconScale,.iconTileBevel,.iconTileMaterial,.iconTileElevation,.iconTileForm))' <<<"$registry")"
    after="$(panel_registry_json | jq -cS 'map(del(.animationProfile,.iconStyle,.iconThemeId,.themeId,.iconStyleDefinition,.iconGlobalDefaults,.iconAnimation,.animationTrigger,.animationSpeed,.animationIntensity,.magnificationRadius,.magnificationFalloff,.presetOrigin,.settingsRevision,.iconShape,.iconDiameter,.iconLogoSize,.iconOutlineWidth,.iconBodyColor,.iconOutlineColor,.iconGlowColor,.iconPedestalEnabled,.iconPedestalHeight,.iconPedestalColor,.iconTilesEnabled,.iconTileMode,.iconTileColor,.iconTileOpacity,.iconTileBorderColor,.iconTileBorderWidth,.iconTileTexture,.iconTileThickness,.iconTileIconOffsetX,.iconTileIconOffsetY,.iconTileIconScale,.iconTileBevel,.iconTileMaterial,.iconTileElevation,.iconTileForm))')"
    preset_require_equal "$before" "$after" 'S7 Apply preserves all panel values'
    preset_require_equal "$(($(jq -r '.[] | select(.id=="bottom") | .settingsRevision' <<<"$registry")+1))" \
        "$(panel_registry_value bottom settingsRevision)" 'S7 one icon Apply revision'
    panel_registry_json | jq -e 'first(.[] | select(.id=="bottom")) | .iconThemeId==.iconStyle and .presetOrigin.iconPresetId=="glass-tile"' >/dev/null
    preset_require_equal "$host" "$(preset_host_snapshot "$PRESET_BOTTOM_HOST")" 'S7 Apply host unchanged'
    preset_unrelated_unchanged S7; preset_no_orphans

    # Every icon preset may change its bounded
    # appearance block; geometry, content, iconSize, spacing, per-entry
    # overrides and ownership remain protected by the full-record projection.
    local id preset definition expected saved revision defaults_file copy_file
    local protected baseline builtins before_values target_values new_id reply
    reply="$(preset_variant_json "$(panel_call createFreePanel)")"
    jq -e '.success and .ownershipVerified' <<<"$reply" >/dev/null
    id="$(jq -r '.panelId' <<<"$reply")"
    # Its saved place counts as a change of the panel, so nothing is changed
    # before that: a change made on the older settings is refused.
    preset_free_place_settled "$(panel_registry_value "$id" freeDesktopContainmentId)" "$(panel_registry_value "$id" freeDockAppletId)"
    revision="$(panel_registry_value "$id" settingsRevision)"
    reply="$(panel_call applyPanelSettingsTransaction "$id" "uint64 $revision" \
        "{'type': <'launcher'>, 'layout': <'circular'>, 'layoutRadius': <150>, 'iconSize': <52>, 'spacing': <9>}" '{}')"
    [[ "$reply" == *"'success': <true>"* ]] || { printf '%s\n' "$reply" >&2; return 1; }
    require_true_reply "$(panel_call pinPanelUrls "$id" "['file:///usr/share/applications/firefox.desktop', 'file:///usr/share/applications/org.kde.dolphin.desktop', 'file:///usr/share/applications/org.kde.kate.desktop']")"
    # The pictures compare what each action leaves drawn. An icon animation
    # that runs by itself (Slow turn turns its icons all the time) would be
    # caught at a different moment in every picture, so the group takes them
    # with reduced motion, which holds such an animation still; the projected
    # motion profile is still checked for every preset.
    revision="$(panel_registry_value "$id" settingsRevision)"
    reply="$(panel_call applyPanelSettingsTransaction "$id" "uint64 $revision" '{}' "{'reducedMotion': <true>}")"
    [[ "$reply" == *"'success': <true>"* ]] || { printf '%s\n' "$reply" >&2; return 1; }
    preset_free_place_settled "$(panel_registry_value "$id" freeDesktopContainmentId)" "$(panel_registry_value "$id" freeDockAppletId)"
    builtins="$(find "$ARCHDOCK_PRESET_BUILTIN_ROOT/icons" -type f -name '*.json' -print0 | sort -z | xargs -0 sha256sum)"
    defaults_file="$XDG_DATA_HOME/Arch Dock/Arch Dock/presets/defaults.json"
    local index=0 selection='.presets[0:5][]'
    case "$ARCHDOCK_PRESET_MATRIX_GROUP" in
        icons-middle) selection='.presets[5:10][]' ;;
        icons-last) selection='.presets[10:15][]' ;;
    esac
    for preset in $(jq -r "$selection" "$ARCHDOCK_PRESET_BUILTIN_ROOT/icons/builtin-icon-presets.json"); do
        log_session_phase "ADREP-TASK-005 icon preset $preset seven actions"
        definition="$ARCHDOCK_PRESET_BUILTIN_ROOT/icons/$preset.json"
        expected="$(jq -r '.icon.iconStyleId' "$definition")"
        baseline="$(preset_renderer "$id")"; registry="$(panel_registry_json)"
        protected="$(jq -cS 'del(.animationProfile,.iconStyle,.iconThemeId,.themeId,.iconStyleDefinition,.iconGlobalDefaults,.iconAnimation,.animationTrigger,.animationSpeed,.animationIntensity,.magnificationRadius,.magnificationFalloff,.presetOrigin,.settingsRevision,.iconShape,.iconDiameter,.iconLogoSize,.iconOutlineWidth,.iconBodyColor,.iconOutlineColor,.iconGlowColor,.iconPedestalEnabled,.iconPedestalHeight,.iconPedestalColor,.iconTilesEnabled,.iconTileMode,.iconTileColor,.iconTileOpacity,.iconTileBorderColor,.iconTileBorderWidth,.iconTileTexture,.iconTileThickness,.iconTileIconOffsetX,.iconTileIconOffsetY,.iconTileIconScale,.iconTileBevel,.iconTileMaterial,.iconTileElevation,.iconTileForm)' <<<"$baseline")"
        preset_begin icon "$preset" false "$id" >/dev/null
        preset_require_equal "$expected" "$(preset_renderer "$id" | jq -r '.iconStyle')" "$preset preview style"
        preset_require_equal "$(jq -r '.icon.motion.profileId' "$definition")" \
            "$(preset_renderer "$id" | jq -r '.animationProfile.id')" "$preset projected motion profile"
        preset_require_equal "$registry" "$(panel_registry_json)" "$preset preview no durable write"
        preset_require_equal "$protected" "$(preset_renderer "$id" | jq -cS 'del(.animationProfile,.iconStyle,.iconThemeId,.themeId,.iconStyleDefinition,.iconGlobalDefaults,.iconAnimation,.animationTrigger,.animationSpeed,.animationIntensity,.magnificationRadius,.magnificationFalloff,.presetOrigin,.settingsRevision,.iconShape,.iconDiameter,.iconLogoSize,.iconOutlineWidth,.iconBodyColor,.iconOutlineColor,.iconGlowColor,.iconPedestalEnabled,.iconPedestalHeight,.iconPedestalColor,.iconTilesEnabled,.iconTileMode,.iconTileColor,.iconTileOpacity,.iconTileBorderColor,.iconTileBorderWidth,.iconTileTexture,.iconTileThickness,.iconTileIconOffsetX,.iconTileIconOffsetY,.iconTileIconScale,.iconTileBevel,.iconTileMaterial,.iconTileElevation,.iconTileForm)')" "$preset preview icon-only scope"
        preset_capture "$id" "$preset-preview"
        target_values="$(preset_renderer "$id" | jq -cS 'del(.settingsRevision)')"
        preset_ok cancel >/dev/null
        preset_require_equal "$baseline" "$(preset_renderer "$id")" "$preset Cancel exact"
        preset_capture "$id" "$preset-cancel"
        preset_begin icon "$preset" false "$id" >/dev/null
        preset_ok revert >/dev/null
        preset_require_equal "$baseline" "$(preset_renderer "$id")" "$preset Revert exact"
        preset_capture "$id" "$preset-revert"
        preset_begin icon "$preset" false "$id" >/dev/null
        preset_ok updateDraft "{'animationSpeed': <1.4>}" >/dev/null
        saved="$(preset_ok saveAsCustomPreset "Matrix $preset" | jq -r '.presetId')"
        [[ "$saved" == user-* ]]
        copy_file="$XDG_DATA_HOME/Arch Dock/Arch Dock/presets/icons/$saved.json"
        [[ -f "$copy_file" ]]
        jq -e --arg p "$preset" '.identity.builtIn==false and .identity.derivedFromPresetId==$p and .icon.motion.animationSpeed==1.4 and (.icon.parameters|length)==25 and (.icon.parameters|has("iconTileForm"))' "$copy_file" >/dev/null
        preset_ok restoreBuiltInDefaults >/dev/null
        preset_require_equal "$target_values" "$(preset_renderer "$id" | jq -cS 'del(.settingsRevision)')" "$preset Restore exact built-in"
        preset_capture "$id" "$preset-restore"
        revision="$(panel_registry_value "$id" settingsRevision)"
        preset_ok applyAsActive >/dev/null
        preset_require_equal "$((revision+1))" "$(panel_registry_value "$id" settingsRevision)" "$preset Apply one revision"
        preset_require_equal "$preset" "$(panel_registry_record_snapshot "$id" | jq -r '.presetOrigin.iconPresetId')" "$preset durable origin"
        preset_require_equal "$protected" "$(preset_renderer "$id" | jq -cS 'del(.animationProfile,.iconStyle,.iconThemeId,.themeId,.iconStyleDefinition,.iconGlobalDefaults,.iconAnimation,.animationTrigger,.animationSpeed,.animationIntensity,.magnificationRadius,.magnificationFalloff,.presetOrigin,.settingsRevision,.iconShape,.iconDiameter,.iconLogoSize,.iconOutlineWidth,.iconBodyColor,.iconOutlineColor,.iconGlowColor,.iconPedestalEnabled,.iconPedestalHeight,.iconPedestalColor,.iconTilesEnabled,.iconTileMode,.iconTileColor,.iconTileOpacity,.iconTileBorderColor,.iconTileBorderWidth,.iconTileTexture,.iconTileThickness,.iconTileIconOffsetX,.iconTileIconOffsetY,.iconTileIconScale,.iconTileBevel,.iconTileMaterial,.iconTileElevation,.iconTileForm)')" "$preset Apply icon-only scope"
        preset_capture "$id" "$preset-apply"
        preset_begin icon "$saved" false "$id" >/dev/null
        preset_require_equal 1.4 "$(preset_renderer "$id" | jq -r '.animationSpeed')" "$preset My copy reusable"
        preset_ok applyAsActive >/dev/null
        preset_require_equal "$saved" "$(panel_registry_record_snapshot "$id" | jq -r '.presetOrigin.iconPresetId')" "$preset My copy durable"
        preset_capture "$id" "$preset-my-copy"
        registry="$(panel_registry_json)"
        preset_ok setAsDefault icon "$preset" false >/dev/null
        preset_require_equal "$preset" "$(jq -r '.iconPresetId' "$defaults_file")" "$preset default durable"
        preset_require_equal "$registry" "$(panel_registry_json)" "$preset default preserves existing panels"
        reply="$(preset_variant_json "$(panel_call createFreePanel)")"
        jq -e '.success and .ownershipVerified' <<<"$reply" >/dev/null
        new_id="$(jq -r '.panelId' <<<"$reply")"
        preset_require_equal "$preset" "$(panel_registry_record_snapshot "$new_id" | jq -r '.presetOrigin.iconPresetId')" "$preset default used by new panel"
        preset_free_place_settled "$(panel_registry_value "$new_id" freeDesktopContainmentId)" "$(panel_registry_value "$new_id" freeDockAppletId)"
        apply_panel_settings "$new_id" "{'type': <'launcher'>}" "$preset default capture content"
        require_true_reply "$(panel_call pinPanelUrls "$new_id" "['file:///usr/share/applications/firefox.desktop', 'file:///usr/share/applications/org.kde.dolphin.desktop', 'file:///usr/share/applications/org.kde.kate.desktop']")"
        preset_capture "$new_id" "$preset-default"
        panel_call removePanel "$new_id" >/dev/null
        preset_ok setAsDefault icon "$preset" true >/dev/null
        preset_require_equal '' "$(jq -r '.iconPresetId' "$defaults_file")" "$preset default removed"
        preset_unrelated_unchanged "$preset"; preset_no_orphans
        python - "$ARCHDOCK_TEST_LOG_DIR" "$preset" <<'PY_PIXELS'
from pathlib import Path
from PySide6.QtGui import QImage
import sys
root, preset = Path(sys.argv[1]), sys.argv[2]
for left, right in (("cancel", "revert"), ("preview", "restore"), ("restore", "apply")):
    first = QImage(str(root / (preset + "-" + left + ".png")))
    second = QImage(str(root / (preset + "-" + right + ".png")))
    assert not first.isNull() and first == second, (preset, left, right, "native pixels differ")
print(preset, "Cancel/Revert, Preview/Restore and Restore/Apply native pixels identical")
PY_PIXELS
        printf '%s\tPASS seven actions; durable My copy %s\n' "$preset" "$saved" >>"$ARCHDOCK_TEST_LOG_DIR/icon-actions.log"
        ((++index))
    done
    preset_require_equal 5 "$index" 'five presets in the bounded group'
    preset_require_equal "$builtins" "$(find "$ARCHDOCK_PRESET_BUILTIN_ROOT/icons" -type f -name '*.json' -print0 | sort -z | xargs -0 sha256sum)" 'all built-in bytes immutable'
    panel_call removePanel "$id" >/dev/null
}

preset_recovery_group() {
    local registry host reply record id token managed journal desktop applet state
    registry="$(panel_registry_json)"; host="$(preset_host_snapshot "$PRESET_BOTTOM_HOST")"
    log_session_phase 'S8 service crash during temporary free preview'
    reply="$(preset_begin panel circular-blue-ring false)"; id="$(jq -r '.panelId' <<<"$reply")"
    token="$(jq -r '.record.previewToken' "$(preset_journal_path)")"
    preset_crash_service free
    preset_require_equal 0 "$(free_host_match_count "$id" "$token")" 'S8 crashed free host removed'
    preset_require_equal "$registry" "$(panel_registry_json)" 'S8 free crash no commit'
    preset_no_orphans; preset_unrelated_unchanged S8-free

    log_session_phase 'S8 service crash during existing placement preview'
    preset_begin panel obsidian-glass-dock false >/dev/null
    preset_ok updateDraft "{'width': <640>}" >/dev/null
    preset_crash_service placement
    preset_require_equal "$host" "$(preset_host_snapshot "$PRESET_BOTTOM_HOST")" 'S8 placement restored'
    preset_require_equal "$registry" "$(panel_registry_json)" 'S8 placement no commit'
    preset_no_orphans; preset_unrelated_unchanged S8-placement

    log_session_phase 'S8 conversion-before-adoption crash window'
    preset_begin panel circular-blue-ring false >/dev/null
    journal="$(preset_journal_path)"; record="$(jq -c '.record' "$journal")"
    id="$(jq -r '.panelId' <<<"$record")"; token="$(jq -r '.previewToken' <<<"$record")"
    desktop="$(jq -r '.containmentId' <<<"$record")"; applet="$(jq -r '.appletId' <<<"$record")"
    managed="archdock-managed-$(cat /proc/sys/kernel/random/uuid)"
    # This fixture reproduces the durable CONVERTING record and native token
    # write, then kills the service before registry adoption.
    python - "$journal" "$managed" <<'PY'
import json, os, sys
path, token = sys.argv[1:]
with open(path) as f: data = json.load(f)
data['record']['phase'] = 'CONVERTING'; data['record']['managedToken'] = token
with open(path + '.fixture', 'w') as f: json.dump(data, f)
os.chmod(path + '.fixture', 0o600); os.replace(path + '.fixture', path)
PY
    reply="$(plasma_script "var d = desktopById($desktop); var w = d ? d.widgetById($applet) : null; if (!w || w.type !== 'org.archdock.dock') { print(0); } else { w.currentConfigGroup = ['General']; if (String(w.readConfig('panelId', '')) !== '$id' || String(w.readConfig('ownerToken', '')) !== '$token') { print(0); } else { w.writeConfig('ownerToken', '$managed'); w.reloadConfig(); print(String(w.readConfig('ownerToken', '')) === '$managed' ? 1 : 0); } }" | gvariant_string)"
    preset_require_equal 1 "$reply" 'S8 fixture verified conversion'
    preset_crash_service conversion
    preset_require_equal 0 "$(free_host_match_count "$id" "$managed")" 'S8 converted unadopted host removed'
    preset_require_equal "$registry" "$(panel_registry_json)" 'S8 conversion no silent adoption'
    preset_no_orphans; preset_unrelated_unchanged S8-conversion

    log_session_phase 'S9 PlasmaShell interruption during temporary preview'
    preset_begin panel circular-blue-ring false >/dev/null
    restart_plasmashell
    wait_for_native_panel_screen "$PRESET_UNRELATED_ID" 0
    for ((attempt=0; attempt<100; ++attempt)); do
        state="$(preset_call getStatus | jq -r '.state')"
        [[ "$state" == IDLE || "$state" == BLOCKED ]] && break
        sleep 0.1
    done
    if [[ "$state" == BLOCKED ]]; then
        [[ -f "$(preset_journal_path)" ]]
        preset_ok recoverInterruptedPreview >/dev/null
    fi
    preset_wait_idle
    preset_require_equal "$registry" "$(panel_registry_json)" 'S9 no silent commit'
    preset_no_orphans; preset_unrelated_unchanged S9
}

preset_defaults_group() {
    local registry id reply desktop applet geometry renderer
    registry="$(panel_registry_json)"
    log_session_phase 'S11 defaults affect only new instances'
    preset_ok setAsDefault panel obsidian-glass-dock false >/dev/null
    preset_ok setAsDefault icon glass-tile false >/dev/null
    preset_require_equal "$registry" "$(panel_registry_json)" 'S11 selecting defaults preserves existing records'
    id="$(panel_call createNativePanel top launcher | gvariant_string)"
    [[ -n "$id" ]]
    preset_require_equal "$registry" "$(panel_registry_json | jq -c --arg id "$id" '[.[] | select(.id!=$id)]')" 'S11 creation preserves all earlier records'
    reply="$(panel_registry_record_snapshot "$id")"
    jq -e '.presetOrigin.panelPresetId=="obsidian-glass-dock" and .presetOrigin.iconPresetId=="glass-tile"' <<<"$reply" >/dev/null
    registry="$(panel_registry_json)"
    reply="$(panel_call createFreePanel)"; reply="$(preset_variant_json "$reply")"
    jq -e '.success==true and .ownershipVerified==true' <<<"$reply" >/dev/null
    id="$(jq -r '.panelId' <<<"$reply")"
    preset_require_equal "$registry" "$(panel_registry_json | jq -c --arg id "$id" '[.[] | select(.id!=$id)]')" 'S11 free creation preserves all earlier records'
    panel_registry_record_snapshot "$id" | jq -e '.presetOrigin.panelPresetId=="obsidian-glass-dock" and .presetOrigin.iconPresetId=="glass-tile"' >/dev/null
    desktop="$(panel_registry_value "$id" freeDesktopContainmentId)"
    applet="$(panel_registry_value "$id" freeDockAppletId)"
    wait_for_free_host_snapshot_stable "$desktop" "$applet" default >/dev/null
    # A plain Plasma panel at the top reserves room: Plasma's widget area then
    # starts below it, while Plasma reports a widget's place on the screen.
    # A preview's end and a recovery put the free panel back exactly where it
    # stood, not lower by the top panel's depth.
    local top_panel
    top_panel="$(plasma_script "var p = new Panel; p.location = 'top'; p.height = 66; print(p.id);" | gvariant_string)"
    [[ "$top_panel" =~ ^[0-9]+$ ]] || { printf 'S12 top panel not made: %s\n' "$top_panel" >&2; return 1; }
    preset_free_place_settled "$desktop" "$applet" \
        || { printf 'S12 the free panel did not settle under the top panel\n' >&2; return 1; }
    registry="$(panel_registry_json)"; renderer="$(preset_renderer "$id")"
    geometry="$(preset_free_geometry "$desktop" "$applet")"
    log_session_phase 'S12 existing free layout / inactive edit refusal / exact Cancel'
    preset_ok beginPreview "{'kind': <'panel'>, 'presetId': <'obsidian-glass-dock'>, 'panelId': <'$id'>, 'newPanel': <false>, 'useRecommendedIcons': <false>}" >/dev/null
    reply="$(preset_call updateDraft "{'layoutRadius': <181>}")"
    jq -e '.success==false and .errorCode=="unavailable-panel-field" and .state=="ACTIVE"' <<<"$reply" >/dev/null
    preset_ok cancel >/dev/null
    preset_ok beginPreview "{'kind': <'panel'>, 'presetId': <'circular-blue-ring'>, 'panelId': <'$id'>, 'newPanel': <false>, 'useRecommendedIcons': <false>}" >/dev/null
    # A baked platform draws no procedural surface, so its Theme is a refused
    # edit. Appearance > Shape, drawn by nothing, is no editor field any more
    #. Opacity is not such a field: every renderer
    # applies it, so it is no longer a refused edit.
    reply="$(preset_call updateDraft "{'appearance': <'neon'>}")"
    jq -e '.success==false and .errorCode=="unavailable-panel-field" and .state=="ACTIVE"' <<<"$reply" >/dev/null
    preset_ok updateDraft "{'layoutRadius': <240>}" >/dev/null
    preset_free_geometry_leaves "$desktop" "$applet" "$geometry" 'S12 preview'
    wait_for_free_host_snapshot_stable "$desktop" "$applet" preview >/dev/null
    preset_require_equal "$registry" "$(panel_registry_json)" 'S12 no durable preview write'
    preset_ok cancel >/dev/null
    wait_for_free_host_snapshot_stable "$desktop" "$applet" rollback >/dev/null
    preset_require_equal "$geometry" "$(preset_free_geometry "$desktop" "$applet")" 'S12 exact free geometry restored'
    preset_require_equal "$renderer" "$(preset_renderer "$id")" 'S12 free renderer restored'
    preset_require_equal "$registry" "$(panel_registry_json)" 'S12 free registry restored'
    log_session_phase 'S12 existing free service interruption / exact recovery'
    preset_ok beginPreview "{'kind': <'panel'>, 'presetId': <'circular-blue-ring'>, 'panelId': <'$id'>, 'newPanel': <false>, 'useRecommendedIcons': <false>}" >/dev/null
    preset_ok updateDraft "{'layoutRadius': <240>}" >/dev/null
    preset_free_geometry_leaves "$desktop" "$applet" "$geometry" 'S12 preview before the crash'
    wait_for_free_host_snapshot_stable "$desktop" "$applet" crash >/dev/null
    preset_crash_service existing-free
    wait_for_free_host_snapshot_stable "$desktop" "$applet" recovery >/dev/null
    preset_require_equal "$geometry" "$(preset_free_geometry "$desktop" "$applet")" 'S12 exact free crash recovery'
    preset_require_equal "$registry" "$(panel_registry_json)" 'S12 recovery never commits'
    plasma_script "var p = panelById($top_panel); if (p) p.remove(); print('removed');" >/dev/null
    preset_free_place_settled "$desktop" "$applet" \
        || { printf 'S12 the free panel did not settle after the top panel went\n' >&2; return 1; }
    # Desktop 3D editing is an audition of the panel itself.
    log_session_phase 'S13 desktop 3D edit / exact Cancel / single Apply / interruption recovery'
    local revision applied
    revision="$(panel_registry_value "$id" settingsRevision)"
    reply="$(panel_call applyPanelSettingsTransaction "$id" "uint64 $revision" \
        "{'layout': <'ring'>, 'panelThemeId': <'ring-platform-blue'>, 'completeThemeId': <'ring-platform-blue'>, 'rendererTier': <'true3d'>}" '{}')"
    [[ "$reply" == *"'success': <true>"* ]] || { printf 'S13 3D setup failed: %s\n' "$reply" >&2; return 1; }
    wait_for_free_host_snapshot_stable "$desktop" "$applet" scene3d >/dev/null
    # The 3D look has another size, and with it another recorded place.
    preset_free_place_settled "$desktop" "$applet" \
        || { printf 'S13 the free panel did not settle with its 3D look\n' >&2; return 1; }
    registry="$(panel_registry_json)"; renderer="$(preset_renderer "$id")"
    jq -e '.effectiveRendererTier=="true3d" and .sceneEditActive==false' <<<"$renderer" >/dev/null
    reply="$(panel_call updateSceneEditDraft "$id" "{'scene3DRoll': <30.0>}")"
    [[ "$reply" == *"scene-edit-not-active"* ]] || { printf 'S13 edit outside a session: %s\n' "$reply" >&2; return 1; }
    preset_ok beginPreview "{'kind': <'scene3d'>, 'panelId': <'$id'>}" >/dev/null
    preset_renderer "$id" | jq -e '.sceneEditActive==true and .completeThemeId=="ring-platform-blue"' >/dev/null
    reply="$(panel_call updateSceneEditDraft "$id" "{'scene3DRoll': <30.0>, 'scene3DScale': <0.8>}")"
    [[ "$reply" == *"'success': <true>"* ]] || { printf 'S13 gizmo draft refused: %s\n' "$reply" >&2; return 1; }
    preset_renderer "$id" | jq -e '.scene3DRoll==30 and .scene3DScale==0.8 and .sceneEditActive==true' >/dev/null
    reply="$(panel_call updateSceneEditDraft "$id" "{'scene3DPositionX': <0.25>}")"
    [[ "$reply" == *"'success': <true>"* ]]
    preset_renderer "$id" | jq -e '.scene3DRoll==30 and .scene3DPositionX==0.25' >/dev/null
    reply="$(panel_call updateSceneEditDraft "$id" "{'layout': <'vertical'>}")"
    [[ "$reply" == *"unavailable-scene-edit-field"* ]] || { printf 'S13 non-3D edit accepted: %s\n' "$reply" >&2; return 1; }
    preset_require_equal "$registry" "$(panel_registry_json)" 'S13 no durable desktop-edit write'
    preset_ok cancel >/dev/null
    preset_require_equal "$registry" "$(panel_registry_json)" 'S13 Cancel keeps the saved panel'
    preset_require_equal "$renderer" "$(preset_renderer "$id")" 'S13 Cancel restores the drawn panel'
    preset_ok beginPreview "{'kind': <'scene3d'>, 'panelId': <'$id'>}" >/dev/null
    reply="$(panel_call updateSceneEditDraft "$id" "{'scene3DRoll': <20.0>}")"
    [[ "$reply" == *"'success': <true>"* ]]
    preset_ok applyAsActive >/dev/null
    panel_registry_record_snapshot "$id" | jq -e '.scene3DRoll==20 and .completeThemeId=="ring-platform-blue"' >/dev/null
    preset_renderer "$id" | jq -e '.sceneEditActive==false and .scene3DRoll==20' >/dev/null
    preset_free_place_settled "$desktop" "$applet" \
        || { printf 'S13 the free panel did not settle after Apply\n' >&2; return 1; }
    applied="$(panel_registry_json)"
    preset_ok beginPreview "{'kind': <'scene3d'>, 'panelId': <'$id'>}" >/dev/null
    reply="$(panel_call updateSceneEditDraft "$id" "{'scene3DRoll': <45.0>}")"
    [[ "$reply" == *"'success': <true>"* ]]
    wait_for_free_host_snapshot_stable "$desktop" "$applet" scene3d-crash >/dev/null
    preset_crash_service scene3d-edit
    wait_for_free_host_snapshot_stable "$desktop" "$applet" scene3d-recovery >/dev/null
    preset_require_equal "$applied" "$(panel_registry_json)" 'S13 an interrupted edit never commits'
    preset_renderer "$id" | jq -e '.sceneEditActive==false and .scene3DRoll==20' >/dev/null
    preset_ok setAsDefault panel obsidian-glass-dock true >/dev/null
    log_session_phase 'S11 independent Icon Preset defaults / new native and free instances'
    registry="$(panel_registry_json)"
    # The left edge: Plasma's own panel stands on the right one.
    id="$(panel_call createNativePanel left launcher | gvariant_string)"
    [[ -n "$id" ]]
    preset_require_equal "$registry" "$(panel_registry_json | jq -c --arg id "$id" '[.[] | select(.id!=$id)]')" 'S11 icon-only native creation preserves earlier records'
    panel_registry_record_snapshot "$id" | jq -e '.presetOrigin.iconPresetId=="glass-tile" and (.presetOrigin.panelPresetId // "")==""' >/dev/null
    registry="$(panel_registry_json)"
    reply="$(panel_call createFreePanel)"; reply="$(preset_variant_json "$reply")"
    jq -e '.success==true and .ownershipVerified==true' <<<"$reply" >/dev/null
    id="$(jq -r '.panelId' <<<"$reply")"
    preset_require_equal "$registry" "$(panel_registry_json | jq -c --arg id "$id" '[.[] | select(.id!=$id)]')" 'S11 icon-only free creation preserves earlier records'
    panel_registry_record_snapshot "$id" | jq -e '.presetOrigin.iconPresetId=="glass-tile" and (.presetOrigin.panelPresetId // "")==""' >/dev/null
    preset_ok setAsDefault icon glass-tile true >/dev/null
    preset_unrelated_unchanged S11; preset_no_orphans
}

# Waits until a free panel's place and the panels' list hold still (Plasma's
# desktop eases its widgets to a changed widget area) and the panel's record
# holds that place: Arch Dock reads where Plasma put a new free panel a few
# seconds after it was made.
preset_free_place_settled() {
    local previous='' place records current attempt same=0
    for ((attempt = 0; attempt < 250; ++attempt)); do
        place="$(preset_free_geometry "$1" "$2")"; records="$(panel_registry_json)"; current="$place|$records"
        if [[ "$current" == "$previous" ]]; then ((same += 1)); else same=0; previous="$current"; fi
        ((same >= 8)) && jq -e --arg applet "$2" --argjson place "$place" \
            'any(.[]; (.freeDockAppletId | tostring) == $applet and .x == ($place.x | round) and .y == ($place.y | round))' \
            <<<"$records" >/dev/null && return 0
        sleep 0.1
    done
    printf 'Free panel widget %s did not settle, or its place was not saved: %s, saved %s\n' "$2" "$place" \
        "$(jq -c --arg applet "$2" '[.[] | select((.freeDockAppletId | tostring) == $applet) | {x, y}]' <<<"$records")" >&2
    return 1
}
# A previewed free panel has its new size once its widget has drawn the look,
# which a slow machine takes longer for than the panel is watched for changes.
preset_free_geometry_leaves() {
    local desktop="$1" applet="$2" before="$3" phase="$4" attempt
    for ((attempt = 0; attempt < 150; ++attempt)); do
        [[ "$(preset_free_geometry "$desktop" "$applet")" != "$before" ]] && return 0
        sleep 0.1
    done
    printf '%s: the free panel keeps the size and place it had: %s\n' "$phase" "$before" >&2
    return 1
}
preset_free_geometry() {
    plasma_script "var d=desktopById($1); var w=d ? d.widgetById($2) : null; if (!w) throw Error('missing free host'); var g=w.geometry; w.currentConfigGroup=['General']; print(JSON.stringify({x:Number(g.x),y:Number(g.y),width:Number(g.width),height:Number(g.height),command:String(w.readConfig('auditionRestoreGeometry',''))}));" | gvariant_string | jq -cS .
}

run_preset_audition_matrix() {
    [[ "${ARCHDOCK_PLASMA_LIFECYCLE_SESSION:-}" == 1 && "$XDG_CURRENT_DESKTOP" == archdock-test ]] || return 2
    trap record_session_result EXIT
    log_session_phase "TASK-0041 ${ARCHDOCK_PRESET_MATRIX_GROUP} private startup"
    start_compositor
    start_plasmashell plasmashell.log
    PRESET_UNRELATED_ID="$(create_unrelated_panel_fixture)"
    wait_for_native_panel_screen "$PRESET_UNRELATED_ID" 0
    PRESET_UNRELATED_SNAPSHOT="$(unrelated_panel_snapshot "$PRESET_UNRELATED_ID")"
    local free_fixture
    free_fixture="$(create_unrelated_free_host_sentinel)"
    PRESET_FREE_DESKTOP="${free_fixture%%|*}"; PRESET_FREE_APPLET="${free_fixture#*|}"
    PRESET_FREE_SNAPSHOT="$(wait_for_free_host_snapshot_stable "$PRESET_FREE_DESKTOP" "$PRESET_FREE_APPLET" fixture)"
    start_arch_dock arch-dock.log
    wait_for_owned_panel bottom
    PRESET_BOTTOM_HOST="$(owned_panel_record bottom)"
    PRESET_BOTTOM_HOST="${PRESET_BOTTOM_HOST%%|*}"
    wait_for_panel_registry_value bottom nativePanelId "$PRESET_BOTTOM_HOST"
    # Native recovery finishes before snapshots; the service's own placement
    # adapter provides the independent initial read-back.
    wait_for_native_panel_placement "$PRESET_BOTTOM_HOST" bottom bottom center baseline
    preset_wait_idle
    case "$ARCHDOCK_PRESET_MATRIX_GROUP" in
        existing) preset_existing_group ;;
        temporary) preset_temporary_group ;;
        icons|icons-middle|icons-last) preset_icons_group ;;
        recovery) preset_recovery_group ;;
        defaults) preset_defaults_group ;;
        *) return 2 ;;
    esac
    if rg -n 'module "ArchDock.Rendering" is not installed|error when loading applet "org.archdock.dock"|ReferenceError:.*presetAudition' "$ARCHDOCK_TEST_LOG_DIR"/*.log; then
        printf 'Preset runtime renderer or Studio failed to load.\n' >&2
        return 1
    fi
    log_session_phase "TASK-0041 ${ARCHDOCK_PRESET_MATRIX_GROUP} completed"
}

if [[ "${BASH_SOURCE[0]}" == "$0" ]]; then
    if [[ "${1:-}" == --parser-fixture ]]; then
        preset_require_equal '{"array":[],"success":true,"value":{"revision":7}}' \
            "$(preset_variant_json "({'success': <true>, 'array': <@av []>, 'value': <{'revision': <uint64 7>}>},)")" parser
        printf 'Preset GVariant parser fixture passed.\n'
    else
        script_root="$(cd -- "$(dirname -- "$0")" && pwd)"
        exec env ARCHDOCK_PRESET_MATRIX_SCRIPT="$script_root/run-preset-audition-matrix.sh" \
            ARCHDOCK_PRESET_MATRIX_GROUP="${1:-existing}" \
            bash "$script_root/run-plasma-lifecycle.sh"
    fi
fi
