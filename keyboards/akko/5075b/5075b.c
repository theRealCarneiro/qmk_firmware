// Copyright 2024 yangzheng20003 (@yangzheng20003)
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Akko 5075B (ANSI and ISO). This file only does what the hardware needs: wireless and
// mode handling, battery and charging, the LED power rails and the side
// strip. Akko's convenience features (RGB presets and effect list, RGB
// recording, WASD/arrow swap, Ctrl/App swap, Mac shortcuts and layer keys,
// key-press blinks, factory white-light test, 3 s EE_CLR, EEPROM wipe on
// QK_BOOT) were removed so the board behaves like the wired 5075; keymaps
// and the userspace handle that kind of thing.

#include QMK_KEYBOARD_H
#include <hal.h>
#include "usb_main.h"
#include "wls/wls.h"
#include "rgb_rgblight.h"

#ifdef WIRELESS_ENABLE
#    include "wireless.h"
#    include "usb_main.h"
#    include "lowpower.h"
#endif

// Saved in the 32-bit keyboard EEPROM word.
typedef union {
    uint32_t raw;
    struct {
        uint8_t flag : 1; // never 0 once written, so 0 means "not initialised"
        uint8_t devs : 3;
        uint8_t last_btdevs : 3;
    };
} confinfo_t;
static confinfo_t confinfo;

static uint32_t post_init_timer = 0x00;
static bool     charging_state  = false;
static bool     bat_full_flag   = false;
static bool     bat_query_held  = false; // HS_BATQ held: show the battery bar
static uint32_t bat_query_start = 0;     // when HS_BATQ was pressed (bar animation)
bool            lower_sleep     = false; // empty battery: deep sleep until the cable is plugged

static void confinfo_update(void) {
    eeconfig_update_kb(confinfo.raw);
}

static void confinfo_init(void) {
    confinfo.raw = eeconfig_read_kb();
    if (!confinfo.raw) {
        confinfo.flag        = true;
        confinfo.devs        = DEVS_USB;
        confinfo.last_btdevs = DEVS_BT1;
        confinfo_update();
    }
}

void keyboard_post_init_kb(void) {
    confinfo_init();

#ifdef LED_POWER_EN_PIN
    gpio_set_pin_output(LED_POWER_EN_PIN);
    if (rgb_matrix_get_val() != 0) gpio_write_pin_high(LED_POWER_EN_PIN);

    gpio_set_pin_output(HS_LED_BOOSTING_PIN);
    gpio_write_pin_high(HS_LED_BOOSTING_PIN);

    gpio_set_pin_output(A9);
    gpio_write_pin_high(A9);
#endif

    // Caps and Win-lock LEDs are not used on this board's ANSI firmware.
    // They are active low: drive them high so they stay off instead of
    // floating (the official firmware does the same).
    gpio_set_pin_output(HS_WIN_LOCK_PIN);
    gpio_write_pin_high(HS_WIN_LOCK_PIN);
    gpio_set_pin_output(HS_CAPS_PIN);
    gpio_write_pin_high(HS_CAPS_PIN);

#ifdef USB_POWER_EN_PIN
    gpio_write_pin_low(USB_POWER_EN_PIN);
    gpio_set_pin_output(USB_POWER_EN_PIN);
#endif

#ifdef HS_BAT_CABLE_PIN
    gpio_set_pin_input(HS_BAT_CABLE_PIN);
#endif

#ifdef BAT_FULL_PIN
    gpio_set_pin_input_high(BAT_FULL_PIN);
#endif

    gpio_set_pin_input_high(HS_BT_DEF_PIN);
    gpio_set_pin_input_high(HS_2G4_DEF_PIN);
    waitInputPinDelay();

#ifdef WIRELESS_ENABLE
    wireless_init();
    // Start in the mode the rear switch selects. Restoring a saved wireless
    // mode while the switch is on USB stopped USB in the middle of
    // enumeration, and the host waited ~5 s for a timeout before retrying.
    confinfo.devs = hs_switch_boot_devs(confinfo.devs, confinfo.last_btdevs);
    wireless_devs_change(!confinfo.devs, confinfo.devs, false);
    post_init_timer = timer_read32();
#endif

    keyboard_post_init_user();
}

