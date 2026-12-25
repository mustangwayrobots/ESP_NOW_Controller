/**
 * ==============================================================================
 * Lights.ino - Four colored lights and the rumble motor (V4 board only)
 * ==============================================================================
 * (The lights use the RMT hardware, so radio interrupts cannot upset their timing.)
 * Everything here shares one pin (BATTERY_SENSE_PIN, GPIO0):
 *   idle        analog input: the battery divider is read (see PowerSave.ino)
 *   lights      a short burst of WS2812 data (about 0.15 ms, sent by RMT), then back to analog input
 *   rumble      held HIGH, which switches the motor on. The lights keep their color.
 * While the pin is held HIGH the battery cannot be read, and the lights cannot change.
 * After a rumble the lights are sent again, because the first one may have flickered.
 *
 * LED1 and LED2 show the radio signal. LED3 and LED4 show the battery (the weaker of
 * the car's and this controller's). Dimmed or asleep, they are off.
 * On other boards everything in this file does nothing.
 */
// Set by showConnected() in loopNormalMode.ino
int  lightSignalDbm = 0;       // what the car hears of us, in dBm
int  lightCarMv     = 0;       // car battery, 0 = unknown
bool lightCarLow    = false;
uint16_t lightCarId = 0;
unsigned long lightShowIdUntil = 0;
uint8_t lightRefState = STATE_FREE;

#ifdef BATTERY_SENSE_PIN

// 0-255, about 16 percent. Low on purpose: it saves the battery. No light shows more than two
// colors at once and white is never used, so all four lights take at most about 16 mA.
// The lights run straight from the battery, not from the 3.3 V regulator, so they do not add to
// its load. The regulator (HT7833, 500 mA) carries a radio burst (335 mA) and the rumble motor
// (about 80 mA steady) = about 415 mA. The motor's start current (150-200 mA) could touch 550 mA
// on top of a burst, so the rumble starts with a 60 ms soft start. The 470 uF capacitors cover the rest.
// The lights are rated 3.7 V and up, so they switch off below LIGHTS_OFF_MV. The screen and the
// buzzer carry the low battery warning (3.6 V) as before.
const int           LIGHTS_OFF_MV    = 3700;
const int           LIGHTS_ON_MV     = 3780;   // back on above this (no flicker at the edge)
const uint8_t       LIGHT_BRIGHT     = 40;
const unsigned long LIGHT_REFRESH_MS = 1000;   // send again at least this often, in case a light glitched
const unsigned long LIGHT_QUIET_MS   = 10;     // no battery reading right after sending light data


static unsigned long rumbleUntil = 0;
static bool rumbling = false;
static unsigned long lastSent = 0;
static uint8_t sentColors[LIGHT_COUNT][3];
static bool lightsSentOnce = false;

// Starts the rumble motor for a short time. Calls while it already runs make it longer.
void rumble(unsigned long ms) {
  if (controllerIdle) return;
  rumbleUntil = max(rumbleUntil, millis() + ms);
}

// True while GPIO0 is an analog input that can be read for the battery
bool batteryPinReadable() {
  return !rumbling && millis() - lastSent >= LIGHT_QUIET_MS;
}

// Sends the colors with the chip's RMT hardware, so radio interrupts cannot upset the timing.
// The pin is handed to RMT for the burst (about 0.15 ms) and then back to analog input.
// Two RMT memory blocks hold all 96 bits, so the hardware needs no help while it sends.
static void sendLights(const uint8_t colors[LIGHT_COUNT][3]) {
  const uint32_t TICK_HZ = 10000000;                  // 0.1 us per tick
  static rmt_data_t bits[LIGHT_COUNT * 24];
  int n = 0;
  for (int led = 0; led < LIGHT_COUNT; led++) {
    const uint8_t grb[3] = { colors[led][1], colors[led][0], colors[led][2] };   // WS2812 wants green first
    for (int byte = 0; byte < 3; byte++) {
      for (int bit = 7; bit >= 0; bit--, n++) {
        bool one = (grb[byte] >> bit) & 1;
        bits[n].level0 = 1; bits[n].duration0 = one ? 8 : 4;   // 0.8 us or 0.4 us high
        bits[n].level1 = 0; bits[n].duration1 = one ? 4 : 8;   // then low for the rest of the 1.2 us
      }
    }
  }
  if (rmtInit(BATTERY_SENSE_PIN, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_2, TICK_HZ)) {
    rmtWrite(BATTERY_SENSE_PIN, bits, n, 20);
    rmtDeinit(BATTERY_SENSE_PIN);
  } else {
    Serial.println("[ERR] Lights: RMT could not start");
  }
  pinMode(BATTERY_SENSE_PIN, ANALOG);        // line low for good: the lights show their color
  analogSetPinAttenuation(BATTERY_SENSE_PIN, ADC_0db);
  memcpy(sentColors, colors, sizeof(sentColors));
  lightsSentOnce = true;
  lastSent = millis();
}

