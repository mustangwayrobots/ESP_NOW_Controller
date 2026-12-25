/**
 * ==============================================================================
 * ESP NOW Controller - handheld controller for the ESP NOW CAR (ESP32-C3)
 * ==============================================================================
 * Start here. setup() runs once at power-on and picks a mode:
 *   Normal Mode   setupNormalMode.ino, then loopNormalMode.ino over and over
 *   Pairing Mode  setupBindingMode.ino, then loopBindingMode.ino over and over
 */
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <Preferences.h>
#include <Wire.h>
#include <U8g2lib.h>
#include "ConfigData.h"

// --- Board choice: change HARDWARE_V1 below to HARDWARE_V2 or HARDWARE_V5 for those boards ---
// (A build that passes -DHARDWARE_Vx, like the GitHub flasher build, overrides this.)
#if !defined(HARDWARE_V1) && !defined(HARDWARE_V2) && !defined(HARDWARE_V5)
  #define HARDWARE_V1
#endif
#include "HardwareConfig.h" // Pin numbers and screen type per board

// The GitHub build passes the commit it was built from; Arduino IDE builds do not
#ifndef BUILD_COMMIT
  #define BUILD_COMMIT local
#endif
#define TEXT_OF_(x) #x
#define TEXT_OF(x)  TEXT_OF_(x)

Preferences preferences;

// --- Display driver, picked by the screen type in HardwareConfig.h ---
#if defined(OLED_SH1106_128X64)
  U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE);
#else
  #error "No screen type set for this board in HardwareConfig.h"
#endif

// --- Shared variables (declared for every tab in ConfigData.h) ---
int  currentSettings[SETTING_COUNT];
RC_Packet_Structure SendingData;
uint8_t cachedCarMac[6];
bool carPaired = false;

static bool normalMode = true;

// "Pair a car" in the menu leaves this note for the next start-up. RTC memory
// survives a restart but not a power-off, so it can never get stuck.
const uint32_t PAIR_REQUEST = 0x50414952;
RTC_NOINIT_ATTR static uint32_t restartNote;

void restartIntoPairing() {
  restartNote = PAIR_REQUEST;
  ESP.restart();
}

void setup() {
  setCpuFrequencyMhz(80);
  Serial.begin(115200);
  Serial.printf("\nSTARTING %s, build %s\n", BOARD_VERSION_STR, TEXT_OF(BUILD_COMMIT));

  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  u8g2.setBusClock(400000);   // fast I2C: a full screen takes about 25 ms
  u8g2.begin();
  u8g2.setFlipMode(1);
  u8g2.setContrast(255);

  bool quietStart = startedFromSleep();   // also frees the buzzer pin
  pinMode(PIEZO_PIN, OUTPUT);
  pinMode(MENU_BUTTON_PIN, INPUT_PULLUP);
  pinMode(SELECT_BUTTON_PIN, INPUT_PULLUP);
  pinMode(SPIN_BUTTON_PIN, INPUT_PULLUP);
  pinMode(UP_BUTTON_PIN, INPUT_PULLUP);
  pinMode(DOWN_BUTTON_PIN, INPUT_PULLUP);
#ifdef LEFT_TRIGGER_PIN
  pinMode(LEFT_TRIGGER_PIN, INPUT_PULLUP);
  pinMode(RIGHT_TRIGGER_PIN, INPUT_PULLUP);
#endif
#ifdef BATTERY_SENSE_PIN
  analogSetPinAttenuation(BATTERY_SENSE_PIN, ADC_0db);   // 0 to 750 mV: the battery divided by 11
#endif

  loadSettings();
  readInputs();

  bool pairNow = menuButton.down || restartNote == PAIR_REQUEST;
  restartNote = 0;

  if (pairNow) {
    normalMode = false;
    setupBindingMode();
    return;
  }

  if (startedFromBrownout()) quietStart = true;
  if (!quietStart) playTune(currentSettings[SET_POWER_ON_TUNE]);   // any button skips it
  if (!stickIsCalibrated()) calibrateStick();     // first power-on
  setupNormalMode();
}

void loop() {
  if (normalMode) loopNormalMode();
  else            loopBindingMode();
}
