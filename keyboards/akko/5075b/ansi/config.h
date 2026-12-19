// Copyright 2024 yangzheng20003 (@yangzheng20003)
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#define USB_POWER_EN_PIN                    B1 // USB ENABLE pin
#define LED_POWER_EN_PIN                    A8 // LED ENABLE pin (Akko official firmware switches A8 with RGB on/off and sleep; A5 is never used)
#define HS_BAT_CABLE_PIN                    A7 // USB insertion detection pin
#define HS_LED_BOOSTING_PIN                 B9 // LED BOOSTING (official firmware drives B9 from the cable state; A9 must stay high while awake)

#define BAT_FULL_PIN                        A15
#define BAT_FULL_STATE                      1

#define HS_RGB_INDICATOR_COUNT              99
#define HS_RGB_BAT_COUNT                    1

#define MD_BT1_NAME                         "Akko 5075-1"
#define MD_BT2_NAME                         "Akko 5075-2"
#define MD_BT3_NAME                         "Akko 5075-3"
#define MD_DONGLE_PRODUCT                   "Akko 2.4G VIA KB"

/* Device Connection RGB Indicator Light Index And Color */
#define HS_RGB_BLINK_INDEX_BT1              41
#define HS_RGB_BLINK_INDEX_BT2              40
#define HS_RGB_BLINK_INDEX_BT3              39
#define HS_RGB_BLINK_INDEX_2G4              38
#define HS_RGB_BLINK_INDEX_USB              37

#define HS_LBACK_COLOR_BT1                  RGB_RED
#define HS_LBACK_COLOR_BT2                  RGB_BLUE
#define HS_LBACK_COLOR_BT3                  RGB_YELLOW
#define HS_LBACK_COLOR_2G4                  RGB_GREEN
#define HS_LBACK_COLOR_USB                  RGB_WHITE

#define HS_PAIR_COLOR_BT1                   RGB_RED
#define HS_PAIR_COLOR_BT2                   RGB_BLUE
#define HS_PAIR_COLOR_BT3                   RGB_YELLOW
#define HS_PAIR_COLOR_2G4                   RGB_GREEN
#define HS_PAIR_COLOR_USB                   RGB_WHITE

/* Battery */
#define BATTERY_CAPACITY_LOW                15
#define BATTERY_CAPACITY_STOP               0
#define RGB_MATRIX_BAT_INDEX_MAP            {16, 17, 18, 19, 20, 21, 22, 23, 24, 25}

/* Status Indicator Lamp */
#define HS_MATRIX_BLINK_INDEX_BAT           0
#define HS_BAT_LED_LEVEL                    0x50 // brightness of the battery LED (0-255)
#define HS_BAT_LED_RED_BELOW                5    // percent
#define HS_BAT_LED_YELLOW_BELOW             20   // percent
#define HS_CAPS_PIN                         C5
#define HS_WIN_LOCK_PIN                     B0

#define HS_RGB_BLINK_INDEX_WIN              53
#define HS_RGB_BLINK_INDEX_MAC              54

// Rear mode switch (Akko's code called these the Win/Mac pins).
#define HS_2G4_DEF_PIN                      C15 // low: 2.4G side
#define HS_BT_DEF_PIN                       C14 // low: BT side; both high: USB (middle)

/* UART */
#define UART_DRIVER                         SD3
#define UART_TX_PIN                         C10
#define UART_RX_PIN                         C11
#define UART_RX_PAL_MODE                    7 // also used directly by common/wireless/lpwr_wb32.c

/* Encoder */
// ENCODER_MAP_KEY_DELAY is left to its default (TAP_CODE_DELAY), as on the
// wired 5075: Akko's 1 ms sent each volume step as a near-instant tap.
#define ENCODER_DEFAULT_POS                 0x3 // the knob rests with both pins high (same as the wired 5075)

/* SPI */
#define SPI_DRIVER                          SPIDQ
#define SPI_SCK_PIN                         B3
#define SPI_MOSI_PIN                        B5
#define SPI_MISO_PIN                        B4

/* Flash */
#define EXTERNAL_FLASH_SPI_SLAVE_SELECT_PIN C12
#define WEAR_LEVELING_LOGICAL_SIZE          (WEAR_LEVELING_BACKING_SIZE / 2)

/* RGB Matrix */
#define RGB_MATRIX_FRAMEBUFFER_EFFECTS
#define RGB_MATRIX_KEYPRESSES

/* WS2812 */
#define WS2812_SPI_DRIVER  SPIDM2
#define WS2812_SPI_DIVISOR 32
/* RGB Light */
#define RGBLIGHT_LED_COUNT 22
#define RGBLIGHT_DISABLE_KEYCODES


/* rgb_record */
#define ENABLE_RGB_MATRIX_RGBR_PLAY
#define RGBREC_CHANNEL_NUM         4
#define EECONFIG_CONFINFO_USE_SIZE (4 + 16)
#define EECONFIG_RGBREC_USE_SIZE   (RGBREC_CHANNEL_NUM * MATRIX_ROWS * MATRIX_COLS * 2)
#define EECONFIG_USER_DATA_SIZE    (EECONFIG_RGBREC_USE_SIZE + EECONFIG_CONFINFO_USE_SIZE)
/* offsets inside the user datablock */
#define RGBREC_EECONFIG_OFFSET     0
#define CONFINFO_EECONFIG_OFFSET   (EECONFIG_RGBREC_USE_SIZE)
