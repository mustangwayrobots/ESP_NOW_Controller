/**
 * ==============================================================================
 * Protocol.h - The radio "language" spoken by the car and the controller
 * ==============================================================================
 * THIS FILE MUST BE IDENTICAL in the ESP_NOW_CAR and ESP_NOW_Controller repos.
 * If you change anything in it: raise PROTOCOL_VERSION, copy the file to the
 * other repo, and flash BOTH the car and the controller.
 *
 * Every packet starts with PROTOCOL_VERSION. A packet with a different
 * version or a different size is ignored, so a car and a controller with
 * mismatched firmware can never drive each other by accident.
 *
 * Pairing (always on BINDING_CHANNEL):
 *   controller --BIND_REQUEST (broadcast, carries the drive channel)--> car
 *   controller <--BIND_ACK (sent back to that controller)-------------- car
 *   controller --BIND_CONFIRM (to that car, carries the drive channel)--> car
 *   The controller saves the car's MAC. The car saves the controller's MAC
 *   and the drive channel. Both restart into Normal Mode.
 *
 * Driving (on the saved drive channel, in Long Range mode):
 *   controller --DRIVE every 20-100 ms----> car
 *   controller <--TELEMETRY every 200 ms--- car  (only while DRIVE packets arrive)
 *   The controller shows CONNECTED only while TELEMETRY keeps arriving,
 *   so CONNECTED means "the car is really listening to this controller".
 *
 * Referee (a teacher's controller, to every car of the class on all three channels):
 *   referee --REFEREE (broadcast, repeated every 100 ms for a while)--> all cars
 *   A car obeys only if the packet's class code is not 0 and equals the class code
 *   that its own controller puts in every DRIVE packet. The car reports what it is
 *   doing in the telemetry (refState), so the student's controller can show it.
 *
 * Long Range mode is a slower Espressif radio mode that reaches farther. Firmware
 * before version 3 cannot hear it. So pairing uses normal packets, and so does
 * everything a car or controller with other firmware must be able to hear:
 *   - a controller without a car sends every second DRIVE packet as a normal one
 *   - a car answers a controller with other firmware with a normal packet
 * ==============================================================================
 */
#pragma once
#include <stdint.h>

// Version 1: 25-byte packet with no version byte.
// Version 2: 27-byte packet that starts with the version.
// Version 3: Long Range mode, and the car reports how well it hears the controller.
// Version 4: car colour and number, class code, and referee commands.
// Version 5: car sounds (the sound field in the drive packet).
const uint8_t PROTOCOL_VERSION = 5;

enum PacketType : uint8_t {
  PKT_BIND_REQUEST = 0,  // controller -> everyone: "I want to pair"
  PKT_DRIVE        = 1,  // controller -> car: motor and weapon values
  PKT_BIND_ACK     = 2,  // car -> controller: "I heard you"
  PKT_BIND_CONFIRM = 3,  // controller -> car: "I heard you too, save me"
  PKT_TELEMETRY    = 4,  // car -> controller: battery and signal (also proves the car is listening)
  PKT_REFEREE      = 5   // referee controller -> every car of the class (broadcast)
};

// Bits of the DRIVE packet's sound field
const uint8_t SOUND_HORN    = 1;   // beep now, so this car can be found (only while the car stands still)
const uint8_t SOUND_ALLOWED = 2;   // the car may make its own sounds (connected, low battery, match start)

// What the referee asks (PKT_REFEREE, field refCommand)
enum RefCommand : uint8_t {
  REF_FREEZE  = 1,   // stop and stay stopped, until REF_RELEASE or for at most 2 minutes (matchId = number of this freeze, refGoMs = time left in 10 ms units)
  REF_RELEASE = 2,   // drive freely again
  REF_MATCH   = 3    // stay stopped for refGoMs, then drive for refMatchSec seconds, then freeze
};

// What the car is doing (PKT_TELEMETRY, field refState)
enum RefState : uint8_t {
  STATE_FREE      = 0,   // drives as the stick says
  STATE_FROZEN    = 1,   // held by the referee
  STATE_COUNTDOWN = 2,   // a match is about to start
  STATE_MATCH     = 3    // a match is running
};

const uint8_t       BINDING_CHANNEL     = 1;    // pairing always happens on this Wi-Fi channel
const unsigned long TELEMETRY_PERIOD_MS = 200;  // the car replies this often while being driven

struct __attribute__((packed)) RC_Packet_Structure {
  uint8_t protocolVersion;  // always PROTOCOL_VERSION
  uint8_t packetType;       // one of the PacketType values above
  uint8_t channel;          // BIND packets: the drive channel (1, 6 or 11). Otherwise 0.
  int motor_A1; int motor_A2;   // DRIVE: 0-255
  int motor_B1; int motor_B2;   // DRIVE: 0-255
  int weapon;                   // DRIVE: servo angle 0-180
  int battery;                  // TELEMETRY: car battery in millivolts
  int8_t signal;                // TELEMETRY: how strongly the car hears the controller, in dBm
  uint16_t carId;               // TELEMETRY: colour (low 3 bits) and number (the rest, 1 to 999), made from the car's MAC
  uint8_t sound;                // DRIVE: SOUND_HORN while the "find my car" button is held, SOUND_ALLOWED if car sounds are on
  uint8_t classCode;            // DRIVE and REFEREE: 0 = no class, 1 to 99
  uint8_t refCommand;           // REFEREE: one of RefCommand
  uint8_t refState;             // TELEMETRY: one of RefState
  uint8_t matchId;              // REFEREE: changes with every new match or freeze, so a late copy cannot start it again
  uint16_t refGoMs;             // REFEREE (REF_MATCH): time until GO, in milliseconds
  uint16_t refMatchSec;         // REFEREE (REF_MATCH): length of the match, in seconds
};

// True if the received bytes are a packet in THIS protocol version
inline bool isCurrentProtocol(const uint8_t *data, int len) {
  return len == (int)sizeof(RC_Packet_Structure) && data[0] == PROTOCOL_VERSION;
}

// Sets the first three bytes of a packet. The other fields are left alone.
inline void setPacketHeader(RC_Packet_Structure &packet, uint8_t type, uint8_t channel = 0) {
  packet.protocolVersion = PROTOCOL_VERSION;
  packet.packetType      = type;
  packet.channel         = channel;
}

// The three Wi-Fi channels used for driving
inline bool isDriveChannel(uint8_t ch) {
  return ch == 1 || ch == 6 || ch == 11;
}
