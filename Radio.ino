// ==============================================================================
// Radio.ino - Starting the radio, adding a car, choosing the channel and the power
// ==============================================================================

// Transmit powers, strongest first. Not every controller can use full power: each packet
// is a short burst of current, and when the 3.3 V regulator cannot keep up (V2 on battery),
// the packet goes out garbled. So the controller looks for the strongest power that works.
const wifi_power_t RADIO_POWERS[] = { WIFI_POWER_20dBm, WIFI_POWER_15dBm, WIFI_POWER_11dBm, WIFI_POWER_8_5dBm };
const int RADIO_POWER_COUNT  = sizeof(RADIO_POWERS) / sizeof(RADIO_POWERS[0]);
const int POWER_TEST_PACKETS = 10;    // test packets per power
const int POWER_TEST_GOOD    = 8;     // this many acknowledged = no need to try a lower power
const int POWER_TEST_BETTER  = 3;     // a lower power must be heard this many times more to win

static volatile bool lastSendHeard = false;   // the last packet was acknowledged

// millis(), but never 0, because 0 means "never" in the shared times
static unsigned long timeStamp() {
  unsigned long now = millis();
  return now ? now : 1;
}

// Runs inside the Wi-Fi task after every packet, so it only stores a few numbers
static void onPacketSent(const esp_now_send_info_t *tx_info, esp_now_send_status_t status) {
  lastSendHeard = (status == ESP_NOW_SEND_SUCCESS);
  if (lastSendHeard) lastSendAckTime = timeStamp();
  radioBusy = false;
}

// Turns on ESP-NOW on one Wi-Fi channel. Restarts the board if that fails.
void startRadio(uint8_t channel) {
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_20dBm);   // full power (19.5 would be rounded down to 18)
  WiFi.setSleep(false);   // keep the receiver on, so replies are never delayed
  // Hear Long Range packets as well as normal ones
  if (esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G |
                                         WIFI_PROTOCOL_11N | WIFI_PROTOCOL_LR) != ESP_OK) {
    Serial.println("[ERR] Could not turn on Long Range mode.");
  }

  if (esp_now_init() != ESP_OK) {
    Serial.println("[ERR] ESP-NOW failed to start. Restarting...");
    delay(500);
    ESP.restart();
  }
  esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
  esp_now_register_send_cb(onPacketSent);
}

// While no car is heard, packets take turns at every power, so a controller that
// cannot use full power is heard too. Each power is kept for this many packets.
void useNextRadioPower(int packetsPerPower) {
  static int count = 0;
  WiFi.setTxPower(RADIO_POWERS[count / packetsPerPower % RADIO_POWER_COUNT]);
  count++;
}

// Finds the strongest power at which this car really hears us, and stays on it. The
// car's radio acknowledges each packet it hears, so those are counted. This takes
// about 20 ms when full power works. Returns the power in dBm.
float findRadioPower(const uint8_t* mac) {
  RC_Packet_Structure packet = {};
  setPacketHeader(packet, PKT_BIND_ACK);     // a car ignores this type

  int best = 0, bestHeard = 0;
  for (int i = 0; i < RADIO_POWER_COUNT && bestHeard < POWER_TEST_GOOD; i++) {
    WiFi.setTxPower(RADIO_POWERS[i]);
    int heard = 0;
    for (int n = 0; n < POWER_TEST_PACKETS; n++) {
      if (n == 3 && heard == 0) break;       // hopeless, go on to the next power
      lastSendHeard = false;
      radioBusy = true;                      // cleared by onPacketSent()
      if (esp_now_send(mac, (uint8_t *)&packet, sizeof(packet)) != ESP_OK) radioBusy = false;
      unsigned long start = millis();
      while (radioBusy && millis() - start < SEND_STUCK_MS) delay(1);
      if (lastSendHeard) heard++;
    }
    if (i == 0 || heard >= bestHeard + POWER_TEST_BETTER) {
      best = i;
      bestHeard = heard;
    }
  }
  WiFi.setTxPower(RADIO_POWERS[best]);
  float dBm = (int)RADIO_POWERS[best] / 4.0f;   // the numbers are quarters of a dBm
  Serial.printf("[RADIO] Transmit power %.1f dBm: the car heard %d of %d test packets\n", dBm, bestHeard, POWER_TEST_PACKETS);
  return dBm;
}

// ESP-NOW only sends to boards that were added as a "peer" first
void addPeer(const uint8_t* mac, uint8_t channel) {
  if (esp_now_is_peer_exist(mac)) return;
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, 6);
  peer.channel = channel;
  peer.ifidx   = WIFI_IF_STA;
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) != ESP_OK) Serial.println("[WARN] Could not add the peer.");
}

// Chooses how packets to one peer are sent from now on.
//   true  = Long Range mode: 500 kbit/s, reaches farther
//   false = normal packets: 1 Mbit/s, any firmware version can hear them
// Receiving needs no choice: startRadio() lets the radio hear both kinds.
void setLongRange(const uint8_t* mac, bool longRange) {
  esp_now_rate_config_t rate = {};
  rate.phymode = longRange ? WIFI_PHY_MODE_LR        : WIFI_PHY_MODE_11B;
  rate.rate    = longRange ? WIFI_PHY_RATE_LORA_500K : WIFI_PHY_RATE_1M_L;
  if (esp_now_set_peer_rate_config(mac, &rate) != ESP_OK) Serial.println("[ERR] Could not set the radio mode.");
}

// The drive channel for this controller. Controllers are spread over the 3 channels
// that do not overlap (1, 6, 11) by the last byte of this board's MAC address, so a
// room full of cars does not crowd one channel. Wi-Fi must be on first.
uint8_t getRadioChannel() {
  uint8_t myMac[6];
  WiFi.macAddress(myMac);

  switch (myMac[5] % 3) {
    case 1:  return 6;
    case 2:  return 11;
    default: return 1;
  }
}
