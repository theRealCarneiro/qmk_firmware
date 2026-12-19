RGB_MATRIX_CUSTOM_USER = yes
RGBLIGHT_DRIVER = custom

# Code shared by the ANSI and ISO boards.
VPATH += keyboards/akko/5075b/common
include keyboards/akko/5075b/common/rgb_record/rgb_record.mk
include keyboards/akko/5075b/common/wls/wls.mk
include keyboards/akko/5075b/common/wireless/wireless.mk
