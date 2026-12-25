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

// Sends one referee packet on each of the three drive channels, so cars of the class
// are reached wherever their controllers live.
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

// Sends the same command for a while, so every car hears it
static void shout(uint8_t command, const char *big) {
  unsigned long start = millis();
  while (millis() - start < REFEREE_SHOUT_MS) {
    refereeScreen(big, "Sending...");
    sendReferee(command, 0, 0, 0);
    delay(REFEREE_REPEAT_MS);
  }
}

// A light guard against pressing it by accident (or for fun): SEL must be held for 2 seconds.
// It is not a lock. A student who knows the class code can still do it, so the teacher's
// controller should be the only one that is used for it, and a frozen car frees itself.
static bool heldLongEnough() {
  unsigned long start = millis();
  while (selectButton.down && millis() - start < 2000) {
    showStatus("REFEREE", "", "Keep holding", "SEL for 2 seconds");
    delay(10);
    readInputs();
  }
  if (selectButton.down) return true;
  showStatus("REFEREE", "", "Hold SEL", "for 2 seconds");
  waitStopped(1200);
  return false;
}

void runReferee() {
  if (!heldLongEnough()) return;
  if (currentSettings[SET_CLASS_CODE] == 0) {
    showStatus("REFEREE", "", "Set Class", "code first");
    waitStopped(1800);
    return;
  }
  uint8_t matchId = (uint8_t)(esp_random() & 0xFF);
  Serial.printf("[REF] Referee mode, class %d\n", currentSettings[SET_CLASS_CODE]);

  while (true) {
    readInputs();
    if (menuButton.pressed) break;
    if (upButton.pressed)   { tone(PIEZO_PIN, 440, 300); shout(REF_FREEZE,  "FROZEN"); continue; }
    if (downButton.pressed) { tone(PIEZO_PIN, 1319, 150); shout(REF_RELEASE, "FREE");   continue; }

    if (selectButton.pressed) {
      matchId++;
      unsigned long goAt  = millis() + COUNTDOWN_MS;
      unsigned long endAt = goAt + 1000UL * currentSettings[SET_MATCH_SECONDS];
      bool stopped = false;
      int lastShown = -1;
      while (!stopped && millis() < endAt) {
        readInputs();
        if (upButton.pressed || menuButton.pressed) { stopped = true; break; }
        unsigned long now = millis();
        if (now < goAt) {                                // 3, 2, 1
          int n = (goAt - now + 999) / 1000;
          char big[4]; snprintf(big, sizeof(big), "%d", n);
          if (n != lastShown) { tone(PIEZO_PIN, 880, 120); lastShown = n; }
          refereeScreen(big, "UP = cancel");
          sendReferee(REF_MATCH, matchId, goAt - now, currentSettings[SET_MATCH_SECONDS]);
        } else {                                          // the match
          if (lastShown != 0) { tone(PIEZO_PIN, 1760, 500); lastShown = 0; }
          unsigned long left = (endAt - now + 999) / 1000;
          char big[8]; snprintf(big, sizeof(big), "%lu:%02lu", left / 60, left % 60);
          refereeScreen(big, "UP = freeze all");
          static unsigned long lastCall = 0;              // late cars are still told, at a slower beat
          if (now - lastCall >= 400) { lastCall = now; sendReferee(REF_MATCH, matchId, 0, (uint16_t)left); }
        }
        delay(REFEREE_REPEAT_MS);
      }
      tone(PIEZO_PIN, 440, 600);
      shout(REF_FREEZE, stopped ? "FROZEN" : "TIME UP");   // the cars also freeze by themselves
      continue;
    }

    // Idle: the two help lines take turns
    refereeScreen("READY", (millis() / 2000) % 2 ? "SEL=match MENU=exit" : "UP=freeze DN=free");
    delay(10);
  }
  screenInvalidate();
}
