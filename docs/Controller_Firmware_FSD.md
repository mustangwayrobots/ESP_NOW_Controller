# Controller Firmware – Functional Specification

Dec 24, 2026 · @Hog

This document describes what the handheld controller firmware does as of the Dec 24, 2026 code. That code has been compiled and run in a simulator; it still has to be tried on V1 controller hardware. It is one of four specifications: Car Firmware, Controller Firmware (this one), Car Hardware and Controller Hardware. It uses protocol version 3; the car and controller must run the same version and carry an identical `Protocol.h`.

## 1. Scope

- **Covers:** all `.ino` and `.h` files of the controller sketch (listed in Section 4).
- **Does not cover:** the car side of the protocol (Car Firmware FSD), the controller board (Controller Hardware FSD), or the web flasher files in the `flash` and `.github` folders.
- **Status:** Draft 3.0, as-built. Unknowns are marked **\[?\]**.

## 2. What the Controller Does

1. Pairs with one car over ESP-NOW using a three-step handshake and remembers the car's MAC address in flash.
2. Reads a two-axis joystick and five buttons and mixes them into left and right motor commands.
3. Sends drive and weapon commands to the car: every 20 ms while driving, every 50 ms when idle or in the menu, every 100 ms once the car has been silent for 3 s.
4. Shows link state, signal strength, radio channel and the car's battery on a 128×64 OLED, with a low-battery warning. The link counts as up only while the car replies.
5. Offers a 20-item settings menu with an edit screen, help pages, stick calibration, pairing, a trim test and a startup tune.

## 3. Hardware Dependencies

All pin numbers live in `HardwareConfig.h`. V1 (booster) and V2 (HT7833 regulator) use the same pins. The file explains how to add another board, which must be tested on real hardware first, because the web flasher offers every board in the file. Both use an SH1106 128×64 OLED (`OLED_SH1106_128X64`). `BOARD_DESCRIPTION` is shown on the web flasher.

| Macro | Role | V1 and V2 (GPIO) |
| --- | --- | --- |
| `JOYSTICK_THROTTLE_PIN` | Forward/back stick axis (analog) | 3 |
| `JOYSTICK_STEER_PIN` | Left/right stick axis (analog) | 4 |
| `SPIN_BUTTON_PIN` | Stick press: spin, help | 7 |
| `MENU_BUTTON_PIN` | Menu and back, pairing at power-up | 10 |
| `SELECT_BUTTON_PIN` | Select | 8 |
| `UP_BUTTON_PIN` | Up, weapon while driving | 1 |
| `DOWN_BUTTON_PIN` | Down | 0 |
| `PIEZO_PIN` | Buzzer through a MOSFET | 20 |
| `OLED_SDA_PIN`, `OLED_SCL_PIN` | OLED I2C at 400 kHz | 5, 6 |

`DEBUG_SERIAL_OUTPUT` (false by default) prints raw stick readings 5 times a second.

## 4. Software Structure

| File | Role |
| --- | --- |
| `ESP_NOW_Controller.ino` | Shared variables, display driver, `setup()`, mode dispatch |
| `HardwareConfig.h` | Pin numbers and screen type per board |
| `Protocol.h` | Packet struct, packet types, version, binding channel, telemetry rate. Identical copy in the car repo. |
| `Settings.h` | The settings menu: one line per setting with label, limits, default and help. Build-time checks. |
| `ConfigData.h` | Tuning numbers, `Button`, shared declarations |
| `Inputs.ino` | Stick and buttons, contact bounce, holding UP or DOWN |
| `Calibration.ino` | Stick calibration |
| `MotorControl.ino` | Mixing, trim, acceleration limit, pin values, weapon value |
| `SendData.ino` | Sends drive packets; keeps the car stopped during menus and messages |
| `Radio.ino` | Starts ESP-NOW, adds peers, `getRadioChannel()`, finds the transmit power (6.7) |
| `setupNormalMode.ino`, `loopNormalMode.ino` | Radio callbacks, link status, let-go check, send rate, waiting and driving screens |
| `setupBindingMode.ino`, `loopBindingMode.ino` | Pairing handshake |
| `storage.ino` | All flash reads and writes (settings, settings upgrade, car MAC) |
| `Menu.ino`, `MenuActions.ino` | Menu navigation; what SELECT does |
| `PowerSave.ino` | Warning for the controller's own battery, screen dimming, sleep |
| `Screens.ino` | Every OLED screen |
| `TestRoutine.ino` | Trim test |
| `Sounds.ino`, `songs2.h` | Beeps, RTTTL player, 94 tunes |

