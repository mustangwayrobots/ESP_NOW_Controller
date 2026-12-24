# Changelog

All notable changes to the controller firmware. Newest first.
The car and the controller must run the same **protocol version**.

## Not released yet: battery and power

Update the car too, because both use the new low-battery level. Pairing and settings are kept.
- **The controller warns about its own battery:** LOW BATTERY / Charge the remote. It has no wire to measure it, so it watches the resting stick, whose reading sinks when the battery is almost empty. This works only on a calibrated stick and on V2 controllers. V1 gives no warning, because its booster hides the falling battery, so charge it regularly.
- **The car no longer creeps by itself when the controller's battery is almost empty.** The controller corrects the stick for the sinking supply.
- If the controller restarted because its battery was too low, it says so when it starts.
- **LOW BATTERY for the car comes on below 3.6 V**, when about a tenth should be left. The car now sends a steadier voltage, so hard driving does not set it off.
- No more false LOW BATTERY when the car runs from USB without a battery.
- **A controller that was left on saves power:** the screen dims after 1 minute without a touch, and the controller goes to sleep after 10 minutes. Press UP or DOWN to wake it. It never sleeps while it is connected to a computer.

## 2026-12-24

### V2 controllers
- **V2 is back on the web flasher.** Pick V1 if your controller has a small booster board, and V2 if it has an HT7833 regulator (small, 3 legs) instead. Both use the same pins.
- **V2 controllers pair and drive on battery.** V2's regulator cannot supply the radio at full power, so the car never heard it. Every controller now finds the strongest power that works, when pairing and each time it connects to the car. Controllers that can use full power still do.
- The **Paired!** screen shows that power, for example 20 dBm.

### Protocol version 3 (update the car at the same time)
The pairing is kept. Until both are updated, the controller shows **FIRMWARE / Mismatch** and the car does not drive.
- **Longer range:** the car and controller now talk in Espressif's Long Range radio mode. Pairing still uses normal packets.
- The radio really sends at full power. The old setting was rounded down to 18 dBm; it is now 20 dBm.
- **Signal strength in dBm** next to the signal bars. Closer to zero is better: -50 is strong, -90 is weak. It shows the weaker direction, car to controller or controller to car.
- **Less stutter at the edge of the range.** The controller keeps sending at full speed for 3 seconds when the car's replies stop, and it always sends the newest stick position instead of a queue of old ones.

### Driving
- **Rev trim now works the right way round:** + slows the left wheel, - slows the right wheel, the same as Fwd trim. A Rev trim you already saved is flipped for you, so it keeps its meaning. Run the trim test again to check it.
- Trim slows a wheel by a percentage. It works at any speed and can no longer make a wheel turn backwards.
- **Max speed is a real limit** now, also in turns and when spinning. Spin speed is a percentage of Max speed.
- **Accel rate is 90% by default** (was 50%). Controllers still set to 50% move to 90% once.
- The car cannot drive off by itself: at power-on, after the menu and after a long loss of signal, let go of the stick once first.
- Opening the menu switches the weapon off at once, and the trim test never runs the weapon.

### Easier to use
- **Calibrate stick** replaces Throttle zero and Steer zero. A new controller asks for it at the first power-on. Factory reset keeps it.
- **Pair a car** from the menu, or press SELECT on the NOT PAIRED screen. Pairing searches for 60 seconds and MENU cancels it.
- New driving screen: battery symbol, signal bars and a **LOW BATTERY** warning with a beep below 3.4 V.
- Press the stick on any setting for help on it. On Startup tune it plays the tune. Any button stops a tune.
- Hold UP or DOWN for faster changes. A normal press never moves two steps.
- The menu is in a more useful order, with the trims and Trim test together, and reopens where you left it.
- The connection stays up while the menu is open, so there is no NO SIGNAL afterwards.
- A mark above the bar shows each setting's factory value.
- Sounds when the car connects and when the signal is lost. Beeps no longer pause the driving.
- One press of MENU or SELECT is never counted twice.
- Tune 94 (90210) can be selected, and tune 1 (Abdelazer) has notes.

### Web flasher
- Clearer steps: which USB port to use, and what each board version looks like.
- Old firmware files are removed from the site. Pull requests are compiled before they are merged.

### For programmers
- `Settings.h` holds each setting on one line. The build stops if a line is missing or listed twice.
- Joined or renamed: `ConfigData.ino`, `MenuHelp.ino`, `displayMsg.ino`, `Beep.ino`, `playtune.ino` (now `Sounds.ino`) and `RadioChannel.ino` (now `Radio.ino`). New: `Calibration.ino`.

## 2026-11-12

### Protocol version 2 (update the car at the same time)
- Every packet now starts with a protocol version number. Packets from mismatched firmware are ignored.
- CONNECTED now means the car is really replying, not just that its radio is on.
- New screens: **NO REPLY** (car is on but not answering: re-pair or update it) and **FIRMWARE / Mismatch** (car runs a different protocol version).
- The drive channel is sent to the car during pairing.
- Battery voltage on screen updates 5 times a second.

### Web flasher
- Web flashing no longer erases the saved pairing or settings.

### Repository
- Specifications moved to `docs/`. Pinned copy of U8g2 2.36.19 in `libraries/`. Added `README.md`, `LICENSE` (MIT) and this changelog.

### Earlier on Nov 12
- Board select line, matching pairing handshake, menu and screen fixes.

Earlier history: see the git log.
