// ==============================================================================
// ConfigData.h - Tuning numbers and everything the tabs share
// ==============================================================================
// Which header has what:
//   HardwareConfig.h = pin numbers for each board revision
//   Settings.h       = the settings menu: names, limits, defaults and help
//   Protocol.h       = the radio packets (identical copy in the car repo)
//   ConfigData.h     = this file
// Because the Arduino IDE glues all .ino tabs together, a variable defined in one
// tab and used in another only needs to be declared ONCE, here, with "extern".
// ==============================================================================
#pragma once
#include "Protocol.h"
#include "Settings.h"

// ------------------------------------------------------------------------------
// Tuning numbers (change them here, not inside the code)
// ------------------------------------------------------------------------------
// Stick and motors
const int  STICK_FULL_RANGE         = 1800;  // ADC counts from stick center to full push
const int  STICK_EDGE_MARGIN        = 50;    // full stick counts this far before the end of the ADC's range
const int  DEADZONE_MIN             = 20;    // smallest deadzone allowed (matches the menu minimum)
const int  MOTOR_MIN_SPEED          = 3;     // speeds (0-255) smaller than this are sent as 0
const int  STICK_SAMPLES            = 4;     // stick readings to average each time, against noise
const int  ACCEL_FULL_RAMP_MS       = 1000;  // stop-to-full-speed time when Accel rate is 0% (100% = no limit)
const int  ACCEL_MAX_DT_MS          = 50;    // longest time step the ramp will use (so the first packet after a pause still starts gently)
const int  STICK_REST_ZONE          = 400;   // "you let go of the stick" = within this many counts of center
const unsigned long FLIP_HOLD_MS     = 600;   // hold DOWN this long to change the flipped-car driving
const unsigned long REARM_AFTER_MS  = 2000;  // link lost this long: the stick must be let go before driving again

// Radio
const unsigned long SEND_INTERVAL_ACTIVE_MS  = 20;    // packet every 20 ms (50 Hz) while driving
const unsigned long SEND_INTERVAL_IDLE_MS    = 50;    // every 50 ms when the stick is parked or the menu is open
const unsigned long SEND_INTERVAL_WAITING_MS = 100;   // while no car has answered for a while
const unsigned long KEEP_SENDING_MS          = 3000;  // after the last reply, keep sending at full speed this long
const unsigned long SEND_STUCK_MS            = 200;   // stop waiting for the radio to finish a packet after this long
const unsigned long LINK_TIMEOUT_MS          = 650;   // no reply (telemetry) from the car for this long = not linked
const unsigned long CAR_RADIO_TIMEOUT_MS     = 500;   // no radio-level ACK for this long = car is off or out of range
const unsigned long NO_REPLY_AFTER_MS        = 1000;  // the car's radio must answer this long before we blame the car...
const unsigned long REPLIED_LATELY_MS        = 10000; // ...and if the car itself replied this recently, it is only out of range
const unsigned long MISMATCH_SHOW_MS         = 2500;  // show "firmware mismatch" this long after the last mismatched packet

// Car battery (one LiPo cell). The car sends the voltage without the dips from driving.
const int  BATTERY_LOW_MV           = 3600;  // warn below this: about a tenth is left...
const int  BATTERY_OK_MV            = 3700;  // ...until it is back above this
const int  BATTERY_PRESENT_MV       = 2500;  // below this the car has no battery (it runs from USB)

// Buttons
const unsigned long BUTTON_RELEASE_MS = 30;    // a button counts as released after this long without contact
const unsigned long HOLD_DELAY_MS     = 400;   // hold UP or DOWN this long before it repeats
const unsigned long HOLD_REPEAT_MS    = 150;   // then repeat this often
const unsigned long HOLD_FAST_MS      = 1500;  // held this long: big steps
const int           FAST_STEP         = 5;     // size of a big step

// ------------------------------------------------------------------------------
// One push button. updateButton() in Inputs.ino keeps it up to date.
// ------------------------------------------------------------------------------
struct Button {
  bool down;                 // held right now (contact bounce removed)
  bool pressed;              // true for one pass, at the moment it is pushed
  bool opening;              // contact is open, waiting to be sure it is a release
  unsigned long openSince;
};

