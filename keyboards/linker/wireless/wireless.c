
// Copyright 2024 Su (@isuua)
// SPDX-License-Identifier: GPL-2.0-or-later

#include "quantum.h"
#include "wireless.h"
#include "smsg.h"
#include "action_util.h"

#ifndef WLS_INQUIRY_BAT_TIME
#    define WLS_INQUIRY_BAT_TIME 3000
#endif

#ifndef WLS_RESELECT_INTERVAL
#    define WLS_RESELECT_INTERVAL 5000 // ms between device re-selects while disconnected
#endif

static uint8_t wls_devs          = DEVS_USB;
static uint32_t wls_select_timer = 0;
#ifndef WLS_REPORT_REFRESH_DELAY
#    define WLS_REPORT_REFRESH_DELAY 30 // ms of no new reports before re-sending the final state
#endif

// Set when a keyboard report could not be delivered (link down or queue
// full), and after every report: once things are quiet the current key state
// is sent again, so the host never keeps a key "held" whose release was lost
// (dropped frame, or a late ACK that popped the next frame unsent).
static bool wls_report_pending     = false;
static bool wls_report_resending   = false;
static uint32_t wls_report_timer   = 0;

static void wireless_report_sent(void) {
    if (!wls_report_resending) {
        wls_report_pending = true;
        wls_report_timer   = sync_timer_read32();
    }
}

void last_matrix_activity_trigger(void);

static bool is_key_pressed_nkro(const report_nkro_t *report, uint8_t usage) {
    if ((usage >> 3) >= NKRO_REPORT_BITS) {
        return false;
    }
    return report->bits[usage >> 3] & (1 << (usage & 7));
}

/* Re-select the current device so the module reconnects and reports its
 * state. Rate-limited: re-sending the select on every report restarts the
 * module's reconnect each time, so it may never finish while you type. */
static void wireless_reselect(void) {
    if (sync_timer_elapsed32(wls_select_timer) >= WLS_RESELECT_INTERVAL) {
        wireless_devs_change(wls_devs, wls_devs, false);
    }
}

uint8_t wireless_keyboard_leds(void);
void wireless_send_keyboard(report_keyboard_t *report);
void wireless_send_nkro(report_nkro_t *report);
void wireless_send_mouse(report_mouse_t *report);
void wireless_send_extra(report_extra_t *report);

host_driver_t wireless_driver = {
    .keyboard_leds = wireless_keyboard_leds,
    .send_keyboard = wireless_send_keyboard,
    .send_nkro     = wireless_send_nkro,
    .send_mouse    = wireless_send_mouse,
    .send_extra    = wireless_send_extra,
};

void wireless_init(void) {

    md_init();
}

uint8_t wireless_keyboard_leds(void) {

    if (*md_getp_state() == MD_STATE_CONNECTED) {
        return *md_getp_indicator();
    }

    return 0;
}

void wireless_send_keyboard(report_keyboard_t *report) {
    uint8_t wls_report_kb[MD_SND_CMD_KB_LEN] = {0};

    if (*md_getp_state() != MD_STATE_CONNECTED) {
        wls_report_pending = true;
        wireless_reselect();
        return;
    }

    if (report != NULL) {
        // Copy from mods: with KEYBOARD_SHARED_EP the struct starts with a
        // report ID, which the module does not expect.
        memcpy(wls_report_kb, (uint8_t *)&report->mods, sizeof(wls_report_kb));
    }
    md_send_kb(wls_report_kb);
    wireless_report_sent();
}

void wireless_send_nkro(report_nkro_t *report) {
    static report_keyboard_t temp_report_keyboard = {0};
    uint8_t wls_report_nkro[MD_SND_CMD_NKRO_LEN]  = {0};

    if (*md_getp_state() != MD_STATE_CONNECTED) {
        wls_report_pending = true;
        wireless_reselect();
        return;
    }

    if (report != NULL) {
        report_nkro_t temp_report_nkro = *report;
        uint8_t key_count              = 0;

        temp_report_keyboard.mods = temp_report_nkro.mods;
        for (uint8_t i = 0; i < NKRO_REPORT_BITS; i++) {
            key_count += __builtin_popcount(temp_report_nkro.bits[i]);
        }

        // Drop released keys from the 6KRO slots. The old code consumed bits
        // from a shared copy while searching, so later slots could not find
        // keys that were still held, and it stopped at the first empty slot,
        // so a key in a slot after a gap was never released (stuck key).
        for (uint8_t i = 0; i < KEYBOARD_REPORT_KEYS; i++) {
            if (!temp_report_keyboard.keys[i]) {
                continue;
            }
            if (!is_key_pressed_nkro(&temp_report_nkro, temp_report_keyboard.keys[i])) {
                temp_report_keyboard.keys[i] = 0x00;
            }
        }

        /*
         * Use NKRO for sending when more than 6 keys are pressed
         * to solve the issue of the lack of a protocol flag in wireless mode.
         */

        temp_report_nkro = *report;

        for (uint8_t i = 0; i < key_count; i++) {
            uint8_t usageid;
            uint8_t idx, n = 0;

            for (n = 0; n < NKRO_REPORT_BITS && !temp_report_nkro.bits[n]; n++) {}
            usageid = (n << 3) | biton(temp_report_nkro.bits[n]);
            del_key_bit(&temp_report_nkro, usageid);

            for (idx = 0; idx < KEYBOARD_REPORT_KEYS; idx++) {
                if (temp_report_keyboard.keys[idx] == usageid) {
                    break;
                }
                if (temp_report_keyboard.keys[idx] == 0x00) {
                    temp_report_keyboard.keys[idx] = usageid;
                    break;
                }
            }

            if (idx == KEYBOARD_REPORT_KEYS && (usageid < (MD_SND_CMD_NKRO_LEN * 8))) {
                wls_report_nkro[usageid / 8] |= 0x01 << (usageid % 8);
            }
        }
    } else {
        memset(&temp_report_keyboard, 0, sizeof(temp_report_keyboard));
    }

    wireless_driver.send_keyboard(&temp_report_keyboard);
    md_send_nkro(wls_report_nkro);
    wireless_report_sent();
}