The sketch is a cooperative loop. The Arduino IDE joins all `.ino` tabs into one unit; shared variables are declared once in `ConfigData.h`. The CPU runs at 80 MHz. Built with Arduino-ESP32 core 3.3.12.

## 5. Communication Protocol (Controller View)

The packet is a packed 28-byte struct defined in `Protocol.h` and shared with the car (see Car Firmware FSD): `protocolVersion`, `packetType` and `channel` (1 byte each), then `motor_A1`, `motor_A2`, `motor_B1`, `motor_B2`, `weapon` and `battery` (4-byte ints), then `signal` (1 byte, dBm, telemetry only). Packets are accepted only if they are exactly 28 bytes with `PROTOCOL_VERSION` (3). The driving channel comes from `getRadioChannel()`: the last byte of the controller's own MAC modulo 3 gives 0 → channel 1, 1 → channel 6, 2 → channel 11. Pairing always uses channel 1 (`BINDING_CHANNEL`).

| Type | Controller does |
| --- | --- |
| 0 `PKT_BIND_REQUEST` | Broadcasts it on channel 1 every 200 ms while pairing, carrying its drive channel |
| 2 `PKT_BIND_ACK` | Receives it from the car. Of all that echo the right channel, the strongest signal wins and its sender MAC is kept |
| 3 `PKT_BIND_CONFIRM` | Sends it to the car every 100 ms for 1.5 s after the acknowledgement, carrying the drive channel |
| 1 `PKT_DRIVE` | Sends drive and weapon values to the car |
| 4 `PKT_TELEMETRY` | Receives the car's battery voltage (mV) and how strongly the car hears the controller (dBm), every 200 ms while the car is accepting drive packets |

The link counts as up only while telemetry from the paired car keeps arriving (within 650 ms). The radio-level send acknowledgement is still tracked, but only to tell "car off" from "car on but not answering". A packet from the paired car with the wrong size or version marks a firmware mismatch.

**Long Range mode.** `startRadio()` lets the radio hear normal and Espressif Long Range packets. `setLongRange()` picks how packets to the car are sent: Long Range at 500 kbit/s or normal at 1 Mbit/s. While the car has replied in the last 3 s, all drive packets are Long Range. Otherwise every second one is a normal packet, because firmware before version 3 cannot hear Long Range, and it must hear something to report the mismatch. Pairing uses normal packets.

**One packet at a time.** `SendData()` sends nothing while the last packet is still being sent (`radioBusy`, cleared by the send callback, ignored after 200 ms). At the edge of the range the radio repeats a packet many times; without this, old stick positions would queue up.

## 6. Operating Modes

### 6.1 Boot

1. Set CPU to 80 MHz, start Serial at 115200 and print the board name and the build commit.
2. Start I2C at 400 kHz and the OLED (flipped, full contrast).
3. Set the buzzer pin as output and the five button pins as inputs with pull-ups.
4. Load the saved settings from flash. One never saved, or outside its range, gets its factory default. Settings saved by older firmware are converted once (Section 11).
5. MENU held, or "Pair a car" chosen before the restart: Pairing Mode.
6. After a brownout restart: show `Low battery` / Charge the remote for 2.5 s.
7. Otherwise play the startup tune if set (any button skips it; no tune after a brownout or sleep), run the stick calibration if it was never done, then Normal setup.

### 6.2 Normal setup

1. Read the car MAC from flash into RAM (`cachedCarMac`). `carPaired` is false if no MAC is saved.
2. Station mode, Wi-Fi sleep off, Long Range packets accepted, ESP-NOW on the channel from `getRadioChannel()` (restart the board if it fails). Add the car as a unicast peer.
3. Send callback (set in `startRadio()`): clear `radioBusy`. On success, record the time.
4. Receive callback: ignore packets not from the paired car. Wrong size or version: record a mismatch time and the car's protocol version. Current telemetry: store the battery, the weaker of the two signal strengths (the car's and ours) and the time.

