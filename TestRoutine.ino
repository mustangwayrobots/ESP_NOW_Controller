// ==============================================================================
// TestRoutine.ino - Trim test: forward, pause, reverse, stop
// ==============================================================================
// "Moves the stick" in software by giving calculateDriveValues() a position
// relative to the calibrated stick center. Press MENU to stop early.

// One part of the test. Returns true if MENU was pressed (stop the test).
static bool testLeg(const char* label, const char* footer, int throttleOffset, unsigned long ms) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    readInputs();
    if (menuButton.pressed) return true;
    calculateDriveValues(currentSettings[SET_ZERO_THROTTLE] + throttleOffset,
                         currentSettings[SET_ZERO_STEER], false, false);   // no spin, weapon off
    SendData();

    char big[24];
    snprintf(big, sizeof(big), "%s %lu", label, (ms - (millis() - start) + 999) / 1000);
    showStatus("TRIM TEST", "MENU=stop", big, footer);
    delay(SEND_INTERVAL_ACTIVE_MS);
  }
  return false;
}

void runTrimTest() {
  if (!carLinked()) {
    showStatus("TRIM TEST", "", "No car", "Connect the car first");
    waitStopped(1500);
    return;
  }

  unsigned long legMs = currentSettings[SET_TEST_TRIM] * 1000UL;
  bool stopped = testLeg("FWD",   "Driving forward",  -STICK_FULL_RANGE, legMs)
              || testLeg("PAUSE", "Stopped",           0,                1000)
              || testLeg("REV",   "Driving backward",  STICK_FULL_RANGE, legMs);

  showStatus("TRIM TEST", "", stopped ? "Stopped" : "Done", "");
  waitStopped(1000);
}
