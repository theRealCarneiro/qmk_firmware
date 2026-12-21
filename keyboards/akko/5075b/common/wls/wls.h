#include QMK_KEYBOARD_H

#include "quantum.h"
#include <stdbool.h>
#include "wireless.h"

#define HS_MODEIO_DETECTION_TIME          50
#define HS_LBACK_TIMEOUT                  (30 * 1000)
#define HS_SLEEP_TIMEOUT                  (1 * 60000) //(1 * 60000)

enum modeio_mode {
    hs_none = 0,
    hs_usb,
    hs_bt,
    hs_2g4,
    hs_wireless
};

extern bool lower_sleep;

// True while the USB cable powers the board (HS_BAT_CABLE_PIN is high).
static inline bool hs_cable_present(void) {
    return gpio_read_pin(HS_BAT_CABLE_PIN);
}
bool hs_rgb_blink_hook(void);
bool hs_mode_scan(bool update, uint8_t moude, uint8_t lsat_btdev);
bool hs_modeio_detection(bool update, uint8_t *mode, uint8_t lsat_btdev);
uint8_t hs_switch_boot_devs(uint8_t saved_devs, uint8_t last_btdev);
void hs_rgb_blink_set_timer(uint32_t time);
