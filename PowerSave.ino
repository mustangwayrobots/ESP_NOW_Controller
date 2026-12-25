// ==============================================================================
// PowerSave.ino - Saving the controller's own battery
// ==============================================================================
// V5 measures its battery directly (see BATTERY_SENSE_PIN) and warns below 3.6 V (back to
// normal above 3.7 V, the same as the car). The stick correction below is still used.
// The other boards have no wire to measure their battery, but two things give it away:
//   1. The stick. Its parts get the 3.3 V supply, and the chip measures them against
//      a fixed voltage of its own. When the battery is almost empty the supply sinks,
//      and BOTH stick readings sink with it, by the same share. That share is also used
//      to correct the readings, so the car does not creep.
//      This works on V2, which has a 3.3 V regulator (HT7833) behind the battery. On V1 a
//      5 V booster keeps the supply steady until the battery is empty, so the stick
//      readings never sink: no warning, but no creeping either.
//   2. A restart because the voltage dropped too low (a "brownout").
//
// A controller that nobody touches dims its screen after a minute and goes to sleep
// after 10 minutes. UP or DOWN wakes it: only GPIO0 to GPIO5 can do that.
static_assert(UP_BUTTON_PIN <= 5 && DOWN_BUTTON_PIN <= 5, "UP and DOWN must be on GPIO0-GPIO5 to wake the controller");

const unsigned long DIM_AFTER_MS    = 60UL * 1000;        // nobody touched it: dim the screen
const unsigned long SLEEP_AFTER_MS  = 10UL * 60 * 1000;   // nobody touched it: go to sleep
const unsigned long SLEEP_NOTICE_MS = 4000;               // show "Sleeping" this long first

const float SUPPLY_LOW     = 0.95;   // supply below 95% of what it was at the calibration = battery low
const float SUPPLY_OK      = 0.97;   // above this it is fine again
const float SUPPLY_LOWEST  = 0.80;   // less than this is somebody pushing the stick
const float SUPPLY_MATCH   = 0.03;   // both axes must have sunk by the same share
const int   STILL_COUNTS   = 60;     // a stick held by a hand moves more than this
const int   MOVED_COUNTS   = 120;    // this much is a push or a release, not noise
const int   STILL_CHECKS   = 15;     // checks (20 ms each) that a stick must be still before the car may move
const unsigned long SUPPLY_HOLD_MS = 8000;   // the warning goes on or off after this long

// How fast the estimate of the supply may change per check (50 checks a second). While
// the car can drive it changes slowly, so holding the stick a little to one corner is
// not mistaken for an empty battery. A real battery sinks much slower than this.
const float SUPPLY_FALL    = 0.00004;   // 0.2% per second
const float SUPPLY_RISE    = 0.01;      // 50% per second, once the stick is really still. A wrong
                                        // estimate (stick held at power-on) is then soon gone
const float SUPPLY_LEARN   = 0.2;       // share of the difference, while the car is kept stopped

bool triggerBlock = false;
bool controllerIdle = false;         // the screen is dimmed: lights and rumble stay off
static float batteryMv = 0;          // V5: smoothed battery voltage, 0 = not read yet
static float supplyShare   = 1.0;    // estimate: the 3.3 V supply now, 1.0 = as at the calibration
static int   stillChecks   = 0;
static bool  supplyLearned = false;
static bool  controllerLow = false;

// V5: battery in millivolts, 0 = unknown (not read yet, or no sense pin)
int controllerBatteryMv() {
  return (int)batteryMv;
}

bool controllerBatteryLow() {
  return controllerLow;
}

// True once the resting stick has been looked at long enough to trust its center.
// Without this, a controller switched on with an almost empty battery would creep.
bool stickCenterKnown() {
  return !stickIsCalibrated() || (supplyLearned && stillChecks >= STILL_CHECKS);
}

