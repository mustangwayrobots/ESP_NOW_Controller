/**
 * ==============================================================================
 * HardwareConfig.h - Board Pin Definitions (the ONLY place pin numbers live)
 * ==============================================================================
 * Pins are named for what they DO, not how the stick is mounted:
 *   THROTTLE pin = the forward/back stick axis (must be GPIO0-GPIO5: analog)
 *   STEER pin    = the left/right stick axis   (must be GPIO0-GPIO5: analog)
 *
 * Adding a board, for example V2:
 *   1. Copy the V1 block below its last line, change its first line to
 *        #elif defined(HARDWARE_V2)
 *      and set the pins from the V2 schematic.
 *   2. Test it on a real V2 board BEFORE pushing to main. The student flasher
 *      offers every board listed here.
 *   3. Update the board choice at the top of ESP_NOW_Controller.ino.
 *
 * BOARD_DESCRIPTION is shown on the web flasher, so students can tell boards apart.
 * Screen type: OLED_SH1106_128X64 (1.3" 128x64). Every screen is drawn for 128x64.
 */
#pragma once

#if defined(HARDWARE_V1)
  #define BOARD_VERSION_STR "ESP32-C3 RC Controller V1"
  #define BOARD_DESCRIPTION "1.3 inch screen, joystick and four buttons"
  #define DEBUG_SERIAL_OUTPUT false  // true: print raw stick readings to Serial
  #define OLED_SH1106_128X64
  #define OLED_SDA_PIN      5
  #define OLED_SCL_PIN      6
  #define JOYSTICK_THROTTLE_PIN 3    // forward/back
  #define JOYSTICK_STEER_PIN    4    // left/right
  #define SPIN_BUTTON_PIN   7        // pressing the stick
  #define MENU_BUTTON_PIN   10
  #define SELECT_BUTTON_PIN 8
  #define UP_BUTTON_PIN     1
  #define DOWN_BUTTON_PIN   0
  #define PIEZO_PIN         20

#else
  #error "No board chosen. Set the board line at the top of ESP_NOW_Controller.ino."
#endif