// ------------------------------------------------------------------------------
// Shared variables (each one is created in the tab named above it)
// ------------------------------------------------------------------------------
// ESP_NOW_Controller.ino
extern int  currentSettings[];             // use with a SettingId: currentSettings[SET_MAX_SPEED]
extern RC_Packet_Structure SendingData;    // the next drive packet
extern uint8_t cachedCarMac[6];            // the paired car's MAC, kept in RAM for fast sending
extern bool carPaired;                     // false if no car is saved in flash

// Inputs.ino
extern Button menuButton, selectButton, stickButton, upButton, downButton;
extern Button rightButton, rightTrigger;    // only read on the five-button board (V5); the left trigger is stickButton
extern int  stickThrottle;                 // raw ADC reading, forward/back stick
extern int  stickSteer;                    // raw ADC reading, left/right stick

// setupNormalMode.ino (written by the radio callbacks)
extern volatile unsigned long lastSendAckTime;    // last time the car's radio acknowledged a send (0 = never)
extern volatile unsigned long lastTelemetryTime;  // last time the car replied (0 = never)
extern volatile unsigned long lastMismatchTime;   // last packet from our car in another protocol version (0 = never)
extern volatile int carProtocol;                  // the protocol version of that packet
extern volatile int carBatteryMv;                 // car battery from the last telemetry
extern volatile int carSignalDbm;                 // signal strength in dBm, the weaker of the two directions
extern volatile bool radioBusy;                   // the last packet is still being sent
extern volatile uint16_t carIdSeen;                // the car's colour and number, from the last telemetry (0 = unknown)
extern volatile uint8_t carRefState;              // what the car says the referee made it do (RefState)

// setupBindingMode.ino (written by the radio callback)
extern volatile bool carAnswered;          // a car has acknowledged our bind request
extern volatile bool carChosen;            // set by the loop: from now on bindingMac does not change
extern uint8_t bindingMac[6];              // MAC of the car with the strongest signal so far
extern uint8_t bindDriveChannel;           // drive channel offered to the car while pairing

// MotorControl.ino
extern int driveFlip;                      // 0 normal, 1 left/right mirrored, 2 forward/back swapped (hold DOWN)
// Replay.ino
bool anyInputTouched();                    // any button, trigger or the stick button is down
bool startRun(bool record);                // menu action: begin recording or playing a run
bool runActive();                          // recording or playing now
bool runStep(bool linked, bool stickReady);   // true while a replay supplies the packet
void runRecordStep(bool stickReady);       // call after the stick was turned into SendingData
void drawRunScreen(const char* channelText);
void loadRun();
extern bool runAbortedNeedsRest;           // a replay was stopped by a touch: the stick must be let go first

// MotorControl.ino
extern int lastLeftSpeed, lastRightSpeed;  // what the last stick position asked of each wheel, -255 to 255
void calculateReplayValues(int left, int right);

// Lights and rumble (V5 only: Lights.ino). On other boards these do nothing.
void rumble(unsigned long ms);
void updateLights(bool linked);
void lightsOff();
int  controllerBatteryMv();
void lightsService();   // ends a rumble on time during long waits
extern bool triggerBlock;   // a trigger was held on a dimmed screen: ignore it until let go
bool batteryPinReadable();
extern int  lightSignalDbm, lightCarMv;
extern bool lightCarLow;
extern uint16_t lightCarId;                // colour shown on the lights for a moment after connecting
extern unsigned long lightShowIdUntil;
extern uint8_t lightRefState;              // frozen / countdown shown on the lights
extern bool controllerIdle;   // screen dimmed: nobody is using the controller
// SendData.ino
extern bool hornRequested;                 // SEL is held: the car should beep so it can be found

// Referee.ino (other tabs test HAS_REFEREE to know that carRefState exists)
#define HAS_REFEREE
extern const char* const CAR_COLOR_NAMES[8];
extern const uint8_t CAR_COLOR_RGB[8][3];
void runReferee();                         // menu action: the teacher's screen
const int LIGHT_COUNT = 4;    // lights on the V5 board (Lights.ino)