static void setColor(uint8_t colors[LIGHT_COUNT][3], int led, uint8_t r, uint8_t g, uint8_t b) {
  colors[led][0] = r * LIGHT_BRIGHT / 255;
  colors[led][1] = g * LIGHT_BRIGHT / 255;
  colors[led][2] = b * LIGHT_BRIGHT / 255;
}

static void stopRumble() {
  ledcDetach(BATTERY_SENSE_PIN);
  pinMode(BATTERY_SENSE_PIN, OUTPUT);
  digitalWrite(BATTERY_SENSE_PIN, LOW);
  pinMode(BATTERY_SENSE_PIN, ANALOG);
  analogSetPinAttenuation(BATTERY_SENSE_PIN, ADC_0db);
  rumbling = false;
  rumbleUntil = 0;
  lastSent = 0;        // the lights are sent again on the next updateLights()
}

// For long waits (waitStopped, waitingPass) that do not call updateLights(): only makes sure a rumble ends.
void lightsService() {
  if (rumbling && (millis() >= rumbleUntil || controllerIdle)) stopRumble();
}

// Call on every pass. linked = the car replies.
void updateLights(bool linked) {
  unsigned long now = millis();

  // Rumble first: it owns the pin while it runs
  bool wantRumble = now < rumbleUntil && !controllerIdle;
  if (wantRumble) {
    // Soft start: the duty rises from 45% to 100% in 60 ms, so the motor's start current does not
    // stack on a radio burst. 45% is the least that keeps the lights from seeing a reset (a low
    // longer than 50 us) in the 20 kHz pulses.
    static unsigned long rumbleStart = 0;
    if (!rumbling) {
      pinMode(BATTERY_SENSE_PIN, OUTPUT);
      if (!ledcAttach(BATTERY_SENSE_PIN, 20000, 8)) Serial.println("[ERR] Rumble: PWM could not start");
      rumbling = true;
      rumbleStart = now;
    }
    ledcWrite(BATTERY_SENSE_PIN, min(255UL, 115 + (now - rumbleStart) * 140 / 60));
    return;
  }
  bool justStopped = rumbling;
  if (rumbling) stopRumble();

  uint8_t colors[LIGHT_COUNT][3] = {};
  bool blink = (now / 400) % 2;
  static bool battWeak = false;
  int mv = controllerBatteryMv();
  if (mv > BATTERY_PRESENT_MV) {                 // no reading or USB only (no battery): lights stay on
    if (mv < LIGHTS_OFF_MV) battWeak = true;
    if (mv > LIGHTS_ON_MV)  battWeak = false;
  } else battWeak = false;
  if (linked && lightRefState == STATE_FROZEN) {              // held by the referee: all purple
    for (int led = 0; led < LIGHT_COUNT; led++) setColor(colors, led, 160, 0, 255);
  } else if (linked && lightRefState == STATE_COUNTDOWN) {    // match about to start: white blink
    if ((now / 150) % 2) for (int led = 0; led < LIGHT_COUNT; led++) setColor(colors, led, 255, 255, 255);
  } else if (linked && now < lightShowIdUntil) {              // just connected: the car's colour
    const uint8_t *c = CAR_COLOR_RGB[lightCarId & 7];
    for (int led = 0; led < LIGHT_COUNT; led++) setColor(colors, led, c[0], c[1], c[2]);
  } else if (!controllerIdle && !battWeak) {
    // Signal: green strong, yellow so-so, red weak. Blue and slow when nobody answers.
    if (!linked) {
      uint8_t b = blink ? 255 : 40;
      setColor(colors, 0, 0, 0, b);
      setColor(colors, 1, 0, 0, b);
    } else {
      int dbm = lightSignalDbm;
      for (int led = 0; led < 2; led++) {
        // LED1 turns red below -80 dBm, LED2 below -70 dBm: two lights green = very good
        int limit = led == 0 ? -85 : -72;
        if (dbm >= limit + 8)   setColor(colors, led, 0, 255, 0);
        else if (dbm >= limit)  setColor(colors, led, 255, 150, 0);
        else                    setColor(colors, led, 255, 0, 0);
      }
    }
    // Battery: green fine, orange getting low, red blinking = charge it
    bool low = controllerBatteryLow() || (linked && lightCarLow);
    for (int led = 2; led < 4; led++) {
      if (low)                                         { if (blink) setColor(colors, led, 255, 0, 0); }
      else if (linked && lightCarMv > 0 && lightCarMv < 3800) setColor(colors, led, 255, 150, 0);
      else                                             setColor(colors, led, 0, 255, 0);
    }
  }

  bool changed = !lightsSentOnce || memcmp(colors, sentColors, sizeof(colors)) != 0;
  if (justStopped || (changed && now - lastSent >= 50) || now - lastSent >= LIGHT_REFRESH_MS) sendLights(colors);
}

// Everything off. Call before the controller goes to sleep.
void lightsOff() {
  uint8_t colors[LIGHT_COUNT][3] = {};
  rumbling = false;
  sendLights(colors);
}

#else
void rumble(unsigned long) {}
void updateLights(bool) {}
void lightsService() {}
void lightsOff() {}
bool batteryPinReadable() { return true; }
#endif
