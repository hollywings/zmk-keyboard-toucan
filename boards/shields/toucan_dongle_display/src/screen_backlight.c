/*
 * Backlight power management for the Toucan dongle display.
 *
 * ZMK's CONFIG_ZMK_DISPLAY_BLANK_ON_IDLE path (enabled in this shield's
 * .conf) puts the ST7789V panel into its DISP_OFF state on idle and back
 * to DISP_ON when activity resumes, so the panel itself is truly off
 * rather than showing a black frame. That path does not touch this
 * board's PWM backlight, because the zmk,display-led chosen node is
 * intentionally left unset (the dongle screen engine owns brightness).
 *
 * This listener completes the picture: when the dongle goes idle it
 * turns the backlight fully off (no gray glow from a lit backlight
 * behind a dark panel), and when activity resumes it restores the
 * configured CONFIG_ZMK_DONGLE_SCREEN_BRIGHTNESS level.
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/led.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

#include <zmk/event_manager.h>
#include <zmk/events/activity_state_changed.h>

LOG_MODULE_REGISTER(screen_backlight);

#define DISP_BL_NODE DT_NODELABEL(disp_bl)
#define DISP_BL_DEV DEVICE_DT_GET(DT_PARENT(DISP_BL_NODE))
#define DISP_BL_IDX DT_NODE_CHILD_IDX(DISP_BL_NODE)

#if CONFIG_ZMK_DONGLE_SCREEN_BRIGHTNESS > 0
#define DISP_BL_ACTIVE_PERCENT CONFIG_ZMK_DONGLE_SCREEN_BRIGHTNESS
#else
#define DISP_BL_ACTIVE_PERCENT 80
#endif

/* Percent to restore on the next work run; 0 means off. */
static atomic_t target_percent;

static struct k_work_delayable backlight_work;

static void backlight_work_cb(struct k_work *work) {
    ARG_UNUSED(work);

    const struct device *dev = DISP_BL_DEV;

    if (!device_is_ready(dev)) {
        return;
    }

    int percent = (int)atomic_get(&target_percent);

    if (percent > 0) {
        led_set_brightness(dev, DISP_BL_IDX, (uint8_t)percent);
        LOG_INF("backlight on: %d%%", percent);
    } else {
        led_off(dev, DISP_BL_IDX);
        LOG_INF("backlight off (idle)");
    }
}

static int backlight_event_handler(const zmk_event_t *eh) {
    const struct zmk_activity_state_changed *ev = as_zmk_activity_state_changed(eh);

    if (ev == NULL) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    if (ev->state == ZMK_ACTIVITY_ACTIVE) {
        atomic_set(&target_percent, DISP_BL_ACTIVE_PERCENT);
        /* Defer the PWM update off the event context; the short delay lets
         * ZMK's display unblank work run first so the panel is already
         * refreshing when the backlight comes back on. */
        k_work_reschedule_for_queue(&k_sys_work_q, &backlight_work, K_MSEC(100));
    } else {
        /* IDLE and SLEEP both blank the display; darken the backlight
         * immediately so no glow remains behind the blanked panel. */
        atomic_set(&target_percent, 0);
        k_work_reschedule_for_queue(&k_sys_work_q, &backlight_work, K_NO_WAIT);
    }

    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(screen_backlight, backlight_event_handler);
ZMK_SUBSCRIPTION(screen_backlight, zmk_activity_state_changed);

static int screen_backlight_init(void) {
    k_work_init_delayable(&backlight_work, backlight_work_cb);
    return 0;
}

SYS_INIT(screen_backlight_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
