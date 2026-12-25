# ESP NOW Controller

The handheld controller for the [ESP NOW CAR](https://github.com/mustangwayrobots/ESP_NOW_CAR). It talks to the car over the low-latency **ESP-NOW** wireless protocol.

Developed for high school STEM and robotics education. It runs on an ESP32-C3 with a 1.3" OLED screen, a two-axis joystick, five buttons and a buzzer, and is powered by a 1S 500 mAh LiPo.

---

## ✨ Features

* Pairs with one car and remembers it. Pairing survives power-off and web flashing.
* Long Range radio mode, for driving farther away.
* Shows the link state, signal strength in dBm, radio channel and the car's battery, with a low-battery warning.
* 20-item settings menu: speed limit, acceleration, start power, steering, trims, stick calibration, motor direction, weapon angles, startup tune and more. Press the stick on any item for help.
* Built-in trim test that drives the car forward and back.
* The car never drives off by itself: after power-on or the menu, the stick must be let go first.

![The controller's screens](docs/images/screens.png)

**New here?** Follow [your first hour](https://github.com/mustangwayrobots/ESP_NOW_CAR#-start-here-your-first-hour) in the car's README. It covers charging, flashing, pairing and the first drive, for the car and the controller together. This page has the details of the controller.

**Jump to:** [Flashing](#-firmware-installation--web-flashing) · [Pairing](#pairing) · [Buttons](#buttons) · [Drive straight](#if-the-car-does-not-drive-straight) · [Screens](#screens-when-not-connected) · [Change the code](#-change-the-code)

---

## ⚡ Firmware Installation & Web Flashing

1. Switch the controller off. Connect it to your computer with a USB-C **data** cable. Use the port on the **ESP32 board**, not the one on the charger.
2. Open the [Firmware Flasher](https://mustangwayrobots.github.io/ESP_NOW_Controller/flash/) in Chrome or Edge and follow its steps. Pick your version:
   * **V1:** has a small booster board
   * **V2:** has an HT7833 regulator (small, 3 legs) and no booster board
   * **V5:** the new gamepad-shaped board with two trigger buttons (not built or tested yet). Do not hold **SELECT** while switching on: that puts the chip in download mode and the screen stays blank. Let go, switch off and on.
3. When asked **Erase device**, leave the box **unchecked**. Your pairing and settings are kept.
4. Unplug the cable, then switch the controller on. While the cable is in, the switch cannot turn it off.
5. The car and the controller must run matching firmware (same protocol version). After updating one, update the other too.

### First power-on: calibrate the stick

A new controller shows **CALIBRATE**. Let go of the stick and press **SELECT**. This teaches the controller where the stick rests, so the car does not creep. To do it again later, choose **Calibrate stick** in the menu.

### Pairing

1. Unplug the car's USB cable. Hold the **bind button** on the car while switching it on, then let go. The car waits 60 seconds.
2. On the controller, open the menu and choose **Pair a car**. A controller that has never been paired shows **NOT PAIRED**: press **SELECT**. Holding **MENU** while switching the controller on also works.
3. The controller shows **Paired!** and the transmit power it uses, and both restart. 20 dBm is full power. A V2 controller may use less on battery.

Pair one car at a time, with the car close to its controller.

### Buttons

| Button | Driving | Settings list | Changing a setting |
| :--- | :--- | :--- | :--- |
| **Stick** | Drive and steer | | |
| **Press the stick** | Hold and push sideways to spin | Help on this item | Play the tune (Startup tune only) |
| **MENU** | Open the menu (the car stops) | Close the menu | Back without saving |
| **SELECT** | | Open the item | Save |
| **UP** | Weapon on while held | Move up | Higher |
| **DOWN** | | Move down | Lower |

Hold UP or DOWN to move faster.

**V5 controller (five-way pad and two triggers):**

| Button | Driving | Settings list | Changing a setting |
| :--- | :--- | :--- | :--- |
| **Stick** | Drive and steer | | |
| **Left trigger** | Hold and push sideways to spin | Help on this item | Play the tune (Startup tune only) |
| **Right trigger** | Weapon on while held | | |
| **LEFT** | Open the menu (the car stops) | Close the menu | Back without saving |
| **OK** or **RIGHT** | | Open the item | Save |
| **UP** | Weapon on while held | Move up | Higher |
| **DOWN** | | Move down | Lower |

Think of LEFT as "back" and RIGHT as "go in". Hold LEFT while switching on to pair a car. SELECT is called OK on this board.

### If the car does not drive straight

1. Run **Calibrate stick** first.
2. Run **Trim test**. The car drives forward, then backward. Press MENU to stop it.
3. If it drifts, change **Fwd trim** or **Rev trim**: **+** slows the left wheel, **-** slows the right wheel. Then test again.

### Signal strength

The number next to the signal bars is the signal in dBm. Closer to zero is better: **-50** is strong, **-90** is weak. It shows the weaker direction, car to controller or controller to car. To compare two spots or two antennas, hold the controller the same way and watch the number for about 10 seconds.

### Screens when not connected

| Screen | Meaning |
| :--- | :--- |
| **NOT PAIRED** | No car saved. Press SELECT to pair one. |
| **NO SIGNAL / Turn on the car** | The car is off, asleep or out of range. |
| **NO SIGNAL / Move closer to it** | The signal was lost a moment ago. The car is probably out of range. |
| **NO REPLY** | The car has been on for a while but does not answer this controller. Pair it again, or update its firmware. |
| **FIRMWARE / Mismatch** | The two do not run matching firmware. The bottom line says which one to update: **the car** or **this remote** (the controller). |
| **CONNECTED / Let go** | The stick is pushed. Let go of it once to start driving. If it stays, calibrate the stick. |
| **No car found** (pairing) | Check that the car's LED was blinking very fast, and that both have the latest firmware. |

---

## 💻 Change the code

You cannot break anything for good. If your change does not work, the [flasher](https://mustangwayrobots.github.io/ESP_NOW_Controller/flash/) puts the club's firmware back.

### Set up (once)

1. Install [Arduino IDE](https://www.arduino.cc/en/software).
2. Open **Tools > Board > Boards Manager**, search for `esp32`, and install **esp32 by Espressif Systems**, version **3.3.12**. If that version is not in the list, first paste this into **File > Preferences > Additional boards manager URLs**:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. Open **Tools > Manage Libraries**, search for `U8g2`, and install **U8g2 by oliver**, version **2.36.19**. It draws the screen.
4. [Download the code](https://mustangwayrobots.github.io/ESP_NOW_Controller/flash/ESP_NOW_Controller.zip) and unzip it (on Windows: right-click, **Extract All**).
5. Open the `ESP_NOW_Controller` folder and double-click `ESP_NOW_Controller.ino`. You should see all the files as tabs along the top.
6. Do you have a V2 or V5 controller? Change `#define HARDWARE_V1` near the top of that file to `#define HARDWARE_V2` or `#define HARDWARE_V5`.
7. Choose **Tools > Board > esp32 > MakerGO ESP32 C3 SuperMini**.

Did you use GitHub's own **Download ZIP** button? Then rename the folder from `ESP_NOW_Controller-main` to `ESP_NOW_Controller` first. If Arduino IDE offers to create a folder and move the file, say no: the other tabs would be left behind.

### Your first change

1. Open the `loopNormalMode.ino` tab and find `"Turn on the car"`.
2. Put your own text between the quotes, such as your name. Up to 21 characters fit on the screen.
3. Switch the controller off and plug the USB cable into the ESP32 board. Pick the port under **Tools > Port** and click **Upload** (the arrow).
4. Leave the car off. A paired controller now shows your text on its **NO SIGNAL** screen.

### Where to look

| To change | Open |
| :--- | :--- |
| A menu setting: its limits, factory value or help text | `Settings.h`. Everything about a setting is on one line. |
| How the stick drives the car | `MotorControl.ino` |
| What the screens look like | `Screens.ino` |
| When each screen is shown while driving | `loopNormalMode.ino` |
| Beeps, and the startup tunes | `Sounds.ino` and `songs2.h` |
| How pairing works | `loopBindingMode.ino` |
| Pins, or adding a board | `HardwareConfig.h`. The file explains how to add one. |

A new **factory value** shows up only after **Factory reset** in the menu, because the controller keeps the settings it has already saved.

The GitHub build uses its own copy of U8g2, in `libraries/U8g2`. Arduino IDE uses the one from step 3.

---

## 📄 Specifications

| Document | Covers |
| :--- | :--- |
| [Controller Firmware FSD](docs/Controller_Firmware_FSD.md) | What the controller firmware does, protocol, menu, open items |
| [Controller Hardware FSD](docs/Controller_Hardware_FSD.md) | Controller board: power, pins, parts, open items |
| [Car Firmware FSD](https://github.com/mustangwayrobots/ESP_NOW_CAR/blob/main/docs/Car_Firmware_FSD.md) | Car firmware (separate repo) |
| [Car Hardware FSD](https://github.com/mustangwayrobots/ESP_NOW_CAR/blob/main/docs/Car_Hardware_FSD.md) | Car board (separate repo) |

---

## 📁 Repository Layout

| Path | Contents |
| :--- | :--- |
| `*.ino`, `*.h` | The firmware (Arduino sketch). `Protocol.h` must match the car repo's copy exactly. |
| `docs/` | Functional specifications and the screens picture |
| `libraries/` | Pinned copies of the libraries the build needs (U8g2) |
| `flash/` | Web flasher page (GitHub Pages) and its "What next" list |
| `.github/workflows/build.yml` | Compiles every pull request. On each push to `main`, also publishes the flasher |
| `CHANGELOG.md` | What changed, by date |
| `LICENSE` | MIT License |

---

## 📜 License

Released under the [MIT License](LICENSE). The U8g2 library in `libraries/U8g2` keeps its own license (see its `LICENSE` file).
