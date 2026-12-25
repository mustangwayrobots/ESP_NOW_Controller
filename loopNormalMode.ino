// ==============================================================================
// loopNormalMode.ino - Driving: link status, screens, and sending the stick
// ==============================================================================

// True if the car replied during the last limitMs. (The time is copied first, then
// millis() is read, so a reply arriving in between cannot make the subtraction go negative.)
bool carHeardWithin(unsigned long limitMs) {
  unsigned long lastReply = lastTelemetryTime;
  return lastReply != 0 && millis() - lastReply <= limitMs;
}

// True while the car keeps replying
bool carLinked() {
  return carHeardWithin(LINK_TIMEOUT_MS);
}

// True if something happened recently. 0 = it never happened.
static bool isRecent(unsigned long eventTime, unsigned long limitMs) {
  return eventTime != 0 && millis() - eventTime <= limitMs;
}

bool stickAtRest() {
  return abs(stickThrottle - currentSettings[SET_ZERO_THROTTLE]) < STICK_REST_ZONE &&
         abs(stickSteer    - currentSettings[SET_ZERO_STEER])    < STICK_REST_ZONE;
}

// Screen and sound while the car is not answering
static void showWaiting(const char* channelText) {
  // "The car's radio answers, but the car does not" is only worth saying when it lasts.
  // It also happens for a moment while connecting, and at the edge of the range.
  static unsigned long radioOnlySince = 0;         // 0 = not now
  bool repliedLately = carHeardWithin(REPLIED_LATELY_MS);
  if (repliedLately || !isRecent(lastSendAckTime, CAR_RADIO_TIMEOUT_MS)) radioOnlySince = 0;
  else if (radioOnlySince == 0) radioOnlySince = millis();
  bool noReply = radioOnlySince != 0 && millis() - radioOnlySince >= NO_REPLY_AFTER_MS;

  if (!carPaired) {
    showStatus("NOT PAIRED", channelText, "No car", "Press SEL to pair");
  } else if (isRecent(lastMismatchTime, MISMATCH_SHOW_MS)) {
    showStatus("FIRMWARE", channelText, "Mismatch",
               carProtocol < PROTOCOL_VERSION ? "Update the car" : "Update this remote");
  } else if (noReply) {
    showStatus("NO REPLY", channelText, "Car on", "Re-pair or update car");
  } else {
    showStatus("NO SIGNAL", channelText, "Waiting", repliedLately ? "Move closer to it" : "Turn on the car");
  }
  beepEvery(10000, 1000, 100);
}

// Screen and sound while driving
static unsigned long carNameUntil = 0;     // show the car's colour and number until this time

static void showConnected(const char* channelText, bool stickReady) {
  static int  smoothMv = 0;          // battery and signal are averaged, so they do not flicker
  static float smoothDbm = 0;
  static bool batteryLow = false;
  static unsigned long lastReplyUsed = 0;
  static unsigned long notReadySince = 0;

  unsigned long lastReply = lastTelemetryTime;
  if (lastReply != lastReplyUsed) {  // a new reply, 5 times a second
    bool longGap = lastReply - lastReplyUsed > LINK_TIMEOUT_MS;
    lastReplyUsed = lastReply;
    int mv = carBatteryMv, dbm = carSignalDbm;
    if (longGap || smoothMv == 0) { smoothMv = mv; smoothDbm = dbm; }
    smoothMv  = (smoothMv * 15 + mv) / 16;    // about 3 seconds
    smoothDbm = (smoothDbm * 3 + dbm) / 4;    // about 1 second
    if (smoothMv < BATTERY_LOW_MV) batteryLow = smoothMv >= BATTERY_PRESENT_MV;
    if (smoothMv > BATTERY_OK_MV)  batteryLow = false;
  }

  lightSignalDbm = lroundf(smoothDbm);
  lightCarMv     = smoothMv;
  lightCarLow    = batteryLow;
  lightCarId     = carIdSeen;
  lightRefState  = carRefState;

  // The teacher's referee comes first, then the car's name for a moment after connecting
  if (carRefState != STATE_FREE) {
    static const char* const text[] = {"", "FROZEN", "GET READY", "MATCH"};
    static const char* const foot[] = {"", "Referee holds the car", "Wait for GO", "Drive!"};
    bool mustLetGo = carRefState == STATE_MATCH && !stickReady;   // held through GO: the car waits
    showStatus("REFEREE", channelText, text[carRefState & 3], mustLetGo ? "Let go of the stick" : foot[carRefState & 3]);
    return;
  }
  if (carIdSeen && stickReady && millis() < carNameUntil) {
    char name[16];
    snprintf(name, sizeof(name), "%s %d", CAR_COLOR_NAMES[carIdSeen & 7], carIdSeen >> 3);
    showStatus("CONNECTED", channelText, name, "This is your car");
    return;
  }

  if (stickReady) {
    notReadySince = 0;
    drawDriving(channelText, smoothMv, batteryLow, controllerBatteryLow(), lroundf(smoothDbm));
    if (batteryLow || controllerBatteryLow()) beepEvery(10000, 600, 300);
  } else {
    if (notReadySince == 0) notReadySince = millis();
    bool stuck = millis() - notReadySince > 3000;
    showStatus("CONNECTED", channelText, "Let go", stuck ? "Or MENU: calibrate" : "of the stick to start");
  }
}