#ifdef WIRELESS_ENABLE

void usb_power_connect(void) {
#    ifdef USB_POWER_EN_PIN
    gpio_write_pin_low(USB_POWER_EN_PIN);
#    endif
}

void usb_power_disconnect(void) {
#    ifdef USB_POWER_EN_PIN
    gpio_write_pin_high(USB_POWER_EN_PIN);
#    endif
}

void suspend_power_down_kb(void) {
#    ifdef LED_POWER_EN_PIN
    gpio_write_pin_low(LED_POWER_EN_PIN);
#    endif

    suspend_power_down_user();
}

void suspend_wakeup_init_kb(void) {
#    ifdef LED_POWER_EN_PIN
    if (rgb_matrix_get_val() != 0) gpio_write_pin_high(LED_POWER_EN_PIN);
#    endif

    wireless_devs_change(wireless_get_current_devs(), wireless_get_current_devs(), false);
    suspend_wakeup_init_user();
    hs_rgb_blink_set_timer(timer_read32());
}

// No idle sleep in USB mode or while the cable powers the board (any mode):
// sleep only saves battery. This hook is checked before every sleep request,
// including the manual ones from common/wls/wls.c.
bool lpwr_is_allow_timeout_hook(void) {
    return wireless_get_current_devs() != DEVS_USB && !hs_cable_present();
}

void wireless_post_task(void) {
    // Once the module has had time to boot: ask its version, enable its own
    // 30 min sleep in BT and 2.4G, and select the device again.
    if (post_init_timer && timer_elapsed32(post_init_timer) >= 100) {
        md_send_devctrl(MD_SND_CMD_DEVCTRL_FW_VERSION);
        md_send_devctrl(MD_SND_CMD_DEVCTRL_SLEEP_BT_EN);
        md_send_devctrl(MD_SND_CMD_DEVCTRL_SLEEP_2G4_EN);
        wireless_devs_change(!confinfo.devs, confinfo.devs, false);
        post_init_timer = 0x00;
    }

    hs_mode_scan(false, confinfo.devs, confinfo.last_btdevs);
}

// Holding a device key for WLS_KEYCODE_PAIR_TIME starts pairing.
static uint32_t wls_process_long_press(uint32_t trigger_time, void *cb_arg) {
    uint16_t keycode = *((uint16_t *)cb_arg);

    switch (keycode) {
        case KC_BT1:
            wireless_devs_change(wireless_get_current_devs(), DEVS_BT1, true);
            break;
        case KC_BT2:
            wireless_devs_change(wireless_get_current_devs(), DEVS_BT2, true);
            break;
        case KC_BT3:
            wireless_devs_change(wireless_get_current_devs(), DEVS_BT3, true);
            break;
        case KC_2G4:
            wireless_devs_change(wireless_get_current_devs(), DEVS_2G4, true);
            break;
        default:
            break;
    }

    return 0;
}

static bool process_record_wls(uint16_t keycode, keyrecord_t *record) {
    static uint16_t       keycode_shadow               = 0x00;
    static deferred_token wls_process_long_press_token = INVALID_DEFERRED_TOKEN;

    keycode_shadow = keycode;

#    ifndef WLS_KEYCODE_PAIR_TIME
#        define WLS_KEYCODE_PAIR_TIME 3000
#    endif

#    define WLS_KEYCODE_EXEC(wls_dev)                                                                                          \
        do {                                                                                                                   \
            if (record->event.pressed) {                                                                                       \
                if (wireless_get_current_devs() != wls_dev)                                                                    \
                    wireless_devs_change(wireless_get_current_devs(), wls_dev, false);                                         \
                if (wls_process_long_press_token == INVALID_DEFERRED_TOKEN) {                                                  \
                    wls_process_long_press_token = defer_exec(WLS_KEYCODE_PAIR_TIME, wls_process_long_press, &keycode_shadow); \
                }                                                                                                              \
            } else {                                                                                                           \
                cancel_deferred_exec(wls_process_long_press_token);                                                            \
                wls_process_long_press_token = INVALID_DEFERRED_TOKEN;                                                         \
            }                                                                                                                  \
            hs_rgb_blink_set_timer(timer_read32());                                                                            \
        } while (false)

    switch (keycode) {
        case KC_BT1:
            WLS_KEYCODE_EXEC(DEVS_BT1);
            break;
        case KC_BT2:
            WLS_KEYCODE_EXEC(DEVS_BT2);
            break;
        case KC_BT3:
            WLS_KEYCODE_EXEC(DEVS_BT3);
            break;
        case KC_2G4:
            WLS_KEYCODE_EXEC(DEVS_2G4);
            break;
        case KC_USB:
            WLS_KEYCODE_EXEC(DEVS_USB);
            break;
        default:
            return true;
    }

    return false;
}
#endif // WIRELESS_ENABLE

