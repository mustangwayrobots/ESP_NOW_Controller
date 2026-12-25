/**
 * ==============================================================================
 * Lights.ino - Four colored lights and the rumble motor (V4 board only)
 * ==============================================================================
 * Everything here shares one pin (BATTERY_SENSE_PIN, GPIO0):
 *   idle        analog input: the battery divider is read (see PowerSave.ino)
 *   lights      a short burst of WS2812 data (about 0.15 ms), then back to analog input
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

#ifdef BATTERY_SENSE_PIN
#include <soc/gpio_struct.h>

const uint8_t       LIGHT_BRIGHT     = 40;     // 0-255. Low on purpose: it saves the battery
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

static void sendLights(const uint8_t colors[LIGHT_COUNT][3]) {
  const uint32_t mhz = getCpuFrequencyMhz();
  const uint32_t t0h = mhz * 350 / 1000, t1h = mhz * 700 / 1000, period = mhz * 1250 / 1000;
  const uint32_t mask = 1u << BATTERY_SENSE_PIN;
  pinMode(BATTERY_SENSE_PIN, OUTPUT);
  GPIO.out_w1tc.val = mask;
  delayMicroseconds(60);                     // line low: the lights are ready for new data
  noInterrupts();
  for (int led = 0; led < LIGHT_COUNT; led++) {
    const uint8_t grb[3] = { colors[led][1], colors[led][0], colors[led][2] };
    for (int byte = 0; byte < 3; byte++) {
      for (int bit = 7; bit >= 0; bit--) {
        uint32_t start = ESP.getCycleCount();
        GPIO.out_w1ts.val = mask;
        uint32_t high = (grb[byte] >> bit) & 1 ? t1h : t0h;
        while (ESP.getCycleCount() - start < high) {}
        GPIO.out_w1tc.val = mask;
        while (ESP.getCycleCount() - start < period) {}
      }
    }
  }
  interrupts();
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

// Call on every pass. linked = the car replies.
void updateLights(bool linked) {
  unsigned long now = millis();

  // Rumble first: it owns the pin while it runs
  bool wantRumble = now < rumbleUntil && !controllerIdle;
  if (wantRumble) {
    if (!rumbling) { pinMode(BATTERY_SENSE_PIN, OUTPUT); rumbling = true; }
    digitalWrite(BATTERY_SENSE_PIN, HIGH);
    return;
  }
  bool justStopped = rumbling;
  if (rumbling) {
    digitalWrite(BATTERY_SENSE_PIN, LOW);
    pinMode(BATTERY_SENSE_PIN, ANALOG);
    analogSetPinAttenuation(BATTERY_SENSE_PIN, ADC_0db);
    rumbling = false;
    rumbleUntil = 0;
  }

  uint8_t colors[LIGHT_COUNT][3] = {};
  bool blink = (now / 400) % 2;
  if (!controllerIdle) {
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
void lightsOff() {}
bool batteryPinReadable() { return true; }
#endif
