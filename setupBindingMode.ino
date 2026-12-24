/**
 * ==============================================================================
 * setupBindingMode.ino - Gets the radio ready for pairing
 * ==============================================================================
 * The radio callback below only copies data and raises a flag. Slow work (saving
 * to flash, adding the car) is done in loopBindingMode.ino, because callbacks run
 * inside the Wi-Fi task and must return quickly.
 *
 * Several cars may answer: a new car looks for a controller as soon as it is on.
 * The one with the strongest signal is kept, normally the one next to the controller.
 *
 * The bind request and the confirmation carry this controller's drive channel, so
 * the car saves it and does not have to work it out itself.
 */
volatile bool carAnswered = false;
volatile bool carChosen = false;
uint8_t bindingMac[6];
static int bindingRssi = 0;                // signal strength of that car; closer to 0 is stronger
uint8_t bindDriveChannel = 1;

void setupBindingMode() {
  startRadio(BINDING_CHANNEL);
  bindDriveChannel = getRadioChannel();   // worked out here, not in the callback
  Serial.printf("[PAIR] Protocol v%d, offering drive channel %d\n", PROTOCOL_VERSION, bindDriveChannel);

  const uint8_t everyone[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  addPeer(everyone, BINDING_CHANNEL);

  // Remember the car that answers with the strongest signal
  esp_now_register_recv_cb([](const esp_now_recv_info_t *recv_info, const uint8_t *data, int len) {
    if (carChosen) return;                                // the loop has made its choice
    if (!isCurrentProtocol(data, len)) return;            // wrong size or version, ignore

    const RC_Packet_Structure *incoming = (const RC_Packet_Structure*)data;
    if (incoming->packetType == PKT_BIND_ACK &&           // car acknowledgement...
        incoming->channel == bindDriveChannel) {          // ...that echoes our channel
      int rssi = recv_info->rx_ctrl->rssi;
      if (carAnswered && rssi <= bindingRssi) return;     // a closer car has answered
      memcpy(bindingMac, recv_info->src_addr, 6);
      bindingRssi = rssi;
      carAnswered = true;
    }
  });
}
