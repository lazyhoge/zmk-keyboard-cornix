zephyr_library()
zephyr_library_sources(pinmux.c)
zephyr_library_include_directories(${ZEPHYR_BASE}/drivers)

if(CONFIG_CORNIX_EISU_ON_ENDPOINT_CHANGE)
  zephyr_library_include_directories(${CMAKE_SOURCE_DIR}/include)
  zephyr_library_sources(eisu_on_endpoint_change.c)
endif()
