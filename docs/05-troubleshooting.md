# Troubleshooting & Debugging Master Guide

This document consolidates every known hardware, power, wiring, compilation, camera, Wi-Fi, and control issue covered across [00-intro.md](00-intro.md), [01-parts-list.md](01-parts-list.md), [02-build-guide.md](02-build-guide.md), [03-wiring.md](03-wiring.md), and [04-code-setup.md](04-code-setup.md) into a single reference.

---

## Quick Diagnostic Checklist (Before Diving Deep)

1. **Ground Isolation:** Confirm with a multimeter that `ESP_GND` and `PWR_GND` have **zero continuity** (not connected together).
2. **Regulator Voltages:** Confirm **B1205 `Vout` = 5.0V** (to ESP32-CAM) and **MP1584EN `Vout` = 5.0V** (to Servo, Fan, and TB6612FNG `VCC`/`STBY`).
3. **Serial Monitor (`115200` baud):** Plug the ESP32-CAM into USB and verify healthy boot logs (see [Section 6](#6-serial-monitor-diagnostic-reference)).
4. **Control vs. Camera Isolation:** Temporarily set `#define ENABLE_CAMERA false` in `car/car.ino` to test motors/servo without the camera, or unplug actuators to test the camera/Wi-Fi alone.

---

## 1. Power, Voltage Regulators & Ground Isolation Issues

| Symptom | Likely Cause | Fix |
| :--- | :--- | :--- |
| **Severe video interference, glitching lines, or ESP32-CAM resets when motor/servo moves** | `ESP_GND` and `PWR_GND` are connected together, **or** a non-isolated common-ground regulator was used for the ESP32-CAM instead of an isolated **B1205S-2W / B1205S-5W**. | Physically separate `ESP_GND` and `PWR_GND` (only bridged optically via PC817s). Use a galvanically isolated **B1205** converter for the ESP32-CAM. |
| **Video noise or servo brownout/stutter under heavy steering load** | Servo stall current (~700mA; ~500mA operating) exceeds regulator capacity, or non-isolated `MP1584EN` injects switching noise into `PWR_GND`. | Ensure servo power supply handles at least **5W (1000mA)**. Keep the `100µF` cap on `MP1584EN` output and `0.1µF` cap on servo leads; upgrade to an isolated `B1205S-5W` for the servo if needed. |
| **Servo, cooling fan, or TB6612FNG logic overheats or burns immediately on power-up** | **MP1584EN** buck converter `Vout` was not pre-adjusted to **5.0V** before connecting loads. | Disconnect loads, power only the MP1584EN input, and turn its potentiometer until `Vout` measures **5.0V** on a multimeter. |
| **Regulators shut down, overheat, or won't regulate** | Battery voltage does not match regulator input range (e.g., 2S battery `4.5V–9V` feeding a `9V–18V` 3S B1205, or vice versa). | Match your battery pack (2S vs. 3S) to your B1205 model's input voltage rating. |
| **ESP32-CAM brownout / boot loop during Wi-Fi or camera init** | Powering ESP32-CAM from a weak 3.3V FTDI pin during programming/testing, or missing decoupling capacitors across battery/ESP power. | Use a solid **5V** supply on the `5V` pin (never rely on a weak USB-UART 3.3V regulator). Ensure `1000µF` + `470µF` electrolytic caps are across `B+`/`B-` and `0.1µF` ceramic caps are across B1205/ESP32-CAM power pins. |
| **Electrolytic capacitors swell, pop, or heat up** | Reversed polarity on `1000µF`, `470µF`, or `100µF` electrolytic capacitors. | Replace damaged capacitors and verify the negative stripe lead connects to `B-` / `GNDout`. |
| **ESP32-CAM thermal throttling or freezes after prolonged driving** | Camera sensor and ESP32 overheating in an enclosed chassis. | Install/connect the optional **5V mini cooling fan** across `MP1584EN Vout` and `GNDout` aimed at the ESP32-CAM. |
| **Motor electrical noise causes erratic signals or drops Wi-Fi** | Missing `0.1µF` ceramic noise-suppression capacitors. | Solder `0.1µF` ceramic capacitors in parallel across: (1) ESP32-CAM power, (2) servo power, (3) TB6612FNG `VM` & `VCC`, and (4) directly across the DC motor terminals. |

---

## 2. Wiring, Motor Driver & Servo Hardware Issues

| Symptom | Likely Cause | Fix |
| :--- | :--- | :--- |
| **Car drives backward when pressing Forward (and forward on Reverse)** | **Pin mapping difference between [03-wiring.md](03-wiring.md) and `car.ino`:** [03-wiring.md](03-wiring.md) routes `GPIO 14 -> Opto 3 -> AIN1` and `GPIO 15 -> Opto 4 -> AIN2`, whereas `car/car.ino` defines `AIN1_PIN = 15` and `AIN2_PIN = 14`. Or motor wires `A01`/`A02` are flipped. | Either swap `AIN1_PIN` and `AIN2_PIN` in `car/car.ino` to match your wiring, **or** swap the two motor leads on TB6612FNG `A01` and `A02`. |
| **Drive motor does not spin at all** | `TB6612FNG STBY` pin left unconnected/LOW, missing `VM` (`B+`) or `VCC` (`5V`), or PC817 output missing `6.8kΩ` pull-up / `PWR_GND` on `Pin 3`. | Tie `STBY` to `MP1584EN Vout` (`5V`), verify `VM` goes to `B+`, verify `VCC` goes to `5V`, and check `Pin 3 -> PWR_GND` and `Pin 4 -> 6.8kΩ -> 5V` on Optocouplers 2–4. |
| **Motor runs at 100% speed at `0%` throttle (and stops at `100%`)** | Circuit was wired **without** inverting PC817 optocouplers (direct GPIO or non-inverting buffer) while running the optocoupler-inverted firmware (`PWM_MAX - pwmDuty`). | Either wire through the PC817 common-emitter stage as shown in [03-wiring.md](03-wiring.md), or remove the software inversion in `car/car.ino` (see **Section 5C** of [04-code-setup.md](04-code-setup.md)). |
| **Steering servo twitches, does not move, or locks to one side** | Loose signal wire, missing `6.8kΩ` pull-up on Optocoupler 1 `Pin 4`, inverted/non-inverted firmware mismatch on `SERVO_PIN` (`GPIO 12`), or LEDC attach failure. | Check Optocoupler 1 (`220Ω` on `Pin 1`, `ESP_GND` on `Pin 2`, `PWR_GND` on `Pin 3`, `6.8kΩ` pull-up on `Pin 4`). Enable `#define SERVO_DEBUG 1` and verify `[PWM] servo attach: OK (ch 4)` in Serial Monitor. |
| **Servo steers left when sliding right (or vice versa)** | Linkage orientation is opposite to default angle mapping. | Swap `SERVO_LEFT_MAX` (`110`) and `SERVO_RIGHT_MAX` (`70`) in `car/car.ino`. |
| **Car pulls slightly left or right when steering is at `0%`** | Mechanical horn spline offset or slight PC817 pulse-delay skew. | Adjust `SERVO_TRIM_US` (`+/-` microseconds) or `SERVO_CENTER` in `car/car.ino`, or re-seat the servo horn at `0%`. |
| **Servo buzzes or binds at full steering lock** | Steering angles exceed the chassis mechanical travel. | Narrow `SERVO_LEFT_MAX` and `SERVO_RIGHT_MAX` closer to `SERVO_CENTER` (`90`) in `car/car.ino`. |
| **ESP32-CAM fails to boot or enters flash mode unexpectedly** | External hardware pulling ESP32 strapping pins (`GPIO 12`, `GPIO 15`, `GPIO 2`, `GPIO 0`) to invalid boot levels, or `GPIO 0 -> GND` programming jumper left installed. | Remove any programming jumper on `GPIO 0`, and confirm nothing pulls `GPIO 12` (`SERVO_PIN`) `HIGH` at reset. |
| **Cannot program ESP32-CAM while installed in car** | ESP32-CAM is soldered directly or still plugged into carrier pins (`GPIO 12`/`15`/etc. loaded, or UART pins blocked). | Always mount the ESP32-CAM in **female headers** ([01-parts-list.md](01-parts-list.md)) and remove it from the carrier board before connecting the programmer. |
| **Using a brushless motor or different motor driver** | Substituted a brushless motor (requires an ESC) or a driver other than `TB6612FNG`. | Update `car/car.ino` motor logic (`applyControls()`) to output the signal format your ESC (50 Hz servo-style PWM) or alternative driver expects. |

---

## 3. Arduino IDE Compilation & Upload Errors

| Compiler / Upload Error | Cause | Fix |
| :--- | :--- | :--- |
| **`HTTP_GET` / `HTTP_DELETE` redeclaration error** | `ESPAsyncWebServer.h` and `esp_http_server.h` were included in the same `.ino`/`.cpp` file. | Keep them separated: `ESPAsyncWebServer.h` only in `car.ino`, `esp_http_server.h` only in `camera_stream.cpp` (bridged only by `stream_server.h`). |
| **`'ledcAttachChannel' was not declared in this scope`** | Older **ESP32 Arduino Core 2.x** is installed instead of **3.x**. | Open Boards Manager and update **`esp32` by Espressif Systems** to version **3.x**. |
| **`undefined reference to startCameraServer()` or `index_html.h: No such file`** | Arduino created the `car/` sketch folder and moved only `car.ino` into it, leaving the other files behind. | Place `camera_stream.cpp`, `stream_server.h`, and `index_html.h` inside the `car/` folder alongside `car.ino`, then reopen `car.ino`. |
| **Compile errors inside `ESPAsyncWebServer` or `AsyncTCP`** | Abandoned legacy `me-no-dev` forks installed. | Uninstall old versions and install **`ESP32Async/ESPAsyncWebServer`** and **`ESP32Async/AsyncTCP`**. |
| **Sketch too large / flash partition error** | Default partition scheme leaves too little app space for Wi-Fi + WebServer + Camera + embedded HTML. | Set **Tools → Partition Scheme → `Huge APP (3MB No OTA/1MB SPIFFS)`**. |
| **Edits to `controller.html` do not appear on the car's web page** | ESP32 serves `INDEX_HTML` from `car/index_html.h`, not `controller.html` directly. | Copy the updated contents of `controller.html` into `car/index_html.h` between `R"rawliteral(` and `)rawliteral";` (never include `)rawliteral"` inside the HTML), then re-upload. |

---

## 4. Camera Initialization & Video Stream Issues

| Symptom | Likely Cause | Fix |
| :--- | :--- | :--- |
| **`[CAMERA] Init FAILED — continuing in CONTROLS-ONLY mode.` / `Camera init failed with error 0x...`** | Loose/misaligned camera ribbon cable, insufficient 5V current during init, wrong board selected, or faulty camera sensor. | Reseat the ribbon cable cleanly, check 5V supply & decoupling caps, verify **AI Thinker ESP32-CAM** is selected, or set `#define ENABLE_CAMERA false` temporarily to verify controls independently. |
| **Video shows `CAM // OFFLINE`, `CAM // RECONNECTING`, or broken image icon inline** | Mobile browser quirk with `multipart/x-mixed-replace` inside `<img>`, port `81` blocked, or browser Private Network Access check when running `controller.html` locally. | Test `http://192.168.4.1:81/stream` and `http://192.168.4.1:81/capture` directly in a browser tab. Load the UI from `http://192.168.4.1/` (served by ESP32). If `/capture` works reliably while `/stream` breaks inline in `<img>`, switch `startStream()` to poll `:81/capture`. |
| **High video lag, stuttering, or low FPS** | Frame size too large, JPEG quality too low a number (heavy compression/size), `STREAM_GRAYSCALE` set to `true` (forces CPU software JPEG encoding), or PSRAM disabled. | In `car/stream_server.h`: keep `STREAM_GRAYSCALE false`, drop `STREAM_FRAMESIZE` to `FRAMESIZE_QQVGA`, or raise `STREAM_JPEG_QUALITY` to `18–24`. Ensure **PSRAM** is enabled in Arduino IDE so `fb_count = 2` uses PSRAM with `CAMERA_GRAB_LATEST`. |

---

## 5. Wi-Fi, WebSocket, Watchdog & Mobile Browser Issues

| Symptom | Likely Cause | Fix |
| :--- | :--- | :--- |
| **Cannot reach `192.168.4.1` or status stuck on `CONNECTING` / `RECONNECTING`** | Phone automatically switched back to mobile data or another Wi-Fi because `F1_CAR` has no internet; or browser forced `https://` instead of `http://`. | Confirm phone stays connected to `F1_CAR` (accept *"Stay connected without internet"* prompt) and explicitly enter **`http://192.168.4.1/`**. |
| **Car stutters, jerks, or drops to idle while driving** | Wi-Fi packet loss / range limit triggering the `500 ms` safety watchdog (`[WATCHDOG] no command for ... ms -> idle`), or `SEND_HZ` lowered too close to `COMMAND_TIMEOUT`. | Check Serial Monitor for `[GAP]` and `[WATCHDOG]` logs. Keep the ESP32-CAM PCB antenna away from metal/wiring, keep `COMMAND_TIMEOUT` comfortably above `2–3x` the browser send period (`50 ms` at `20 Hz`), or modestly raise `COMMAND_TIMEOUT`. |
| **Gyro button flashes `"No gyro access"` or `"Gyro denied"`** | iOS Safari / Android Chrome blocks `DeviceOrientationEvent` on non-HTTPS origins (`http://192.168.4.1/`), or iOS motion permission was denied. | On Android Chrome, you can test `chrome://flags` (`unsafely-treat-insecure-origin-as-secure`) for local testing, or simply drive using the on-screen touch steering slider. |
| **Web UI clipped or asking to rotate device** | Phone held in portrait orientation. | Rotate phone to **landscape** (`#rotateHint` hides automatically in landscape). |

---

## 6. Serial Monitor Diagnostic Reference

Open Arduino Serial Monitor at **`115200` baud** to inspect live firmware diagnostics:

### Expected Healthy Boot Output
```text
[CAMERA] Camera initialized OK.
[PWM] motor attach: OK (ch 2)  |  servo attach: OK (ch 4)

==========================================
AP Started! SSID: "F1_CAR"
IP Address: 192.168.4.1
Port 80: Control WebSocket (ws://192.168.4.1/ws)
Port 81: MJPEG Video Stream (http://192.168.4.1:81/stream)
==========================================

Stream server started on port 81 (/stream + /capture, with PNA preflight)
```

### Useful Debug Flags in `car/car.ino`
- `#define ENABLE_CAMERA false` — Skips camera initialization so you can isolate motor/servo/Wi-Fi debugging.
- `#define SERVO_DEBUG 1` — Prints `[SERVO] <angle> deg -> <us> us (pin duty ...)` whenever servo duty changes (`0` to silence).
- `#define RAW_DEBUG 1` — Prints every raw JSON WebSocket payload with timestamp (`[RAW] <ms> {"s":0,"t":0}`) before parsing (`0` by default).
- **Automatic Warnings:**
  - `[GAP] <ms> ms since previous command` — Logged whenever WebSocket packets arrive more than `200 ms` apart.
  - `[WATCHDOG] no command for <ms> ms -> idle` — Logged when `COMMAND_TIMEOUT` (`500 ms`) expires and outputs are forced to idle (`0`).
