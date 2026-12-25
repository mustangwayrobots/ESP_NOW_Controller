// ==============================================================================
// Dashboard.ino - Live numbers for the browser dashboard (flash/dashboard.html)
// ==============================================================================
// Talks over the USB cable in plain text lines, 115200 baud. Nothing is sent until
// the page says HELLO, and it stops 3 seconds after the last HELLO (so a closed page
// or a pulled cable costs nothing). The page can read numbers and change settings.
// It can NOT drive the car or fire the weapon: no command here touches the stick,
// the buttons or the packet that is sent to the car. The weapon angles are not offered
// (they move the servo at once), and changes are only accepted while nothing is being driven.
//
// Page -> controller (one line each):
//   HELLO            start (or keep) the live stream, and list the settings
//   SET <id> <value> change a setting right now (not saved). Same limits as the menu.
//   SAVE             save the settings to flash, as the menu does
// Controller -> page:
//   #INFO,<board>,<protocol>
//   #SET,<id>,<label>,<kind>,<min>,<max>,<factory>,<value>   (one per setting, after HELLO)
//   #D,<ms>,<throttle>,<steer>,<A1>,<A2>,<B1>,<B2>,<weapon>,<dbm>,<carMv>,<ctrlMv>,<linked>,<menu>
//   #OK / #ERR,<reason>
// ==============================================================================

static const unsigned long DASH_KEEPALIVE_MS = 3000;
static const unsigned long DASH_PERIOD_MS    = 100;     // 10 lines a second

static unsigned long dashUntil = 0;     // stream until this time (0 = off)
static unsigned long dashLast  = 0;
static char dashLine[32];
static uint8_t dashLen = 0;
static bool dashSkip = false;           // the line was too long: ignore it up to the next newline

// Only print when the USB buffer has room, so a page that stopped reading never blocks driving
static bool dashRoom(int bytes) { return Serial.availableForWrite() >= bytes; }

static bool dashEditable(const Setting &s) {
  if (s.id == SET_WEAPON_ON || s.id == SET_WEAPON_OFF) return false;   // these move the servo at once
  return s.kind != KIND_ACTION && s.kind != KIND_HIDDEN;               // not the stick calibration either
}

static int dashListRow = -1;      // next settingsTable[] row to send, -1 = nothing to send

// One line per call, only when the USB buffer has room (so a page that does not read cannot block us)
static void dashSendListLine() {
  if (!dashRoom(150)) return;
  if (dashListRow == 0) Serial.printf("#INFO,%s,%d\n", BOARD_VERSION_STR, PROTOCOL_VERSION);
  while (dashListRow < SETTING_COUNT && !dashEditable(settingsTable[dashListRow])) dashListRow++;
  if (dashListRow >= SETTING_COUNT) { dashListRow = -1; return; }
  const Setting &s = settingsTable[dashListRow++];
  Serial.printf("#SET,%d,%s,%d,%d,%d,%d,%d\n", s.id, s.label, s.kind, s.min, s.max, s.factory, currentSettings[s.id]);
}

static void dashReply(const char *text) {
  if (dashRoom(40)) Serial.println(text);   // a reply nobody reads is dropped
}

static void dashCommand(char *line) {
  if (strcmp(line, "HELLO") == 0) {
    if (dashUntil == 0) dashListRow = 0;
    dashUntil = millis() + DASH_KEEPALIVE_MS;
    if (dashUntil == 0) dashUntil = 1;
  } else if (strcmp(line, "SAVE") == 0) {
    static unsigned long lastSave = 0;
    if (lastSave != 0 && millis() - lastSave < 1000) { dashReply("#ERR,too often"); return; }   // protects the flash
    lastSave = millis();
    saveSettings();
    dashReply("#OK");
  } else if (strncmp(line, "SET ", 4) == 0) {
    int id = -1, value = 0;
    if (sscanf(line + 4, "%d %d", &id, &value) != 2 || id < 0 || id >= SETTING_COUNT) {
      dashReply("#ERR,bad command");
      return;
    }
    if (dashUntil == 0)                        { dashReply("#ERR,say HELLO first"); return; }
    const Setting *found = nullptr;
    for (const Setting &t : settingsTable) if (t.id == id) found = &t;
    if (!found || !dashEditable(*found))       { dashReply("#ERR,not editable"); return; }
    if (value < found->min || value > found->max) { dashReply("#ERR,out of range"); return; }
    if (ActiveMenu())                          { dashReply("#ERR,menu is open"); return; }
    // Settings change the driving at once, so only while the stick is at rest (the menu stops the car too)
    if (!dashCarIdle())                        { dashReply("#ERR,let go of the stick"); return; }
    currentSettings[id] = value;
    dashReply("#OK");
  } else {
    dashReply("#ERR,unknown");
  }
}

// True only when nobody is driving: stick at rest, no drive or weapon button held, and no wheel being driven.
// (Both inputs of a wheel equal means stopped or braking, not driving.)
static bool dashCarIdle() {
  return stickAtRest() && !upButton.down && !stickButton.down && !leftTrigger.down && !rightTrigger.down &&
         SendingData.motor_A1 == SendingData.motor_A2 && SendingData.motor_B1 == SendingData.motor_B2;
}

// Called from loopNormalMode() every time round
void dashboardService() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (dashLen > 0 && !dashSkip) { dashLine[dashLen] = 0; dashCommand(dashLine); }
      dashLen = 0; dashSkip = false;
    } else if (dashLen < sizeof(dashLine) - 1) {
      dashLine[dashLen++] = c;
    } else {
      dashSkip = true;                      // too long: not ours, drop all of it
    }
  }

  unsigned long now = millis();
  if (dashListRow >= 0) dashSendListLine();
  if (dashUntil == 0) return;
  if ((long)(now - dashUntil) > 0) { dashUntil = 0; dashListRow = -1; return; }
  if (now - dashLast < DASH_PERIOD_MS || !dashRoom(120)) return;
  dashLast = now;
  Serial.printf("#D,%lu,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", now, stickThrottle, stickSteer,
                SendingData.motor_A1, SendingData.motor_A2, SendingData.motor_B1, SendingData.motor_B2,
                SendingData.weapon, carLinked() ? (int)carSignalDbm : 0, carLinked() ? (int)carBatteryMv : 0,
                controllerBatteryMv(), carLinked() ? 1 : 0, ActiveMenu() ? 1 : 0);
}
