/**
 * ==============================================================================
 * Referee.ino - Car colours, and the teacher's referee mode
 * ==============================================================================
 * Referee mode (Menu > Referee mode) turns this controller into a teacher's box. It
 * speaks to every car of the class at once, on all three channels:
 *   UP    freeze every car                 DOWN   free every car
 *   SEL   start a match: 3-2-1, GO, then the Match length, then every car freezes
 *   MENU  leave referee mode
 * A car obeys only if its own controller has the same Class code (1 to 9) as this one.
 * The cars count the time themselves. The referee repeats its message, so a lost
 * packet does not matter.
 */
const char* const CAR_COLOR_NAMES[8] = {"Red", "Green", "Blue", "Yellow", "Cyan", "Purple", "Orange", "White"};
const uint8_t CAR_COLOR_RGB[8][3] = {{255,0,0}, {0,255,0}, {0,0,255}, {255,200,0},
                                     {0,255,255}, {160,0,255}, {255,70,0}, {255,255,255}};

static const uint8_t BROADCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
const unsigned long REFEREE_REPEAT_MS = 100;    // the referee repeats its message this often
const unsigned long REFEREE_SHOUT_MS  = 1500;   // freeze and free are repeated for this long
const unsigned long COUNTDOWN_MS      = 3000;   // 3-2-1
const unsigned long FREEZE_MAX_MS     = 120000; // a freeze lasts this long: the cars free themselves, so the referee stops repeating it

// Sends one referee packet on each of the three drive channels, so cars of the class
// are reached wherever their controllers live.
// Time left of a freeze, in units of 10 ms (a car that restarts frees itself with the teacher's clock)
static uint16_t freezeLeft(unsigned long sinceFreeze) { return sinceFreeze >= FREEZE_MAX_MS ? 0 : (FREEZE_MAX_MS - sinceFreeze) / 10; }

static void sendReferee(uint8_t command, uint8_t matchId, uint16_t goMs, uint16_t matchSec) {
  RC_Packet_Structure packet = {};
  setPacketHeader(packet, PKT_REFEREE);
  packet.classCode   = currentSettings[SET_CLASS_CODE];
  packet.refCommand  = command;
  packet.matchId     = matchId;
  packet.refGoMs     = goMs;
  packet.refMatchSec = matchSec;
  addPeer(BROADCAST_MAC, 0);
  static const uint8_t channels[3] = {1, 6, 11};
  for (uint8_t ch : channels) {
    esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
    setLongRange(BROADCAST_MAC, true);
    radioBusy = true;                                   // cleared by the send callback
    if (esp_now_send(BROADCAST_MAC, (uint8_t *)&packet, sizeof(packet)) != ESP_OK) radioBusy = false;
    unsigned long start = millis();
    while (radioBusy && millis() - start < SEND_STUCK_MS) delay(1);
  }
  esp_wifi_set_channel(getRadioChannel(), WIFI_SECOND_CHAN_NONE);   // back to our own channel
}

static void refereeScreen(const char *big, const char *foot) {
  char right[12];
  snprintf(right, sizeof(right), "CLASS %d", currentSettings[SET_CLASS_CODE]);
  showStatus("REFEREE", right, big, foot);
}

// A light guard against pressing it by accident (or for fun): SEL must be held for 2 seconds.
// It is not a lock. A student who knows the class code can still do it, so the teacher's
// controller should be the only one that is used for it, and a frozen car frees itself.
static bool heldLongEnough() {
  unsigned long start = millis();
  while (selectButton.down && millis() - start < 2000) {
    showStatus("REFEREE", "", "Keep holding", BTN_OK " for 2 seconds");
    delay(10);
    readInputs();
  }
  if (selectButton.down) return true;
  showStatus("REFEREE", "", "Hold " BTN_OK, "for 2 seconds");
  waitStopped(1200);
  return false;
}

