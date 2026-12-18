SRC += rgb_record/rgb_record.c

ifeq ($(strip $(RGBLIGHT_ENABLE)), yes)
	SRC += rgb_record/rgb_rgblight.c
endif
