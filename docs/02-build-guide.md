# Build Guide — Getting Started from Scratch

This guide walks you through building the **ESP32-CAM FPV RC Car** step by step, from gathering parts and bench-testing electronics to flashing the firmware, soldering the circuit board, calibrating steering, and taking your first drive.

> **Related Documentation**
> - Overview & project goals: [00-intro.md](00-intro.md)
> - Full component & tool checklist: [01-parts-list.md](01-parts-list.md)
> - Pin-by-pin wiring & circuit diagram: [03-wiring.md](03-wiring.md)
> - Firmware setup, tuning & code walkthrough: [04-code-setup.md](04-code-setup.md)
> - Unified issue & fix reference: [05-troubleshooting.md](05-troubleshooting.md)

---

## Step 1: Gather Parts & Verify Compatibility

Before starting assembly, review [01-parts-list.md](01-parts-list.md) and confirm a few critical component matches:

1. **Battery vs. B1205 Regulator Range:**
   - If using the **B1205S** (9V–18V input), pair it with a **3S** LiPo/Li-Ion pack (like the prototype's **3S 1800mAh 30C LiPo**).
   - If using a **2S** pack (4.5V–9V), verify your DC-DC converter supports that lower input range.
2. **Isolated ESP32-CAM Power:**
   - Ensure you have a **galvanically isolated** `B1205S-2W` (or `B1205S-5W`) dedicated to the ESP32-CAM. Do **not** substitute a cheap common-ground buck converter for the ESP32-CAM—it will cause severe video interference and signal instability.
3. **Sockets & Removable Headers:**
   - Plan to use **female headers** for the ESP32-CAM and TB6612FNG, and **DIP-4 IC sockets** for the four PC817 optocouplers. Because the ESP32-CAM must be unplugged from the carrier board every time you upload code, female headers save you from desoldering later.

---

## Step 2: Prepare the RC Chassis & Mechanicals

As noted in [00-intro.md](00-intro.md), chassis conversion varies depending on the toy car or RC donor you start with. Before soldering your electronics permanently:

1. **Mount the Drive Motor:** Secure the 6V DC motor to the rear gearbox/axle and verify the wheels spin freely without binding.
2. **Mount the Steering Servo:** Install the 9g SG90 servo near the front steering rack, **leaving the servo horn detached for now** (you will attach it after centering the servo in Step 7 so it doesn't crash into mechanical stops).
3. **Plan Board & Battery Placement:**
   - Leave space for the perfboard, battery pack, and main power switch.
   - Keep the **ESP32-CAM** positioned at the front/cockpit with a clear FPV view, and try not to bury its PCB Wi-Fi antenna directly against metal parts or heavy power wires.
   - If using the optional **5V mini cooling fan**, mount it so airflow crosses the ESP32-CAM and camera sensor.

---

## Step 3: Flash & Bench-Test the ESP32-CAM First

Uploading firmware *before* installing the ESP32-CAM into your circuit board lets you verify Wi-Fi, camera initialization, and the web controller independently.

1. Follow **Section 4** of [04-code-setup.md](04-code-setup.md):
   - Install **ESP32 Arduino Core 3.x** (`esp32` by Espressif Systems).
   - Install `ArduinoJson`, `ESP32Async/ESPAsyncWebServer`, and `ESP32Async/AsyncTCP`.
   - Download the 5 code files, open `car.ino` in Arduino IDE so it creates the `car/` sketch folder, and place `camera_stream.cpp`, `stream_server.h`, and `index_html.h` inside `car/` alongside `car.ino`.
   - Select **Board: `AI Thinker ESP32-CAM`**, **PSRAM: `Enabled`**, **Partition Scheme: `Huge APP (3MB No OTA/1MB SPIFFS)`**.
2. Connect your FTDI / ESP32-CAM-MB programmer and upload the sketch.
3. Open **Serial Monitor at `115200` baud** and verify:
   - `[CAMERA] Camera initialized OK.`
   - `[PWM] motor attach: OK (ch 2) | servo attach: OK (ch 4)`
   - `AP Started! SSID: "F1_CAR"` (`192.168.4.1`)
   - `Stream server started on port 81 (/stream + /capture, with PNA preflight)`
4. On your phone, join the **`F1_CAR`** Wi-Fi (`racecar1`), open **`http://192.168.4.1/`**, tap **Start**, and confirm the live camera stream appears and Serial Monitor prints steering/throttle values when you move the sliders.

> **Tip:** If you want to test motor/servo wiring first without the camera module attached, set `#define ENABLE_CAMERA false` in `car/car.ino`.

---

## Step 4: Pre-Configure the MP1584EN Buck Converter (Critical!)

Before wiring the MP1584EN to any 5V components:

1. Connect **only** your battery (via the main power switch) to `Vin` and `GNDin` of the MP1584EN.
2. Measure `Vout` with a multimeter.
3. Turn the onboard potentiometer until `Vout` reads **5.0V** steadily.
4. Disconnect power before continuing.

> **Warning:** Many MP1584EN modules ship set to a higher voltage or variable voltage. Connecting the SG90 servo, cooling fan, or TB6612FNG `VCC` before tuning `Vout` to 5.0V can permanently damage them.

---

## Step 5: Breadboard Prototype Test (Recommended)

As recommended in [01-parts-list.md](01-parts-list.md), test the entire circuit on a **breadboard** before soldering onto perfboard:

1. Wire the circuit step by step following [03-wiring.md](03-wiring.md):
   - **Stage 1:** Main battery input + `1000µF` & `470µF` bulk electrolytic capacitors (watch polarity!).
   - **Stage 2:** `B1205` isolated converter + `0.1µF` cap $\rightarrow$ ESP32-CAM (`ESP_GND` domain).
   - **Stage 3:** 4x `220Ω` resistors + PC817 input pins (Pins 1 & 2) in `ESP_GND` domain.
   - **Stage 4:** Pre-adjusted `MP1584EN` (5.0V) + `100µF` cap + optional cooling fan (`PWR_GND` domain).
   - **Stage 5:** PC817 output pins (Pins 3 & 4) + 4x `6.8kΩ` pull-up resistors in `PWR_GND` domain.
   - **Stage 6:** Steering servo (+ `0.1µF` cap).
   - **Stage 7:** TB6612FNG motor driver (`VM`, `VCC`, `STBY`, `PWMA`, `AIN1`, `AIN2`, caps) + DC drive motor.
2. **Double-check ground isolation with a multimeter (continuity mode) before powering on:**
   - Verify there is **NO continuity** between `ESP_GND` and `PWR_GND`!
3. Power on with the wheels lifted off the ground and test steering, forward, reverse, and video stream.

> **Pin Mapping Note:** Check [03-wiring.md](03-wiring.md) vs. `car/car.ino`: `03-wiring.md` wires `GPIO 14 -> Opto 3 -> AIN1` and `GPIO 15 -> Opto 4 -> AIN2`, whereas `car/car.ino` defines `AIN1_PIN = 15` and `AIN2_PIN = 14`. If forward and reverse are swapped during your test, either swap `AIN1_PIN`/`AIN2_PIN` in `car.ino` or swap the motor wires `A01`/`A02`.

---

## Step 6: Solder the Final Perfboard Carrier

Once your breadboard test works cleanly:

1. Lay out the female headers (ESP32-CAM, TB6612FNG), DIP-4 sockets (4x PC817), B1205, MP1584EN, 3-pin servo male header, 2-pin motor screw terminal, and power switch on your perfboard.
2. Keep the **`ESP_GND`** trace cluster and **`PWR_GND`** trace cluster physically separated on the board.
3. Place the **`0.1µF` ceramic noise-suppression capacitors** as close as possible to the ESP32-CAM power pins, servo header, TB6612FNG `VM`/`VCC` pins, and across the DC motor terminals.
4. Before inserting the ESP32-CAM, PC817s, or TB6612FNG into their sockets, power the bare board and verify:
   - ESP32-CAM socket receives **5.0V** (`ESP_GND` reference).
   - Servo / TB6612FNG `VCC` / `STBY` pins receive **5.0V** (`PWR_GND` reference).
   - Continuity between `ESP_GND` and `PWR_GND` is **open (no connection)**.
5. Power off, insert the PC817s, TB6612FNG, and ESP32-CAM in the right orientation.

---

## Step 7: Calibrate Steering & Motor Direction

1. Power on the car with the wheels off the ground and connect to `http://192.168.4.1/` (steering slider will start at `0%`).
2. With the servo centered at `0%` (`SERVO_CENTER = 90`), attach the steering horn so the front wheels point straight ahead.
3. Fine-tune `car/car.ino` and re-upload if needed (remember to unplug the ESP32-CAM from the board to flash):
   - **Center slightly off?** Adjust `SERVO_TRIM_US` (`+/-` microseconds) or `SERVO_CENTER`.
   - **Wheels turn the wrong direction?** Swap `SERVO_LEFT_MAX` (`110`) and `SERVO_RIGHT_MAX` (`70`).
   - **Servo binds at full lock?** Narrow `SERVO_LEFT_MAX` and `SERVO_RIGHT_MAX` closer to `SERVO_CENTER`.
   - **Car drives backward on Forward?** Swap `A01`/`A02` at the screw terminal, or swap `AIN1_PIN`/`AIN2_PIN` in `car.ino`.

---

## Step 8: Final Assembly & First Drive

1. Secure the perfboard, battery (with main switch accessible), cooling fan, and camera module inside the chassis.
2. Tuck loose wires away from moving gears, driveshafts, and front steering linkages.
3. Power on, connect your phone in landscape mode to `F1_CAR`, open `http://192.168.4.1/`, and test slow throttle and steering in an open area.
4. Keep an eye on Serial Monitor or video stability during your first run—if you encounter any issues, check [troubleshooting.md](troubleshooting.md).
