# Changelog

All notable changes to the controller firmware. Newest first.
The car and the controller must run the same **protocol version**.

## 2026-12-25 (idea prototype, protocol 4)

### Class code, referee mode, car name (not tried on hardware)
- Protocol version 4 (5 with the sounds below). Update the car and the controller together.
- New settings: **Class code** (0 = off), **Match length**, and the action **Referee mode** for the teacher.
- Referee mode: UP freezes every car of the class, DOWN frees them, SEL starts a match (3-2-1, GO, timer, freeze). Cars obey only if their controller has the same Class code.
- When a car connects, the screen shows its colour and number ("Green 7") for 2.5 seconds, and on V5 the four lights show its colour. Frozen cars free themselves after 2 minutes at the most, and the teacher's screen shows the time left. A frozen car shows FROZEN on the screen, purple lights and a buzz. A freed car never jumps or fires: the stick and triggers must be let go once first. Referee mode needs SEL held for 2 seconds, and keeps repeating FREEZE while it is open.
- **Car sounds** setting (default Yes) and a **horn**: hold SEL while the car stands still and it beeps through its motors, so you can find it in a room full of cars.
- Class code is 0 to 99.
## 2026-12-25 (idea prototype)

### Flipped car driving (not tried on hardware)
- Hold **DOWN** for about half a second while the stick rests to change how the stick drives: normal, **FLIPPED L/R** (a car on its roof: left and right are mirrored), **FLIPPED F/B** (landed on its end: forward and back are swapped), normal again. A buzz and a beep confirm, and the screen header says which mode is on. It resets when the controller is switched off.
## 2026-12-25 (idea prototype)

### Record and replay a run (not tried on hardware)
- New menu items **Record a run** and **Play the run**. Record: drive a route (up to 30 seconds), press SEL to finish. The two wheel speeds are saved, so the run survives switching off. Play: 3 seconds with hands off, then the car drives the route by itself.
- A replaying car stops at once, and you must let go before driving on, if the stick moves, any button or trigger is pressed, or the car stops answering. The weapon is never recorded and never moves during a replay. A replay never goes faster than the Max speed setting, and a damaged saved run is thrown away.

## 2026-12-25

### Browser dashboard (draft, not on the student site)
- With the controller plugged in by USB, a web page (`flash/dashboard.html`, Chrome or Edge) shows live signal strength, both batteries, the stick and the motor power as graphs, lets you change settings with sliders, and records test drives to compare. It cannot drive the car or fire the weapon. It has a demo mode with made-up data.
- The controller prints nothing extra until the page asks for it.

### New board: controller V5 (not built or tested yet)
- Support for the new V5 controller (gamepad shape). It appears as V5 on the flasher.
- **Left trigger spins the car** (like pressing the stick) and **right trigger runs the weapon** (like UP). The old buttons still work. Holding a trigger while switching on does not fire the weapon: let go of the stick and triggers first, as before.
- **Four lights.** The first two show the radio signal: green is good, orange so-so, red weak, blue and blinking when the car does not answer. The last two show the battery of the car and the controller: green is fine, orange is getting low, red and blinking means charge it. They go off when the screen dims.
- **Rumble:** a short buzz when the car connects, a firing buzz when you start the weapon, a longer one when the link is lost.
- V5 reads its own battery and warns below 3.6 V (back to normal above 3.7 V), instead of guessing from the stick.
- **V5 has a five-way pad:** UP, DOWN, LEFT, RIGHT and OK. LEFT opens the menu and goes back, RIGHT and OK go in and save, UP and DOWN move and change. The left trigger spins the car and shows help in the menu, so V5 has no stick press. Screens say OK and LEFT instead of SEL and MENU.
- No change for V1 and V2.

## 2026-12-24

### Battery and power

Update the car too, because both use the new low-battery level. Pairing and settings are kept.
- **The controller warns about its own battery:** LOW BATTERY / Charge the remote. It has no wire to measure it, so it watches the resting stick, whose reading sinks when the battery is almost empty. This works only on a calibrated stick and on V2 controllers. V1 gives no warning, because its booster hides the falling battery, so charge it regularly.
- **The car no longer creeps by itself when the controller's battery is almost empty.** The controller corrects the stick for the sinking supply.
- If the controller restarted because its battery was too low, it says so when it starts.
- **LOW BATTERY for the car comes on below 3.6 V**, when about a tenth should be left. The car now sends a steadier voltage, so hard driving does not set it off.
- No more false LOW BATTERY when the car runs from USB without a battery.
- **A controller that was left on saves power:** the screen dims after 1 minute without a touch, and the controller goes to sleep after 10 minutes. Press UP or DOWN to wake it. It never sleeps while it is connected to a computer.

### Finer stick control

- **The car reacts to small stick movements.** New setting **Start power** (10%) gives the motors the push they need to start turning. Raise it until a tiny push makes the car creep.
- **Turning on the spot starts much sooner** and needs less stick.
- **Spinning follows the stick:** hold the stick button and push a little for a slow spin, all the way for a fast one. Before, the smallest movement was a full-speed spin.
- **Full stick is full speed in every direction.** The controller could not see the last part of the stick's travel on one side, so reverse and one steering direction could stay below full.
- Speed grows smoothly from the edge of the Deadzone. Deadzone is now 80 by default (was 20). Controllers still set to 20 move to 80 once.
- The stick reading is averaged, so the wheels are steadier.
- **Pushing the stick forward drives the car forward with both wheels on Normal.** Before, both had to be set to Rev. A controller that is already set up is converted once, so its car keeps driving the same way: Rev becomes Normal, and Normal becomes Rev.
- **Motor A dir** and **Motor B dir** are now called **Left wheel** and **Right wheel**. That is what they always changed, also with Swap motors on.
- A changing signal number no longer holds up the driving for as long (about 6 ms instead of 25 ms, once a second).
- Works with the current car firmware. Pairing and settings are kept.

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

### Pairing and messages, second update
- **Pairs with the car next to it.** When several cars are looking for a controller, as new cars do as soon as they are on, the one with the strongest signal wins. Before, it was whichever answered first.
- **NO REPLY** no longer flashes when the car connects, or tells you to re-pair a car that is only out of range. At the edge of the range it now says **Move closer to it**.
- The **Mismatch** screen says which one to update: **Update the car** or **Update this remote**.
- **Trim test stops when the signal is lost.** Before, the car drove on by itself when the signal came back.
- Holding MENU to cancel pairing no longer starts it again.
- Opening the menu with UP held (weapon on) no longer scrolls the list.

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

### Web flasher, second update
- **Works on more school networks.** The installer now comes from our own page instead of unpkg.com. If it cannot load, the page says so. Before, the Install button did nothing.
- The install steps match every window you see, and the page points to **What next** when it is done: unplug, flash the other robot, pair.
- **Having trouble?** lists the real error messages with a fix for each.
- Installing ends about 10 seconds sooner, and always uses the newest build, never one the browser kept.
- **Download the code (ZIP)** gives a folder that Arduino IDE opens right away.
- The build time is shown in your own time zone.

### README, second update
- New **Change the code** guide: setting up Arduino IDE, a first change to try, and where to look.
- Links to the new first-hour guide in the car's README.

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