void wireless_send_mouse(report_mouse_t *report) {
    typedef struct {
        uint8_t buttons;
        int8_t x;
        int8_t y;
        int8_t v;
        int8_t h;
    } __attribute__((packed)) wls_report_mouse_t;

    wls_report_mouse_t wls_report_mouse = {0};

    if (*md_getp_state() != MD_STATE_CONNECTED) {
        wireless_reselect();
        return;
    }

    if (report != NULL) {
        // Module order is [buttons, x, y, v_wheel, h_wheel]; the wheels
        // were swapped, so the vertical wheel scrolled sideways.
        wls_report_mouse.buttons = report->buttons;
        wls_report_mouse.x       = report->x;
        wls_report_mouse.y       = report->y;
        wls_report_mouse.v       = report->v;
        wls_report_mouse.h       = report->h;
    }

    md_send_mouse((uint8_t *)&wls_report_mouse);
}

void wireless_send_extra(report_extra_t *report) {
    uint16_t usage = 0;

    if (*md_getp_state() != MD_STATE_CONNECTED) {
        wireless_reselect();
        return;
    }

    if (report != NULL) {
        usage = report->usage;

        switch (usage) {
            case 0x81:
            case 0x82:
            case 0x83: { // system usage
                usage = 0x01 << (usage - 0x81);
                md_send_system((uint8_t *)&usage);
            } break;
            default: {
                md_send_consumer((uint8_t *)&usage);
            } break;
        }
    }
}

void wireless_devs_change_user(uint8_t old_devs, uint8_t new_devs, bool reset) __attribute__((weak));
void wireless_devs_change_user(uint8_t old_devs, uint8_t new_devs, bool reset) {}

void wireless_devs_change_kb(uint8_t old_devs, uint8_t new_devs, bool reset) __attribute__((weak));
void wireless_devs_change_kb(uint8_t old_devs, uint8_t new_devs, bool reset) {}

void wireless_devs_change(uint8_t old_devs, uint8_t new_devs, bool reset) {
    bool changed = (old_devs == DEVS_USB) ? (new_devs != DEVS_USB) : (new_devs == DEVS_USB);

    if (changed) {
        set_transport((new_devs != DEVS_USB) ? TRANSPORT_WLS : TRANSPORT_USB);
    }

    if ((wls_devs != new_devs) || reset) {
        *md_getp_state()     = MD_STATE_DISCONNECTED;
        *md_getp_indicator() = 0;
    }

    wls_devs = new_devs;
    last_matrix_activity_trigger();

    wls_select_timer = sync_timer_read32();
    md_devs_change(new_devs, reset);
    wireless_devs_change_kb(old_devs, new_devs, reset);
    wireless_devs_change_user(old_devs, new_devs, reset);
}

uint8_t wireless_get_current_devs(void) {
    return wls_devs;
}

/* QMK only sends a report when the key state changes, so a report that was
 * lost is never retried and the host keeps the last delivered state: e.g. a
 * key held forever, repeating. Re-send the current state once the link is up,
 * the queue is empty and no new report came for WLS_REPORT_REFRESH_DELAY. */
static void wireless_resend_pending_report(void) {
    if (!wls_report_pending || get_transport() != TRANSPORT_WLS) {
        return;
    }
    if (*md_getp_state() != MD_STATE_CONNECTED || smsg_is_busy()) {
        return;
    }
    if (sync_timer_elapsed32(wls_report_timer) < WLS_REPORT_REFRESH_DELAY) {
        return;
    }

    wls_report_pending   = false;
    wls_report_resending = true;
#ifdef NKRO_ENABLE
    if (keymap_config.nkro) {
        wireless_send_nkro(nkro_report);
    } else
#endif
    {
        wireless_send_keyboard(keyboard_report);
    }
    wls_report_resending = false;
}

void wireless_pre_task(void) __attribute__((weak));
void wireless_pre_task(void) {}

void wireless_post_task(void) __attribute__((weak));
void wireless_post_task(void) {}

void wireless_task(void) {

    // QMK's protocol_post_init() installs the USB host driver after
    // keyboard_post_init_kb() has picked wireless at boot, so key reports went
    // to the stopped USB driver until the mode was switched by hand.
    if (get_transport() == TRANSPORT_WLS && host_get_driver() != &wireless_driver) {
        wls_transport_enable(true);
    }

    wireless_pre_task();
    lpwr_task();
    md_main_task();
    wireless_resend_pending_report();
    wireless_post_task();

    /* usb_remote_wakeup() should be invoked last so that we have chance
     * to switch to wireless after start-up when usb is not connected
     */
    if (get_transport() == TRANSPORT_USB) {
        usb_remote_wakeup();
    } else if (lpwr_get_state() == LPWR_NORMAL) {
        static uint32_t inqtimer = 0x00;

        if (sync_timer_elapsed32(inqtimer) >= (WLS_INQUIRY_BAT_TIME)) {
            if (md_inquire_bat()) {
                inqtimer = sync_timer_read32();
            }
        }
    }
}

// void housekeeping_task_kb(void) {
//
//     wireless_task();
// }
