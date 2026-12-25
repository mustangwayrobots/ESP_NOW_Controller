/**
 * ==============================================================================
 * SendData.ino - Sends drive packets, and "stay stopped" packets
 * ==============================================================================
 */

// Sends SendingData to the paired car. Returns false if the radio is still busy
// with the last packet: at the edge of the range it repeats a packet many times.
// Waiting packets would pile up, and the car would then follow old stick positions.
bool hornRequested = false;

bool SendData() {
  static unsigned long sendTime = 0;
  if (radioBusy && millis() - sendTime < SEND_STUCK_MS) return false;

  // Without a car, packets take turns at every transmit power. As soon as the car
  // replies, find the strongest power that works. (The car is still stopped then.)
  static bool searching = true;
  bool carHeard = carHeardWithin(KEEP_SENDING_MS);
  if (!carHeard)      useNextRadioPower(2);
  else if (searching) findRadioPower(cachedCarMac);
  searching = !carHeard;

  // Long Range while there is a car. Without one, every second packet is a normal
  // one, so a car with older firmware hears it and can report the mismatch.
  static bool longRange = false;
  longRange = carHeard || !longRange;
  setLongRange(cachedCarMac, longRange);

  setPacketHeader(SendingData, PKT_DRIVE);
  SendingData.classCode = currentSettings[SET_CLASS_CODE];
  SendingData.sound = (currentSettings[SET_CAR_SOUNDS] ? SOUND_ALLOWED : 0) | (hornRequested ? SOUND_HORN : 0);
  sendTime  = millis();
  radioBusy = true;                       // cleared by the send callback
  if (esp_now_send(cachedCarMac, (uint8_t *)&SendingData, sizeof(SendingData)) != ESP_OK) {
    radioBusy = false;
    return false;
  }
  return true;
}

// Call this often while something other than driving is going on (menu, tune,
// messages). The car gets "motors off, weapon off" and the link stays up.
void keepCarStopped() {
  if (!carPaired) return;
  static unsigned long lastStopSend = 0;
  if (millis() - lastStopSend < SEND_INTERVAL_IDLE_MS) return;
  calculateStopValues();
  hornRequested = false;      // menus and messages: no horn
  if (SendData()) lastStopSend = millis();
}

// One pass of "waiting": reads the inputs and keeps the car stopped
void waitingPass() {
  lightsService();   // a rumble must end on time even in a long wait
  readInputs();
  keepCarStopped();
  delay(1);
}

// Use this instead of delay() while a message is on screen, so the link stays up
void waitStopped(unsigned long ms) {
  unsigned long start = millis();
  do waitingPass(); while (millis() - start < ms);
}
