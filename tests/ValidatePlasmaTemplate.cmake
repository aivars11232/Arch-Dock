file(READ
  "${SOURCE_DIR}/plasma-layout-template-free/contents/layout.js"
  free_panel_layout)

string(FIND "${free_panel_layout}" "const bridgePanel = new Panel" bridge_panel_position)
if(bridge_panel_position EQUAL -1)
  message(FATAL_ERROR
    "The free-panel Add Panel template must create a native Plasma Panel bridge.")
endif()

string(FIND "${free_panel_layout}" "desktopsForActivity" direct_desktop_position)
if(NOT direct_desktop_position EQUAL -1)
  message(FATAL_ERROR
    "A panel-category template must not directly create a desktop widget.")
endif()

foreach(required_value
    "create-circular-free-panel"
    "bootstrapToken"
    "bootstrapPanelId")
  string(FIND "${free_panel_layout}" "${required_value}" required_value_position)
  if(required_value_position EQUAL -1)
    message(FATAL_ERROR
      "The free-panel bridge is missing ${required_value}.")
  endif()
endforeach()

file(READ
  "${SOURCE_DIR}/plasma-dock-widget/contents/config/config.qml"
  dock_config_model)
file(READ
  "${SOURCE_DIR}/plasma-dock-widget/contents/ui/configBehavior.qml"
  dock_behavior_page)
file(READ
  "${SOURCE_DIR}/plasma-dock-widget/contents/ui/ConfigPageBase.qml"
  dock_config_page_base)
file(READ
  "${SOURCE_DIR}/plasma-dock-widget/contents/ui/main.qml"
  dock_main)
file(READ
  "${SOURCE_DIR}/plasma-dock-widget/contents/ui/DockEntry.qml"
  dock_entry)
file(READ
  "${SOURCE_DIR}/qml/runtime/IconProperties.qml"
  icon_properties_editor)
file(READ
  "${SOURCE_DIR}/src/DockModel.h"
  dock_model_header)
file(READ
  "${SOURCE_DIR}/plasma-dock-widget/contents/ui/configLayout.qml"
  dock_layout_page)
file(READ
  "${SOURCE_DIR}/plasma-dock-widget/contents/ui/configAppearance.qml"
  dock_appearance_page)
file(READ
  "${SOURCE_DIR}/plasma-dock-widget/contents/ui/configAnimation.qml"
  dock_animation_page)

string(FIND
  "${dock_config_model}"
  "source: \"configBehavior.qml\""
  behavior_page_position)
if(behavior_page_position EQUAL -1)
  message(FATAL_ERROR
    "The dock configuration model must register the functional Behavior page.")
endif()

string(REGEX MATCHALL
  "source:[ \t]*\"[^\"]+\\.qml\""
  dock_config_pages
  "${dock_config_model}")
list(LENGTH dock_config_pages dock_config_page_count)
if(NOT dock_config_page_count EQUAL 2)
  message(FATAL_ERROR
    "The native dock configuration must remain limited to its two existing pages.")
endif()

foreach(required_runtime_contract
    "panelRendererConfiguration"
    "capabilityResolution"
    "effectiveRendererTier"
    "PanelScene"
    "scenePanelDefinition"
    "sceneRuntimeState"
    "sceneHostCapabilities"
    "entryDelegate: liveEntryDelegate"
    "entryInteractionEnabled: root.sceneInputEnabled"
    "FreeEntryPolicy.interactionEnabled(plasmaEditMode)"
    "dockService.registered && (!plasmaEditMode || reordersInEditMode)"
    "inputEnabled: parent.sceneInputEnabled"
    "editMode: root.plasmaEditMode"
    "invoke: root.invokeEntry"
    "reorder: root.reorderEntry"
    "pinUrls: root.pinDroppedUrls"
    "openPanelStudio: root.openPanelStudio"
    "openIconProperties: root.openIconProperties"
    "showIconProperties"
    "PlasmaCore.Types.NoBackground")
  string(FIND
    "${dock_main}"
    "${required_runtime_contract}"
    main_runtime_contract_position)
  if(main_runtime_contract_position EQUAL -1)
    message(FATAL_ERROR
      "The dock runtime is missing ${required_runtime_contract}.")
  endif()
endforeach()

