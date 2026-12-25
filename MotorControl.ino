/**
 * ==============================================================================
 * MotorControl.ino - Turns the stick position into motor and weapon values
 * ==============================================================================
 * Fills in SendingData (the packet for the car). It does not send anything itself.
 * Left wheel = motor A, right wheel = motor B, unless "Swap motors" is on.
 */

// 0 = normal. 1 = the car lies on its roof (rolled over): left and right are mirrored.
// 2 = the car landed on its other end: forward and back are swapped. Changed by holding DOWN.
int driveFlip = 0;

// Current speeds after the soft start, -255 to 255
static float rampLeft = 0, rampRight = 0;
static unsigned long lastRampTime = 0;

// Moves a motor speed toward its target, but never speeds up faster than maxStep.
// Slowing down or stopping is instant; reversing stops first, then speeds up.
static float applyAccelLimit(float current, float target, float maxStep) {
  if (current != 0 && ((target > 0) != (current > 0))) current = 0;  // reversing: stop first
  if (fabsf(target) <= fabsf(current)) return target;                // slowing down: no limit
  return current + constrain(target - current, -maxStep, maxStep);   // speeding up: limited
}

// Turns a raw stick reading into -1.0 ... +1.0. Inside the deadzone it is 0, and it
// grows smoothly from there, so nothing jumps at the edge of the deadzone.
static float stickPosition(int offset, int center) {
  // The ESP32-C3 cannot measure the top part of the stick's travel: it reads 4095 from
  // about 2.8 V up. If there is less room on that side, use the shorter range on both
  // sides, so full stick is full speed and left feels the same as right.
  int room  = min(center, 4095 - center) - STICK_EDGE_MARGIN;
  int range = min(STICK_FULL_RANGE, room);

  int deadzone = max(currentSettings[SET_DEADZONE], DEADZONE_MIN);
  if (abs(offset) <= deadzone) return 0;
  float position = constrain((abs(offset) - deadzone) / (float)(range - deadzone), 0.0f, 1.0f);
  return offset > 0 ? position : -position;
}

// A motor needs some power before it turns at all. This adds Start power to the smallest
// speed and squeezes the rest in above it, so the top speed stays the same.
static int addStartPower(float speed, float topSpeed) {
  if (fabsf(speed) < MOTOR_MIN_SPEED) return 0;
  float start = min(currentSettings[SET_START_POWER] * 2.55f, topSpeed);
  float power = start + fabsf(speed) * (1.0f - start / topSpeed);
  return lroundf(speed > 0 ? power : -power);
}

// Writes one motor's speed (-255 to 255) into its two pins. Only one is ever on.
// The car's motors are wired so that input 2 drives forward.
static void setMotorPins(int speed, bool reversed, int &pin1, int &pin2) {
  if (reversed) speed = -speed;
  pin1 = speed < 0 ? -speed : 0;
  pin2 = speed > 0 ?  speed : 0;
}

int lastLeftSpeed = 0, lastRightSpeed = 0;

static void fillPacket(int left, int right, bool weaponOn) {
  int a1, a2, b1, b2;
  setMotorPins(left,  currentSettings[SET_MOTOR_A_DIR], a1, a2);
  setMotorPins(right, currentSettings[SET_MOTOR_B_DIR], b1, b2);

  bool swap = currentSettings[SET_MOTOR_SWAP];
  SendingData.motor_A1 = swap ? b1 : a1;
  SendingData.motor_A2 = swap ? b2 : a2;
  SendingData.motor_B1 = swap ? a1 : b1;
  SendingData.motor_B2 = swap ? a2 : b2;
  SendingData.weapon   = currentSettings[weaponOn ? SET_WEAPON_ON : SET_WEAPON_OFF];
}

// A replay: the two wheel speeds come from a recorded run. The weapon is always off.
void calculateReplayValues(int left, int right) {
  rampLeft = left; rampRight = right;
  fillPacket(left, right, false);
}

// Motors off, weapon off. The next start is a soft start again.
void calculateStopValues() {
  rampLeft = rampRight = 0;
  lastLeftSpeed = lastRightSpeed = 0;
  fillPacket(0, 0, false);
}

// spin = stick button held, weaponOn = UP held
void calculateDriveValues(int rawThrottle, int rawSteer, bool spin, bool weaponOn) {
  // 1. Stick position, -1.0 ... +1.0. Pushing the stick forward LOWERS the throttle
  //    reading on this board, hence the order.
  int centerThrottle = currentSettings[SET_ZERO_THROTTLE];
  int centerSteer    = currentSettings[SET_ZERO_STEER];
  float throttle = stickPosition(centerThrottle - rawThrottle, centerThrottle);
  float steering = stickPosition(rawSteer - centerSteer, centerSteer);
  if (driveFlip == 1) steering = -steering;      // flipped over: the wheels have changed sides
  if (driveFlip == 2) throttle = -throttle;      // flipped end over end: the front is the back

  // 2. The fastest either wheel may turn, 0-255. Nothing below goes past it.
  float topSpeed = currentSettings[SET_MAX_SPEED] * 2.55f;
  float left = 0, right = 0;

  if (spin) {
    // 3a. Spin in place, toward the side the stick is pushed. Farther = faster.
    left  = steering * topSpeed * currentSettings[SET_SPIN_SPEED] / 100.0f;
    right = -left;
  } else {
    // 3b. Normal driving. Steer expo blends a straight line with a cubic curve,
    //     which is gentle near center.
    float expo  = currentSettings[SET_STEER_EXPO] / 100.0f;
    float curve = steering * (1.0f - expo) + steering * steering * steering * expo;

    float forward = throttle * topSpeed;
    float turn    = curve * topSpeed * currentSettings[SET_STEER_RATE] / 100.0f;
    left  = constrain(forward + turn, -topSpeed, topSpeed);
    right = constrain(forward - turn, -topSpeed, topSpeed);

    // 4. Trim slows ONE wheel by a percentage, so it works the same at any speed
    //    and in both directions, and can never turn a wheel backwards.
    //    + slows the left wheel, - slows the right wheel. 255 would stop it.
    int trim = 0;
    if (throttle > 0) trim = currentSettings[SET_FORWARD_TRIM];
    if (throttle < 0) trim = currentSettings[SET_REVERSE_TRIM];
    if (trim > 0) left  *= 1.0f - trim / 255.0f;
    if (trim < 0) right *= 1.0f + trim / 255.0f;
  }

  // 5. Soft start (Accel rate): 0% takes ACCEL_FULL_RAMP_MS to full speed, 100% is instant
  unsigned long now = millis();
  unsigned long dt = min(now - lastRampTime, (unsigned long)ACCEL_MAX_DT_MS);
  lastRampTime = now;
  int accelRate = currentSettings[SET_ACCEL_RATE];
  if (accelRate >= 100) {
    rampLeft  = left;
    rampRight = right;
  } else {
    float rampMs  = (100 - accelRate) * ACCEL_FULL_RAMP_MS / 100.0f;
    float maxStep = 255.0f * dt / rampMs;
    rampLeft  = applyAccelLimit(rampLeft,  left,  maxStep);
    rampRight = applyAccelLimit(rampRight, right, maxStep);
  }

  // 6. Start power
  lastLeftSpeed  = addStartPower(rampLeft, topSpeed);
  lastRightSpeed = addStartPower(rampRight, topSpeed);
  fillPacket(lastLeftSpeed, lastRightSpeed, weaponOn);
}
