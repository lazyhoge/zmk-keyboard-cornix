zephyr_include_directories(include)

# Like oskey, build the host-aware code only where the keymap is evaluated.
if ((NOT CONFIG_ZMK_SPLIT) OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources_ifdef(CONFIG_CORNIX_HOST_STATE app PRIVATE src/host_state.c)
  target_sources_ifdef(CONFIG_CORNIX_BEHAVIOR_HOST_SELECT app PRIVATE src/behavior_host_select.c)
  target_sources_ifdef(CONFIG_CORNIX_BEHAVIOR_LAYOUT_KEY app PRIVATE src/behavior_layout_key.c)
  target_sources_ifdef(CONFIG_CORNIX_BEHAVIOR_TEST_ENDPOINT app PRIVATE tests/support/behavior_test_endpoint.c)
endif()

# zmk-ble-mouse-host includes ZMK's own headers (<zmk/ble.h> ...) but its CMakeLists.txt does not add
# ZMK's include directory, so its build fails. Add it here instead of forking the module.
# Remove when the module does it itself.
zephyr_include_directories_ifdef(CONFIG_ZMK_BLE_MOUSE_HOST ${APPLICATION_SOURCE_DIR}/include)

# Swap Zephyr's smp.c for a patched copy (see CORNIX_BT_LEGACY_PAIRING_CENTRAL in Kconfig). The west workspace
# is not modified. If Zephyr moves and the patch no longer applies, the build stops here.
if(CONFIG_CORNIX_BT_LEGACY_PAIRING_CENTRAL)
  set(cornix_host_dir ${ZEPHYR_BASE}/subsys/bluetooth/host)
  set(cornix_smp_dir ${CMAKE_CURRENT_BINARY_DIR}/patched)
  set(cornix_smp_patch ${CMAKE_CURRENT_SOURCE_DIR}/patches/zephyr/smp-legacy-pairing-central.patch)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${cornix_smp_patch} ${cornix_host_dir}/smp.c)
  file(REMOVE_RECURSE ${cornix_smp_dir})
  file(COPY ${cornix_host_dir}/smp.c DESTINATION ${cornix_smp_dir})
  # The ceiling keeps git from treating the build directory as part of a surrounding repository.
  execute_process(
    COMMAND ${CMAKE_COMMAND} -E env GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}
            git apply --verbose ${cornix_smp_patch}
    WORKING_DIRECTORY ${cornix_smp_dir}
    RESULT_VARIABLE cornix_patch_result)
  file(STRINGS ${cornix_smp_dir}/smp.c cornix_patch_marker REGEX "^#undef CONFIG_BT_SMP_SC_PAIR_ONLY")
  if(NOT cornix_patch_result EQUAL 0 OR NOT cornix_patch_marker)
    message(FATAL_ERROR "${cornix_smp_patch} does not apply to ${cornix_host_dir}/smp.c")
  endif()

  # Modules are processed before subsys/, so swap the source once Zephyr's own directory is done.
  function(cornix_swap_smp host_dir patched)
    get_target_property(sources subsys__bluetooth__host SOURCES)
    set(kept ${sources})
    list(FILTER kept EXCLUDE REGEX "(^|/)smp\\.c$")
    list(LENGTH sources before)
    list(LENGTH kept after)
    math(EXPR removed "${before} - ${after}")
    if(NOT removed EQUAL 1)
      message(FATAL_ERROR "expected one smp.c in subsys__bluetooth__host, found ${removed}")
    endif()
    set_property(TARGET subsys__bluetooth__host PROPERTY SOURCES ${kept} ${patched})
    target_include_directories(subsys__bluetooth__host PRIVATE ${host_dir})
    message(STATUS "cornix: smp.c replaced by ${patched}")
  endfunction()
  cmake_language(EVAL CODE "cmake_language(DEFER DIRECTORY [[${ZEPHYR_BASE}]] CALL cornix_swap_smp [[${cornix_host_dir}]] [[${cornix_smp_dir}/smp.c]])")
endif()

