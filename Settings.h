// ==============================================================================
// Settings.h - Every menu item, all in one place
// ==============================================================================
// To add a setting:
//   1. Add a name at the END of the SettingId list (before SETTING_COUNT).
//      Its number is where it is saved in flash, so never reorder or remove names.
//   2. Add one line to settingsTable[]. The menu shows the lines in this order,
//      so put it wherever it makes sense to a driver.
//   3. Use it in the code as:   currentSettings[SET_MAX_SPEED]
// If you forget a line, or list one twice, the build stops and tells you.
// ==============================================================================
#pragma once
#include "songs2.h"   // NUM_SONGS

enum SettingId {
  SET_MAX_SPEED,       // 0
  SET_FORWARD_TRIM,    // 1
  SET_REVERSE_TRIM,    // 2
  SET_ACCEL_RATE,      // 3
  SET_STEER_RATE,      // 4
  SET_STEER_EXPO,      // 5
  SET_SPIN_SPEED,      // 6
  SET_MOTOR_A_DIR,     // 7
  SET_MOTOR_B_DIR,     // 8
  SET_MOTOR_SWAP,      // 9
  SET_WEAPON_ON,       // 10
  SET_WEAPON_OFF,      // 11
  SET_TEST_TRIM,       // 12
  SET_DEADZONE,        // 13
  SET_ZERO_THROTTLE,   // 14 (set by "Calibrate stick")
  SET_ZERO_STEER,      // 15 (set by "Calibrate stick")
  SET_POWER_ON_TUNE,   // 16
  SET_DEFAULTS,        // 17 (menu action, nothing saved)
  SET_INFO_HELP,       // 18 (menu action, nothing saved)
  SET_CALIBRATE,       // 19 (menu action, nothing saved)
  SET_PAIR_CAR,        // 20 (menu action, nothing saved)
  SET_START_POWER,     // 21
  SET_CLASS_CODE,      // 22
  SET_MATCH_SECONDS,   // 23
  SET_REFEREE,         // 24 (menu action, nothing saved)
  SET_CAR_SOUNDS,      // 25
  SET_RECORD_RUN,      // 26 (menu action, nothing saved)
  SET_PLAY_RUN,        // 27 (menu action, nothing saved)
  SETTING_COUNT        // always last: this is the number of settings
};

// What kind of value it is. This decides how it is shown.
enum SettingKind {
  KIND_NUMBER,      // 20
  KIND_PERCENT,     // 50%
  KIND_TRIM,        // +5
  KIND_DEGREES,     // 90 degrees
  KIND_SECONDS,     // 3 s
  KIND_DIRECTION,   // Normal / Reversed
  KIND_YES_NO,      // Yes / No
  KIND_TUNE,        // Off, or the name of the tune
  KIND_ACTION,      // does something when selected, nothing is saved
  KIND_HIDDEN       // saved, but not shown in the menu
};

struct Setting {
  SettingId   id;
  const char* label;        // up to 15 characters
  SettingKind kind;
  int         min;
  int         max;
  int         factory;      // factory default
  const char* help;         // about 75 characters (4 lines of 21 on the screen)
};

const int STICK_CENTER_DEFAULT = 2048;   // both centers at exactly this value = never calibrated