bool process_record_kb(uint16_t keycode, keyrecord_t *record) {
#ifdef WIRELESS_ENABLE
    // Typing keeps the connected link from going to sleep.
    if (*md_getp_state() == MD_STATE_CONNECTED) {
        hs_rgb_blink_set_timer(timer_read32());
    }
#endif

    if (!process_record_user(keycode, record)) {
        return false;
    }

#ifdef WIRELESS_ENABLE
    if (!process_record_wls(keycode, record)) {
        return false;
    }
#endif

    switch (keycode) {
        // The LED supply is cut at brightness 0 to save battery; the WS2812s
        // draw current even when black.
        case RM_VALU:
            if (record->event.pressed) {
                gpio_write_pin_high(LED_POWER_EN_PIN);
            }
            break;
        case RM_VALD:
            if (record->event.pressed && rgb_matrix_get_val() <= RGB_MATRIX_VAL_STEP) {
                gpio_write_pin_low(LED_POWER_EN_PIN);
            }
            break;

        case HS_BATQ: {
            // Battery bar while held, in any mode. The bar is drawn by the RGB
            // matrix task, which does not run while RGB is off, and LED power
            // is cut at brightness 0, so turn both on (without saving).
            static bool batq_rgb_was_enabled;
            if (record->event.pressed && !bat_query_held) {
                batq_rgb_was_enabled = rgb_matrix_is_enabled();
                if (!batq_rgb_was_enabled) rgb_matrix_enable_noeeprom();
                gpio_write_pin_high(LED_POWER_EN_PIN);
                bat_query_start = timer_read32();
                bat_query_held  = true;
            } else if (!record->event.pressed && bat_query_held) {
                bat_query_held = false;
                if (!batq_rgb_was_enabled) rgb_matrix_disable_noeeprom();
                if (rgb_matrix_get_val() == 0) gpio_write_pin_low(LED_POWER_EN_PIN);
            }
            return false;
        }

        default:
            break;
    }

    return true;
}

// The two small LEDs beside the battery LED (active low). By default they
// follow Caps Lock (left) and GUI lock (right). A keymap/userspace can take
// them over: led_update_user() returning false frees the Caps LED, and
// hs_win_lock_led_user() returning false frees the GUI lock LED.
bool led_update_kb(led_t led_state) {
    bool res = led_update_user(led_state);
    if (res) {
        gpio_write_pin(HS_CAPS_PIN, !led_state.caps_lock);
    }
    return res;
}

__attribute__((weak)) bool hs_win_lock_led_user(void) {
    return true;
}

// Shut down after a minute at empty battery (not charging).
static void bat_low_power_check(void) {
    static uint32_t battery_process_time = 0;

    if (charging_state || *md_getp_bat() > BATTERY_CAPACITY_STOP) {
        battery_process_time = 0;
        return;
    }
    if (!battery_process_time) {
        battery_process_time = timer_read32();
    }
    if (timer_elapsed32(battery_process_time) > 60000) {
        battery_process_time = 0;
        lower_sleep          = true;
        lpwr_set_timeout_manual(true);
    }
}

