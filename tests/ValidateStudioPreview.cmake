if(NOT DEFINED SOURCE_DIR)
  message(FATAL_ERROR "SOURCE_DIR is required")
endif()

file(READ "${SOURCE_DIR}/qml/runtime/SettingsEditorModel.js" editor_model)
file(READ "${SOURCE_DIR}/qml/runtime/SettingsPopup.qml" settings_popup)
file(READ "${SOURCE_DIR}/qml/runtime/StudioForm.qml" studio_form)
file(READ "${SOURCE_DIR}/qml/runtime/ThemeSampleCard.qml" theme_card)
file(READ "${SOURCE_DIR}/qml/runtime/PresetCard.qml" preset_card)
file(READ "${SOURCE_DIR}/qml/runtime/PresetBrowser.qml" preset_browser)
file(READ "${SOURCE_DIR}/qml/runtime/PresetAuditionBar.qml" preset_audition_bar)

foreach(required_editor_contract
        "function rendererCandidate(session)"
        "function rendererThemeCandidate(session, theme)"
        "result.capabilityResolution = copyValue"
        "result.iconStyleDefinition = copyValue")
  string(FIND "${editor_model}" "${required_editor_contract}"
         editor_contract_position)
  if(editor_contract_position EQUAL -1)
    message(FATAL_ERROR
            "The renderer draft model is missing ${required_editor_contract}")
  endif()
endforeach()

foreach(required_studio_contract
        "selectedRendererCandidate:"
        "EditorModel.rendererCandidate(editorSession)"
        "LivePanelPreview {"
        "const panel = EditorModel.rendererCandidate(editorSession)"
        "capabilities: editorSession.capabilityResolution"
        "panelDefinition: root.picture.values.panel"
        "hostCapabilities: root.picture.values.capabilities"
        ".iconStyleDefinition || ({})"
        "Draft only — desktop unchanged"
        "applyPanelSettingsTransaction")
  string(FIND "${settings_popup}" "${required_studio_contract}"
         studio_contract_position)
  if(studio_contract_position EQUAL -1)
    message(FATAL_ERROR
            "Panel Studio is missing ${required_studio_contract}")
  endif()
endforeach()

foreach(required_theme_card_contract
        "LivePanelPreview {"
        "studio.themeRendererCandidate(theme)"
        "panelDefinition: root.rendererCandidate"
        ".iconStyleDefinition || ({})")
  string(FIND "${theme_card}" "${required_theme_card_contract}"
         theme_card_contract_position)
  if(theme_card_contract_position EQUAL -1)
    message(FATAL_ERROR
            "The theme card is missing ${required_theme_card_contract}")
  endif()
endforeach()

# Studio shows no renderer's own name: not under the preview, not on a
# preset or decoration card, not in the bar of a preview on the desktop (the
# bar names the fallback's reason in plain words, not the renderer it uses).
string(FIND "${preset_audition_bar}" "effectiveRendererTier" bar_renderer_position)
if(NOT bar_renderer_position EQUAL -1)
  message(FATAL_ERROR "The preview bar shows the renderer's own name")
endif()
foreach(forbidden_renderer_name
        "rendererStatusText"
        "qsTr(\"Renderer: "
        "qsTr(\"Fallback: %1")
  string(FIND "${settings_popup}${theme_card}${preset_card}${preset_audition_bar}"
         "${forbidden_renderer_name}" renderer_name_position)
  if(NOT renderer_name_position EQUAL -1)
    message(FATAL_ERROR
            "Panel Studio shows a renderer's own name: ${forbidden_renderer_name}")
  endif()
endforeach()

# (Asking the shared engine which depth settings a look shows draws nothing.)
string(REPLACE "LayoutEngine.depthOfLook" "" settings_popup_layout "${settings_popup}")
foreach(forbidden_parallel_preview
        "PanelScene {"
        "LayoutEngine."
        "Canvas {"
        "model: 6"
        "themeSample.panelStyle"
        "themeSample.iconStyle")
  string(FIND "${settings_popup_layout}${studio_form}${theme_card}"
         "${forbidden_parallel_preview}" parallel_preview_position)
  if(NOT parallel_preview_position EQUAL -1)
    message(FATAL_ERROR
            "Parallel Studio preview remains: ${forbidden_parallel_preview}")
  endif()
endforeach()

