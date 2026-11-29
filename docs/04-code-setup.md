# ESP32-CAM F1 RC Car — FPV Telemetry & Control System

A self-contained Wi-Fi FPV RC car built on the **AI-Thinker ESP32-CAM**. The ESP32 creates its own Wi-Fi Access Point (no router or internet required), serves a mobile-first landscape controller UI from flash memory, accepts low-latency steering and throttle commands over WebSockets on **Port 80**, and streams live MJPEG camera video over a dedicated HTTP server on **Port 81**.

---

## Table of Contents

1. [Repository Structure & How the Files Work Together](#1-repository-structure--how-the-files-work-together)
2. [System Architecture & Data Flow](#2-system-architecture--data-flow)
3. [Hardware & Electrical Architecture](#3-hardware--electrical-architecture)
4. [Setup, Dependencies & Flashing Guide](#4-setup-dependencies--flashing-guide)
5. [Configuration & Customization Guide (Strict vs. Flexible vs. Optional)](#5-configuration--customization-guide-strict-vs-flexible-vs-optional)
6. [Code Chunk Explanations (File by File)](#6-code-chunk-explanations-file-by-file)
7. [Workflow for Editing the Web Interface](#7-workflow-for-editing-the-web-interface)
8. [Debugging & Troubleshooting Guide](#8-debugging--troubleshooting-guide)

---

## 1. Repository Structure & How the Files Work Together

```text
FPVCAR/
├── controller.html                 # Standalone source copy of the web controller UI
└── car/                            # Arduino sketch folder (matches car.ino)
    ├── car.ino                     # Main firmware: Wi-Fi AP, Port 80 WebSocket, PWM, Watchdog, Camera init
    ├── stream_server.h             # Shared header: video tuning constants + startCameraServer() prototype
    ├── camera_stream.cpp           # Port 81 HTTP video server (/stream, /capture, OPTIONS preflight)
    └── index_html.h                # PROGMEM C++ header embedding controller.html into ESP32 flash
```

### ⚠️ Important Arduino Sketch Folder Setup
**Arduino IDE requires the main `.ino` file (`car.ino`) and its parent folder (`car/`) to have the exact same name.**
- When you download the 5 code files and open `car.ino` in Arduino IDE, Arduino IDE will prompt to create a `car/` sketch folder and move `car.ino` into it.
- Once the `car/` folder is created, **move/place `camera_stream.cpp`, `stream_server.h`, and `index_html.h` into that same `car/` folder** alongside `car.ino`.
- If `camera_stream.cpp`, `stream_server.h`, or `index_html.h` are left outside the `car/` folder, Arduino will not see them and compilation will fail. (`controller.html` is only the standalone web UI reference and does not need to be inside `car/` for compilation.)

### How the 5 Files Interact

| File | Role | Interacts With |
| :--- | :--- | :--- |
| **`car/car.ino`** | Entry point (`setup()` / `loop()`). Initializes optocoupled pins safely, starts the camera, configures LEDC PWM timers, creates the `F1_CAR` Wi-Fi AP, runs `AsyncWebServer` + `/ws` WebSocket on Port 80, parses JSON control packets, and enforces the 500 ms watchdog. | Includes `stream_server.h` and `index_html.h`. Calls `startCameraServer()` implemented in `camera_stream.cpp`. |
| **`car/stream_server.h`** | Isolates the control server from the video server and holds shared video tuning constants (`STREAM_GRAYSCALE`, `STREAM_FRAMESIZE`, `STREAM_JPEG_QUALITY`) plus the `startCameraServer()` declaration. | Included by both `car.ino` and `camera_stream.cpp`. |
| **`car/camera_stream.cpp`** | Runs a separate ESP-IDF `httpd` server on Port 81 dedicated purely to camera frames (`/stream`, `/capture`, and CORS/PNA `OPTIONS` preflight). | Compiled as its own C++ translation unit; reads tuning constants from `stream_server.h` and is started by `car.ino`. |
| **`car/index_html.h`** | Wraps the full web controller UI inside a `PROGMEM` raw string literal (`INDEX_HTML`) so the ESP32 serves the page directly from flash memory. | Included by `car.ino` and served on `GET /`. |
| **`controller.html`** | Identical standalone HTML/CSS/JS source of the UI stored in `index_html.h`. Used for reading, editing, and testing the UI cleanly outside a C++ string literal. | Must be synced manually into `index_html.h` after any UI edit (see [Section 7](#7-workflow-for-editing-the-web-interface)). |

---

## 2. System Architecture & Data Flow

The firmware deliberately separates **control** (Port 80) and **video** (Port 81) onto two independent servers so heavy JPEG frame transfers never block or add jitter to steering and throttle commands.

```mermaid
flowchart LR
    subgraph Phone["Phone Browser (Landscape UI)"]
        UI["Touch Sliders / Gyro\n(20 Hz Loop)"]
        Graph["Telemetry Canvas\n(150 samples)"]
        Video["&lt;img id='camStream'&gt;"]
    end

    subgraph ESP32["AI-Thinker ESP32-CAM (AP: 192.168.4.1)"]
        HTTP80["Port 80: AsyncWebServer\nGET / -> INDEX_HTML\nWS /ws -> onWsEvent()"]
        Ctrl["applyControls() &\nservoWriteAngle()\n+ 500 ms Watchdog"]
        HTTP81["Port 81: esp_http_server\nGET /stream (MJPEG)\nGET /capture (JPEG)"]
        Cam["OV2640/OV3660 Sensor\n(2 Frame Buffers in PSRAM)"]
    end

    subgraph HW["Optocoupled Output Stage (PC817)"]
        Opto["PC817 Optocouplers\n(Logic Inverted)"]
        Motor["Motor Driver\n(PWMA, AIN1, AIN2)"]
        Servo["Steering Servo\n(50 Hz PWM)"]
        RevLED["Reverse LED\n(GPIO 2, Direct)"]
    end

    HTTP80 -- "Serves UI on connect" --> Phone
    UI -- "JSON {s, t} @ 20 Hz" --> HTTP80
    UI --> Graph
    HTTP80 --> Ctrl
    Ctrl -- "Inverted GPIO / LEDC" --> Opto
    Ctrl -- "Direct GPIO" --> RevLED
    Opto --> Motor
    Opto --> Servo
    Cam --> HTTP81
    HTTP81 -- "multipart/x-mixed-replace" --> Video
```

---

## 3. Hardware & Electrical Architecture

### Board
- **AI-Thinker ESP32-CAM** (with PSRAM recommended for dual frame buffers).

### Pinout Table

#### Control, Motor, Servo & LED Pins (`car.ino`)
| Macro | ESP32 GPIO | Connected To | Optocoupled (PC817)? | Notes |
| :--- | :--- | :--- | :--- | :--- |
| `PWMA_PIN` | `13` | Motor driver PWM speed input (`PWMA`) | **Yes (Inverted)** | LEDC Channel 2 / Timer 1, 5 kHz, 8-bit (`0–255`). |
| `AIN1_PIN` | `15` | Motor driver direction A (`AIN1`) | **Yes (Inverted)** | Strapping pin on ESP32; driven `HIGH` at boot for driver idle (`LOW`). |
| `AIN2_PIN` | `14` | Motor driver direction B (`AIN2`) | **Yes (Inverted)** | Driven `HIGH` at boot for driver idle (`LOW`). |
| `SERVO_PIN` | `12` | Steering servo signal | **Yes (Inverted)** | LEDC Channel 4 / Timer 2, 50 Hz, 14-bit. **Strapping pin (MTDI)** — keep pull-up/down safe at boot. |
| `LED_PIN` | `2` | Reverse indicator LED | **No (Direct)** | Driven `HIGH` only when `throttleValue < 0` (reversing). |

#### Camera Pins — AI-Thinker ESP32-CAM (`car.ino`)
| Signal | GPIO | Signal | GPIO |
| :--- | :--- | :--- | :--- |
| `PWDN_GPIO_NUM` | `32` | `Y6_GPIO_NUM` | `36` |
| `RESET_GPIO_NUM` | `-1` | `Y5_GPIO_NUM` | `21` |
| `XCLK_GPIO_NUM` | `0` | `Y4_GPIO_NUM` | `19` |
| `SIOD_GPIO_NUM` | `26` | `Y3_GPIO_NUM` | `18` |
| `SIOC_GPIO_NUM` | `27` | `Y2_GPIO_NUM` | `5` |
| `Y9_GPIO_NUM` | `35` | `VSYNC_GPIO_NUM` | `25` |
| `Y8_GPIO_NUM` | `34` | `HREF_GPIO_NUM` | `23` |
| `Y7_GPIO_NUM` | `39` | `PCLK_GPIO_NUM` | `22` |

### Why Outputs Are Inverted (PC817 Optocouplers)
The hardware uses **PC817 optocouplers** wired in a **common-emitter configuration with pull-ups to 5 V** to isolate the ESP32-CAM from motor/servo electrical noise and voltage differences. Because a common-emitter optocoupler **inverts** the logic signal:
- ESP32 pin **`HIGH`** $\rightarrow$ Optocoupler LED ON $\rightarrow$ Transistor conducts to GND $\rightarrow$ Motor driver / Servo sees **`LOW`**
- ESP32 pin **`LOW`** $\rightarrow$ Optocoupler LED OFF $\rightarrow$ Pull-up pulls line to 5 V $\rightarrow$ Motor driver / Servo sees **`HIGH`**

Therefore, the firmware writes the **complement** of every signal:
- **Boot idle state (`setup()`)**: `SERVO_PIN`, `PWMA_PIN`, `AIN1_PIN`, and `AIN2_PIN` are immediately set `HIGH` before camera init so the driver and servo see `LOW` (off/quiet).
- **Motor PWM**: `ledcWrite(PWMA_PIN, PWM_MAX - pwmDuty)` (e.g., `0%` speed writes `255` on the ESP32 pin).
- **Servo PWM**: `duty = SERVO_FULL - counts` (pin idles `HIGH`, pulses `LOW` for 0.5–2.4 ms every 20 ms; after the PC817, the servo sees a standard positive 0.5–2.4 ms `HIGH` pulse).
- **Motor H-Bridge Direction (`AIN1` / `AIN2` truth table)**:

| `throttleValue` | Intended Driver State | Driver `AIN1` / `AIN2` | ESP32 `AIN1_PIN` / `AIN2_PIN` | `LED_PIN` (GPIO 2) |
| :--- | :--- | :--- | :--- | :--- |
| `> 0` (Forward) | Forward | `HIGH` / `LOW` | `LOW` / `HIGH` | `LOW` (Off) |
| `< 0` (Reverse) | Reverse | `LOW` / `HIGH` | `HIGH` / `LOW` | `HIGH` (On) |
| `== 0` (Idle) | Stop / Coast | `LOW` / `LOW` | `HIGH` / `HIGH` | `LOW` (Off) |

### LEDC PWM Timer Allocation
In **Arduino-ESP32 3.x**, LEDC timers are automatically assigned via `timer = (channel / 2) % 4`. Two channels sharing a timer overwrite each other's frequency and resolution. The sketch prevents collisions explicitly:

| Function | LEDC Channel | Hardware Timer | Frequency | Resolution |
| :--- | :--- | :--- | :--- | :--- |
| Camera `XCLK` | `LEDC_CHANNEL_0` (`0`) | Timer `0` | 20 MHz | Camera driver |
| Motor `PWMA` | `MOTOR_LEDC_CH` (`2`) | Timer `1` | 5,000 Hz | 8-bit (`0–255`) |
| Steering `SERVO` | `SERVO_LEDC_CH` (`4`) | Timer `2` | 50 Hz | 14-bit (`0–16384`) |

---

## 4. Setup, Dependencies & Flashing Guide

### 1. Required Software & Core Version
- **Arduino IDE** (2.x recommended)
- **ESP32 Board Package (`esp32` by Espressif Systems) — Version 3.x**
  - *Why 3.x?* `car.ino` calls `ledcAttachChannel(pin, freq, res, channel)`, which is the ESP32 Arduino Core **3.x** LEDC API (Core 2.x used `ledcSetup` + `ledcAttachPin` and will fail to compile without modifying those lines).

### 2. Required Libraries
Install these libraries in Arduino IDE (**Sketch → Include Library → Manage Libraries...** or via GitHub ZIP):
1. **ArduinoJson** by Benoit Blanchon (`bblanchon/ArduinoJson`, v6.x or v7.x — note `StaticJsonDocument<128>` is used, which works in v6 and with deprecation warning in v7).
2. **ESPAsyncWebServer** by **ESP32Async** (`ESP32Async/ESPAsyncWebServer`).
3. **AsyncTCP** by **ESP32Async** (`ESP32Async/AsyncTCP`).

> **Note:** Make sure to use the maintained `ESP32Async` forks of `ESPAsyncWebServer` and `AsyncTCP` rather than abandoned older forks (`me-no-dev`), as older versions often fail to compile on ESP32 Arduino Core 3.x.

### 3. Prepare the Sketch Folder (`car/`)
1. Download the 5 code files (`car.ino`, `camera_stream.cpp`, `stream_server.h`, `index_html.h`, and `controller.html`).
2. Open `car.ino` in Arduino IDE—if it is not already inside a folder named `car/`, Arduino IDE will create a `car/` sketch folder and place `car.ino` inside it.
3. Place `camera_stream.cpp`, `stream_server.h`, and `index_html.h` inside that same `car/` folder alongside `car.ino` (you can also keep `controller.html` in the parent folder or inside `car/` for reference).
4. Reopen `car/car.ino` in Arduino IDE—all four firmware files (`car.ino`, `camera_stream.cpp`, `stream_server.h`, `index_html.h`) should appear as tabs.

### 4. Arduino IDE Board Settings
Select **Tools** and configure:
- **Board**: `AI Thinker ESP32-CAM`
- **PSRAM**: `Enabled` (if your board option exposes PSRAM; AI Thinker ESP32-CAM enables it by default)
- **Partition Scheme**: `Huge APP (3MB No OTA/1MB SPIFFS)` (recommended because Wi-Fi + AsyncWebServer + Camera + embedded HTML uses significant flash)
- **Upload Speed**: `115200` (or `460800` if your USB-UART adapter is stable)

### 5. Flash & Connect
1. Connect your USB-to-TTL programmer (or ESP32-CAM-MB), put the ESP32-CAM into flashing mode (GPIO 0 tied to GND if using a bare FTDI adapter), and click **Upload**.
2. Remove the GPIO 0 jumper (if applicable), reset the board, and open **Serial Monitor at `115200` baud** to verify startup logs.
3. On your phone (landscape orientation recommended), connect to the Wi-Fi network:
   - **SSID**: `F1_CAR`
   - **Password**: `racecar1`
4. If your phone warns *"Internet may not be available"*, choose **Stay Connected / Keep Wi-Fi** (otherwise the phone may route traffic over cellular data).
5. Open a browser and navigate to **`http://192.168.4.1/`**, then tap **Start**.

---

## 5. Configuration & Customization Guide (Strict vs. Flexible vs. Optional)

### A. Strictly DO NOT Change (Without Architectural / Hardware Changes)

1. **Header Separation (`car.ino` vs. `camera_stream.cpp` via `stream_server.h`)**
   - **Never** `#include "esp_http_server.h"` inside `car.ino`, and **never** `#include <ESPAsyncWebServer.h>` inside `camera_stream.cpp`.
   - Both headers define `HTTP_GET`, `HTTP_POST`, `HTTP_DELETE`, etc. in the global namespace. Putting them in the same `.cpp`/`.ino` translation unit causes an immediate redefinition compile error.
2. **LEDC Channel Spacing (`MOTOR_LEDC_CH = 2`, `SERVO_LEDC_CH = 4`)**
   - Do not move either to channels `0` or `1` (Timer 0 is claimed by camera `XCLK`), and do not put motor and servo on the same channel pair (`2` & `3`, or `4` & `5`) because they require completely different frequencies (5 kHz vs. 50 Hz) and bit depths (8-bit vs. 14-bit).
3. **Two Separate Ports & Internal Control Port**
   - Port `80` (control + UI) and Port `81` (video) must remain distinct, and `config.ctrl_port = 32769` in `camera_stream.cpp` must not collide with any other `esp_http_server` instance.
4. **WebSocket Endpoint & JSON Payload Schema**
   - `car.ino` (`AsyncWebSocket ws("/ws")`) and `controller.html`/`index_html.h` (`ws://<IP>/ws`) must match.
   - JSON keys `"s"` (steering `-100..100`) and `"t"` (throttle `-100..100`) must match between `sendState()` and `onWsEvent()`.
5. **Watchdog Read Order in `loop()`**
   - `unsigned long last = lastCommandTime; unsigned long now = millis();` must read `lastCommandTime` **before** `millis()`. Since `onWsEvent()` updates `lastCommandTime` from the AsyncTCP task/core, reading `millis()` first can make `now - last` underflow as an unsigned subtraction and falsely trigger `goIdle()`.
6. **AI-Thinker Camera Pin Map (`PWDN_GPIO_NUM` through `PCLK_GPIO_NUM`)**
   - Fixed by the PCB routing of the AI-Thinker ESP32-CAM. Only change if porting to a completely different ESP32-CAM board (e.g., Wrover-Kit, M5Camera, ESP32-S3-CAM).
7. **PC817 Inversion Logic (Unless Removing Optocouplers)**
   - As long as PC817 common-emitter optocouplers are installed, all `HIGH`/`LOW` writes and `PWM_MAX - pwmDuty` / `SERVO_FULL - counts` inversions are mandatory. *(If you wire directly without optocouplers, see the adaptation note below.)*

---

### B. Flexible — Tune to Your Car & Preferences

#### 1. Wi-Fi Credentials & IP (`car.ino`)
```cpp
const char* AP_SSID     = "F1_CAR";
const char* AP_PASSWORD = "racecar1";   // must be 8+ characters for WPA2, or "" for open AP
```
You can also change `local_ip(192, 168, 4, 1)` in `setup()` (`controller.html` dynamically uses `window.location.hostname || '192.168.4.1'`). If you change `AP_SSID`, consider updating the helper text in `#overlay` inside `controller.html` / `index_html.h`.

#### 2. Steering Servo Angles, Direction & Trim (`car.ino`)
```cpp
const int SERVO_CENTER    = 90;
const int SERVO_LEFT_MAX  = 110;  // swap 110 <-> 70 if steering is reversed!
const int SERVO_RIGHT_MAX = 70;

const int SERVO_MIN_US    = 500;  // pulse at 0 degrees
const int SERVO_MAX_US    = 2400; // pulse at 180 degrees
const int SERVO_TRIM_US   = 0;    // +/- microseconds to fine-tune straight center
```
- **Steering reversed?** Swap `SERVO_LEFT_MAX` and `SERVO_RIGHT_MAX` (e.g., `70` and `110`).
- **Steering hitting mechanical stops?** Narrow the difference from `SERVO_CENTER` (e.g., `105` / `75`).
- **Car pulls slightly left/right at 0%?** Adjust `SERVO_TRIM_US` (e.g., `+15` or `-15`) to compensate for horn splines or PC817 switching delay, or shift `SERVO_CENTER` slightly.

#### 3. Motor PWM & Safety Watchdog (`car.ino`)
```cpp
const int PWM_FREQ = 5000;   // Hz (increase/decrease if motor whines or driver requires different rate)
const int PWM_RES  = 8;      // 8-bit -> 0..255
const unsigned long COMMAND_TIMEOUT = 500; // ms without WebSocket packet before goIdle()
```
- If you raise `COMMAND_TIMEOUT`, the car tolerates longer Wi-Fi hiccups before stopping (less safe at high speed). Never set `COMMAND_TIMEOUT` lower than `2–3x` the browser's `1000 / SEND_HZ` interval (at `SEND_HZ = 20`, packets arrive every `50 ms`, so `500 ms` allows ~10 dropped packets).

#### 4. Motor / Servo / LED GPIO Pins (`car.ino`)
```cpp
#define PWMA_PIN  13
#define AIN1_PIN  15
#define AIN2_PIN  14
#define SERVO_PIN 12
#define LED_PIN   2
```
You may reassign these to other free GPIOs if your PCB differs, **avoiding** camera pins and remembering that GPIOs `0`, `2`, `12`, and `15` are ESP32 boot-strapping pins (external hardware must not force GPIO 12 `HIGH` or GPIO 15 `LOW` during reset, or boot/flash voltage selection can fail).

#### 5. Video Resolution, Quality & Grayscale (`stream_server.h`)
```cpp
#define STREAM_GRAYSCALE false
static const framesize_t STREAM_FRAMESIZE    = FRAMESIZE_QVGA; // 320x240
static const int         STREAM_JPEG_QUALITY = 15;             // 0..63 (higher = smaller/faster/blurrier)
```
- **Need lower latency / higher FPS?** Drop `STREAM_FRAMESIZE` to `FRAMESIZE_QQVGA` (`160x120`) or increase `STREAM_JPEG_QUALITY` to `18–24`.
- **Want sharper video?** Raise `STREAM_FRAMESIZE` to `FRAMESIZE_VGA` (`640x480`) or lower quality to `10–12` (costs Wi-Fi bandwidth and latency).
- **Keep `STREAM_GRAYSCALE` at `false`**: With `false`, the camera outputs hardware-compressed JPEG directly; setting it `true` captures raw frames and runs software `frame2jpg()` on the ESP32 CPU, which increases latency.

#### 6. Web Controller Feel, Gyro & Theme (`controller.html` / `index_html.h`)
```javascript
var SEND_HZ = 20;            // control packets per second
var HIST_LEN = 150;          // telemetry graph window (~7.5s at 20 Hz)
var AUTOCENTER_MS = 180;     // snap-back animation duration on slider release
var VIDEO_ASPECT = 4 / 3;    // match sensor aspect ratio
var VIDEO_MAX_FRAC = 0.5;    // max fraction of screen width for video box

var GYRO_FULL_DEG = 90;      // phone tilt degrees for +/-100% steering
var GYRO_DIR = 1;            // set to -1 if tilt direction is inverted on your phone
var GYRO_SMOOTH = 0.35;      // 0..1 (higher = snappier, lower = smoother)
var GYRO_TIMEOUT_MS = 1500;  // wait time before reporting "No gyro access"
```
- CSS colors (`--bg`, `--panel`, `--blue`, `--white`, `--green`) in `:root` and graph colors (`COL_THROTTLE`, `COL_STEER`) can also be freely restyled.

---

### C. Optional Features & Setup-Specific Adaptations

1. **Controls-Only Bench Testing (`ENABLE_CAMERA` in `car.ino`)**
   - Set `#define ENABLE_CAMERA false` to skip camera initialization and test motor/servo wiring without a camera module attached (or if camera power issues are suspected).
2. **Serial Diagnostics (`SERVO_DEBUG` and `RAW_DEBUG` in `car.ino`)**
   - `SERVO_DEBUG 1` prints `[SERVO] <deg> deg -> <us> us (pin duty ...)` whenever servo duty changes (`0` silences it).
   - `RAW_DEBUG 1` prints every raw WebSocket JSON frame with timestamp `[RAW] <ms> <json>` before parsing (`0` by default).
3. **In-UI Driving Modes (No Re-flash Needed)**
   - **Forward / Reverse toggle**: Flips throttle sign (`throttleSigned`).
   - **Auto-Center: On / Off**: Off by default (sliders hold position on release); when On, releasing either slider smoothly animates back to `0%` over `AUTOCENTER_MS`.
   - **Gyro: On / Off**: Locks touch input on the steering bar and uses phone tilt (`deviceorientation`), animating steering back to center when turned off.
4. **Using `/capture` Snapshot Polling Instead of `/stream` (Optional Browser Workaround)**
   - `camera_stream.cpp` includes both `/stream` (MJPEG) and `/capture` (single JPEG). The UI currently loads `:81/stream`. If a specific mobile browser shows a broken image icon inline for multipart MJPEG, you can modify `startStream()` in `controller.html`/`index_html.h` to poll `http://<ESP_IP>:81/capture?t=<timestamp>` on load.
5. **Wiring WITHOUT PC817 Optocouplers (Direct GPIO Connection)**
   - If your build connects ESP32 GPIOs directly to a 3.3 V-compatible motor driver and servo without inverting optocouplers, you **must remove the software inversion** in `car.ino`:
     - In `setup()`: initialize `SERVO_PIN`, `PWMA_PIN`, `AIN1_PIN`, `AIN2_PIN` to `LOW`, and `ledcWrite(PWMA_PIN, 0)`.
     - In `servoWriteAngle()`: change `uint32_t duty = SERVO_FULL - counts;` to `uint32_t duty = counts;`.
     - In `applyControls()`: flip `LOW`/`HIGH` on `AIN1_PIN`/`AIN2_PIN` to match the driver directly, and change `ledcWrite(PWMA_PIN, PWM_MAX - pwmDuty)` to `ledcWrite(PWMA_PIN, pwmDuty)`.

---

## 6. Code Chunk Explanations (File by File)

### A. `car/stream_server.h`
- **Lines 1–20 (`#pragma once`, `#include "esp_camera.h"`)**: Guards against multiple inclusion and pulls in `framesize_t` for camera resolution constants without touching either web server header.
- **Lines 25–30**: Defines `STREAM_GRAYSCALE`, `STREAM_FRAMESIZE`, `STREAM_JPEG_QUALITY`, and declares `void startCameraServer();`.

### B. `car/camera_stream.cpp`
- **Lines 15–26 (Headers & Multipart Constants)**: Includes `<Arduino.h>` (required explicitly in `.cpp` files for `Serial`), `esp_camera.h`, `esp_http_server.h`, `img_converters.h`, and `stream_server.h`. Defines the `PART_BOUNDARY` (`123456789000000000000987654321`) and headers for `multipart/x-mixed-replace`.
- **Lines 28–85 (`stream_handler`)**:
  - Sets `Content-Type` to `multipart/x-mixed-replace`, disables caching, and adds `Access-Control-Allow-Origin: *` + `Access-Control-Allow-Private-Network: true`.
  - Loops continuously: grabs the latest frame (`esp_camera_fb_get()`), uses hardware JPEG directly if `PIXFORMAT_JPEG` (or software `frame2jpg()` if grayscale), sends boundary + JPEG part header + JPEG payload via `httpd_resp_send_chunk()`, returns the frame buffer (`esp_camera_fb_return(fb)`), and breaks cleanly when the client disconnects (`res != ESP_OK`).
- **Lines 100–130 (`capture_handler`)**: Serves a single `image/jpeg` snapshot on `GET /capture` and immediately returns the frame buffer.
- **Lines 146–153 (`preflight_handler`)**: Answers `OPTIONS` preflight requests with `204 No Content` and `Access-Control-Allow-Private-Network: true`, preventing Chromium-based browsers from blocking fetch/XHR requests to `192.168.4.1` under Private Network Access rules.
- **Lines 155–196 (`startCameraServer`)**: Configures `HTTPD_DEFAULT_CONFIG()` on `server_port = 81`, `ctrl_port = 32769`, `max_open_sockets = 4`, `lru_purge_enable = true`, and registers `/stream` (`GET`/`OPTIONS`) and `/capture` (`GET`/`OPTIONS`).

### C. `car/car.ino`
- **Lines 50–127 (Pin Maps & User Config)**: Defines the AI-Thinker camera pin map, `ENABLE_CAMERA`, `SERVO_DEBUG`, `RAW_DEBUG`, SoftAP credentials, servo pulse/angle calibration (`500–2400 us`), LEDC constants, `COMMAND_TIMEOUT` (`500 ms`), and motor/servo/LED GPIOs.
- **Lines 131–141 (Globals)**: Creates `AsyncWebServer server(80)` and `AsyncWebSocket ws("/ws")`. Uses `volatile` for `steerValue`, `throttleValue`, and `lastCommandTime` because they are shared between the AsyncTCP/WebSocket callback task and `loop()`. `lastServoDuty` caches the last written LEDC duty to avoid redundant hardware writes.
- **Lines 156–234 (`setup()`)**:
  1. Immediately drives all optocoupled pins `HIGH` (idle `LOW` at hardware) before camera initialization.
  2. Initializes `Serial` at `115200` and runs `initCamera()` if `ENABLE_CAMERA` is true (continues in controls-only mode if camera init fails).
  3. Attaches motor (`MOTOR_LEDC_CH = 2`) and servo (`SERVO_LEDC_CH = 4`) via `ledcAttachChannel`, sets motor PWM to idle (`PWM_MAX`), and centers the servo.
  4. Configures static SoftAP IP `192.168.4.1/24` and starts `AP_SSID`.
  5. Attaches `onWsEvent` to `/ws`, serves `INDEX_HTML` from `PROGMEM` on `GET /`, starts Port 80, and calls `startCameraServer()` (Port 81) if `cameraOk` is true.
- **Lines 239–254 (`loop()`)**: Calls `ws.cleanupClients()` and checks whether `now - last > COMMAND_TIMEOUT`. If timed out and outputs are non-zero, calls `goIdle()`.
- **Lines 262–280 (`servoWriteAngle`)**: Constrains angle (`0..180`), converts angle to microseconds (`500..2400 + SERVO_TRIM_US`, clamped `400..2600`), converts microseconds to 14-bit LEDC counts, inverts (`SERVO_FULL - counts`), and writes to `SERVO_PIN` only if `duty != lastServoDuty`.
- **Lines 285–323 (`goIdle` & `applyControls`)**: `goIdle()` zeros `steerValue` and `throttleValue` and calls `applyControls()`. `applyControls()` maps `steerValue` (`-100..100`) to `SERVO_LEFT_MAX..SERVO_RIGHT_MAX`, sets `AIN1_PIN`/`AIN2_PIN`/`LED_PIN` based on throttle sign, maps `abs(throttleValue)` to `0..255`, and writes `PWM_MAX - pwmDuty` to `PWMA_PIN`.
- **Lines 328–362 (`onWsEvent`)**:
  - `WS_EVT_CONNECT`: resets `lastCommandTime`.
  - `WS_EVT_DISCONNECT`: immediately calls `goIdle()` for safety.
  - `WS_EVT_DATA`: parses complete text frames (`StaticJsonDocument<128>`), logs `[GAP]` if `> 200 ms` since the previous packet, updates `steerValue` (if `"s"` is not null) and `throttleValue` (if `"t"` is not null), updates `lastCommandTime`, and calls `applyControls()`.
- **Lines 367–420 (`initCamera`)**: Configures camera pins, `20 MHz` `XCLK`, `CAMERA_GRAB_LATEST` with `fb_count = 2` (in PSRAM if `psramFound()`, else DRAM clamped to `<= SVGA`), applies `OV3660` image adjustments if detected, and sets `STREAM_FRAMESIZE`.

### D. `controller.html` & `car/index_html.h`
- **Layout & CSS (Lines 7–210)**: Harbor-navy dark theme (`100svh` so mobile browser toolbars don't clip the bottom). Displays a portrait warning (`#rotateHint`), an initial tap-to-start `#overlay`, a top `#statusbar` with live connection dot, and a 4-column `#main` landscape layout:
  1. `#steerCol`: `[Forward/Reverse]` + `[Auto-Center]` row, horizontal `#steerTrack` slider, `[Gyro]` button row.
  2. `#videoCol`: 4:3 `#videoBox` sized dynamically by `fitVideo()`.
  3. `#graphBox`: Live HTML5 `<canvas>` telemetry plot.
  4. `#throttleCol`: Vertical `#sliderTrack` throttle slider.
- **Networking (`startStream` & `connectWS`, Lines 357–389)**:
  - Connects `<img>` to `http://<ESP_IP>:81/stream` with a 1.5 s auto-retry on `onerror`.
  - Connects WebSocket to `ws://<ESP_IP>/ws` with a 1.0 s auto-reconnect on `onclose`.
- **Multi-Touch Input (`bindDrag`, Lines 416–438)**: Uses Pointer Events (`pointerdown`, `pointermove`, `pointerup`, `pointercancel`, `lostpointercapture`) + `setPointerCapture(e.pointerId)` so left-thumb steering and right-thumb throttle operate simultaneously without stealing each other's touch events.
- **Auto-Center (`animateSteerToCenter` / `animateThrottleToZero`, Lines 441–460)**: Smoothly interpolates values back to `0` over `AUTOCENTER_MS` using `requestAnimationFrame` when enabled.
- **Gyroscope Steering (`onTilt` / `beginGyro` / `stopGyro`, Lines 503–595)**:
  - Projects the 3D gravity vector from `beta` and `gamma` into the current screen orientation (`screenAngle()`), avoiding gimbal-lock jitter when holding the phone upright like a steering wheel.
  - Ignores tilt if the phone is nearly flat (`sqrt(xs^2 + ys^2) < 0.3`), applies exponential smoothing (`GYRO_SMOOTH`), handles iOS `DeviceOrientationEvent.requestPermission()`, and times out with `"No gyro access"` after `1500 ms` if no sensor data arrives.
- **Telemetry Graph & Main Loop (`drawGraph` & `tick`, Lines 611–663)**:
  - Runs at `SEND_HZ` (`20 Hz` / every `50 ms`): sends `{"s": s, "t": t}` over WebSocket, appends to `steerHist` and `throttleHist` (150-point rolling window = ~7.5 s), and redraws the canvas.
  - Sends `{"s": 0, "t": 0}` on `beforeunload` when closing/leaving the page.

---

## 7. Workflow for Editing the Web Interface

Because the ESP32 serves `INDEX_HTML` from `car/index_html.h` (not `controller.html` directly), **editing `controller.html` alone will not update what the ESP32 serves**.

To update the web UI:
1. Edit and test your HTML/CSS/JS changes in **`controller.html`**.
2. Open **`car/index_html.h`**.
3. Replace everything **between** `R"rawliteral(` (line 4) and `)rawliteral";` (last line) with the full contents of `controller.html`.
4. Ensure `controller.html` never contains the literal character sequence `)rawliteral"` (which would terminate the C++ raw string early).
5. Recompile and upload the sketch to the ESP32-CAM.

---

## 8. Debugging & Troubleshooting Guide

### 1. Compilation & Build Errors

| Symptom / Compiler Error | Cause | Fix |
| :--- | :--- | :--- |
| **`HTTP_GET` / `HTTP_DELETE` redeclaration error** | `ESPAsyncWebServer.h` and `esp_http_server.h` were included in the same `.ino`/`.cpp` file. | Keep them separated: `ESPAsyncWebServer.h` only in `car.ino`, `esp_http_server.h` only in `camera_stream.cpp`. |
| **`'ledcAttachChannel' was not declared in this scope`** | Using ESP32 Arduino Core 2.x instead of 3.x. | Upgrade `esp32` by Espressif Systems in Boards Manager to **3.x**. |
| **`undefined reference to startCameraServer()` or missing `index_html.h`** | Arduino created the `car/` folder and moved `car.ino` into it, leaving the other files behind (or the folder name doesn't match `car.ino`). | Move `camera_stream.cpp`, `stream_server.h`, and `index_html.h` into the `car/` folder alongside `car.ino`, then reopen `car.ino`. |
| **Library compile errors in `ESPAsyncWebServer` / `AsyncTCP`** | Incompatible older `me-no-dev` fork installed. | Remove old copies and install **`ESP32Async/ESPAsyncWebServer`** and **`ESP32Async/AsyncTCP`**. |

### 2. Boot, Power & Camera Initialization Issues

Connect Serial Monitor at **`115200` baud** to inspect boot messages:
- **Expected healthy boot output**:
  ```text
  [CAMERA] Camera initialized OK.
  [PWM] motor attach: OK (ch 2)  |  servo attach: OK (ch 4)
  AP Started! SSID: "F1_CAR"
  IP Address: 192.168.4.1
  Port 80: Control WebSocket (ws://192.168.4.1/ws)
  Port 81: MJPEG Video Stream (http://192.168.4.1:81/stream)
  Stream server started on port 81 (/stream + /capture, with PNA preflight)
  ```
- **`[CAMERA] Init FAILED — continuing in CONTROLS-ONLY mode.` / `Camera init failed with error 0x...`**:
  - Reseat the camera ribbon cable carefully (make sure the latch is seated squarely).
  - Check power supply stability: the ESP32-CAM draws high current spikes during camera + Wi-Fi init. Use a solid 5 V supply (not a weak 3.3 V FTDI pin) and add bulk capacitance if browning out.
  - Verify the camera module is compatible with the AI-Thinker pinout.
  - Set `#define ENABLE_CAMERA false` temporarily to verify motor/servo control independently.
- **ESP32 fails to boot or enters flash mode unexpectedly**:
  - Check external wiring on strapping pins **GPIO 12** (`SERVO_PIN`), **GPIO 15** (`AIN1_PIN`), **GPIO 2** (`LED_PIN`), and **GPIO 0** (`XCLK`). An optocoupler LED with current-limiting resistor driven by GPIO is usually safe, but ensure nothing pulls GPIO 12 `HIGH` externally during reset.

### 3. Wi-Fi, WebSocket & Browser Video Issues

- **Page loads, but status stays `CONNECTING` or `RECONNECTING`**:
  - Verify your phone didn't auto-switch back to cellular data or another Wi-Fi network with internet.
  - Confirm you opened `http://192.168.4.1/` (HTTP, not HTTPS—the ESP32 does not serve TLS).
- **Video box stays `CAM // OFFLINE` or `CAM // RECONNECTING`, or shows a broken image icon**:
  - Test `http://192.168.4.1:81/stream` and `http://192.168.4.1:81/capture` directly in a browser tab.
  - If `/stream` works in its own tab but fails inside the controller `<img>` on your mobile browser, switch `startStream()` in the UI to poll `/capture` instead.
  - If opening `controller.html` directly from your computer/phone filesystem instead of `http://192.168.4.1/`, Chromium browsers apply Private Network Access checks—`camera_stream.cpp` already responds to `OPTIONS` with `Access-Control-Allow-Private-Network: true`, but serving directly from `http://192.168.4.1/` is always most reliable.
- **High video lag or choppy FPS**:
  - Lower `STREAM_FRAMESIZE` in `stream_server.h` from `FRAMESIZE_QVGA` to `FRAMESIZE_QQVGA`.
  - Raise `STREAM_JPEG_QUALITY` from `15` to `18–24`.
  - Confirm `STREAM_GRAYSCALE` is `false` (software JPEG conversion is much slower).
  - Confirm PSRAM is enabled in Arduino IDE so `fb_count = 2` runs in PSRAM with `CAMERA_GRAB_LATEST`.
- **Gyro button shows `"No gyro access"` or `"Gyro denied"`**:
  - Modern iOS Safari and Android Chrome frequently restrict `DeviceOrientationEvent` to **HTTPS (secure contexts)** and block motion sensors on plain `http://192.168.4.1/`. On iOS, Safari settings or HTTPS constraints may block sensor access; on Android Chrome, `chrome://flags` (`unsafely-treat-insecure-origin-as-secure`) can be used for local testing if needed, or simply use the touch slider.

### 4. Motor, Servo & Watchdog Issues

- **Motor runs at full speed at 0% throttle or runs backward**:
  - **Full speed at 0%**: You likely wired the motor driver without PC817 optocouplers (or with non-inverting buffers) while keeping the inverted firmware (`PWM_MAX - pwmDuty`). See [Section 5C](#c-wiring-without-pc817-optocouplers-direct-gpio-connection).
  - **Runs backward on Forward**: Swap the two motor wires on the driver output, or flip `AIN1_PIN` / `AIN2_PIN` logic.
- **Servo twitches, sits at the wrong limit, or steers the wrong way**:
  - **Steers left when sliding right**: Swap `SERVO_LEFT_MAX` and `SERVO_RIGHT_MAX` in `car.ino`.
  - **Off-center at 0%**: Adjust `SERVO_TRIM_US` (in microseconds) or `SERVO_CENTER`.
  - **Servo unresponsive**: Enable `#define SERVO_DEBUG 1` and watch Serial Monitor for `[SERVO] ...` lines and `[PWM] motor attach: OK (ch 2) | servo attach: OK (ch 4)`.
- **Car stutters or drops to idle while driving**:
  - Watch Serial Monitor for `[GAP] ... ms since previous command` and `[WATCHDOG] no command for ... ms -> idle`.
  - Frequent `[GAP]` / `[WATCHDOG]` logs indicate Wi-Fi packet loss or poor signal strength—reduce distance, remove metal shielding near the ESP32-CAM PCB antenna (or attach an external antenna if your module's 0-ohm resistor is configured for it), or modestly increase `COMMAND_TIMEOUT`.
- **Verify exact phone payloads**:
  - Set `#define RAW_DEBUG 1` in `car.ino` to print every raw JSON string received (`[RAW] 12345 {"s":25,"t":60}`).
