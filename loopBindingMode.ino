/**
 * ==============================================================================
 * loopBindingMode.ino - Pairing with a car
 * ==============================================================================
 * 1. Send a bind request over and over until a car acknowledges it.
 * 2. Keep asking for 1 more second and choose the car with the strongest signal.
 * 3. Save that car, and find the strongest transmit power it hears (Radio.ino).
 * 4. Send it confirmations for a moment, then restart and drive.
 * If no car answers, or MENU is pressed, the old pairing stays saved.
 */
const unsigned long BIND_TIMEOUT_MS   = 60000; // give up if no car answers (the car also waits 60 s)
const unsigned long BIND_SEND_MS      = 200;   // bind request repeat
const unsigned long COMPARE_MS        = 1000;  // after the first answer, wait this long for a closer car
const unsigned long CONFIRM_SEND_MS   = 100;   // confirmation repeat
const unsigned long CONFIRM_TIME_MS   = 1500;  // keep confirming this long, then restart

static void sendBindPacket(const uint8_t* mac, uint8_t type) {
  RC_Packet_Structure packet = {};
  setPacketHeader(packet, type, bindDriveChannel);
  esp_now_send(mac, (uint8_t *)&packet, sizeof(packet));
}

// Runs once, right after the car is chosen
static void saveCar() {
  uint8_t oldMac[6];
  bool sameCar = readStoredMac(oldMac) && memcmp(oldMac, bindingMac, 6) == 0;
  if (!sameCar) writeStoredMac(bindingMac);     // skipping the same car saves flash wear
  addPeer(bindingMac, BINDING_CHANNEL);
  Serial.printf("[PAIR] Car %02x:%02x:%02x:%02x:%02x:%02x %s\n",
                bindingMac[0], bindingMac[1], bindingMac[2], bindingMac[3], bindingMac[4], bindingMac[5],
                sameCar ? "(same car as before)" : "saved");
}

static void searchForCar(unsigned long searchStart) {
  static const uint8_t everyone[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  static unsigned long lastSend = 0;
  unsigned long elapsed = millis() - searchStart;

  if (menuButton.pressed) {
    showStatus("PAIRING", "", "Cancelled", "Nothing was changed");
    delay(1000);
    while (menuButton.down) {        // MENU still held at start-up would start pairing again
      readInputs();
      delay(10);
    }
    ESP.restart();
  }
  if (elapsed > BIND_TIMEOUT_MS) {
    showStatus("PAIRING", "", "No car found", "Nothing was changed");
    delay(2500);
    showStatus("PAIRING", "", "Same firmware?", "Update car + remote");
    delay(2500);
    ESP.restart();
  }

  // Two hints take turns: what to do on the car, and how to get out of here
  char timeLeft[12];
  snprintf(timeLeft, sizeof(timeLeft), "%lus", (BIND_TIMEOUT_MS - elapsed) / 1000 + 1);
  bool firstHint = (elapsed / 3000) % 3 != 2;
  showStatus("PAIRING", timeLeft, "Searching", firstHint ? "Car: BIND + power on" : BTN_BACK "=cancel");

  if (millis() - lastSend > BIND_SEND_MS) {
    lastSend = millis();
    useNextRadioPower(1);
    sendBindPacket(everyone, PKT_BIND_REQUEST);
  }
}

static void confirmCar() {
  static unsigned long answerTime = 0;
  static unsigned long lastSend = 0;
  static float power = 0;
  if (answerTime == 0) {
    saveCar();
    power = findRadioPower(bindingMac);
    soundConnected();
    answerTime = millis();
  }

  char footer[32];   // for example "Car ..:a1:b2  20 dBm"
  snprintf(footer, sizeof(footer), "Car ..:%02x:%02x  %g dBm", bindingMac[4], bindingMac[5], power);
  showStatus("PAIRING", "", "Paired!", footer);

  if (millis() - lastSend > CONFIRM_SEND_MS) {
    lastSend = millis();
    sendBindPacket(bindingMac, PKT_BIND_CONFIRM);
  }
  if (millis() - answerTime > CONFIRM_TIME_MS) {
    delay(500);
    ESP.restart();
  }
}

void loopBindingMode() {
  static bool started = false;
  static unsigned long searchStart = 0;
  readInputs();
  updateLights(false);               // blue and blinking while pairing (V5)

  if (!started) {                    // came here by holding MENU: wait for the release
    if (menuButton.down) {
      showStatus("PAIRING", "", "Release", "Let go of " BTN_BACK);
      delay(10);
      return;
    }
    started = true;
    searchStart = millis();
  }

  static unsigned long firstAnswer = 0;
  if (carAnswered && firstAnswer == 0) firstAnswer = millis();
  if (firstAnswer != 0 && millis() - firstAnswer >= COMPARE_MS) carChosen = true;

  if (carChosen) confirmCar();
  else           searchForCar(searchStart);
  delay(10);
}
