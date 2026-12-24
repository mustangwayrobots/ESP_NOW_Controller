/**
 * ==============================================================================
 * MotorControl.ino - Turns the stick position into motor and weapon values
 * ==============================================================================
 * Fills in SendingData (the packet for the car). It does not send anything itself.
 * Left wheel = motor A, right wheel = motor B, unless "Swap motors" is on.
 */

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

// Writes one motor's speed (-255 to 255) into its two pins. Only one is ever on.
static void setMotorPins(int speed, bool reversed, int &pin1, int &pin2) {
  if (reversed) speed = -speed;
  pin1 = speed > 0 ?  speed : 0;
  pin2 = speed < 0 ? -speed : 0;
}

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

// Motors off, weapon off. The next start is a soft start again.
void calculateStopValues() {
  rampLeft = rampRight = 0;
  fillPacket(0, 0, false);
}

// spin = stick button held, weaponOn = UP held
void calculateDriveValues(int rawThrottle, int rawSteer, bool spin, bool weaponOn) {
  // 1. Stick position relative to center. Pushing the stick forward LOWERS the
  //    throttle reading on this board, hence the order.
  int throttle = currentSettings[SET_ZERO_THROTTLE] - rawThrottle;
  int steering = rawSteer - currentSettings[SET_ZERO_STEER];

  // 2. Ignore small movement around the center
  int deadzone = max(currentSettings[SET_DEADZONE], DEADZONE_MIN);
  if (abs(throttle) < deadzone) throttle = 0;
  if (abs(steering) < deadzone) steering = 0;

  // 3. The fastest either wheel may turn, 0-255. Nothing below goes past it.
  float topSpeed = currentSettings[SET_MAX_SPEED] * 2.55f;
  float left = 0, right = 0;

  if (spin) {
    // 4a. Spin in place, toward the side the stick is pushed
    float spinSpeed = topSpeed * currentSettings[SET_SPIN_SPEED] / 100.0f;
    if (steering > 0) { left =  spinSpeed; right = -spinSpeed; }
    if (steering < 0) { left = -spinSpeed; right =  spinSpeed; }
  } else {
    // 4b. Normal driving. Stick positions become -1.0 ... +1.0
    float throttleNorm = constrain(throttle / (float)STICK_FULL_RANGE, -1.0f, 1.0f);
    float steeringNorm = constrain(steering / (float)STICK_FULL_RANGE, -1.0f, 1.0f);

    // Steer expo blends a straight line with a cubic curve, which is gentle near center
    float expo  = currentSettings[SET_STEER_EXPO] / 100.0f;
    float curve = steeringNorm * (1.0f - expo) + steeringNorm * steeringNorm * steeringNorm * expo;

    float forward = throttleNorm * topSpeed;
    float turn    = curve * topSpeed * currentSettings[SET_STEER_RATE] / 100.0f;
    left  = constrain(forward + turn, -topSpeed, topSpeed);
    right = constrain(forward - turn, -topSpeed, topSpeed);

    // 5. Trim slows ONE wheel by a percentage, so it works the same at any speed
    //    and in both directions, and can never turn a wheel backwards.
    //    + slows the left wheel, - slows the right wheel. 255 would stop it.
    int trim = 0;
    if (throttle > 0) trim = currentSettings[SET_FORWARD_TRIM];
    if (throttle < 0) trim = currentSettings[SET_REVERSE_TRIM];
    if (trim > 0) left  *= 1.0f - trim / 255.0f;
    if (trim < 0) right *= 1.0f + trim / 255.0f;
  }

  // 6. Soft start (Accel rate): 0% takes ACCEL_FULL_RAMP_MS to full speed, 100% is instant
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

  // 7. Tiny values only make the motors buzz, so they become 0
  int leftOut  = abs((int)rampLeft)  < MOTOR_MIN_PWM ? 0 : (int)rampLeft;
  int rightOut = abs((int)rampRight) < MOTOR_MIN_PWM ? 0 : (int)rampRight;
  fillPacket(leftOut, rightOut, weaponOn);
}
