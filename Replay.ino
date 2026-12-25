/**
 * ==============================================================================
 * Replay.ino - Record a run with the stick, and let the car drive it again
 * ==============================================================================
 * Menu > Record a run: drive a route (up to 30 s) and press SEL to finish. The two
 * wheel speeds are saved 20 times a second, in flash, so the run survives switching off.
 * Menu > Play the run: after 3 seconds (hands off the stick) the car drives the route.
 *
 * A replaying car moves without anyone steering, so it stops at once, and the stick
 * has to be let go before driving goes on, when:
 *   - the stick moves, or any button or trigger is pressed
 *   - the car stops answering (it stops by itself after 0.25 s anyway)
 *   - a referee freezes the car (when the referee code is in this firmware)
 * The weapon is never recorded and never moves during a replay.
 */
const int           RUN_MAX_SAMPLES = 600;     // 30 seconds at 20 samples a second
const unsigned long RUN_SAMPLE_MS   = 50;
const unsigned long RUN_COUNTDOWN_MS = 3000;
const int           RUN_MIN_SAMPLES = 10;      // a run shorter than half a second is thrown away

static int8_t  runLeft[RUN_MAX_SAMPLES], runRight[RUN_MAX_SAMPLES];   // wheel speed / 2
static int     runCount = 0;                   // saved samples
enum RunMode { RUN_OFF, RUN_RECORDING, RUN_COUNTDOWN, RUN_PLAYING };
static RunMode runMode = RUN_OFF;
static unsigned long runStarted = 0;           // recording or playing: when it began
static unsigned long runLastSample = 0;
static unsigned long runBegan = 0;             // when the menu started it (its SEL press must not stop it)
static bool runMoved = false;                  // recording: the stick has been pushed once
bool runAbortedNeedsRest = false;

bool runActive() { return runMode != RUN_OFF; }

const uint8_t RUN_FORMAT = 1;                  // changes if the saved format ever changes

// A check byte over the saved data, so a damaged or foreign "run" is thrown away
static uint8_t runCheck(const uint8_t* data, size_t n) {
  uint8_t sum = 0x5A;
  for (size_t i = 0; i < n; i++) sum = (uint8_t)((sum << 1 | sum >> 7) ^ data[i]);
  return sum;
}

void loadRun() {
  runCount = 0;
  preferences.begin("rc-config", true);
  // Saved as: version byte, then left and right per sample, then a check byte
  size_t n = preferences.getBytesLength("run");
  size_t data = n >= 2 ? n - 2 : 0;
  if (data >= 2 * RUN_MIN_SAMPLES && data <= 2 * RUN_MAX_SAMPLES && data % 2 == 0) {
    uint8_t buf[2 + 2 * RUN_MAX_SAMPLES];
    preferences.getBytes("run", buf, n);
    if (buf[0] == RUN_FORMAT && buf[n - 1] == runCheck(buf + 1, data)) {
      runCount = data / 2;
      for (int i = 0; i < runCount; i++) { runLeft[i] = (int8_t)buf[1 + 2 * i]; runRight[i] = (int8_t)buf[2 + 2 * i]; }
    }
  }
  preferences.end();
}

static void saveRun() {
  uint8_t buf[2 + 2 * RUN_MAX_SAMPLES];
  buf[0] = RUN_FORMAT;
  for (int i = 0; i < runCount; i++) { buf[1 + 2 * i] = (uint8_t)runLeft[i]; buf[2 + 2 * i] = (uint8_t)runRight[i]; }
  buf[1 + 2 * runCount] = runCheck(buf + 1, 2 * runCount);
  preferences.begin("rc-config", false);
  if (runCount >= RUN_MIN_SAMPLES) preferences.putBytes("run", buf, 2 + 2 * runCount);
  else                             preferences.remove("run");
  preferences.end();
}

bool anyInputTouched() {
  return menuButton.down || selectButton.down || rightButton.down || stickButton.down || upButton.down || downButton.down ||
         leftTrigger.down || rightTrigger.down;
}

// Menu action. Returns true if it started (the menu closes), false after showing why not.
// A low battery (the car's or our own) puts LOW BATTERY on the screen over the replay screen, so no replay then
static bool runBatteryLow() { return controllerBatteryLow() || lightCarLow; }

bool startRun(bool record) {
  if (!carPaired || !carLinked()) {
    showStatus(record ? "RECORD" : "PLAY", "", "No car", "Connect the car first");
    waitStopped(1500);
    return false;
  }
  if (!record && runBatteryLow()) {
    showStatus("PLAY", "", "Battery low", "Charge it first");
    waitStopped(1500);
    return false;
  }
  if (!record && runCount < RUN_MIN_SAMPLES) {
    showStatus("PLAY", "", "No run saved", "Record one first");
    waitStopped(1500);
    return false;
  }
  runStarted = runBegan = millis();
  runLastSample = 0;
  if (record) {
    runCount = 0;
    runMoved = false;
    runMode = RUN_RECORDING;
  } else {
    runMode = RUN_COUNTDOWN;
  }
  return true;
}

