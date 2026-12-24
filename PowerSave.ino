// ==============================================================================
// PowerSave.ino - Saving the controller's own battery
// ==============================================================================
// The controller has no wire to measure its battery, but two things give it away:
//   1. The stick. Its parts get the 3.3 V supply, and the chip measures them against
//      a fixed voltage of its own. When the battery is almost empty the supply sinks,
//      and BOTH stick readings sink with it, by the same share.
//   2. A restart because the voltage dropped too low (a "brownout").
//
// A controller that nobody touches dims its screen after a minute and goes to sleep
// after 10 minutes. UP or DOWN wakes it: only GPIO0 to GPIO5 can do that.
static_assert(UP_BUTTON_PIN <= 5 && DOWN_BUTTON_PIN <= 5, "UP and DOWN must be on GPIO0-GPIO5 to wake the controller");

const unsigned long DIM_AFTER_MS    = 60UL * 1000;        // nobody touched it: dim the screen
const unsigned long SLEEP_AFTER_MS  = 10UL * 60 * 1000;   // nobody touched it: go to sleep
const unsigned long SLEEP_NOTICE_MS = 4000;               // show "Sleeping" this long first

const float SUPPLY_LOW     = 0.95;   // stick readings below 95% of the calibrated center = battery low
const float SUPPLY_OK      = 0.97;   // above this it is fine again
const float SUPPLY_LOWEST  = 0.80;   // less than this is somebody pushing the stick
const float SUPPLY_MATCH   = 0.02;   // both axes must have sunk by the same share
const int   STILL_COUNTS   = 60;     // a stick held by a hand moves more than this
const unsigned long SUPPLY_HOLD_MS = 8000;   // it has to stay that way this long

static bool controllerLow = false;

bool controllerBatteryLow() {
  return controllerLow;
}

// Watches the resting stick. Call once per pass.
static void checkControllerBattery() {
  static float smoothThrottle = 0, smoothSteer = 0;
  static unsigned long lastCheck = 0, lastAgreed = 0;
  if (millis() - lastCheck < 20) return;
  lastCheck = millis();
  if (!stickIsCalibrated()) return;                    // nothing to compare with
  if (smoothThrottle == 0) {                           // first time here
    smoothThrottle = stickThrottle;
    smoothSteer    = stickSteer;
    lastAgreed     = millis();
  }
  smoothThrottle += (stickThrottle - smoothThrottle) / 32;
  smoothSteer    += (stickSteer    - smoothSteer) / 32;

  float throttle = smoothThrottle / currentSettings[SET_ZERO_THROTTLE];   // 1.0 = as calibrated
  float steer    = smoothSteer    / currentSettings[SET_ZERO_STEER];
  bool still = fabsf(stickThrottle - smoothThrottle) < STILL_COUNTS && fabsf(stickSteer - smoothSteer) < STILL_COUNTS;
  bool sunk  = still && fabsf(throttle - steer) < SUPPLY_MATCH &&
               max(throttle, steer) < SUPPLY_LOW && min(throttle, steer) > SUPPLY_LOWEST;
  bool fine  = still && stickAtRest() && min(throttle, steer) > SUPPLY_OK;

  if (controllerLow ? !fine : !sunk) lastAgreed = millis();
  if (millis() - lastAgreed >= SUPPLY_HOLD_MS) {
    controllerLow = !controllerLow;
    lastAgreed = millis();
  }
}

static bool anyButtonDown() {
  return menuButton.down || selectButton.down || stickButton.down || upButton.down || downButton.down;
}

static bool touched() {
  return anyButtonDown() || !stickAtRest();
}

// Turns everything off. Pushing UP or DOWN starts the controller again from setup().
static void goToSleep() {
  u8g2.setContrast(255);
  showStatus("SAVING BATTERY", "", "Sleeping", "UP or DOWN = wake up");
  unsigned long start = millis();
  while (millis() - start < SLEEP_NOTICE_MS) {
    waitingPass();
    if (touched()) {                            // somebody is here after all
      while (anyButtonDown()) waitingPass();    // this push only wakes the screen
      closeMenu();
      return;
    }
  }

  u8g2.setPowerSave(1);              // screen off
  esp_now_deinit();
  WiFi.mode(WIFI_OFF);
  noTone(PIEZO_PIN);
  pinMode(PIEZO_PIN, OUTPUT);
  digitalWrite(PIEZO_PIN, LOW);      // keep the buzzer off while asleep
  gpio_hold_en((gpio_num_t)PIEZO_PIN);
  gpio_deep_sleep_hold_en();
  esp_deep_sleep_enable_gpio_wakeup((1ULL << UP_BUTTON_PIN) | (1ULL << DOWN_BUTTON_PIN), ESP_GPIO_WAKEUP_GPIO_LOW);
  esp_deep_sleep_start();            // never returns
}

// Call once per pass of the main loop, after readInputs()
void savePower() {
  static unsigned long lastTouched = millis();
  static bool dimmed = false;

  checkControllerBattery();

  if (touched()) lastTouched = millis();
  unsigned long idle = millis() - lastTouched;

  bool dim = idle >= DIM_AFTER_MS;
  if (dim != dimmed) u8g2.setContrast(dim ? 1 : 255);
  dimmed = dim;

  // Never sleep with a computer connected: a sleeping ESP32 cannot be flashed
  if (idle >= SLEEP_AFTER_MS && !HWCDC::isPlugged()) {
    goToSleep();
    lastTouched = millis();          // still here: somebody touched it
  }
}

// Call early in setup(). Returns true if this start should be quiet (no startup tune).
bool startedFromSleep() {
  gpio_hold_dis((gpio_num_t)PIEZO_PIN);   // undo goToSleep()
  gpio_deep_sleep_hold_dis();
  return esp_reset_reason() == ESP_RST_DEEPSLEEP;
}

// Shown once if the last run ended because the voltage dropped too low
bool startedFromBrownout() {
  if (esp_reset_reason() != ESP_RST_BROWNOUT) return false;
  controllerLow = true;
  Serial.println("[WARN] Restarted because the voltage dropped too low. Charge the controller.");
  showStatus("CONTROLLER", "", "Low battery", "Charge the remote");
  waitStopped(2500);
  return true;
}
