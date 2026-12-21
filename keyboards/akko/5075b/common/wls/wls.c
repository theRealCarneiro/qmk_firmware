#include "wls.h"
static ioline_t col_pins[MATRIX_COLS] = MATRIX_COL_PINS;

// Rear switch: one side pulls HS_2G4_DEF_PIN low, the other pulls
// HS_BT_DEF_PIN low, and the middle leaves both high. Without the cable the
// middle position also cuts the battery, so the board is off there.
static uint8_t hs_switch_read(void) {
    bool bt  = !gpio_read_pin(HS_BT_DEF_PIN);
    bool g24 = !gpio_read_pin(HS_2G4_DEF_PIN);

    if (bt && !g24) return hs_bt;
    if (g24 && !bt) return hs_2g4;
    return hs_usb;
}

static uint8_t hs_switch_stable = hs_none; // last accepted position
static uint8_t hs_switch_last   = hs_none; // last raw reading

static uint8_t hs_switch_bt_devs(uint8_t saved_devs, uint8_t last_btdev) {
    if (saved_devs >= DEVS_BT1 && saved_devs <= DEVS_BT5) return saved_devs;
    if (last_btdev >= DEVS_BT1 && last_btdev <= DEVS_BT5) return last_btdev;
    return DEVS_BT1;
}

// Device to start in: the one the switch selects. On the BT side keep the
// saved BT slot (BT1-3 are still chosen with the Fn keys).
uint8_t hs_switch_boot_devs(uint8_t saved_devs, uint8_t last_btdev) {
    uint8_t pos      = hs_switch_read();
    hs_switch_stable = pos;
    hs_switch_last   = pos;

    switch (pos) {
        case hs_bt:
            return hs_switch_bt_devs(saved_devs, last_btdev);
        case hs_2g4:
            return DEVS_2G4;
        default:
            return DEVS_USB;
    }
}

// Switch the device when the rear switch moves. Only a change of position
// acts, so the Fn mode keys keep working while the switch stays put. A new
// position must read the same twice in a row (HS_MODEIO_DETECTION_TIME
// apart), so sliding through the middle with the cable in does not bounce
// through USB.
bool hs_modeio_detection(bool update, uint8_t *mode, uint8_t lsat_btdev) {
    static uint32_t scan_timer = 0x00;
    if ((update != true) && (timer_elapsed32(scan_timer) <= (HS_MODEIO_DETECTION_TIME))) {
        return false;
    }
    scan_timer = timer_read32();

    uint8_t now_mode = hs_switch_read();
    bool settled     = (now_mode == hs_switch_last);
    hs_switch_last   = now_mode;
    *mode            = now_mode;

    if (!settled || now_mode == hs_switch_stable) {
        return false;
    }
    hs_switch_stable = now_mode;

    switch (now_mode) {
        case hs_bt:
            wireless_devs_change(wireless_get_current_devs(), hs_switch_bt_devs(wireless_get_current_devs(), lsat_btdev), false);
            break;
        case hs_2g4:
            wireless_devs_change(wireless_get_current_devs(), DEVS_2G4, false);
            break;
        default:
            wireless_devs_change(wireless_get_current_devs(), DEVS_USB, false);
            break;
    }
    hs_rgb_blink_set_timer(timer_read32());
    return true;
}
static uint32_t hs_linker_rgb_timer = 0x00;

bool hs_mode_scan(bool update, uint8_t moude, uint8_t lsat_btdev) {

    if (hs_modeio_detection(update, &moude, lsat_btdev)) {

        return true;
    }
    hs_rgb_blink_hook();
    return false;
}

void hs_rgb_blink_set_timer(uint32_t time) {
    hs_linker_rgb_timer = time;
}

uint32_t hs_rgb_blink_get_timer(void) {
    return hs_linker_rgb_timer;
}

