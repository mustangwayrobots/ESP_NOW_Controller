# ESP NOW Controller

The handheld controller for the [ESP NOW CAR](https://github.com/mustangwayrobots/ESP_NOW_CAR). It talks to the car over the low-latency **ESP-NOW** wireless protocol.

Developed for high school STEM and robotics education. It runs on an ESP32-C3 with a 1.3" OLED screen, a two-axis joystick, five buttons and a buzzer, and is powered by a 1S 500 mAh LiPo.

---

## ✨ Features

* Pairs with one car and remembers it. Pairing survives power-off and web flashing.
* Long Range radio mode, for driving farther away.
* Shows the link state, signal strength in dBm, radio channel and the car's battery, with a low-battery warning.
* 19-item settings menu: speed limit, acceleration, steering, trims, stick calibration, motor direction, weapon angles, startup tune and more. Press the stick on any item for help.
* Built-in trim test that drives the car forward and back.
* The car never drives off by itself: after power-on or the menu, the stick must be let go first.

![The controller's screens](docs/images/screens.png)

---

## ⚡ Firmware Installation & Web Flashing

1. Connect the controller to your computer with a USB-C data cable. Use the port on the ESP32 board, not the one on the charger.
2. Open the browser-based [Firmware Flasher Portal](https://mustangwayrobots.github.io/ESP_NOW_Controller/flash/) in Chrome or Edge.
3. Click **Install Firmware** and pick the serial port. When asked **Erase device?**, leave the box unchecked. Your pairing and settings are kept.
4. The car and the controller must run matching firmware (same protocol version). After updating one, update the other too.

### First power-on: calibrate the stick

A new controller shows **CALIBRATE**. Let go of the stick and press **SELECT**. This teaches the controller where the stick rests, so the car does not creep. To do it again later, choose **Calibrate stick** in the menu.

### Pairing

1. Hold the **bind button** on the car while switching it on, then let go. The car waits 60 seconds.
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
| **NO SIGNAL** | The car is off or out of range. |
| **NO REPLY** | The car is on but not answering this controller. Re-pair it, or update its firmware. |
| **FIRMWARE / Mismatch** | The car runs a different protocol version. Update both. |
| **CONNECTED / Let go** | The stick is pushed. Let go of it once to start driving. If it stays, calibrate the stick. |
| **No car found** (pairing) | Check that the car's LED was blinking very fast, and that both have the latest firmware. |

### Building in Arduino IDE

* **Board:** MakerGO ESP32 C3 SuperMini · **Core:** esp32 3.3.12 (Boards Manager)
* **Library:** U8g2 2.36.19 (Library Manager). A pinned copy is kept in `libraries/U8g2` for the GitHub build; Arduino IDE uses the one in your own libraries folder.
* Open `ESP_NOW_Controller.ino`. For a V2 controller, change `#define HARDWARE_V1` near the top to `HARDWARE_V2`. V1 has a small booster board; V2 has an HT7833 regulator (small, 3 legs) instead.
* To add or change a menu setting, edit `Settings.h`. Everything about a setting is on one line there.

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
| `flash/` | Web flasher page (GitHub Pages) |
| `.github/workflows/build.yml` | Compiles every pull request. On each push to `main`, also publishes the flasher |
| `CHANGELOG.md` | What changed, by date |
| `LICENSE` | MIT License |

---

## 📜 License

Released under the [MIT License](LICENSE). The U8g2 library in `libraries/U8g2` keeps its own license (see its `LICENSE` file).
