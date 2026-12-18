// Akko's custom rgblight effects for the 5075b side strip.
//
// Akko's fork made rgblight_effect_breathing/rainbow_mood weak and added a
// rainbow_swirl hook in quantum/rgblight/rgblight.c. Modern QMK has neither,
// so these effects run from rgb_effect_akko_task() on their own timer and
// write into akko_buf, which replaces the stock effect's output in led[].

#include "rgb_effect.h"
#include "timer.h"
#include "progmem.h"
#include "color.h"

extern const uint8_t RGBLED_BREATHING_INTERVALS[] PROGMEM;
extern const uint8_t RGBLED_RAINBOW_MOOD_INTERVALS[] PROGMEM;
extern const uint8_t RGBLED_RAINBOW_SWIRL_INTERVALS[] PROGMEM;

static rgb_t akko_buf[RGBLIGHT_LED_COUNT];

static void akko_set_all(uint8_t r, uint8_t g, uint8_t b) {
    for (uint8_t j = 0; j < RGBLIGHT_LED_COUNT; j++) {
        akko_buf[j] = (rgb_t){.r = r, .g = g, .b = b};
    }
}

static void akko_sethsv(uint8_t hue, uint8_t sat, uint8_t val, uint8_t index) {
    if (index < RGBLIGHT_LED_COUNT) {
        akko_buf[index] = hsv_to_rgb((hsv_t){.h = hue, .s = sat, .v = val});
    }
}

static void akko_effect_breathing(animation_status_t *anim) {
    static uint8_t i, r, g, b, dir;

    switch (i) {
        case 0: {
            if (dir == 0) {
                if (r < breathing_val - 1)
                    r += 2;
                else
                    r++;
            }
            if (r == breathing_val) dir = 1;
            if (dir == 1) {
                if (r > 1)
                    r -= 2;
                else
                    r--;
                if (r == 0) {
                    dir = 0;
                    i   = 1;
                }
            }
        } break;
        case 1: {
            if (dir == 0) {
                if (g < breathing_val - 1)
                    g += 2;
                else
                    g++;
            }
            if (g == breathing_val) dir = 1;
            if (dir == 1) {
                if (g > 1)
                    g -= 2;
                else
                    g--;
                if (g == 0) {
                    dir = 0;
                    i   = 2;
                }
            }
        } break;
        case 2: {
            if (dir == 0) {
                if (b < breathing_val - 1)
                    b += 2;
                else
                    b++;
            }
            if (b == breathing_val) dir = 1;
            if (dir == 1) {
                if (b > 1)
                    b -= 2;
                else
                    b--;

                if (b == 0) {
                    dir = 0;
                    i   = 3;
                }
            }
        } break;
        case 3: {
            if (dir == 0) {
                if (r < breathing_val - 1) {
                    r += 2;
                    b += 2;
                } else {
                    r++;
                    b++;
                }
            }
            if (r == breathing_val) dir = 1;
            if (dir == 1) {
                if (r > 1) {
                    r -= 2;
                    b -= 2;
                } else {
                    r--;
                    b--;
                }
                if (r == 0) {
                    dir = 0;
                    i   = 4;
                }
            }
        } break;
        case 4: {
            if (dir == 0) {
                if (r < breathing_val - 1) {
                    r += 2;
                    g += 2;
                } else {
                    r++;
                    g++;
                }
            }
            if (r == breathing_val) dir = 1;
            if (dir == 1) {
                if (r > 1) {
                    r -= 2;
                    g -= 2;
                } else {
                    r--;
                    g--;
                }
                if (r == 0) {
                    dir = 0;
                    i   = 5;
                }
            }
        } break;
        case 5: {
            if (dir == 0) {
                if (g < breathing_val - 1) {
                    g += 2;
                    b += 2;
                } else {
                    g++;
                    b++;
                }
            }
            if (g == breathing_val) dir = 1;
            if (dir == 1) {
                if (g > 1) {
                    g -= 2;
                    b -= 2;
                } else {
                    g--;
                    b--;
                }
                if (g == 0) {
                    dir = 0;
                    i   = 6;
                }
            }
        } break;
        case 6: {
            if (dir == 0) {
                if (g < breathing_val - 1) {
                    g += 2;
                    b += 2;
                    r += 2;
                } else {
                    g++;
                    r++;
                    b++;
                }
            }
            if (g == breathing_val) dir = 1;
            if (dir == 1) {
                if (g > 1) {
                    g -= 2;
                    b -= 2;
                    r -= 2;
                } else {
                    g--;
                    r--;
                    b--;
                }
                if (g == 0) {
                    dir = 0;
                    i   = 0;
                }
            }
        } break;
        default:
            break;
    }
    akko_set_all(r, g, b);
}

