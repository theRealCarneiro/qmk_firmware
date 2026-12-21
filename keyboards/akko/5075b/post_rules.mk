# Code shared by the ANSI and ISO boards.
VPATH += keyboards/akko/5075b/common
include keyboards/akko/5075b/common/wls/wls.mk
include keyboards/akko/5075b/common/wireless/wireless.mk

# The side strip is the end of the RGB matrix chain; rgblight only stores
# its colours and the matrix draws them (common/rgb_rgblight.c).
RGBLIGHT_DRIVER = custom
ifeq ($(strip $(RGBLIGHT_ENABLE)), yes)
	SRC += rgb_rgblight.c
endif