// Workaround for a lost SETUP in the WB32 USB driver (ChibiOS-Contrib
// WB32/LLD/USBv1). When the end of one control transfer and the next SETUP
// packet arrive in the same EP0 interrupt, usb_serve_ep0_handler() only
// completes the transfer and leaves the SETUP waiting in the FIFO, and no
// new interrupt comes for it. The host then gets NAKs until its 5 s timeout,
// so the keyboard took 5-10 s (or several reconnects) to work after
// switching to USB. Measured on the board: a SETUP stuck 5088 ms with the
// driver idle, between the address and the configuration.
// If a SETUP has been waiting with the driver idle for 2 ms or more (the
// interrupt handles it in microseconds), serve it here, with the USB
// interrupt masked so the driver is not entered twice.
static void usb_ep0_lost_setup_check(void) {
    static uint32_t seen = 0;

    if (USB_DRIVER.state == USB_STOP || USB_DRIVER.state == USB_UNINIT) {
        seen = 0;
        return;
    }

    NVIC_DisableIRQ((IRQn_Type)WB32_USB1_NUMBER); // keeps a pending interrupt pending
    uint8_t index   = WB32_USB->INDEX;
    WB32_USB->INDEX = 0;
    uint8_t csr0    = WB32_USB->CSR0;
    bool    idle    = USB_DRIVER.ep0state == USB_EP0_STP_WAITING || USB_DRIVER.ep0state == USB_EP0_ERROR;

    if ((csr0 & USB_CSR0_OUTPKTRDY) && idle) {
        if (!seen) {
            seen = timer_read32() | 1;
        } else if (timer_elapsed32(seen) >= 2) {
            seen = 0;
            if (csr0 & USB_CSR0_SETUPEND) WB32_USB->CSR0 = USB_CSR0_SVDSETUPEND;
            _usb_isr_invoke_setup_cb(&USB_DRIVER, 0);
            WB32_USB->INDEX = 0;
        }
    } else {
        seen = 0;
    }

    WB32_USB->INDEX = index;
    NVIC_EnableIRQ((IRQn_Type)WB32_USB1_NUMBER);
}

void housekeeping_task_kb(void) {
    usb_ep0_lost_setup_check();
    wireless_task();

    uint8_t         hs_now_mode;
    static uint32_t hs_current_time;

    charging_state = gpio_read_pin(HS_BAT_CABLE_PIN);
    bat_full_flag  = gpio_read_pin(BAT_FULL_PIN);

    if (charging_state && bat_full_flag) {
        hs_now_mode = MD_SND_CMD_DEVCTRL_CHARGING_DONE;
    } else if (charging_state) {
        hs_now_mode = MD_SND_CMD_DEVCTRL_CHARGING;
    } else {
        hs_now_mode = MD_SND_CMD_DEVCTRL_CHARGING_STOP;
    }

    // Tell the module the charging state when it changes (and every 10 s as
    // a refresh). The battery level is polled by wireless_task() in wireless
    // mode; here only in USB mode.
    static uint8_t  hs_last_mode = 0xFF;
    static uint32_t hs_inqvol_time;
    if (hs_now_mode != hs_last_mode || !hs_current_time || timer_elapsed32(hs_current_time) > 10000) {
        hs_last_mode    = hs_now_mode;
        hs_current_time = timer_read32();
        md_send_devctrl(hs_now_mode);
    }
    if (get_transport() == TRANSPORT_USB && timer_elapsed32(hs_inqvol_time) > 3000) {
        hs_inqvol_time = timer_read32();
        md_inquire_bat();
    }

    bat_low_power_check();

    // The LED boost converter is off while the cable powers the board.
    gpio_write_pin(HS_LED_BOOSTING_PIN, charging_state ? 0 : 1);

    if (hs_win_lock_led_user()) {
        gpio_write_pin(HS_WIN_LOCK_PIN, !keymap_config.no_gui);
    }

    housekeeping_task_user();
}

#ifdef RGB_MATRIX_ENABLE

#    ifdef WIRELESS_ENABLE
// Device key blinks while (re)connecting or pairing.
static bool     wls_rgb_indicator_reset    = false;
static uint32_t wls_rgb_indicator_timer    = 0x00;
static uint32_t wls_rgb_indicator_interval = 0;
static uint32_t wls_rgb_indicator_times    = 0;
static uint32_t wls_rgb_indicator_index    = 0;
static RGB      wls_rgb_indicator_rgb      = {0};

