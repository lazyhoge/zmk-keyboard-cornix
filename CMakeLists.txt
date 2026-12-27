zephyr_include_directories(include)

# Like oskey, build the host-aware code only where the keymap is evaluated.
if ((NOT CONFIG_ZMK_SPLIT) OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources_ifdef(CONFIG_CORNIX_HOST_STATE app PRIVATE src/host_state.c)
  target_sources_ifdef(CONFIG_CORNIX_BEHAVIOR_HOST_SELECT app PRIVATE src/behavior_host_select.c)
  target_sources_ifdef(CONFIG_CORNIX_BEHAVIOR_LAYOUT_KEY app PRIVATE src/behavior_layout_key.c)
  target_sources_ifdef(CONFIG_CORNIX_BEHAVIOR_TEST_ENDPOINT app PRIVATE tests/support/behavior_test_endpoint.c)
endif()

target_sources_ifdef(CONFIG_CORNIX_BLE_ADV_REARM app PRIVATE src/ble_adv_rearm.c)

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