### 6.3 Normal loop

1. Read inputs. Correct the stick for a sinking supply, check the controller's own battery, dimming and sleep (6.6).
2. **Link status:** up if telemetry arrived in the last 650 ms. Two rising notes when it comes up, two falling notes when it is lost.
3. **Menu open:** run only the menu, and send "motors off, weapon off" every 50 ms. The car stays stopped and the link stays up.
4. **Let-go check:** the car is kept stopped until the stick has been within 400 counts of center and steady for 0.3 s, with UP and the stick button released. This is asked at power-on, after the menu, and after more than 2 s without a link. A shorter dropout does not ask.
5. **Not linked:** a 1000 Hz, 100 ms beep every 10 s. The screen shows, in this order of priority: `NOT PAIRED` / No car / Press SEL to pair; `FIRMWARE` / Mismatch after a mismatched packet in the last 2.5 s, with Update the car or Update this remote, whichever is older; `NO REPLY` / Car on if the car's radio has acknowledged sends for 1 s (none older than 500 ms) and the car has not replied for 10 s; otherwise `NO SIGNAL` / Waiting, with Move closer to it for the first 10 s after the last reply and Turn on the car after that. If no car is saved, nothing is sent, and SELECT starts pairing.
6. **Linked:** the screen shows `CONNECTED`, the signal strength in dBm, four signal bars, a battery symbol, the car battery as x.x V, and the channel. Battery and signal are averaged. The screen is redrawn only on a change, at most once a second. When only the signal strength changed, just the header is sent (about 6 ms). Below 3.6 V it shows `LOW BATTERY` / Charge the car and beeps every 10 s, until the voltage is above 3.7 V. Readings below 2.5 V mean the car has no battery and give no warning. When the controller's own battery is low it shows `LOW BATTERY` / Charge the remote. While the let-go check is waiting it shows Let go instead.
7. **Adaptive rate:** input counts as active when any motor value is not zero or UP or the stick button is held. Active sends every 20 ms, idle every 50 ms. This continues for 3 s after the car's last reply, because the car may still hear the controller; after that a packet goes out every 100 ms. On letting go, the stop packet is sent at once, or as soon as the radio is free.
8. Wait 1 ms.

### 6.4 Pairing

**Setup:** station mode, ESP-NOW on channel 1, broadcast peer. The drive channel from `getRadioChannel()` is worked out once (`bindDriveChannel`). The receive callback ignores packets that are not the current protocol, keeps the sender MAC of the strongest acknowledgement that echoes that channel and raises a flag. Flash writes are done in the loop, not the callback.

**Loop:**

1. While MENU is still held from power-up: `PAIRING` / Release / Let go of MENU. The 60 s window starts on release.
2. Searching: shows `Searching` with a countdown and two alternating hints, and broadcasts a bind request every 200 ms, each at the next transmit power (6.7). MENU cancels; the restart waits until MENU is released, because MENU held at power-up starts pairing.
3. No answer in 60 s: shows `No car found`, then `Same firmware?`, then restarts. The old pairing stays saved.
4. A car answers: searches for 1 more second, then chooses the car with the strongest signal, saves its MAC (only if it is a different car), adds it as a peer, finds the transmit power (6.7) and shows `Paired!` with the last two MAC bytes and that power.
5. Sends a bind confirmation to the car every 100 ms for 1.5 s, waits 0.5 s and restarts into Normal Mode.

### 6.5 Settings menu and screens

Every screen has a white header bar (title left, info right), a main area and a one-line hint at the bottom. Status screens redraw only when their text changes, because a full frame takes about 25 ms over I2C.

| Button | Settings list | Edit screen | Help pages |
| --- | --- | --- | --- |
| MENU | Close the menu | Cancel, back to list (not saved) | Back to list |
| SELECT | Edit or run the item | Save | Back to list |
| UP | Previous item (higher on screen) | Value +1 | Previous page |
| DOWN | Next item (lower on screen) | Value −1 | Next page |
| Stick press | Help on this item | Startup tune: play it | n/a |

