// ==============================================================================
// Radio.ino - Starting the radio, adding a car, and choosing the channel
// ==============================================================================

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