void loopNormalMode() {
  static bool stickReady = false;    // the stick was let go, so the car may move (see 2)
  static bool wasLinkedForRumble = false;

  readInputs();
  dashboardService();     // USB dashboard: only talks after the page says HELLO
  savePower(stickReady);

#if DEBUG_SERIAL_OUTPUT
  static unsigned long lastDebugPrint = 0;
  if (millis() - lastDebugPrint > 200) {
    lastDebugPrint = millis();
    Serial.printf("stick raw: throttle=%d steer=%d\n", stickThrottle, stickSteer);
  }
#endif

  // --- 1. Link status ---
  static bool wasLinked = false;
  static unsigned long lastLinkedTime = 0;
  bool linked = carLinked();
  if (linked) lastLinkedTime = millis();
  if (linked && !wasLinked) {
    soundConnected();
    static uint16_t lastNamedCar = 0;                    // the name appears once per car, not at every dropout
    if (carIdSeen != lastNamedCar) {
      lastNamedCar = carIdSeen;
      carNameUntil = lightShowIdUntil = millis() + 2500;
    }
  }
  if (!linked && wasLinked) soundLost();
  wasLinked = linked;
  if (linked && !wasLinkedForRumble) rumble(120);        // buzz when the car connects
  if (!linked && wasLinkedForRumble) rumble(300);        // longer when the link is lost
  wasLinkedForRumble = linked;
  static uint8_t lastRefState = STATE_FREE;
  if (linked && carRefState != lastRefState) {          // the referee did something
    rumble(200);
    if (carRefState == STATE_FROZEN) tone(PIEZO_PIN, 440, 300);
    if (carRefState == STATE_MATCH)  { tone(PIEZO_PIN, 1760, 400); }
    if (carRefState == STATE_FREE)   soundConnected();
  }
  lastRefState = linked ? carRefState : STATE_FREE;
  updateLights(linked);

  // --- 2. The stick must be let go once before the car may move. This is asked at
  //        power-on, after the menu, and after a long loss of signal, so the car
  //        never shoots off because the stick happened to be pushed. ---

  // --- 3. Menu. While it is open the car is kept stopped. ---
  if (ActiveMenu()) {
    stickReady = false;
    hornRequested = false;
    keepCarStopped();
    delay(10);
    return;
  }

  if (millis() - lastLinkedTime > REARM_AFTER_MS) stickReady = false;
  else if (stickAtRest() && stickCenterKnown() && !upButton.down && !stickButton.down &&
           !leftTrigger.down && !rightTrigger.down) stickReady = true;

  // A car held by the referee must not jump when it is freed, whatever the hands are doing
  // then: the stick (and triggers) must be let go once more first. The car's own state
  // arrives with every reply, so this is known before the car is freed. During the countdown
  // a stick at rest counts as ready (the car ignores the packets until GO), so a quick push
  // at GO works, while a held stick or trigger still has to be let go first.
  if (carRefState == STATE_FROZEN) stickReady = false;
  if (carRefState == STATE_COUNTDOWN &&                      // a held weapon or spin button must not fire at GO
      (upButton.down || stickButton.down || leftTrigger.down || rightTrigger.down)) stickReady = false;

  // --- 4. Screen ---
  static uint8_t channel = getRadioChannel();
  char channelText[8];
  snprintf(channelText, sizeof(channelText), "CH %d", channel);
  if (runActive())  drawRunScreen(channelText);
  else if (linked)  showConnected(channelText, stickReady);
  else              showWaiting(channelText);

  if (!carPaired) {
    hornRequested = false;
    if (selectButton.pressed) restartIntoPairing();
    delay(1);
    return;                       // nobody to send to
  }

  hornRequested = selectButton.down && stickReady && stickAtRest();   // SEL: the car beeps (find my car)
  // Flipped car: hold DOWN for about half a second to go on to the next way of driving
  // (normal, left/right mirrored, forward/back swapped). Standing still only.
  // Only a hold that began with the stick at rest counts: not one that began while driving, and
  // not the DOWN press that woke the controller (it is already held on the first pass).
  static unsigned long flipHeldSince = 0;
  static bool flipDone = false, firstPass = true;
  if (!downButton.down) { flipHeldSince = 0; flipDone = false; }
  else if (flipHeldSince == 0) {
    flipHeldSince = millis();
    if (firstPass || !stickAtRest() || controllerIdle) flipDone = true;   // ignore this hold until DOWN is let go
  }
  firstPass = false;
  if (flipHeldSince && !flipDone && millis() - flipHeldSince >= FLIP_HOLD_MS && stickAtRest()) {
    flipDone = true;
    driveFlip = (driveFlip + 1) % 3;
    rumble(120);
    tone(PIEZO_PIN, driveFlip ? 1200 : 800, 120);
    screenInvalidate();
  }

  // --- 5. Work out what to send ---
  // The stick button or the left trigger spins the car. UP or the right trigger runs the weapon.
  bool spinHeld   = stickButton.down || (leftTrigger.down && !triggerBlock);
  bool weaponHeld = upButton.down || (rightTrigger.down && !triggerBlock);
  if (stickReady && linked && ((rightTrigger.pressed && !triggerBlock) || upButton.pressed)) rumble(80);
  bool replaying = runStep(linked, stickReady);       // a saved run is driving the car
  if (replaying) {
    spinHeld = weaponHeld = false;
  } else {
    if (runAbortedNeedsRest) {                        // a replay just ended or was stopped: let go first
      stickReady = false;
      if (stickAtRest() && !anyInputTouched()) runAbortedNeedsRest = false;
    }
    if (stickReady) calculateDriveValues(stickThrottle, stickSteer, spinHeld, weaponHeld);
    else            calculateStopValues();
    runRecordStep(stickReady);
  }

  bool active = SendingData.motor_A1 || SendingData.motor_A2 ||
                SendingData.motor_B1 || SendingData.motor_B2 ||
                weaponHeld || spinHeld;

  // --- 6. Send it: fast while driving, slower when parked or waiting. When replies stop
  //        coming, keep the speed up for a while: the car may still hear us, and it
  //        stops after 250 ms without a packet. ---
  static bool wasActive = false;
  static bool sendNow = false;
  static unsigned long lastSendTime = 0;
  unsigned long interval = !carHeardWithin(KEEP_SENDING_MS) ? SEND_INTERVAL_WAITING_MS
                         : active                           ? SEND_INTERVAL_ACTIVE_MS
                                                            : SEND_INTERVAL_IDLE_MS;
  if (wasActive && !active) sendNow = true;    // stick let go: send the STOP packet right now
  wasActive = active;

  if ((sendNow || millis() - lastSendTime >= interval) && SendData()) {
    lastSendTime = millis();
    sendNow = false;
  }
  delay(1);
}