- **List:** header `SETTINGS` and n/20, four rows with the current item highlighted and its value on the right. Moving past either end wraps around. The menu reopens at the item it was closed on.
- **Edit:** header shows the setting name and EDIT, the value in large text, a range bar with a mark at the factory default (not for on/off items, tune or actions) and a hint.
- **Help:** header shows the setting name and n/20, with its help text wrapped over up to four lines.
- **Buttons:** a press counts at once. A release counts after the contact has been open for 30 ms, so bounce cannot count twice. UP and DOWN repeat every 150 ms after being held for 400 ms, and after 1.5 s values with a range of 100 or more move in steps of 5. If UP or DOWN is held while the menu opens (UP is the weapon button), it does nothing until released.
- Saving writes the changed settings to flash and shows `Saved` for 0.5 s.
- **Calibrate stick:** asks to let go and press SELECT, waits 0.3 s, then averages 64 readings of each axis. Refused if an axis moves more than 150 counts or its center is outside 1600 to 2900. MENU leaves without a change.
- **Pair a car:** asks first, then restarts into Pairing Mode.
- **Factory reset:** asks first, then restores all defaults and shows `Reset done` for 1.2 s. Pairing and stick calibration are kept.
- **Trim test:** needs a linked car. SELECT saves, then drives forward for the set time, stops 1 s, reverses for the set time, then stops. Full stick at `Max speed`, through the acceleration limit, weapon off. MENU stops it early, and so does losing the link. The car then stays stopped when the signal comes back.

### 6.6 Own battery, dimming and sleep

**Own battery.** The board has no battery sense (HC-2). The joystick is supplied from the 3.3 V rail, and the ADC measures against its own fixed reference. When the cell gets too low for the regulator, the rail sinks and both resting axes read low by the same share. The firmware keeps an estimate of that share, 80 to 100% of the calibrated center. It learns only from a steady stick with both axes within 3 points of each other.

- **Correction:** every stick reading is divided by the estimate, so the car does not creep when the rail sinks.
- **Speed:** while the car may move, the estimate falls at most 0.2% per second, so a stick held a little to one corner is not mistaken for an empty cell. It rises 50% per second once the stick has been steady for 0.3 s, so a wrong estimate from a stick that was held at power-on is soon gone. While the car is kept stopped it settles in under a second. The let-go check waits for that.
- **Warning:** on when the estimate has been below 95% for 8 s (a rail of about 3.1 V), off after 8 s above 97%.

An uncalibrated stick gets no correction and no warning.

This works on boards with the HT7833 regulator (hardware schematics 2 and 3). On schematic 1 a booster feeds 5 V to the module, whose own regulator then holds 3.3 V until the cell is empty. The estimate stays at 100% there: no creep, but also no warning. This follows from the circuits and was tried in a simulation, not on a real controller.

**Dimming and sleep.** A touch is any button held, or the stick more than 400 counts from center. After 1 minute without one, the screen goes to its lowest contrast. After 10 minutes the controller shows `Sleeping` for 4 s (a touch cancels and closes the menu), turns off the screen, buzzer and radio, and enters deep sleep. UP or DOWN wakes it through a normal start without the tune. The other buttons cannot, because only GPIO0 to GPIO5 can wake the chip. It does not sleep while a USB host is connected.

### 6.7 Transmit power

A packet at full power is a burst of current that not every power supply can deliver. On a V2 controller running from its battery, packets at 20 dBm never reached the car, while the same controller paired on USB power (tested Dec 24, 2026). So the controller finds its own power: 20, 15, 11 or 8.5 dBm.

- **No car heard** (searching to pair, or no reply for 3 s): packets take turns at the four powers. While searching to pair, each request uses the next power. While driving, each power is used for two packets, one normal and one Long Range.
- **Car heard again:** `findRadioPower()` starts at 20 dBm and sends 10 packets the car ignores. The car's radio acknowledges the ones it hears. 8 or more: this power is used. Otherwise it tries the next power, which wins only if it is heard at least 3 times more. The car is stopped during the test, because the link was down for more than 2 s.