// The teacher's screen. One loop, one pass every 10 ms, so no button press is missed.
void runReferee() {
  if (!heldLongEnough()) return;
  if (currentSettings[SET_CLASS_CODE] == 0) {
    showStatus("REFEREE", "", "Set Class", "code first");
    waitStopped(1800);
    return;
  }
  static uint8_t matchId = 0;
  if (matchId == 0) matchId = (uint8_t)(esp_random() & 0xFF);
  Serial.printf("[REF] Referee mode, class %d\n", currentSettings[SET_CLASS_CODE]);

  bool inMatch = false;                 // 3-2-1 or the match is running
  unsigned long goAt = 0, endAt = 0;
  int lastShown = -1;
  bool frozenMode = false;              // the cars were told to freeze: keep telling them, for 2 minutes
  static uint8_t freezeId = 0;          // starts at a random number, so a restarted controller is never mistaken for the old one          // every new freeze has its own number, and gives the cars a new 2 minutes
  unsigned long freezeStart = 0;
  uint8_t shoutCommand = 0;             // FREEZE or RELEASE, repeated until shoutUntil
  const char *shoutText = "";
  unsigned long shoutUntil = 0, lastSend = 0;

  auto startShout = [&](uint8_t command, const char *text) {
    shoutCommand = command; shoutText = text; shoutUntil = millis() + REFEREE_SHOUT_MS; lastSend = 0;
    frozenMode = (command == REF_FREEZE);
    if (frozenMode) { if (freezeId == 0) freezeId = 1 + esp_random() % 255; if (++freezeId == 0) freezeId = 1; freezeStart = millis(); }
    inMatch = false;
  };

  while (true) {
    readInputs();
    if (!inMatch) savePower(false);          // a forgotten referee controller dims, then sleeps. Not during a match.
    unsigned long now = millis();

    if (inMatch) {
      if (upButton.pressed || menuButton.pressed) {          // cancel: freeze everybody
        tone(PIEZO_PIN, 440, 600);
        startShout(REF_FREEZE, "FROZEN");
      } else if (now >= endAt) {
        tone(PIEZO_PIN, 440, 600);
        startShout(REF_FREEZE, "TIME UP");
      } else if (now < goAt) {                               // 3, 2, 1
        int n = (goAt - now + 999) / 1000;
        char big[4]; snprintf(big, sizeof(big), "%d", n);
        if (n != lastShown) { tone(PIEZO_PIN, 880, 120); lastShown = n; }
        refereeScreen(big, "UP = cancel");
        if (now - lastSend >= REFEREE_REPEAT_MS) { lastSend = now; sendReferee(REF_MATCH, matchId, goAt - now, currentSettings[SET_MATCH_SECONDS]); }
      } else {                                               // the match
        if (lastShown != 0) { tone(PIEZO_PIN, 1760, 500); lastShown = 0; }
        unsigned long left = (endAt - now + 999) / 1000;
        char big[8]; snprintf(big, sizeof(big), "%lu:%02lu", left / 60, left % 60);
        refereeScreen(big, "UP = freeze all");
        if (now - lastSend >= 400) { lastSend = now; sendReferee(REF_MATCH, matchId, 0, (uint16_t)left); }   // for late cars
      }
    } else {
      if (menuButton.pressed) break;
      if (upButton.pressed)   { tone(PIEZO_PIN, 440, 300);  startShout(REF_FREEZE,  "FROZEN"); }
      if (downButton.pressed) { tone(PIEZO_PIN, 1319, 150); startShout(REF_RELEASE, "FREE"); }
      if (selectButton.pressed) {
        matchId++;
        if (matchId == 0) matchId = 1;
        frozenMode = false; shoutUntil = 0; inMatch = true; lastShown = -1; lastSend = 0;
        goAt  = now + COUNTDOWN_MS;
        endAt = goAt + 1000UL * currentSettings[SET_MATCH_SECONDS];
      } else if (now < shoutUntil) {                         // freeze or free, said again and again
        refereeScreen(shoutText, "Sending...");
        if (now - lastSend >= REFEREE_REPEAT_MS) { lastSend = now; sendReferee(shoutCommand, shoutCommand == REF_FREEZE ? freezeId : 0, shoutCommand == REF_FREEZE ? freezeLeft(millis() - freezeStart) : 0, 0); }
      } else {                                               // waiting
        if (frozenMode && now - freezeStart >= FREEZE_MAX_MS) frozenMode = false;   // the cars have freed themselves
        if (frozenMode && now - lastSend >= 1000) {          // a car that was switched off and on freezes again
          lastSend = now;
          sendReferee(REF_FREEZE, freezeId, freezeLeft(now - freezeStart), 0);
        }
        char foot[24];
        if (frozenMode && (now / 2000) % 2) {
          unsigned long left = (FREEZE_MAX_MS - (now - freezeStart) + 999) / 1000;
          snprintf(foot, sizeof(foot), "Cars free in %lu:%02lu", left / 60, left % 60);
        } else {
          snprintf(foot, sizeof(foot), "%s", (now / 2000) % 2 ? BTN_OK "=match " BTN_BACK "=exit" : "UP=freeze DN=free");
        }
        refereeScreen(frozenMode ? "FROZEN" : "READY", foot);
      }
    }
    delay(10);
  }
  screenInvalidate();
}
