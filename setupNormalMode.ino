/**
 * ==============================================================================
 * setupNormalMode.ino - Gets the radio ready for driving
 * ==============================================================================
 * Two different "the car heard us" signals:
 *   lastSendAckTime   the car's RADIO acknowledged a packet. Proves the car is
 *                     on and in range, but not that it is listening to us.
 *   lastTelemetryTime the car REPLIED with telemetry. It only does that while
 *                     it accepts our drive packets, so this is the real link.
 * The callbacks run inside the Wi-Fi task, so they only store a few numbers.
 */
volatile unsigned long lastSendAckTime   = 0;
volatile unsigned long lastTelemetryTime = 0;
volatile unsigned long lastMismatchTime  = 0;
volatile int carProtocol = 0;
volatile int carBatteryMv = 0;
volatile int carSignalDbm = 0;
volatile bool radioBusy = false;

// millis(), but never 0, because 0 means "never" in the times above
static unsigned long timeStamp() {
  unsigned long now = millis();
  return now ? now : 1;
}

void setupNormalMode() {
  carPaired = readStoredMac(cachedCarMac);
  WiFi.mode(WIFI_STA);                       // the MAC address can only be read with Wi-Fi on
  uint8_t channel = getRadioChannel();
  startRadio(channel);
  Serial.printf("[NORMAL] Drive channel %d, protocol v%d\n", channel, PROTOCOL_VERSION);

  if (carPaired) {
    addPeer(cachedCarMac, channel);
    Serial.printf("[NORMAL] Paired car: %02x:%02x:%02x:%02x:%02x:%02x\n",
                  cachedCarMac[0], cachedCarMac[1], cachedCarMac[2],
                  cachedCarMac[3], cachedCarMac[4], cachedCarMac[5]);
  } else {
    Serial.println("[NORMAL] No car is paired yet.");
  }

  esp_now_register_send_cb([](const esp_now_send_info_t *tx_info, esp_now_send_status_t status) {
    if (status == ESP_NOW_SEND_SUCCESS) lastSendAckTime = timeStamp();
    radioBusy = false;
  });

  esp_now_register_recv_cb([](const esp_now_recv_info_t *recv_info, const uint8_t *data, int len) {
    if (memcmp(recv_info->src_addr, cachedCarMac, 6) != 0) return;   // not our car
    if (!isCurrentProtocol(data, len)) {                             // our car, other firmware
      carProtocol = len > 25 ? data[0] : 1;                          // version 1 (25 bytes) had no version byte
      lastMismatchTime = timeStamp();
      return;
    }
    const RC_Packet_Structure *incoming = (const RC_Packet_Structure*)data;
    if (incoming->packetType != PKT_TELEMETRY) return;
    carBatteryMv = incoming->battery;
    // The link is only as good as its weaker direction: how we hear the car, or how it hears us
    carSignalDbm = min((int)recv_info->rx_ctrl->rssi, (int)incoming->signal);
    lastTelemetryTime = timeStamp();
  });
}