// Estimates the supply from the resting stick, and turns the warning on and off
static void checkSupply(bool carMayMove) {
  static float smoothThrottle = 0, smoothSteer = 0;
  static unsigned long lastCheck = 0, lastAgreed = 0;
  if (abs(stickThrottle - smoothThrottle) > MOVED_COUNTS || abs(stickSteer - smoothSteer) > MOVED_COUNTS) {
    smoothThrottle = stickThrottle;                    // pushed or let go: start again from here
    smoothSteer    = stickSteer;
    stillChecks    = 0;
  }
  if (millis() - lastCheck < 20) return;
  lastCheck = millis();

  smoothThrottle += (stickThrottle - smoothThrottle) / 32;
  smoothSteer    += (stickSteer    - smoothSteer) / 32;
  bool still  = fabsf(stickThrottle - smoothThrottle) < STILL_COUNTS && fabsf(stickSteer - smoothSteer) < STILL_COUNTS;
  stillChecks = constrain(stillChecks + (still ? 1 : -1), 0, STILL_CHECKS);

  float throttle = smoothThrottle / currentSettings[SET_ZERO_THROTTLE];   // 1.0 = as calibrated
  float steer    = smoothSteer    / currentSettings[SET_ZERO_STEER];
  bool  resting  = still && fabsf(throttle - steer) < SUPPLY_MATCH &&
                   min(throttle, steer) > SUPPLY_LOWEST && max(throttle, steer) < 2 - SUPPLY_LOW;
  supplyLearned = true;
  if (resting) {
    float change = min((throttle + steer) / 2, 1.0f) - supplyShare;
    if (carMayMove) {
      change = constrain(change, -SUPPLY_FALL, stillChecks == STILL_CHECKS ? SUPPLY_RISE : 0.0f);
    } else {
      supplyLearned = fabsf(change) < 0.01;
      change *= SUPPLY_LEARN;
    }
    supplyShare += change;
  }

#ifdef BATTERY_SENSE_PIN
  // Real battery voltage, smoothed. Under 2.5 V there is no battery: USB power only.
  static bool haveReading = false;
  if (batteryPinReadable()) {   // not while the pin runs the rumble motor or just sent light data
    float mv = analogReadMilliVolts(BATTERY_SENSE_PIN) * (float)BATTERY_SENSE_DIVIDER;
    batteryMv = haveReading ? batteryMv + (mv - batteryMv) * 0.01 : mv;
    haveReading = true;
  }
  bool batteryPresent = !haveReading || batteryMv > BATTERY_PRESENT_MV;   // not read yet: assume yes. 0 mV = no battery (USB only)
  bool agreed = controllerLow ? !batteryPresent || batteryMv > BATTERY_OK_MV : batteryPresent && batteryMv < BATTERY_LOW_MV;   // true = time to switch the warning
#else
  bool agreed = controllerLow ? supplyShare > SUPPLY_OK : supplyShare < SUPPLY_LOW;
#endif
  if (!agreed) lastAgreed = millis();
  if (millis() - lastAgreed >= SUPPLY_HOLD_MS) {
    controllerLow = !controllerLow;
    lastAgreed = millis();
  }
}

// Undoes the sinking of the stick readings. Without this the car would drive off by
// itself when the controller's battery is almost empty.
static void correctStick() {
  stickThrottle = min((int)lroundf(stickThrottle / supplyShare), 4095);
  stickSteer    = min((int)lroundf(stickSteer    / supplyShare), 4095);
}

static bool anyButtonDown() {
  return menuButton.down || selectButton.down || stickButton.down || upButton.down || downButton.down ||
         rightButton.down || rightTrigger.down;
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

  lightsOff();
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

// Call once per pass of the main loop, right after readInputs(). carMayMove is false
// while the car is kept stopped (menu, start, no signal).
void savePower(bool carMayMove) {
  static unsigned long lastTouched = millis();
  static bool dimmed = false;

  if (stickIsCalibrated()) {        // else there is nothing to compare with
    checkSupply(carMayMove);
    correctStick();
  }

  if (touched()) lastTouched = millis();
  unsigned long idle = millis() - lastTouched;

#ifdef FIVE_BUTTONS
  if (dimmed && (stickButton.down || rightTrigger.down)) triggerBlock = true;   // a bump that woke the screen is not a command
  if (!stickButton.down && !rightTrigger.down) triggerBlock = false;
#endif
  bool dim = idle >= DIM_AFTER_MS;
  if (dim != dimmed) u8g2.setContrast(dim ? 1 : 255);
  dimmed = dim;
  controllerIdle = dim;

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
