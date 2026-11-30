/*
 * Boot-time BLE fallback for a keyboard half that starts in nemu-link 2.4GHz
 * mode (CONFIG_ZMK_NEMU_LINK_BOOT_ESB).
 *
 * For CONFIG_TSUKI_BOOT_BLE_FALLBACK_TIMEOUT_MS after power-on this half polls
 * its own 2.4GHz link state. If the link to the dongle comes up even once, the
 * fallback is disarmed for the rest of this boot: a later dongle loss (for
 * example, the PC going to sleep) never switches the half to BLE. If the link
 * never came up by the deadline and the half is still in 2.4GHz mode, it asks
 * nemu-link to switch this half alone to BLE.
 *
 * Only the public API in <zmk/nemu_link/control.h> is used:
 * - zmk_nemu_link_debug_state(): link state bits, read-only.
 * - zmk_nemu_link_owns_radio(): true while this half is in (or entering) 2.4GHz mode.
 * - zmk_nemu_link_request_mode(false): switch this half to BLE. On a mode-switch
 *   keyboard this is what `&nl_mode 0` ends up calling for the local half.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <zmk/nemu_link/control.h>

LOG_MODULE_REGISTER(tsuki_boot_fallback, LOG_LEVEL_INF);

/*
 * zmk_nemu_link_debug_state() bit layout on a peripheral keyboard, as built by
 * zmk-feature-nemu-link (zmk-v0.4, src/link/link_esb.c):
 *   bit 0     the 2.4GHz link worker is enabled
 *   bits 5-6  enum nemu_link_link_peripheral_phase
 *             (0 HELLO, 1 SYNCING, 2 UP, 3 LOST)
 * UP means the dongle acknowledged an authenticated state report.
 */
#define LINK_ENABLED_BIT BIT(0)
#define LINK_PHASE_SHIFT 5
#define LINK_PHASE_MASK 0x03
#define LINK_PHASE_UP 2

#define POLL_MS 100
#define BUSY_RETRY_MS 500
#define BUSY_RETRY_LIMIT 20

static int busy_retries;

static bool link_up(void) {
  uint8_t state = zmk_nemu_link_debug_state();
  uint8_t phase = (state >> LINK_PHASE_SHIFT) & LINK_PHASE_MASK;

  return (state & LINK_ENABLED_BIT) && phase == LINK_PHASE_UP;
}

static void fallback_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(fallback_work, fallback_work_handler);

static void fallback_work_handler(struct k_work *work) {
  ARG_UNUSED(work);
  uint32_t now = k_uptime_get_32();

  if (link_up()) {
    LOG_INF("2.4GHz link up at %u ms; boot BLE fallback disarmed", now);
    return;
  }

  if (now < CONFIG_TSUKI_BOOT_BLE_FALLBACK_TIMEOUT_MS) {
    k_work_reschedule(&fallback_work, K_MSEC(POLL_MS));
    return;
  }

  if (!zmk_nemu_link_owns_radio()) {
    LOG_INF("Already in BLE mode at %u ms; boot BLE fallback not needed", now);
    return;
  }

  if (busy_retries == 0) {
    LOG_WRN(
        "No 2.4GHz link within %d ms of boot; switching this half to BLE",
        CONFIG_TSUKI_BOOT_BLE_FALLBACK_TIMEOUT_MS);
  }
  int err = zmk_nemu_link_request_mode(false);

  if (err == -EBUSY && busy_retries < BUSY_RETRY_LIMIT) {
    /* Another mode change is in flight. Look again shortly; the link may still come up. */
    busy_retries++;
    LOG_WRN("Mode change busy; retry %d/%d", busy_retries, BUSY_RETRY_LIMIT);
    k_work_reschedule(&fallback_work, K_MSEC(BUSY_RETRY_MS));
    return;
  }
  if (err) {
    LOG_ERR("BLE fallback request failed: %d", err);
    return;
  }
  LOG_INF("BLE fallback requested");
}

static int boot_fallback_init(void) {
  LOG_INF(
      "Boot BLE fallback armed: BLE after %d ms without a 2.4GHz link",
      CONFIG_TSUKI_BOOT_BLE_FALLBACK_TIMEOUT_MS);
  k_work_schedule(&fallback_work, K_MSEC(POLL_MS));
  return 0;
}

SYS_INIT(boot_fallback_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