Nothing is saved, so every start and every new link tests again. A controller that can use full power always gets it back.

## 7. Settings

Listed in menu order. Code uses the names in the `SettingId` list (for example `currentSettings[SET_MAX_SPEED]`). "Saved as" is the position in flash, which never changes.

| Menu label | Saved as | Range | Default | Effect |
| --- | --- | --- | --- | --- |
| Max speed | 0 | 0–100 % | 100 | Fastest either wheel may turn, in every situation |
| Accel rate | 3 | 0–100 % | 90 | Soft start: 0 takes 1 s from stop to full, 90 takes 0.1 s, 100 is instant |
| Start power | 21 | 0–40 % | 10 | Power added to the smallest speed, so the motors start turning |
| Steer rate | 4 | 0–100 % | 40 | Steering share of max speed |
| Steer expo | 5 | 0–100 % | 60 | Blend of linear and cubic steering |
| Spin speed | 6 | 0–100 % | 100 | Spin-on-demand speed at full stick, as a share of Max speed |
| Fwd trim | 1 | −50 to 50 | 0 | Drift fix going forward: + slows left wheel, − slows right |
| Rev trim | 2 | −50 to 50 | 0 | Same, in reverse |
| Trim test | 12 | 1–10 s | 3 | Length of each test leg; saving runs the test |
| Calibrate stick | n/a | n/a | n/a | Learns the stick center |
| Deadzone | 13 | 20–150 | 80 | Center deadzone in raw ADC counts |
| Left wheel | 7 | Normal / Rev | Normal | Reverse the left wheel |
| Right wheel | 8 | Normal / Rev | Normal | Reverse the right wheel |
| Swap motors | 9 | No / Yes | No | Swap A and B channels |
| Weapon on | 10 | 0–180° | 180 | Servo angle while UP is held |
| Weapon off | 11 | 0–180° | 0 | Servo angle when UP is released |
| Startup tune | 16 | Off, 1–94 | Off | Tune at power-on; edit screen shows its name |
| Pair a car | n/a | n/a | n/a | Restart into Pairing Mode |
| Factory reset | n/a | n/a | n/a | Restore defaults |
| Help | n/a | n/a | n/a | Help pages |
| (hidden) | 14, 15 | 0–4095 | 2048 | Throttle and steering center, set by Calibrate stick. Both at 2048 means never calibrated. |

## 8. Drive Mixing and Weapon Value

`calculateDriveValues()` fills in the packet; the caller then sends it with `SendData()`. `calculateStopValues()` fills in motors off and weapon off. Left drives motor A, right drives motor B. Steps in order:

1. **Center.** Throttle = throttle center − raw, because pushing forward lowers the reading. Steering = raw − steering center. Units are raw ADC counts, the average of 4 readings (`STICK_SAMPLES`).
2. **Stick position.** An axis within `Deadzone` (at least 20) is 0. From there it grows from 0 to ±1 at the full range: 1800 counts (`STICK_FULL_RANGE`), or less if the center is closer than that to either end of the ADC (minus 50 counts, `STICK_EDGE_MARGIN`). The ESP32-C3 reads 4095 from about 2.8 V, so with a 3.3 V joystick the upper side has less room. The same range is used on both sides.
3. **Top speed** = `Max speed` × 2.55. No later step goes past it.
4. **Spin held:** both wheels at steering × top speed × `Spin speed`, in opposite directions toward the steering side.
5. **Otherwise arcade drive.** Throttle is scaled to ± top speed. Steering blends linear and cubic by `Steer expo`, then is scaled by top speed × `Steer rate`. Left = throttle + steering, right = throttle − steering, each clamped to ± top speed.
6. **Trim** scales one wheel by (1 − trim / 255): `Fwd trim` when throttle is positive, `Rev trim` when negative, none when only steering. It never changes a wheel's direction.
7. **Acceleration limit.** Speeding up is limited to full scale in (100 − `Accel rate`)% of 1000 ms, measured in real time (time step capped at 50 ms). Slowing down is instant. Reversing passes through zero first. At 100% there is no limit.
8. **Start power.** A wheel speed below 3 becomes 0. Any other speed is mapped from 0…top speed to `Start power`…top speed.
9. **Pin values.** Positive speed goes to input 2 of the motor, negative to input 1. This matches how the motors of the V3 car are wired; V2 and V4 have not been checked. Then `Left wheel`, `Right wheel` and `Swap motors` are applied.
10. **Weapon.** UP held: `Weapon on`. UP released: `Weapon off`.

