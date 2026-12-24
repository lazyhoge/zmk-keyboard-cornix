zephyr_include_directories(include)

# Like oskey, build the host-aware code only where the keymap is evaluated.
if ((NOT CONFIG_ZMK_SPLIT) OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources_ifdef(CONFIG_CORNIX_HOST_STATE app PRIVATE src/host_state.c)
  target_sources_ifdef(CONFIG_CORNIX_BEHAVIOR_HOST_SELECT app PRIVATE src/behavior_host_select.c)
  target_sources_ifdef(CONFIG_CORNIX_BEHAVIOR_LAYOUT_KEY app PRIVATE src/behavior_layout_key.c)
  target_sources_ifdef(CONFIG_CORNIX_BEHAVIOR_TEST_ENDPOINT app PRIVATE tests/support/behavior_test_endpoint.c)
endif()