static void rgb_matrix_wls_indicator_set(uint8_t index, RGB rgb, uint32_t interval, uint8_t times) {
    wls_rgb_indicator_timer    = timer_read32();
    wls_rgb_indicator_index    = index;
    wls_rgb_indicator_interval = interval;
    wls_rgb_indicator_times    = times * 2;
    wls_rgb_indicator_rgb      = rgb;
}

// Middle LED blinks in the mode's colour after a mode change (rear switch,
// Fn keys, boot) for at least HS_MODE_FLASH_MS and until the link is up,
// then shows the battery again. It also blinks whenever the link is lost.
#        ifndef HS_MODE_FLASH_MS
#            define HS_MODE_FLASH_MS 1000
#        endif
static uint32_t mode_flash_start = 0;

void wireless_devs_change_kb(uint8_t old_devs, uint8_t new_devs, bool reset) {
    wls_rgb_indicator_reset = reset;

    if (old_devs != new_devs) {
        mode_flash_start = timer_read32() | 1; // never 0 (= not flashing)
    }

    if (confinfo.devs != wireless_get_current_devs()) {
        confinfo.devs = wireless_get_current_devs();
        if (confinfo.devs >= DEVS_BT1 && confinfo.devs <= DEVS_BT3) confinfo.last_btdevs = confinfo.devs;
        confinfo_update();
    }

    uint32_t interval = reset ? 200 : 500;
    switch (new_devs) {
        case DEVS_USB:
            rgb_matrix_wls_indicator_set(HS_RGB_BLINK_INDEX_USB, reset ? (RGB){HS_LBACK_COLOR_USB} : (RGB){HS_PAIR_COLOR_USB}, interval, 1);
            break;
        case DEVS_BT1:
            rgb_matrix_wls_indicator_set(HS_RGB_BLINK_INDEX_BT1, reset ? (RGB){HS_LBACK_COLOR_BT1} : (RGB){HS_PAIR_COLOR_BT1}, interval, 1);
            break;
        case DEVS_BT2:
            rgb_matrix_wls_indicator_set(HS_RGB_BLINK_INDEX_BT2, reset ? (RGB){HS_LBACK_COLOR_BT2} : (RGB){HS_PAIR_COLOR_BT2}, interval, 1);
            break;
        case DEVS_BT3:
            rgb_matrix_wls_indicator_set(HS_RGB_BLINK_INDEX_BT3, reset ? (RGB){HS_LBACK_COLOR_BT3} : (RGB){HS_PAIR_COLOR_BT3}, interval, 1);
            break;
        case DEVS_2G4:
            rgb_matrix_wls_indicator_set(HS_RGB_BLINK_INDEX_2G4, (RGB){HS_LBACK_COLOR_2G4}, interval, 1);
            break;
        default:
            break;
    }
}

static bool rgb_matrix_wls_indicator_cb(void) {
    if (*md_getp_state() != MD_STATE_CONNECTED) {
        wireless_devs_change_kb(wireless_get_current_devs(), wireless_get_current_devs(), wls_rgb_indicator_reset);
        return true;
    }

    // refresh led
    led_wakeup();

    return false;
}

static void rgb_matrix_wls_indicator(void) {
    if (!wls_rgb_indicator_timer) {
        return;
    }

    if (timer_elapsed32(wls_rgb_indicator_timer) >= wls_rgb_indicator_interval) {
        wls_rgb_indicator_timer = timer_read32();

        if (wls_rgb_indicator_times) {
            wls_rgb_indicator_times--;
        }

        if (wls_rgb_indicator_times <= 0) {
            wls_rgb_indicator_timer = 0x00;
            if (rgb_matrix_wls_indicator_cb() != true) {
                return;
            }
        }
    }

    if (wls_rgb_indicator_times % 2) {
        rgb_matrix_set_color(wls_rgb_indicator_index, wls_rgb_indicator_rgb.r, wls_rgb_indicator_rgb.g, wls_rgb_indicator_rgb.b);
    } else {
        rgb_matrix_set_color(wls_rgb_indicator_index, 0x00, 0x00, 0x00);
    }
}

