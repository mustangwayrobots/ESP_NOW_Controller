// ==============================================================================
// Calibration.ino - Learns where the stick rests when nobody touches it
// ==============================================================================
// No two joysticks rest at exactly the same reading. Without this step the car can
// creep with nobody touching the stick. It runs by itself at the first power-on,
// and from "Calibrate stick" in the menu.

const int CAL_SAMPLES    = 64;     // readings to average, one every 5 ms
const int CAL_MAX_WOBBLE = 150;    // more movement than this = the stick was touched
const int CAL_CENTER_MIN = 1600;   // a resting stick reads near the middle...
const int CAL_CENTER_MAX = 2900;   // ...anything else is held over, or a wiring fault

bool stickIsCalibrated() {
  return currentSettings[SET_ZERO_THROTTLE] != STICK_CENTER_DEFAULT ||
         currentSettings[SET_ZERO_STEER]    != STICK_CENTER_DEFAULT;
}

// Averages both axes. Returns false if the stick moved or is far from the middle.
static bool measureStickCenter(int &centerThrottle, int &centerSteer) {
  long sumThrottle = 0, sumSteer = 0;
  int  minThrottle = 4095, maxThrottle = 0, minSteer = 4095, maxSteer = 0;

  for (int i = 0; i < CAL_SAMPLES; i++) {
    waitStopped(5);                        // also reads the stick
    sumThrottle += stickThrottle;
    sumSteer    += stickSteer;
    minThrottle = min(minThrottle, stickThrottle);  maxThrottle = max(maxThrottle, stickThrottle);
    minSteer    = min(minSteer, stickSteer);        maxSteer    = max(maxSteer, stickSteer);
  }
  centerThrottle = sumThrottle / CAL_SAMPLES;
  centerSteer    = sumSteer / CAL_SAMPLES;

  return maxThrottle - minThrottle <= CAL_MAX_WOBBLE && maxSteer - minSteer <= CAL_MAX_WOBBLE &&
         centerThrottle >= CAL_CENTER_MIN && centerThrottle <= CAL_CENTER_MAX &&
         centerSteer    >= CAL_CENTER_MIN && centerSteer    <= CAL_CENTER_MAX;
}

// Shows the calibration screen until the stick is calibrated or MENU is pressed
void calibrateStick() {
  while (true) {
    showStatus("CALIBRATE", BTN_BACK "=skip", "Let go", "of stick + press " BTN_OK);
    waitingPass();
    if (menuButton.pressed) return;
    if (!selectButton.pressed) continue;

    showStatus("CALIBRATE", "", "Hold still", "Do not touch stick");
    waitStopped(300);                      // let the stick settle after the button push
    int centerThrottle, centerSteer;
    if (measureStickCenter(centerThrottle, centerSteer)) {
      currentSettings[SET_ZERO_THROTTLE] = centerThrottle;
      currentSettings[SET_ZERO_STEER]    = centerSteer;
      saveSettings();
      Serial.printf("Stick center: throttle=%d steer=%d\n", centerThrottle, centerSteer);
      showStatus("CALIBRATE", "", "Saved", "Stick is ready");
      waitStopped(800);
      return;
    }
    showStatus("CALIBRATE", "", "Try again", "The stick moved");
    waitStopped(1500);
  }
}
