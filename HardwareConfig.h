/**
 * ==============================================================================
 * HardwareConfig.h - Board Pin Definitions (the ONLY place pin numbers live)
 * ==============================================================================
 * Pins are named for what they DO, not how the stick is mounted:
 *   THROTTLE pin = the forward/back stick axis (must be GPIO0-GPIO5: analog)
 *   STEER pin    = the left/right stick axis   (must be GPIO0-GPIO5: analog)
 *
 * V1 and V2 use the same pins. They differ in how the battery feeds the ESP32:
 *   V1 = small booster board to the 5V pin, V2 = HT7833 regulator to the 3V3 pin.
 *
 * V5 is the new gamepad-shaped board: HT7833 regulator, two trigger buttons, a battery
 * reading on GPIO0 (which also drives the lights and the rumble motor), lights on GPIO0.
 *
 * Adding a board, for example V5:
 *   1. Copy the V2 block below its last line, change its first line to
 *        #elif defined(HARDWARE_V3)
 *      and set the pins from the V3 schematic.
 *   2. Test it on a real V3 board BEFORE pushing to main. The student flasher
 *      offers every board listed here.
 *   3. Update the board choice at the top of ESP_NOW_Controller.ino.
 *
 * BOARD_DESCRIPTION is shown on the web flasher, so students can tell boards apart.
 * Screen type: OLED_SH1106_128X64 (1.3" 128x64). Every screen is drawn for 128x64.
 */
#pragma once

// Words on the screens and in the help for the buttons. V1 and V2 have four buttons and a
// stick press. V5 has a five-way pad (UP, DOWN, LEFT, RIGHT, OK) and two triggers.
//   BTN_OK    chooses and saves             BTN_BACK  opens the menu, goes back, cancels
//   BTN_SPIN  spins the car, shows help     BTN_PLAY  plays the tune in the menu
#if defined(HARDWARE_V5)
  #define FIVE_BUTTONS
  #define BTN_OK    "OK"
  #define BTN_BACK  "LEFT"
  #define BTN_HELP  "the left trigger"
  #define BTN_SPIN  "left trigger"
  #define BTN_PLAY  "L-TRIG"
#else
  #define BTN_OK    "SEL"
  #define BTN_BACK  "MENU"
  #define BTN_HELP  "the stick"
  #define BTN_SPIN  "stick button"
  #define BTN_PLAY  "STICK"
#endif

#if (defined(HARDWARE_V1) + defined(HARDWARE_V2) + defined(HARDWARE_V5)) > 1
  #error "Pick only one board: HARDWARE_V1, HARDWARE_V2 or HARDWARE_V5"
#endif

#if defined(HARDWARE_V1)
  #define BOARD_VERSION_STR "ESP32-C3 RC Controller V1"
  #define BOARD_DESCRIPTION "Has a small booster board that makes 5 V"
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

#elif defined(HARDWARE_V2)
  #define BOARD_VERSION_STR "ESP32-C3 RC Controller V2"
  #define BOARD_DESCRIPTION "Has an HT7833 regulator (small, 3 legs) and no booster board"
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

#elif defined(HARDWARE_V5)
  #define BOARD_VERSION_STR "ESP32-C3 RC Controller V5"
  #define BOARD_DESCRIPTION "Gamepad shape with two triggers, lights and a rumble motor"
  #define DEBUG_SERIAL_OUTPUT false  // true: print raw stick readings to Serial
  #define OLED_SH1106_128X64
  #define OLED_SDA_PIN      5
  #define OLED_SCL_PIN      6
  #define JOYSTICK_THROTTLE_PIN 3    // forward/back
  #define JOYSTICK_STEER_PIN    4    // left/right
  // Five-way pad: UP and DOWN move, LEFT goes back (and opens the menu), RIGHT goes in, OK chooses.
  #define UP_BUTTON_PIN     1
  #define DOWN_BUTTON_PIN   2        // read at start-up: holding it while switching on must not stop the boot
  #define MENU_BUTTON_PIN   10       // LEFT: menu, back, cancel. Held at power-on = pairing
  #define RIGHT_BUTTON_PIN  7        // RIGHT: open an item, save (same as OK)
  #define SELECT_BUTTON_PIN 9        // OK. Holding it at power-on puts the chip in download mode (blank screen)
  // Triggers
  #define SPIN_BUTTON_PIN   8        // left trigger: spins the car; help and tune preview in the menu
  #define RIGHT_TRIGGER_PIN 21       // behind a 1k resistor, because the chip prints on this pin at start-up
  #define PIEZO_PIN         20
  // GPIO0 does three jobs: battery voltage (analog input, the default), lights (WS2812 data)
  // and rumble (held HIGH). In the RC firmware it stays an analog input.
  #define BATTERY_SENSE_PIN     0
  #define BATTERY_SENSE_DIVIDER 11   // 10k + 1k: the pin sees battery voltage / 11 (0 dB range, up to 750 mV)

#else
  #error "No board chosen. Set the board line at the top of ESP_NOW_Controller.ino."
#endif
