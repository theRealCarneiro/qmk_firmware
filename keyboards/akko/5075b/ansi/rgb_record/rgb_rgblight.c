// rgblight "custom" driver for the 5075b side light strip.
//
// The strip is physically wired as the last RGBLIGHT_LED_COUNT LEDs of the
// RGB matrix chain, so rgblight never drives hardware itself: the driver only
// stores colours in `led[]`, and the RGB matrix indicator callback copies them
// onto the matrix every frame.
//
// Ported from Akko's fork, which patched quantum/rgblight/rgblight.c to make
// this work. Modern QMK supports it through RGBLIGHT_DRIVER = custom.

#include "rgb_rgblight.h"
#include "rgb_effect.h"
#include "rgblight.h"

rgb_t led[RGBLIGHT_LED_COUNT];

static void rgblight_strip_init(void) {}

static void rgblight_strip_set_color(int index, uint8_t red, uint8_t green, uint8_t blue) {
    if (index < 0 || index >= RGBLIGHT_LED_COUNT) {
        return;
    }
    led[index].r = red;
    led[index].g = green;
    led[index].b = blue;
}

static void rgblight_strip_set_color_all(uint8_t red, uint8_t green, uint8_t blue) {
    for (int i = 0; i < RGBLIGHT_LED_COUNT; i++) {
        rgblight_strip_set_color(i, red, green, blue);
    }
}

static void rgblight_strip_flush(void) {}

const rgblight_driver_t rgblight_driver = {
    .init          = rgblight_strip_init,
    .set_color     = rgblight_strip_set_color,
    .set_color_all = rgblight_strip_set_color_all,
    .flush         = rgblight_strip_flush,
};

bool rgb_matrix_indicators_advanced_rgblight(uint8_t led_min, uint8_t led_max) {
    rgb_effect_akko_task();

    for (uint8_t i = 0; i < RGBLIGHT_LED_COUNT; i++) {
        rgb_matrix_set_color(RGB_MATRIX_LED_COUNT - RGBLIGHT_LED_COUNT + i, led[i].r, led[i].g, led[i].b);
    }

    return true;
}
