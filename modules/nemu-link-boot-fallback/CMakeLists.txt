if(CONFIG_TSUKI_BOOT_BLE_FALLBACK)
  zephyr_library()
  zephyr_library_sources(boot_fallback.c)
endif()