// Battery/charge indicator: the middle of the three small LEDs above the
// arrows, which is the first LED of the WS2812 chain. It is drawn on every
// frame, after everything else, so RGB effects never paint it:
//   charging      -> green
//   charge done   -> off
//   on battery    -> blinking red below HS_BAT_LED_BLINK_BELOW (off by
//                    default), red below HS_BAT_LED_RED_BELOW (5 %), yellow
//                    below HS_BAT_LED_YELLOW_BELOW (20 %), otherwise off
// While HS_BATQ is held it shows the current mode instead, in the colours
// the device keys blink with (config.h HS_LBACK_COLOR_*).
static void mode_indicator(uint8_t led_min, uint8_t led_max, bool on) {
    RGB rgb = {0, 0, 0};

    if (on) {
        switch (wireless_get_current_devs()) {
            case DEVS_BT1: rgb = (RGB){HS_LBACK_COLOR_BT1}; break;
            case DEVS_BT2: rgb = (RGB){HS_LBACK_COLOR_BT2}; break;
            case DEVS_BT3: rgb = (RGB){HS_LBACK_COLOR_BT3}; break;
            case DEVS_2G4: rgb = (RGB){HS_LBACK_COLOR_2G4}; break;
            default:       rgb = (RGB){HS_LBACK_COLOR_USB}; break;
        }
        rgb.r = (uint16_t)rgb.r * HS_MODE_LED_LEVEL / 0xFF;
        rgb.g = (uint16_t)rgb.g * HS_MODE_LED_LEVEL / 0xFF;
        rgb.b = (uint16_t)rgb.b * HS_MODE_LED_LEVEL / 0xFF;
    }

    RGB_MATRIX_INDICATOR_SET_COLOR(HS_MATRIX_BLINK_INDEX_BAT, rgb.r, rgb.g, rgb.b);
}

// The current mode has a working link: USB configured by the host (or the
// host asleep), or the 2.4G/BT module connected.
static bool hs_link_up(void) {
    if (wireless_get_current_devs() == DEVS_USB) {
        return USB_DRIVER.state == USB_ACTIVE || USB_DRIVER.state == USB_SUSPENDED;
    }
    return *md_getp_state() == MD_STATE_CONNECTED;
}

static void bat_indicators(uint8_t led_min, uint8_t led_max) {
    uint8_t bat = *md_getp_bat();
    uint8_t r = 0x00, g = 0x00;

    if (bat_query_held) {
        mode_indicator(led_min, led_max, true);
        return;
    }

    // After a mode change, and for as long as the current mode has no link,
    // blink in the mode's colour (250 ms on/off): at least HS_MODE_FLASH_MS,
    // so the change shows even when the link comes up at once.
    if (mode_flash_start && timer_elapsed32(mode_flash_start) >= HS_MODE_FLASH_MS) {
        mode_flash_start = 0;
    }
    if (mode_flash_start || !hs_link_up()) {
        uint32_t t = mode_flash_start ? timer_elapsed32(mode_flash_start) : timer_read32();
        mode_indicator(led_min, led_max, ((t / 250) & 1) == 0);
        return;
    }

    if (charging_state) {
        if (!bat_full_flag) g = HS_BAT_LED_LEVEL;
    } else if (bat < HS_BAT_LED_BLINK_BELOW) {
        if ((timer_read32() / 500) & 1) r = HS_BAT_LED_LEVEL; // red, blinking
    } else if (bat < HS_BAT_LED_RED_BELOW) {
        r = HS_BAT_LED_LEVEL;
    } else if (bat < HS_BAT_LED_YELLOW_BELOW) {
        r = HS_BAT_LED_LEVEL;
        g = HS_BAT_LED_LEVEL;
    }

    RGB_MATRIX_INDICATOR_SET_COLOR(HS_MATRIX_BLINK_INDEX_BAT, r, g, 0x00);
}

// HS_BATQ: battery level as a bar on the number row (one key per 10 %), in
// the same colours as the middle LED (HS_BAT_LED_* thresholds): green, then
// yellow, red, and blinking red; all other key LEDs off. With the cable
// plugged in the bar fills up in a loop instead of standing still.
#        define BAT_BAR_VAL 150
#        ifndef BAT_BAR_STEP_MS
#            define BAT_BAR_STEP_MS 100 // cable plugged: time per key while filling
#        endif
#        ifndef BAT_BAR_HOLD_MS
#            define BAT_BAR_HOLD_MS 1000 // cable plugged: full bar shown before restarting
#        endif