static void stopRun(const char* why, bool needRest) {
  Serial.printf("[RUN] Stopped: %s\n", why);
  runMode = RUN_OFF;
  runAbortedNeedsRest = needRest;
  tone(PIEZO_PIN, 440, 250);
  rumble(150);
}

// Recording: call every pass of normal driving, after the stick was turned into wheel speeds.
void runRecordStep(bool stickReady) {
  if (runMode != RUN_RECORDING) return;
  unsigned long now = millis();
  bool stopAsked = (selectButton.pressed || rightButton.pressed || menuButton.pressed) && now - runBegan > 400;
  if (stopAsked || !carLinked() || runCount >= RUN_MAX_SAMPLES) {
    bool ok = runCount >= RUN_MIN_SAMPLES;
    runMode = RUN_OFF;
    saveRun();
    tone(PIEZO_PIN, ok ? 1319 : 440, 200);
    Serial.printf("[RUN] Recorded %d samples\n", runCount);
    return;
  }
  if (!stickReady) return;
  if (!runMoved) {                                   // the run starts with the first push
    if (lastLeftSpeed == 0 && lastRightSpeed == 0) return;
    runMoved = true;
    runStarted = now;
  }
  if (now - runLastSample >= RUN_SAMPLE_MS) {
    runLastSample = now;
    runLeft[runCount]  = (int8_t)(lastLeftSpeed / 2);
    runRight[runCount] = (int8_t)(lastRightSpeed / 2);
    runCount++;
  }
}

// Playing: call every pass. Returns true while the replay fills SendingData itself.
bool runStep(bool linked, bool stickReady) {
  if (runMode == RUN_OFF || runMode == RUN_RECORDING) return false;
  unsigned long now = millis();

  // Anything that must stop it
  bool touched = (anyInputTouched() && now - runBegan > 500) || !stickAtRest();   // the press that started it may still be down
  if (!linked)               { stopRun("the car does not answer", true); return false; }
  if (touched)               { stopRun("touched", true);                 return false; }
  if (runBatteryLow())       { stopRun("battery low", true);             return false; }
#ifdef HAS_REFEREE
  if (carRefState != STATE_FREE) { stopRun("held by the referee", true); return false; }
#endif

  if (runMode == RUN_COUNTDOWN) {
    calculateStopValues();
    if (now - runStarted >= RUN_COUNTDOWN_MS) { runMode = RUN_PLAYING; runStarted = now; tone(PIEZO_PIN, 1760, 300); }
    return true;
  }

  // RUN_PLAYING: the sample for this moment, blended between two saved ones
  unsigned long t = now - runStarted;
  unsigned long index = t / RUN_SAMPLE_MS;
  if (index >= (unsigned long)runCount) {
    calculateStopValues();
    runMode = RUN_OFF;
    runAbortedNeedsRest = true;                     // finished: hands off, then drive on
    tone(PIEZO_PIN, 1319, 200);
    return true;
  }
  int next = min((int)index + 1, runCount - 1);
  int frac = (int)(t % RUN_SAMPLE_MS);
  int left  = (runLeft[index]  * (RUN_SAMPLE_MS - frac) + runLeft[next]  * frac) / (int)RUN_SAMPLE_MS * 2;
  int right = (runRight[index] * (RUN_SAMPLE_MS - frac) + runRight[next] * frac) / (int)RUN_SAMPLE_MS * 2;
  int top = (int)(currentSettings[SET_MAX_SPEED] * 2.55f);   // never faster than Max speed allows now
  calculateReplayValues(constrain(left, -top, top), constrain(right, -top, top));
  return true;
}

void drawRunScreen(const char* channelText) {
  char big[12], foot[24];
  unsigned long now = millis();
  if (runMode == RUN_RECORDING) {
    snprintf(big, sizeof(big), "%d s", (int)(runMoved ? (now - runStarted) / 1000 : 0));
    showStatus("RECORDING", channelText, big, runMoved ? BTN_OK " = finish" : "Push stick to start");
  } else if (runMode == RUN_COUNTDOWN) {
    snprintf(big, sizeof(big), "%d", (int)((RUN_COUNTDOWN_MS - (now - runStarted) + 999) / 1000));
    showStatus("REPLAY", channelText, big, "Hands off! Touch=stop");
  } else {
    snprintf(foot, sizeof(foot), "Touch anything = stop");
    snprintf(big, sizeof(big), "%d s", (int)((runCount * RUN_SAMPLE_MS - (now - runStarted)) / 1000 + 1));
    showStatus("REPLAY", channelText, big, foot);
  }
}