`SendData()` sets the drive packet header (`PKT_DRIVE`) and sends the 28 bytes to the car MAC held in RAM, unless the last packet is still being sent (Section 5). It does not touch flash.

## 9. Functional Requirements

| ID | Requirement |
| --- | --- |
| CR-01 | The controller shall enter Pairing Mode if MENU is held at power-up or "Pair a car" was chosen, and Normal Mode otherwise. |
| CR-02 | At boot it shall load the settings from flash, using defaults for any never saved or out of range, convert settings from older firmware once, and load the car MAC into RAM. |
| CR-03 | It shall drive on the channel from `getRadioChannel()` (1, 6 or 11) and pair on channel 1. |
| CR-04 | It shall send drive packets every 20 ms while input is active, every 50 ms when idle, every 100 ms when the car has not replied for 3 s (only if a car is saved), and send a stop packet at once when input goes idle. It shall not queue drive packets. |
| CR-05 | It shall treat the link as up only while telemetry from the paired car arrived within the last 650 ms. |
| CR-06 | It shall show `CONNECTED` with signal strength (dBm and bars), channel and car battery (x.x V) when linked, `LOW BATTERY` when the car is below 3.6 V until above 3.7 V, or when its own battery is low, `NOT PAIRED` when no car is saved, `FIRMWARE` / Mismatch after a mismatched packet, `NO REPLY` when the car's radio keeps answering but the car does not, and `NO SIGNAL` otherwise. |
| CR-07 | It shall accept only current-protocol packets (exact size, `PROTOCOL_VERSION`), and telemetry only from the paired car. |
| CR-08 | It shall compute motor and weapon values as in Section 8. |
| CR-09 | It shall provide the 20-item menu with the button actions in Section 6.5 and save all settings to flash when an edit is confirmed. |
| CR-10 | While the menu is open it shall send only stop packets (motors off, weapon off). |
| CR-11 | In Pairing Mode it shall broadcast a bind request with its drive channel every 200 ms, keep searching for 1 s after the first acknowledgement that echoes that channel, choose the car with the strongest signal, save the MAC only if it changed, send the confirmation for 1.5 s and restart. |
| CR-12 | Pairing shall time out after 60 s, or end when MENU is pressed, and keep the old pairing. |
| CR-13 | It shall play the selected tune at power-up when one is set. Any button shall stop it. |
| CR-14 | It shall beep for 100 ms every 10 s while not linked. |
| CR-15 | The trim test shall drive forward, stop 1 s, reverse, then stop, with the weapon off throughout, and stop early when MENU is pressed or the link is lost. |
| CR-16 | It shall keep the car stopped at power-on, after the menu and after more than 2 s without a link, until the stick has been let go. |
| CR-17 | No wheel shall be commanded faster than `Max speed`. |
| CR-18 | It shall ask for stick calibration at the first power-on, and keep the calibration on factory reset. |
| CR-20 | It shall dim the screen after 1 minute without a touch and enter deep sleep after 10 minutes, unless a USB host is connected. UP or DOWN shall wake it. |
| CR-19 | One push of a button shall count once, whatever the contact bounce. |

## 10. Key Parameters

All are named constants in `ConfigData.h`, except the pairing timings (top of `loopBindingMode.ino`) and the calibration limits (top of `Calibration.ino`).