// Only touches LEDs in [led_min, led_max): QMK draws the frame in chunks, and
// writing outside the chunk repainted the middle LED black after it had
// been drawn. The middle LED (battery/mode) is left to bat_indicators().
static void bat_query_bar(uint8_t led_min, uint8_t led_max) {
    static const uint8_t bar[10] = RGB_MATRIX_BAT_INDEX_MAP;
    uint8_t              bat     = *md_getp_bat();

#        ifdef RGBLIGHT_ENABLE
    uint8_t keys_end = RGB_MATRIX_LED_COUNT - RGBLIGHT_LED_COUNT;
#        else
    uint8_t keys_end = RGB_MATRIX_LED_COUNT;
#        endif
    for (uint8_t i = 0; i < keys_end; i++) {
        if (i != HS_MATRIX_BLINK_INDEX_BAT) {
            RGB_MATRIX_INDICATOR_SET_COLOR(i, 0, 0, 0);
        }
    }

    uint8_t r = 0x00, g = BAT_BAR_VAL; // green
    if (bat < HS_BAT_LED_BLINK_BELOW) {
        g = 0x00;
        r = ((timer_read32() / 500) & 1) ? BAT_BAR_VAL : 0x00; // red, blinking
    } else if (bat < HS_BAT_LED_RED_BELOW) {
        g = 0x00;
        r = BAT_BAR_VAL;
    } else if (bat < HS_BAT_LED_YELLOW_BELOW) {
        r = BAT_BAR_VAL;
    }

    uint8_t level = bat / 10; // keys for the current charge, at least one
    if (level < 1) level = 1;
    if (level > 10) level = 10;

    // With the cable plugged in, the bar fills key by key up to the level,
    // stays full for BAT_BAR_HOLD_MS so the level can be read, and starts
    // again. Without the cable it is static.
    uint8_t shown = level;
    if (charging_state) {
        uint32_t period = (uint32_t)level * BAT_BAR_STEP_MS + BAT_BAR_HOLD_MS;
        uint32_t t      = timer_elapsed32(bat_query_start) % period;
        if (t < (uint32_t)level * BAT_BAR_STEP_MS) {
            shown = t / BAT_BAR_STEP_MS + 1;
        }
    }

    for (uint8_t i = 0; i < shown; i++) {
        RGB_MATRIX_INDICATOR_SET_COLOR(bar[i], r, g, 0x00);
    }
}
#    endif // WIRELESS_ENABLE

bool rgb_matrix_indicators_advanced_kb(uint8_t led_min, uint8_t led_max) {
#    ifdef WIRELESS_ENABLE
    if (bat_query_held) {
        bat_query_bar(led_min, led_max);
    } else
#    endif
        if (rgb_matrix_indicators_advanced_user(led_min, led_max)) {
#    ifdef RGBLIGHT_ENABLE
        // The side strip is the end of the matrix chain, fed by rgblight.
        rgb_matrix_indicators_advanced_rgblight(led_min, led_max);
#    endif
#    ifdef WIRELESS_ENABLE
        rgb_matrix_wls_indicator();
#    endif
    }

#    ifdef WIRELESS_ENABLE
    // Last, so neither effects nor user indicators overwrite it.
    bat_indicators(led_min, led_max);
#    endif

    return false;
}

#endif // RGB_MATRIX_ENABLE

void lpwr_wakeup_hook(void) {
    hs_mode_scan(false, confinfo.devs, confinfo.last_btdevs);

    if (rgb_matrix_get_val() != 0)
        gpio_write_pin_high(LED_POWER_EN_PIN);
    else
        gpio_write_pin_low(LED_POWER_EN_PIN);

    gpio_write_pin_high(HS_LED_BOOSTING_PIN);
    gpio_write_pin_high(A9);

    // The small LEDs were switched off before sleeping: show Caps Lock again.
    led_update_kb(host_keyboard_led_state());
}
