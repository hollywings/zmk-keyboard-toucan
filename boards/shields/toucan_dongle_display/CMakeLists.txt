# SPDX-License-Identifier: MIT
#
# Display hardware for the Toucan dongle is configured almost entirely through
# devicetree (ST7789V controller, SPI, backlight PWM, ambient sensor) in
# toucan_dongle_display.overlay. The dongle_screen_host shield owns the status
# screen and theme renderer. This shield additionally contributes the
# backlight power management listener that pairs with
# CONFIG_ZMK_DISPLAY_BLANK_ON_IDLE to fully darken the screen on idle.

if(CONFIG_ZMK_DISPLAY)
  zephyr_library_include_directories(${CMAKE_SOURCE_DIR}/include)
  zephyr_library_sources(src/screen_backlight.c)
endif()
