/**
 * ==============================================================================
 * Inputs.ino - Stick, buttons, and holding UP or DOWN
 * ==============================================================================
 * Call readInputs() once per pass. Then use:
 *   menuButton.pressed   true for one pass, at the moment MENU is pushed
 *   upButton.down        true for as long as UP is held
 */
Button menuButton, selectButton, stickButton, upButton, downButton;
Button leftTrigger, rightTrigger;   // stay up on boards without triggers
int stickThrottle = STICK_CENTER_DEFAULT;
int stickSteer    = STICK_CENTER_DEFAULT;

// Button contacts bounce: they open and close for a few milliseconds when pushed
// or released. A push counts at once. A release counts only after the contact has
// stayed open for BUTTON_RELEASE_MS, so one push is never counted twice.
static void updateButton(Button &b, int pin) {
  bool contact = (digitalRead(pin) == LOW);   // LOW = pushed (internal pull-up)
  b.pressed = false;

  if (contact) {
    b.pressed = !b.down;
    b.down    = true;
    b.opening = false;
  } else if (b.down) {
    if (!b.opening) {
      b.opening   = true;
      b.openSince = millis();
    } else if (millis() - b.openSince >= BUTTON_RELEASE_MS) {
      b.down = false;
    }
  }
}

void readInputs() {
  int sumThrottle = 0, sumSteer = 0;
  for (int i = 0; i < STICK_SAMPLES; i++) {
    sumThrottle += analogRead(JOYSTICK_THROTTLE_PIN);   // 12-bit ADC, 0-4095
    sumSteer    += analogRead(JOYSTICK_STEER_PIN);
  }
  stickThrottle = sumThrottle / STICK_SAMPLES;
  stickSteer    = sumSteer / STICK_SAMPLES;

  updateButton(menuButton,   MENU_BUTTON_PIN);
  updateButton(selectButton, SELECT_BUTTON_PIN);
  updateButton(stickButton,  SPIN_BUTTON_PIN);
  updateButton(upButton,     UP_BUTTON_PIN);
  updateButton(downButton,   DOWN_BUTTON_PIN);
#ifdef LEFT_TRIGGER_PIN
  updateButton(leftTrigger,  LEFT_TRIGGER_PIN);
  updateButton(rightTrigger, RIGHT_TRIGGER_PIN);
#endif
}

bool anyButtonPressed() {
  return menuButton.pressed || selectButton.pressed || stickButton.pressed ||
         upButton.pressed || downButton.pressed ||
         leftTrigger.pressed || rightTrigger.pressed;
}

static unsigned long holdStart = 0;
static bool ignoreHeld = false;

// The next readUpDown() calls do nothing until UP and DOWN have both been let go
void ignoreHeldUpDown() {
  ignoreHeld = true;
}

// For the menu: +1 = one step UP, -1 = one step DOWN, 0 = nothing to do.
// One step per push. Holding the button repeats after HOLD_DELAY_MS.
int readUpDown() {
  static int lastDirection = 0;
  static unsigned long lastStep = 0;
  unsigned long now = millis();

  int direction = (int)upButton.down - (int)downButton.down;
  if (ignoreHeld && (upButton.down || downButton.down)) return 0;
  ignoreHeld = false;
  if (direction != lastDirection) {           // newly pushed, or let go
    lastDirection = direction;
    holdStart = lastStep = now;
    return direction;
  }
  if (direction == 0 || now - holdStart < HOLD_DELAY_MS || now - lastStep < HOLD_REPEAT_MS) return 0;
  lastStep = now;
  return direction;
}

// True once UP or DOWN has been held long enough for big steps
bool heldLong() {
  return (upButton.down || downButton.down) && millis() - holdStart > HOLD_FAST_MS;
}
