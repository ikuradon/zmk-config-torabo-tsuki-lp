/*
 * Turn the zmk-layout-shift US to JIS map on at boot.
 *
 * zmk-layout-shift keeps each map's on/off state in RAM and starts with all
 * maps off. This keyboard is used with Windows set to the Japanese (JIS/109)
 * layout, so the map must be on from power-on without pressing a key.
 * CONFIG_LAYOUT_SHIFT_PERSISTENT_STATE is off in this config, so a toggle
 * (&tog_jis on layer 3) lasts until the next reset and this always wins.
 *
 * layout_shift_map_update() is declared in zmk-layout-shift's private header
 * src/layout_shift_map.h. The prototype is repeated here; config/west.yml pins
 * zmk-layout-shift, so re-check it before moving the pin.
 */

#include <errno.h>
#include <stdbool.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/init.h>

#define TSUKI_JIS_MAP DT_NODELABEL(layout_shift_map_us_to_jis)

#if DT_NODE_HAS_STATUS(TSUKI_JIS_MAP, okay)

bool layout_shift_map_update(const struct device *dev, bool active);

static int tsuki_layout_shift_default_on(void) {
  const struct device *map = DEVICE_DT_GET(TSUKI_JIS_MAP);

  if (!device_is_ready(map)) {
    return -ENODEV;
  }
  layout_shift_map_update(map, true);
  return 0;
}

SYS_INIT(tsuki_layout_shift_default_on, APPLICATION, 99);

#endif