# A preset card is drawn exactly as a theme card is: by the shared preview,
# from the record the editor model hands it.
foreach(required_preset_card_contract
        "LivePanelPreview {"
        "EditorModel.presetRendererCandidate(preset, !motionEnabled)"
        "panelDefinition: root.rendererCandidate"
        "root.rendererCandidate.capabilityResolution || ({})"
        "root.rendererCandidate.iconStyleDefinition || ({})"
        "animationProfiles: root.rendererCandidate"
        "active: root.presetState !== \"incompatible\"")
  string(FIND "${preset_card}" "${required_preset_card_contract}"
         preset_card_contract_position)
  if(preset_card_contract_position EQUAL -1)
    message(FATAL_ERROR
            "The preset card is missing ${required_preset_card_contract}")
  endif()
endforeach()

foreach(required_preset_studio_contract
        "function presetRendererCandidate(card, still)"
        "function presetState(card)")
  string(FIND "${editor_model}" "${required_preset_studio_contract}"
         preset_model_contract_position)
  if(preset_model_contract_position EQUAL -1)
    message(FATAL_ERROR
            "The renderer draft model is missing ${required_preset_studio_contract}")
  endif()
endforeach()

# A preset page lists its catalog for the selected panel: panel presets made
# for that panel's kind and orientation, every icon preset.
foreach(required_preset_studio_contract
        "PresetBrowser {"
        "StudioNavigation.presetPage(mainTabIndex, subTabIndex)"
        "presetsForSelectedPanel(page.kind, page.scope)"
        "presetLibrary.panelPresets(scope)"
        "presetLibrary.iconPresets(scope)"
        "panelDefinition: root.selectedPresetCandidate"
        "Preset preview only — no panel is changed")
  string(FIND "${settings_popup}" "${required_preset_studio_contract}"
         preset_studio_contract_position)
  if(preset_studio_contract_position EQUAL -1)
    message(FATAL_ERROR
            "Panel Studio is missing ${required_preset_studio_contract}")
  endif()
endforeach()

# No second renderer and no picture standing in for one: a card either shows
# the shared scene or says that it cannot be drawn.
foreach(forbidden_preset_preview
        "PanelScene {"
        "IconScene {"
        "LayoutEngine."
        "Canvas {"
        "Image {"
        "ShaderEffect {")
  string(FIND "${preset_card}${preset_browser}"
         "${forbidden_preset_preview}" preset_preview_position)
  if(NOT preset_preview_position EQUAL -1)
    message(FATAL_ERROR
            "Parallel preset preview remains: ${forbidden_preset_preview}")
  endif()
endforeach()

# The preset components receive data and emit requests. They hold no route to
# A panel or to the preset store. Explicit action requests came later.
foreach(forbidden_preset_access
        "panelController"
        "panelRegistry"
        "presetLibrary"
        "dockSettings"
        "applyPanelSettingsTransaction"
        "performStudioAction"
        "presetAudition")
  string(FIND "${preset_card}${preset_browser}${preset_audition_bar}"
         "${forbidden_preset_access}" preset_access_position)
  if(NOT preset_access_position EQUAL -1)
    message(FATAL_ERROR
            "Preset components must only emit requests: ${forbidden_preset_access}")
  endif()
endforeach()

foreach(required_audition_contract
        "auditionService.beginPreview("
        "auditionService.updateDraft("
        "auditionService.applyAsActive("
        "auditionService.saveAsCustomPreset("
        "auditionService.setAsDefault("
        "auditionService.cancel("
        "auditionService.revert("
        "auditionService.restoreBuiltInDefaults("
        "enabled: !root.auditionBusy"
        "onClosing: function(event)"
        "event.accepted = false"
        "performAuditionAction(\"cancel\", \"\")")
  string(FIND "${settings_popup}" "${required_audition_contract}" audition_position)
  if(audition_position EQUAL -1)
    message(FATAL_ERROR "Missing audition Studio boundary: ${required_audition_contract}")
  endif()
endforeach()
foreach(required_audition_action
        "Apply as Active" "Save as Custom Preset" "Set as Default"
        "Cancel" "Revert" "Restore Built-in Defaults")
  string(FIND "${preset_audition_bar}" "${required_audition_action}" action_position)
  if(action_position EQUAL -1)
    message(FATAL_ERROR "Missing audition action: ${required_audition_action}")
  endif()
endforeach()

string(REGEX MATCHALL "applyPanelSettingsTransaction[ \t\r\n]*\\("
       settings_apply_calls "${settings_popup}")
list(LENGTH settings_apply_calls settings_apply_call_count)
if(NOT settings_apply_call_count EQUAL 1)
  message(FATAL_ERROR
          "Panel Studio must retain exactly one transactional Apply call")
endif()

message(STATUS "Panel Studio uses isolated shared-renderer previews")