foreach(required_icon_properties_contract
    "Icon Properties…"
    "iconPropertiesSupported"
    "contextInteractionAllowed"
    "requestIconProperties"
    "contextMenu.close()")
  string(FIND
    "${dock_entry}"
    "${required_icon_properties_contract}"
    icon_properties_contract_position)
  if(icon_properties_contract_position EQUAL -1)
    message(FATAL_ERROR
      "DockEntry is missing Icon Properties contract ${required_icon_properties_contract}.")
  endif()
endforeach()

foreach(required_editor_transaction_contract
    "applyIconOverrideTransaction"
    "resetIconOverrideTransaction"
    "applyDraft"
    "cancelDraft"
    "resetOverride"
    "entryIdentity"
    "revision")
  string(FIND
    "${icon_properties_editor}"
    "${required_editor_transaction_contract}"
    editor_transaction_contract_position)
  if(editor_transaction_contract_position EQUAL -1)
    message(FATAL_ERROR
      "Icon Properties is missing transaction contract ${required_editor_transaction_contract}.")
  endif()
endforeach()

foreach(forbidden_legacy_icon_write
    "setCustomIcon"
    "clearCustomIcon"
    "targetRow")
  string(FIND
    "${icon_properties_editor}${dock_model_header}"
    "${forbidden_legacy_icon_write}"
    legacy_icon_write_position)
  if(NOT legacy_icon_write_position EQUAL -1)
    message(FATAL_ERROR
      "The legacy row-based icon write remains: ${forbidden_legacy_icon_write}.")
  endif()
endforeach()

foreach(required_icon_scene_contract
    "IconScene {"
    "width: baseSize"
    "id: magnificationLayer"
    "scale: root.hoverScale"
    "logicalInputRegion"
    "iconVisualState")
  string(FIND
    "${dock_entry}"
    "${required_icon_scene_contract}"
    icon_scene_contract_position)
  if(icon_scene_contract_position EQUAL -1)
    message(FATAL_ERROR
      "DockEntry is missing the shared icon contract ${required_icon_scene_contract}.")
  endif()
endforeach()

foreach(forbidden_icon_implementation
    "width: baseSize * hoverScale"
    "IconVisual {"
    "RunningIndicator {")
  string(FIND
    "${dock_entry}"
    "${forbidden_icon_implementation}"
    forbidden_icon_implementation_position)
  if(NOT forbidden_icon_implementation_position EQUAL -1)
    message(FATAL_ERROR
      "DockEntry still contains the local icon implementation ${forbidden_icon_implementation}.")
  endif()
endforeach()

foreach(obsolete_icon_file
    "${SOURCE_DIR}/plasma-dock-widget/contents/ui/IconVisual.qml"
    "${SOURCE_DIR}/plasma-dock-widget/contents/ui/RunningIndicator.qml")
  if(EXISTS "${obsolete_icon_file}")
    message(FATAL_ERROR
      "Obsolete applet-local icon renderer remains: ${obsolete_icon_file}")
  endif()
endforeach()

string(REGEX MATCHALL
  "PanelScene[ \t\r\n]*\\{"
  panel_scene_instances
  "${dock_main}")
list(LENGTH panel_scene_instances panel_scene_instance_count)
if(NOT panel_scene_instance_count EQUAL 1)
  message(FATAL_ERROR
    "The dock applet must contain exactly one shared PanelScene host.")
endif()

foreach(forbidden_local_renderer
    "Canvas {"
    "LayoutEngine.metrics"
    "LayoutEngine.position"
    "LayoutEngine.surface"
    "LayoutEngine.themeStyle"
    "id: freeEntries"
    "id: horizontalEntries"
    "id: verticalEntries"
    "id: freeSurfaceCanvas")
  string(FIND
    "${dock_main}"
    "${forbidden_local_renderer}"
    forbidden_local_renderer_position)
  if(NOT forbidden_local_renderer_position EQUAL -1)
    message(FATAL_ERROR
      "The dock applet still contains the local renderer branch ${forbidden_local_renderer}.")
  endif()
endforeach()

foreach(required_behavior_contract
    "capabilityResolution"
    "effectiveRendererTier"
    "nativePanelVisibilityStatus"
    "fallbackApplied"
    "visibleFields"
    "applyDraft"
    "cancelDraft"
    "draftDirty")
  string(FIND
    "${dock_behavior_page}"
    "${required_behavior_contract}"
    behavior_contract_position)
  if(behavior_contract_position EQUAL -1)
    message(FATAL_ERROR
      "The Behavior page is missing ${required_behavior_contract}.")
  endif()
endforeach()

