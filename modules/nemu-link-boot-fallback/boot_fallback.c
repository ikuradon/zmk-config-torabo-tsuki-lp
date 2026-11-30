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
 * Waking from ZMK deep sleep resets the chip, but it is not a power-on: the PC
 * may still be asleep with the dongle stopped. Unless
 * CONFIG_TSUKI_BOOT_BLE_FALLBACK_ON_WAKE is set, the fallback is not armed when
 * the reset cause is a low-power wake.
 *
 * From nemu-link, only the public API in <zmk/nemu_link/control.h> is used:
 * - zmk_nemu_link_debug_state(): link state bits, read-only.
 * - zmk_nemu_link_owns_radio(): true while this half is in (or entering) 2.4GHz mode.
 * - zmk_nemu_link_request_mode(false): switch this half to BLE. On a mode-switch
 *   keyboard this is what `&nl_mode 0` ends up calling for the local half.
 * From Zephyr: hwinfo_get_reset_cause() and hwinfo_clear_reset_cause().
 *
 * Limitation: if nemu-link's own boot switch to 2.4GHz fails, it keeps BLE
 * stopped and treats the half as already in BLE, so request_mode(false) does
 * nothing and no public API resumes BLE. This code detects that state (2.4GHz
 * owns the radio but the link worker never started), logs it and stops; the
 * half needs a power cycle.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#include <zephyr/drivers/hwinfo.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <zmk/nemu_link/control.h>

LOG_MODULE_REGISTER(tsuki_boot_fallback, LOG_LEVEL_INF);

/*
 * zmk_nemu_link_debug_state() bit layout on a peripheral keyboard, as built by
 * zmk-feature-nemu-link 7472dd0668181c3fcab82f82c7973f737f4637a5 (zmk-v0.4,
 * src/link/link_esb.c, zmk_nemu_link_debug_state(); phase enum in
 * include/zmk/nemu_link/link.h). The public header does not promise these bit
 * positions, so config/west.yml pins that commit. Re-check both files before
 * moving the pin: a wrong reading either drops a connected half to BLE or stops
 * the fallback.
 *   bit 0     the 2.4GHz link worker is enabled
 *   bit 2     the link start is waiting for local USB readiness (start_pending,
 *             CONFIG_ZMK_NEMU_LINK_PERIPHERAL_WAIT_USB)
 *   bits 5-6  enum nemu_link_link_peripheral_phase
 *             (0 HELLO, 1 SYNCING, 2 UP, 3 LOST)
 * UP means the dongle acknowledged an authenticated state report.
 */
#define LINK_ENABLED_BIT BIT(0)
#define LINK_START_PENDING_BIT BIT(2)
#define LINK_PHASE_SHIFT 5
#define LINK_PHASE_MASK 0x03
#define LINK_PHASE_UP 2

#define POLL_MS 100
#define RETRY_MS 500
#define RETRY_LIMIT 20

static int settle_retries;
static int busy_retries;
static bool fallback_announced;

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

  uint8_t state = zmk_nemu_link_debug_state();

  if (!(state & LINK_ENABLED_BIT)) {
    /*
     * 2.4GHz owns the radio but its link worker is not running. Either a mode
     * change is still settling, the link start is still waiting for local USB
     * (start_pending), or nemu-link's boot switch to 2.4GHz failed. Give it
     * time to settle first.
     */
    if (settle_retries < RETRY_LIMIT) {
      settle_retries++;
      k_work_reschedule(&fallback_work, K_MSEC(RETRY_MS));
      return;
    }
    /*
     * Still waiting for USB: nemu-link has 2.4GHz selected (esb_active), so
     * request_mode(false) cancels the pending start and resumes BLE. Only a
     * failed switch, where nemu-link keeps BLE stopped and request_mode(false)
     * does nothing, is left for a power cycle; no public API resumes BLE there.
     */
    if (!(state & LINK_START_PENDING_BIT)) {
      LOG_ERR("2.4GHz did not start at boot and BLE cannot be resumed from here; power-cycle "
              "this half");
      return;
    }
    LOG_WRN("2.4GHz start still waiting for USB; switching to BLE");
  }

  if (!fallback_announced) {
    fallback_announced = true;
    LOG_WRN(
        "No 2.4GHz link within %d ms of boot; switching this half to BLE",
        CONFIG_TSUKI_BOOT_BLE_FALLBACK_TIMEOUT_MS);
  }
  int err = zmk_nemu_link_request_mode(false);

  if (err == -EBUSY && busy_retries < RETRY_LIMIT) {
    /* Another mode change is in flight. Look again shortly; the link may still come up. */
    busy_retries++;
    LOG_WRN("Mode change busy; retry %d/%d", busy_retries, RETRY_LIMIT);
    k_work_reschedule(&fallback_work, K_MSEC(RETRY_MS));
    return;
  }
  if (err) {
    LOG_ERR("BLE fallback request failed: %d", err);
    return;
  }
  /* The switch itself runs on nemu-link's mode queue; its result is logged there. */
  LOG_INF("BLE mode requested");
}

static bool woke_from_deep_sleep(void) {
  uint32_t cause = 0;

  if (hwinfo_get_reset_cause(&cause)) {
    return false;
  }
  /* The cause register accumulates until cleared; clear it so the next boot reads its own cause. */
  hwinfo_clear_reset_cause();
  LOG_INF("Reset cause 0x%08x", cause);
  return (cause & RESET_LOW_POWER_WAKE) != 0;
}

static int boot_fallback_init(void) {
  if (!IS_ENABLED(CONFIG_TSUKI_BOOT_BLE_FALLBACK_ON_WAKE) && woke_from_deep_sleep()) {
    LOG_INF("Woke from deep sleep; boot BLE fallback not armed");
    return 0;
  }
  LOG_INF(
      "Boot BLE fallback armed: BLE after %d ms without a 2.4GHz link",
      CONFIG_TSUKI_BOOT_BLE_FALLBACK_TIMEOUT_MS);
  k_work_schedule(&fallback_work, K_MSEC(POLL_MS));
  return 0;
}

SYS_INIT(boot_fallback_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
