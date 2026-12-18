#pragma once

#include "rgblight.h"

#define RGBLIGHT_RAINBOW_SWIRL_RANGE 255

extern rgblight_config_t rgblight_config;
extern rgb_t             led[RGBLIGHT_LED_COUNT];

/* Applies Akko's own versions of the breathing, rainbow mood and rainbow
 * swirl rgblight modes on top of the stock effects. Call once per frame. */
void rgb_effect_akko_task(void);