foreach(required_draft_contract
    "panelSettingsEditorSnapshot"
    "applyPanelSettingsTransaction"
    "panelCandidate"
    "globalCandidate"
    "applyInFlight")
  string(FIND
    "${dock_config_page_base}"
    "${required_draft_contract}"
    draft_contract_position)
  if(draft_contract_position EQUAL -1)
    message(FATAL_ERROR
      "The native draft base is missing ${required_draft_contract}.")
  endif()
endforeach()

foreach(forbidden_native_write
    "applyNativePanelVisibilityMode"
    "setPanelVisible"
    "setDockBooleanConfiguration"
    "setDockIntegerConfiguration"
    "setDockRealConfiguration"
    "setDockStringConfiguration")
  string(FIND
    "${dock_behavior_page}${dock_config_page_base}"
    "${forbidden_native_write}"
    forbidden_native_write_position)
  if(NOT forbidden_native_write_position EQUAL -1)
    message(FATAL_ERROR
      "Native configuration still exposes the legacy write bypass ${forbidden_native_write}.")
  endif()
endforeach()

foreach(unregistered_page
    dock_layout_page
    dock_appearance_page
    dock_animation_page)
  string(FIND "${${unregistered_page}}" "setValue(" unregistered_setter_position)
  if(NOT unregistered_setter_position EQUAL -1)
    message(FATAL_ERROR
      "An unregistered native placeholder still contains an editable setter.")
  endif()
endforeach()

string(FIND
  "${dock_behavior_page}"
  "visibility are managed by Plasma's panel Edit Mode"
  stale_visibility_claim_position)
if(NOT stale_visibility_claim_position EQUAL -1)
  message(FATAL_ERROR
    "The Behavior page still contains the obsolete static visibility claim.")
endif()

foreach(token_component
    "bridgePanel.id"
    "currentActivity()"
    "Date.now()"
    "Math.random()")
  string(FIND "${free_panel_layout}" "${token_component}" token_component_position)
  if(token_component_position EQUAL -1)
    message(FATAL_ERROR
      "The free-panel bridge token is missing ${token_component}.")
  endif()
endforeach()

# Plasma's Add Panel menu: one empty Arch Dock panel for each edge and a free
# one, each made by Arch Dock itself from the order the template leaves.
file(GLOB template_folders RELATIVE "${SOURCE_DIR}" "${SOURCE_DIR}/plasma-layout-template*")
list(SORT template_folders)
set(expected_templates plasma-layout-template-bottom plasma-layout-template-free
    plasma-layout-template-left plasma-layout-template-right plasma-layout-template-top)
if(NOT template_folders STREQUAL expected_templates)
  message(FATAL_ERROR "The Add Panel templates are ${template_folders}.")
endif()
set(template_names)
foreach(folder IN LISTS template_folders)
  file(READ "${SOURCE_DIR}/${folder}/metadata.json" template_metadata)
  string(JSON template_name GET "${template_metadata}" KPlugin Name)
  if(NOT template_name MATCHES "^Empty Arch Dock Panel: ")
    message(FATAL_ERROR "${folder} is not named as an empty Arch Dock panel: ${template_name}")
  endif()
  list(APPEND template_names "${template_name}")
  file(READ "${SOURCE_DIR}/${folder}/contents/layout.js" template_layout)
  string(REPLACE "plasma-layout-template-" "" edge "${folder}")
  if(NOT edge STREQUAL "free")
    string(FIND "${template_layout}" "\"create-bar-${edge}\"" order_position)
    if(order_position EQUAL -1)
      message(FATAL_ERROR "${folder} does not ask Arch Dock for a bar on its edge.")
    endif()
  endif()
  if(template_layout MATCHES "org\\.archdock\\.dock")
    message(FATAL_ERROR "${folder} makes a panel of Plasma's with Arch Dock's widget in it.")
  endif()
endforeach()
list(REMOVE_DUPLICATES template_names)
list(LENGTH template_names template_name_count)
if(NOT template_name_count EQUAL 5)
  message(FATAL_ERROR "Two Add Panel entries have one name: Plasma shows only one of them.")
endif()
# The bars' own containment would be a sixth entry.
file(READ "${SOURCE_DIR}/plasma-bar-containment/metadata.json" bar_metadata)
string(JSON bar_hidden GET "${bar_metadata}" NoDisplay)
if(NOT bar_hidden)
  message(FATAL_ERROR "Plasma's Add Panel menu lists the containment of Arch Dock's bars.")
endif()