bool hs_rgb_blink_hook() {
    static uint8_t last_status;

    if (last_status != *md_getp_state()) {
        last_status = *md_getp_state();
        hs_rgb_blink_set_timer(0x00);
    }

    switch (*md_getp_state()) {
        case MD_STATE_NONE: {
            hs_rgb_blink_set_timer(0x00);
        } break;

        case MD_STATE_DISCONNECTED:
            if (hs_rgb_blink_get_timer() == 0x00) {
                hs_rgb_blink_set_timer(timer_read32());
                extern void wireless_devs_change_kb(uint8_t old_devs, uint8_t new_devs, bool reset);
                wireless_devs_change_kb(wireless_get_current_devs(), wireless_get_current_devs(), false);
            } else {
                // On the cable, keep looking for the host instead of
                // stopping the radio and going to sleep.
                if (!hs_cable_present() && timer_elapsed32(hs_rgb_blink_get_timer()) >= HS_LBACK_TIMEOUT) {
                    hs_rgb_blink_set_timer(timer_read32());
                    md_send_devctrl(MD_SND_CMD_DEVCTRL_USB);
                    wait_ms(200);
                    lpwr_set_timeout_manual(true);
                }
            }
            break; // was an implicit fall-through into the CONNECTED case
        case MD_STATE_CONNECTED:
            if (hs_rgb_blink_get_timer() == 0x00) {
                hs_rgb_blink_set_timer(timer_read32());
            } else {
                if (timer_elapsed32(hs_rgb_blink_get_timer()) >= HS_SLEEP_TIMEOUT) {
                    hs_rgb_blink_set_timer(timer_read32());
                    lpwr_set_timeout_manual(true);
                }
            }
            break;
        default:
            break;
    }
    return true;
}

void lpwr_exti_init_hook(void) {

#ifdef HS_BT_DEF_PIN
    gpio_set_pin_input_high(HS_BT_DEF_PIN);
    waitInputPinDelay();
    palEnableLineEvent(HS_BT_DEF_PIN, PAL_EVENT_MODE_BOTH_EDGES);
#endif

#ifdef HS_2G4_DEF_PIN
    gpio_set_pin_input_high(HS_2G4_DEF_PIN);
    waitInputPinDelay();
    palEnableLineEvent(HS_2G4_DEF_PIN, PAL_EVENT_MODE_BOTH_EDGES);
#endif

    if (lower_sleep) {
#if DIODE_DIRECTION == ROW2COL
        for (uint8_t i = 0; i < ARRAY_SIZE(col_pins); i++) {
            if (col_pins[i] != NO_PIN) {
                gpio_set_pin_output(col_pins[i]);
                gpio_write_pin_high(col_pins[i]);
            }
        }
#endif
    }
    gpio_set_pin_input(HS_BAT_CABLE_PIN);
    waitInputPinDelay();
    palEnableLineEvent(HS_BAT_CABLE_PIN, PAL_EVENT_MODE_RISING_EDGE);
}

void palcallback_cb(uint8_t line) {
    switch (line) {
        case PAL_PAD(HS_BAT_CABLE_PIN): {
            lpwr_set_sleep_wakeupcd(LPWR_WAKEUP_CABLE);
        } break;
#ifdef HS_BT_DEF_PIN
        case PAL_PAD(HS_2G4_DEF_PIN): {
            lpwr_set_sleep_wakeupcd(LPWR_WAKEUP_SWITCH);
        } break;
#endif

#ifdef HS_2G4_DEF_PIN
        case PAL_PAD(HS_BT_DEF_PIN): {
            lpwr_set_sleep_wakeupcd(LPWR_WAKEUP_SWITCH);
        } break;
#endif
        default: {

        } break;
    }
}

void lpwr_stop_hook_pre(void) {

    gpio_write_pin_low(LED_POWER_EN_PIN);
    gpio_write_pin_low(A9);
    gpio_write_pin_low(HS_LED_BOOSTING_PIN);

    gpio_write_pin_high(HS_CAPS_PIN);
    gpio_write_pin_high(HS_WIN_LOCK_PIN);

    if (lower_sleep) {
        md_send_devctrl(MD_SND_CMD_DEVCTRL_USB);
        wait_ms(200);
        lpwr_set_sleep_wakeupcd(LPWR_WAKEUP_UART);
    }
}

void lpwr_stop_hook_post(void) {
    if (lower_sleep) {
        switch (lpwr_get_sleep_wakeupcd()) {
            case LPWR_WAKEUP_USB:
            case LPWR_WAKEUP_CABLE: {
                lower_sleep = false;
                lpwr_set_state(LPWR_WAKEUP);
            } break;
            default: {
                lpwr_set_state(LPWR_STOP);
            } break;
        }
    }
}