static void akko_effect_rainbow_mood(animation_status_t *anim) {
    static uint8_t i = 0, r = rainbow_mood, g = 0, b = 0;

    if (rgblight_config.enable) {
        akko_set_all(r, g, b);

        if (i == 0) {
            if (g < rainbow_mood - 1) {
                r -= 2;
                g += 2;
            } else {
                r--;
                g++;
            }
            if (g == rainbow_mood) i = 1;
        }
        if (i == 1) {
            if (b < rainbow_mood - 1) {
                g -= 2;
                b += 2;
            } else {
                g--;
                b++;
            }
            if (b == rainbow_mood) i = 2;
        }
        if (i == 2) {
            if (r < rainbow_mood - 1) {
                b -= 2;
                r += 2;
            } else {
                b--;
                r++;
            }
            if (r == rainbow_mood) i = 0;
        }
    }
}

static void akko_effect_rainbow_swirl(animation_status_t *anim) {
    uint8_t hue;
    uint8_t i;

    for (i = 0; i < rgblight_ranges.effect_num_leds / 2; i++) {
        hue = (RGBLIGHT_RAINBOW_SWIRL_RANGE / rgblight_ranges.effect_num_leds * i + anim->current_hue);
        akko_sethsv(hue, rgblight_config.sat, rgblight_config.val, i + rgblight_ranges.effect_start_pos);
        akko_sethsv(hue, rgblight_config.sat, rgblight_config.val, rgblight_ranges.effect_num_leds - 1 - i + rgblight_ranges.effect_start_pos);
    }

    if (anim->delta % 2) {
        anim->current_hue++;
        anim->current_hue++;
        anim->current_hue++;
    } else {
        anim->current_hue--;
        anim->current_hue--;
        anim->current_hue--;
    }
}

void rgb_effect_akko_task(void) {
    static animation_status_t anim;
    static uint16_t           last_timer;
    static uint8_t            last_mode;

    if (!rgblight_is_enabled()) {
        return;
    }

    uint8_t mode = rgblight_get_mode();
    uint8_t interval;
    void (*effect)(animation_status_t *);

    if (mode >= RGBLIGHT_MODE_BREATHING && mode < RGBLIGHT_MODE_BREATHING + 4) {
        anim.delta = mode - RGBLIGHT_MODE_BREATHING;
        interval   = pgm_read_byte(&RGBLED_BREATHING_INTERVALS[anim.delta]);
        effect     = akko_effect_breathing;
    } else if (mode >= RGBLIGHT_MODE_RAINBOW_MOOD && mode < RGBLIGHT_MODE_RAINBOW_MOOD + 3) {
        anim.delta = mode - RGBLIGHT_MODE_RAINBOW_MOOD;
        interval   = pgm_read_byte(&RGBLED_RAINBOW_MOOD_INTERVALS[anim.delta]);
        effect     = akko_effect_rainbow_mood;
    } else if (mode >= RGBLIGHT_MODE_RAINBOW_SWIRL && mode < RGBLIGHT_MODE_RAINBOW_SWIRL + 6) {
        anim.delta = mode - RGBLIGHT_MODE_RAINBOW_SWIRL;
        interval   = pgm_read_byte(&RGBLED_RAINBOW_SWIRL_INTERVALS[anim.delta / 2]);
        effect     = akko_effect_rainbow_swirl;
    } else {
        last_mode = 0;
        return;
    }

    if (mode != last_mode) {
        last_mode = mode;
        last_timer = timer_read();
        effect(&anim);
    } else if (timer_elapsed(last_timer) >= interval) {
        last_timer += interval;
        if (timer_elapsed(last_timer) >= interval) {
            last_timer = timer_read(); // fell behind, resync
        }
        effect(&anim);
    }

    for (uint8_t j = 0; j < RGBLIGHT_LED_COUNT; j++) {
        led[j] = akko_buf[j];
    }
}