| Parameter | Value |
| --- | --- |
| Packet interval | 20 ms active, 50 ms idle, 100 ms after 3 s without a reply |
| Radio mode | Long Range, 500 kbit/s; normal, 1 Mbit/s, for pairing and every second packet without a car |
| Link-lost threshold | 650 ms without telemetry |
| Car radio threshold | 500 ms without an acknowledged send = car off or out of range |
| `NO REPLY` shown | after 1 s of acknowledged sends, and 10 s after the last reply |
| Mismatch shown for | 2.5 s after the last mismatched packet |
| Protocol version | 3 |
| Let-go check | within 400 counts of center; asked after 2 s without a link |
| Low car battery | on below 3.6 V, off above 3.7 V, ignored below 2.5 V |
| Low own battery | estimated supply below 95% of the value at calibration for 8 s; off above 97% |
| Dim, sleep | after 1 minute, 10 minutes without a touch |
| Stick full range | 1800 ADC counts from center |
| Stick samples per pass | 4 |
| Deadzone minimum | 20 ADC counts |
| Smallest speed sent | 3 of 255, before Start power |
| Accel ramp at 0% | 1000 ms stop to full; time step capped at 50 ms |
| Bind request / confirm interval | 200 ms / 100 ms |
| Comparing cars, confirm time, pairing timeout | 1 s, 1.5 s, 60 s |
| Button release, hold delay, repeat, fast steps | 30 ms, 400 ms, 150 ms, after 1.5 s |
| Driving screen redraw | at most every 1 s |
| Waiting beep | 1000 Hz, 100 ms every 10 s |
| TX power, CPU, I2C | the strongest of 20, 15, 11 and 8.5 dBm that works, 80 MHz, 400 kHz |

## 11. Storage

All flash access is in `storage.ino`, namespace `rc-config`.

- `set_N`: the settings, saved by position in the `SettingId` list. New settings must be added at the end of that list. Actions are not saved. On load, a value outside its range is replaced by its default.
- `set_ver`: the settings version, now 3. When it is missing or lower, `upgradeSettings()` runs once. Below 2: a saved Rev trim changes sign, because it used to work the wrong way round, and an Accel rate of 50 (the old default) becomes 90. Below 3: a Deadzone of 20 (the old default) becomes 80, and saved wheel directions flip, because Normal and Reversed traded places. Directions that were never saved keep the new default.
- `mac`: the car MAC as the text `xx:xx:xx:xx:xx:xx`. Read once at boot; anything else means not paired. Written only when pairing finds a different car.

## 12. Observations and Optimization Candidates

Severity is my estimate.

**Resolved since Draft 1:** C-01, C-02, C-04, C-05, C-06, C-07, C-09, C-10, C-11, C-13, C-22. Resolved Nov 12: menu UP/DOWN direction, C-08 range checks, C-14 `displayMsg()` cleanup, C-15 tune octave range, C-23 deadzone minimum 20, C-24 no sending when not paired. Protocol version 2: C-25 link up only on a car reply, C-26 version byte and telemetry type. Resolved Dec 24: C-03 beeps play in the background and tunes can be skipped, C-12 Wi-Fi sleep is switched off, C-21 the closest car wins when several are pairing.

| ID | Severity | Status | Observation |
| --- | --- | --- | --- |
| C-18 | High | Waiting for a test on a V2 controller | **V2 pins are not verified.** V2 uses the V1 pins, which match schematic 2. A controller built from schematic 3 has the throttle on a pin that cannot read analog signals (HC-1): there, forward and back do not work, and pressing the stick acts as the throttle. |
| C-27 | Medium | Waiting for a test on a V2 controller | **Transmit power search (6.7).** Checked in a simulator only. Which power V2 can use on battery is not known yet. |
| C-19 | Medium | Open, choose a fix | **Channel load can be uneven.** The channel comes from the controller MAC, so 15 pairs could land 8, 3 and 4 on channels 1, 6 and 11. Each pair at 50 Hz uses an estimated 5% of a channel (not measured). |
| C-16 | Low | Accepted | **Trim test runs at full `Max speed`.** MENU stops it. |
| C-17 | Low | Accepted | **GPIO8 is SELECT and may be the module's LED pin.** The module has no other free pin. |

## 13. Open Questions

1. **C-19 fix.** Choose between a channel set in the menu and an automatic quietest-channel pick at pairing. Both need a car firmware change.
2. **V2 pins.** Confirm on a V2 controller that the stick, its press button and all four buttons work (C-18).
3. **Weapon.** Details deferred to next year.
