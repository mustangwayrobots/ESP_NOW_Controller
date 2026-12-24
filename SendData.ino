/**
 * ==============================================================================
 * SendData.ino - Sends drive packets, and "stay stopped" packets
 * ==============================================================================
 */

// Sends SendingData to the paired car
void SendData() {
  setPacketHeader(SendingData, PKT_DRIVE);
  esp_now_send(cachedCarMac, (uint8_t *)&SendingData, sizeof(SendingData));
}

// Call this often while something other than driving is going on (menu, tune,
// messages). The car gets "motors off, weapon off" and the link stays up.
void keepCarStopped() {
  if (!carPaired) return;
  static unsigned long lastStopSend = 0;
  if (millis() - lastStopSend < SEND_INTERVAL_IDLE_MS) return;
  lastStopSend = millis();
  calculateStopValues();
  SendData();
}

// One pass of "waiting": reads the inputs and keeps the car stopped
void waitingPass() {
  readInputs();
  keepCarStopped();
  delay(1);
}

// Use this instead of delay() while a message is on screen, so the link stays up
void waitStopped(unsigned long ms) {
  unsigned long start = millis();
  do waitingPass(); while (millis() - start < ms);
}