constexpr Setting settingsTable[] = {
  // --- How it drives ---
  {SET_MAX_SPEED,     "Max speed",       KIND_PERCENT,     0,  100, 100, "Limits the car's top speed. 100% is full power."},
  {SET_ACCEL_RATE,    "Accel rate",      KIND_PERCENT,     0,  100,  90, "Soft start. Lower is a gentler take-off. 100% is instant."},
  {SET_START_POWER,   "Start power",     KIND_PERCENT,     0,   40,  10, "Raise it until a tiny push makes the car creep. Too high makes it jump."},
  {SET_STEER_RATE,    "Steer rate",      KIND_PERCENT,     0,  100,  40, "How strongly the car turns. Lower gives gentler turns."},
  {SET_STEER_EXPO,    "Steer expo",      KIND_PERCENT,     0,  100,  60, "Softens steering near center for fine control. 0% is linear."},
  {SET_SPIN_SPEED,    "Spin speed",      KIND_PERCENT,     0,  100, 100, "Fastest spin with the " BTN_SPIN " held. 100% is your Max speed."},
  // --- Driving straight ---
  {SET_FORWARD_TRIM,  "Fwd trim",        KIND_TRIM,      -50,   50,   0, "Fixes drift going forward. + slows left wheel, - slows right wheel."},
  {SET_REVERSE_TRIM,  "Rev trim",        KIND_TRIM,      -50,   50,   0, "Fixes drift in reverse. + slows left wheel, - slows right wheel."},
  {SET_TEST_TRIM,     "Trim test",       KIND_SECONDS,     1,   10,   3, "Test length. Saving drives forward, then back, to check trim."},
  // --- The stick ---
  {SET_CALIBRATE,     "Calibrate stick", KIND_ACTION,      0,    0,   0, "Teaches the controller where the stick rests. Use it if the car creeps."},
  {SET_DEADZONE,      "Deadzone",        KIND_NUMBER,     20,  150,  80, "Ignores small stick movement at center. Calibrate the stick first."},
  // --- How the car is wired ---
  {SET_MOTOR_A_DIR,   "Left wheel",      KIND_DIRECTION,   0,    1,   0, "Reverses the left wheel if it turns the wrong way."},
  {SET_MOTOR_B_DIR,   "Right wheel",     KIND_DIRECTION,   0,    1,   0, "Reverses the right wheel if it turns the wrong way."},
  {SET_MOTOR_SWAP,    "Swap motors",     KIND_YES_NO,      0,    1,   0, "Swaps left and right motors if steering is mirrored."},
  {SET_WEAPON_ON,     "Weapon on",       KIND_DEGREES,     0,  180, 180, "Weapon servo angle while UP is held."},
  {SET_WEAPON_OFF,    "Weapon off",      KIND_DEGREES,     0,  180,   0, "Weapon servo angle when UP is released."},
  // --- The controller ---
  {SET_POWER_ON_TUNE, "Startup tune",    KIND_TUNE,        0, NUM_SONGS - 1, 0, "Tune played at power on. Press " BTN_HELP " to hear it."},
  {SET_CLASS_CODE,    "Class code",      KIND_NUMBER,      0,   99,   0, "0 = off. Use the same number as the teacher's referee controller."},
  {SET_CAR_SOUNDS,    "Car sounds",      KIND_YES_NO,      0,    1,   1, "The car hums through its motors when it connects. " BTN_OK " is the horn."},
  {SET_MATCH_SECONDS, "Match length",    KIND_SECONDS,    10,  600, 120, "Referee only: how long a match runs after the 3-2-1."},
  {SET_REFEREE,       "Referee mode",    KIND_ACTION,      0,    0,   0, "Teacher: freeze or free every car of the class, or start a match."},
  {SET_RECORD_RUN,    "Record a run",    KIND_ACTION,      0,    0,   0, "Drive a route (up to 30 s). Press " BTN_OK " to finish. The wheels are saved, not the weapon."},
  {SET_PLAY_RUN,      "Play the run",    KIND_ACTION,      0,    0,   0, "The car drives the saved route by itself. Touch the stick or any button to stop."},
  {SET_PAIR_CAR,      "Pair a car",      KIND_ACTION,      0,    0,   0, "Pairs with a new car. Hold the car's bind button while turning it on."},
  {SET_DEFAULTS,      "Factory reset",   KIND_ACTION,      0,    0,   0, "Resets all settings. Pairing and stick calibration are kept."},
  {SET_INFO_HELP,     "Help",            KIND_ACTION,      0,    0,   0, "UP/DN turn pages. In the settings list, press " BTN_HELP " for help on an item."},
  // --- Hidden: must stay at the end ---
  {SET_ZERO_THROTTLE, "Throttle zero",   KIND_HIDDEN,      0, 4095, STICK_CENTER_DEFAULT, ""},
  {SET_ZERO_STEER,    "Steer zero",      KIND_HIDDEN,      0, 4095, STICK_CENTER_DEFAULT, ""},
};

const int HIDDEN_SETTINGS = 2;
const int MENU_ITEMS      = SETTING_COUNT - HIDDEN_SETTINGS;   // rows shown in the menu

// --- Build-time checks: these stop the build if the table has a mistake ---
constexpr bool everySettingListedOnce() {
  for (int id = 0; id < SETTING_COUNT; id++) {
    int found = 0;
    for (const Setting &s : settingsTable) if (s.id == id) found++;
    if (found != 1) return false;
  }
  return true;
}
constexpr bool hiddenSettingsAreLast() {
  for (int row = 0; row < SETTING_COUNT; row++) {
    if ((settingsTable[row].kind == KIND_HIDDEN) != (row >= MENU_ITEMS)) return false;
  }
  return true;
}
static_assert(sizeof(settingsTable) / sizeof(settingsTable[0]) == SETTING_COUNT,
              "settingsTable[] needs exactly one line for each SettingId");
static_assert(everySettingListedOnce(), "A SettingId is missing from settingsTable[], or listed twice");
static_assert(hiddenSettingsAreLast(),  "KIND_HIDDEN lines must be last, and HIDDEN_SETTINGS must count them");