# ---- Host picking with the knob and the status screen link (one block, so the two lines of work merge easily) ----
if ((NOT CONFIG_ZMK_SPLIT) OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources_ifdef(CONFIG_CORNIX_HOST_STATE app PRIVATE src/events/link_changed.c)
  target_sources_ifdef(CONFIG_CORNIX_BEHAVIOR_HOST_PICK app PRIVATE src/behavior_host_pick.c)
  if(CONFIG_CORNIX_BEHAVIOR_HOST_PICK)
    # tests/ replaces the port (see include/cornix/host_pick_port.h): native_sim has no USB or BLE to switch.
    if(CONFIG_CORNIX_HOST_TESTING)
      target_sources(app PRIVATE tests/support/host_pick_port_test.c)
    else()
      target_sources(app PRIVATE src/host_pick_port.c)
    endif()
  endif()
  target_sources_ifdef(CONFIG_CORNIX_SCREEN_LINK app PRIVATE src/screen_link.c)
endif()

# Swap prospector-zmk-module's status_advertisement.c for a patched copy that calls cornix_screen_link_apply()
# (src/screen_link.c) at the end of build_manufacturer_payload(). The west workspace is not modified, like the
# smp.c swap above. If the module moves and the patch no longer applies, the build stops here.
if(CONFIG_CORNIX_SCREEN_LINK)
  set(cornix_pa_src_name status_advertisement.c)
  set(cornix_pa_dir ${CMAKE_CURRENT_BINARY_DIR}/patched-prospector)
  set(cornix_pa_patch ${CMAKE_CURRENT_SOURCE_DIR}/patches/prospector/status-advertisement-screen-link.patch)
  # The module's own file, found the way its CMakeLists.txt names it (src/status_advertisement.c).
  set(cornix_pa_original ${ZEPHYR_PROSPECTOR_ZMK_MODULE_MODULE_DIR}/src/${cornix_pa_src_name})
  if(NOT EXISTS ${cornix_pa_original})
    message(FATAL_ERROR "prospector-zmk-module is not in the workspace: ${cornix_pa_original}")
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${cornix_pa_patch} ${cornix_pa_original})
  file(REMOVE_RECURSE ${cornix_pa_dir})
  file(COPY ${cornix_pa_original} DESTINATION ${cornix_pa_dir})
  execute_process(
    COMMAND ${CMAKE_COMMAND} -E env GIT_CEILING_DIRECTORIES=${CMAKE_CURRENT_BINARY_DIR}
            git apply --verbose ${cornix_pa_patch}
    WORKING_DIRECTORY ${cornix_pa_dir}
    RESULT_VARIABLE cornix_pa_result)
  file(STRINGS ${cornix_pa_dir}/${cornix_pa_src_name} cornix_pa_marker REGEX "^    cornix_screen_link_apply\\(")
  if(NOT cornix_pa_result EQUAL 0 OR NOT cornix_pa_marker)
    message(FATAL_ERROR "${cornix_pa_patch} does not apply to ${cornix_pa_original}")
  endif()

  # The module adds the source to `app` in its own CMakeLists.txt, which may run after this one: swap it when
  # the application's top directory is done.
  function(cornix_swap_status_advertisement original patched)
    get_target_property(sources app SOURCES)
    set(kept ${sources})
    list(FILTER kept EXCLUDE REGEX "(^|/)status_advertisement\\.c$")
    list(LENGTH sources before)
    list(LENGTH kept after)
    math(EXPR removed "${before} - ${after}")
    if(NOT removed EQUAL 1)
      message(FATAL_ERROR "expected one status_advertisement.c in the app sources, found ${removed}")
    endif()
    set_property(TARGET app PROPERTY SOURCES ${kept} ${patched})
    message(STATUS "cornix: status_advertisement.c replaced by ${patched}")
  endfunction()
  cmake_language(EVAL CODE "cmake_language(DEFER DIRECTORY [[${CMAKE_SOURCE_DIR}]] CALL cornix_swap_status_advertisement [[${cornix_pa_original}]] [[${cornix_pa_dir}/${cornix_pa_src_name}]])")
endif()
