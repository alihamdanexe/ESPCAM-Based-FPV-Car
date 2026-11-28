/*
  =====================================================================
  ESP32-CAM F1 RC Car — Access Point Control + Live MJPEG Stream
  =====================================================================
  Runs entirely off the ESP32's own Access Point (no router needed).

  NOTICE
    This code was written manually and assembled from multiple sketches then formatted using Claude Sonnet 5.5.

  PORTS
    Port 80  -> AsyncWebServer + WebSocket "/ws"   (control)
    Port 81  -> native esp_http_server "/stream"   (MJPEG video)

  FILES (all three must sit in the same sketch folder)
    - F1_CAR_Combined.ino  (this file: control + camera init)
    - camera_stream.cpp    (MJPEG stream on port 81)
    - stream_server.h      (shared stream constants + prototype)
    - index_html.h         (controller page in PROGMEM)

  OPTOCOUPLERS (PC817, common-emitter, pull-up to 5V)
    Every PC817 INVERTS. So every output below is written as the
    OPPOSITE of what the motor driver / servo should see:
      ESP32 pin HIGH -> driver/servo line LOW
      ESP32 pin LOW  -> driver/servo line HIGH
    Servo: this sketch drives the servo with its own LEDC channel and
    writes the inverted duty directly (ESP pin idles HIGH, short LOW
    pulse every 20 ms -> servo sees a normal positive 1-2 ms pulse).
    The ESP32Servo library is no longer used.

  LEDC CHANNELS
    Camera XCLK: channel 0 / timer 0 (camera driver)
    Motor PWM  : channel 2 / timer 1 (explicit, below)
    Servo      : channel 4 / timer 2 (explicit, below)
    (Arduino-ESP32 3.x maps timer = (channel / 2) % 4, so these
     three never share a timer.)

  REQUIRED LIBRARIES
    - ArduinoJson         (bblanchon/ArduinoJson, v6.x/v7.x)
    - ESPAsyncWebServer   (ESP32Async/ESPAsyncWebServer)
    - AsyncTCP            (ESP32Async/AsyncTCP)
  =====================================================================
*/

#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <ArduinoJson.h>

#include "esp_camera.h"     // camera init only — safe alongside ESPAsyncWebServer.h
#include "stream_server.h"  // shared tuning constants + startCameraServer() prototype
#include "index_html.h"     // Web controller HTML embedded directly in PROGMEM flash

// ------------------------------------------------------------------
// CAMERA PIN MAP — AI-Thinker ESP32-CAM
// ------------------------------------------------------------------
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// ------------------------------------------------------------------
// USER CONFIG — tune these to your car
// ------------------------------------------------------------------

// Set to false to disable the camera and test only motor/servo controls.
#define ENABLE_CAMERA true

// Set to 0 to silence the "[SERVO] ..." debug prints.
#define SERVO_DEBUG 1

// Set to 1 to print every raw WebSocket message with a timestamp ("[RAW] ms {json}").
// Diagnostic only: shows exactly what the phone sends, before any filtering.
#define RAW_DEBUG 0

// WiFi network the ESP32 creates (password 8+ chars, or "" for open).
const char* AP_SSID     = "F1_CAR";
const char* AP_PASSWORD = "racecar1";

// Steering servo angles (degrees). Tune these three to match your linkage.
const int SERVO_CENTER    = 90;
const int SERVO_LEFT_MAX  = 110;
const int SERVO_RIGHT_MAX = 70;

// Servo pulse range (same values the old attach(500, 2400) used).
const int SERVO_MIN_US  = 500;    // pulse at 0 degrees
const int SERVO_MAX_US  = 2400;   // pulse at 180 degrees
// Fine-tune the servo center in microseconds (+/-). The PC817 adds a few
// microseconds of delay to the pulse; use this if center is a hair off.
const int SERVO_TRIM_US = 0;

// Servo PWM: 50 Hz, 14-bit (16384 steps per 20 ms period, ~1.2 us each)
const int      SERVO_FREQ      = 50;
const int      SERVO_RES       = 14;
const uint32_t SERVO_FULL      = (1UL << SERVO_RES);        // 16384
const uint32_t SERVO_PERIOD_US = 1000000UL / SERVO_FREQ;    // 20000

// Motor PWM
const int PWM_FREQ = 5000;   // Hz
const int PWM_RES  = 8;      // bits -> duty range 0-255
const int PWM_MAX  = (1 << PWM_RES) - 1;   // 255 (full scale, used for inversion)

// Explicit LEDC channels (see header note)
const int MOTOR_LEDC_CH = 2;   // timer 1
const int SERVO_LEDC_CH = 4;   // timer 2

// Safety cutoff: if no WebSocket command arrives within this many ms,
// zero the throttle and center the steering.
const unsigned long COMMAND_TIMEOUT = 500;

// ------------------------------------------------------------------
// MOTOR / SERVO / LED PIN DEFINITIONS
// ------------------------------------------------------------------
#define PWMA_PIN  13
#define AIN1_PIN  15
#define AIN2_PIN  14
#define SERVO_PIN 12
#define LED_PIN   2

// ------------------------------------------------------------------
// GLOBALS — control (port 80)
// ------------------------------------------------------------------
AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

bool cameraOk = false;
volatile int steerValue    = 0;  // -100 (full left)  .. 100 (full right)
volatile int throttleValue = 0;  // -100 (full reverse) .. 100 (full forward)
volatile unsigned long lastCommandTime = 0;   // written by the WebSocket task, read by loop()


// Last servo duty written, so we only touch the hardware on a real change
uint32_t lastServoDuty = 0xFFFFFFFF;

// ------------------------------------------------------------------
// FORWARD DECLARATIONS
// ------------------------------------------------------------------
void applyControls();
void goIdle();
void servoWriteAngle(int angle);
void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type,
               void *arg, uint8_t *data, size_t len);
bool initCamera();

// ------------------------------------------------------------------
// SETUP
// ------------------------------------------------------------------
void setup() {
  // --- IDLE FIRST: put every optocoupled output in its idle state
  // immediately, before the (slow, current-hungry) camera init.
  // Remember: the PC817 inverts, so ESP32 HIGH = driver/servo LOW.
  pinMode(SERVO_PIN, OUTPUT);
  pinMode(PWMA_PIN,  OUTPUT);
  pinMode(AIN1_PIN,  OUTPUT);
  pinMode(AIN2_PIN,  OUTPUT);
  pinMode(LED_PIN,   OUTPUT);
  digitalWrite(SERVO_PIN, HIGH);  // servo line quiet LOW (no pulses yet)
  digitalWrite(PWMA_PIN,  HIGH);  // driver PWMA LOW  -> motor off
  digitalWrite(AIN1_PIN,  HIGH);  // driver AIN1 LOW
  digitalWrite(AIN2_PIN,  HIGH);  // driver AIN2 LOW  -> stop / coast
  digitalWrite(LED_PIN,   LOW);   // not optocoupled

  Serial.begin(115200);
  delay(200);

  // --- camera initialization (controlled by ENABLE_CAMERA flag) ---
#if ENABLE_CAMERA
  cameraOk = initCamera();
  if (!cameraOk) {
    Serial.println("[CAMERA] Init FAILED — continuing in CONTROLS-ONLY mode.");
  } else {
    Serial.println("[CAMERA] Camera initialized OK.");
  }
#else
  Serial.println("[CAMERA] Camera disabled by ENABLE_CAMERA flag — running in CONTROLS-ONLY mode.");
  cameraOk = false;
#endif

  // --- motor PWM on its own explicit channel ---
  bool okMotor = ledcAttachChannel(PWMA_PIN, PWM_FREQ, PWM_RES, MOTOR_LEDC_CH);
  ledcWrite(PWMA_PIN, PWM_MAX);   // inverted: driver PWMA at 0% -> pin at full duty

  // --- servo PWM on its own explicit channel, centered immediately ---
  bool okServo = ledcAttachChannel(SERVO_PIN, SERVO_FREQ, SERVO_RES, SERVO_LEDC_CH);
  servoWriteAngle(SERVO_CENTER);

  Serial.printf("[PWM] motor attach: %s (ch %d)  |  servo attach: %s (ch %d)\n",
                okMotor ? "OK" : "FAILED", MOTOR_LEDC_CH,
                okServo ? "OK" : "FAILED", SERVO_LEDC_CH);

  // --- access point (serves both port 80 control and port 81 video) ---
  WiFi.mode(WIFI_AP);
  IPAddress local_ip(192, 168, 4, 1);
  IPAddress gateway(192, 168, 4, 1);
  IPAddress subnet(255, 255, 255, 0);
  WiFi.softAPConfig(local_ip, gateway, subnet);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  Serial.println("\n==========================================");
  Serial.print("AP Started! SSID: \"");
  Serial.print(AP_SSID);
  Serial.println("\"");
  Serial.print("IP Address: ");
  Serial.println(WiFi.softAPIP());
  Serial.println("Port 80: Control WebSocket (ws://192.168.4.1/ws)");
  Serial.println("Port 81: MJPEG Video Stream (http://192.168.4.1:81/stream)");
  Serial.println("==========================================\n");

  // --- control WebSocket (port 80) — strictly controls only, zero video data ---
  ws.onEvent(onWsEvent);
  server.addHandler(&ws);

  // Serve the controller HTML directly from flash memory
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send_P(200, "text/html", INDEX_HTML);
  });
  server.begin();

  // --- port-81 HTTP video server: dedicated MJPEG stream ---
  if (cameraOk) {
    startCameraServer();
    Serial.println("[STREAM] Port 81 MJPEG video stream started.");
  }

  lastCommandTime = millis();
}

// ------------------------------------------------------------------
// LOOP — safety watchdog (strictly controls; video runs on Port 81 task)
// ------------------------------------------------------------------
void loop() {
  ws.cleanupClients();

  // Read the timestamp BEFORE the clock. The WebSocket task updates
  // lastCommandTime from another core/task; if millis() is read first, the
  // timestamp can land "in the future" and the unsigned subtraction wraps to a
  // huge number -> a false timeout that briefly zeroed the controls.
  unsigned long last = lastCommandTime;
  unsigned long now  = millis();
  if (now - last > COMMAND_TIMEOUT) {
    if (steerValue != 0 || throttleValue != 0) {
      Serial.printf("[WATCHDOG] no command for %lu ms -> idle\n", now - last);
      goIdle();
    }
  }
}

// ------------------------------------------------------------------
// Servo: write an angle as an INVERTED duty (PC817 flips it back)
// ESP pin: HIGH for (20 ms - pulse), LOW for the pulse.
// After the PC817 the servo sees: LOW, then a HIGH pulse of 'pulse' us.
// Only touches the hardware when the duty actually changes.
// ------------------------------------------------------------------
void servoWriteAngle(int angle) {
  angle = constrain(angle, 0, 180);
  int us = SERVO_MIN_US
         + (int)(((long)angle * (SERVO_MAX_US - SERVO_MIN_US)) / 180)
         + SERVO_TRIM_US;
  us = constrain(us, 400, 2600);   // hard safety clamp on pulse width

  uint32_t counts = ((uint32_t)us * SERVO_FULL) / SERVO_PERIOD_US;  // pulse in LEDC steps
  uint32_t duty   = SERVO_FULL - counts;                            // inverted for the PC817

  if (duty == lastServoDuty) return;   // nothing changed -> leave the signal alone
  lastServoDuty = duty;
  ledcWrite(SERVO_PIN, duty);

#if SERVO_DEBUG
  Serial.printf("[SERVO] %d deg -> %d us (pin duty %lu/%lu)\n",
                angle, us, (unsigned long)duty, (unsigned long)SERVO_FULL);
#endif
}

// ------------------------------------------------------------------
// Force the idle state: steering centered, throttle 0.
// ------------------------------------------------------------------
void goIdle() {
  steerValue    = 0;
  throttleValue = 0;
  applyControls();
}

// ------------------------------------------------------------------
// Turn steerValue / throttleValue into servo + motor + LED outputs
// Output stage inverted for the PC817 optocouplers (see header note)
// ------------------------------------------------------------------
void applyControls() {
  int servoAngle;
  servoAngle = map(steerValue, -100, 100, SERVO_LEFT_MAX, SERVO_RIGHT_MAX);
  servoWriteAngle(servoAngle);
  Serial.print(servoAngle);
  Serial.print("  |  ");

  int pwmDuty = map(abs(throttleValue), 0, 100, 0, 255);  // duty wanted AT THE DRIVER
  if (throttleValue > 0) {
    // Driver: AIN1=H, AIN2=L (forward) -> ESP pins inverted
    digitalWrite(AIN1_PIN, LOW);
    digitalWrite(AIN2_PIN, HIGH);
    digitalWrite(LED_PIN, LOW);
  } else if (throttleValue < 0) {
    // Driver: AIN1=L, AIN2=H (reverse) -> ESP pins inverted
    digitalWrite(AIN1_PIN, HIGH);
    digitalWrite(AIN2_PIN, LOW);
    digitalWrite(LED_PIN, HIGH);  // LED on only while actively reversing
  } else {
    // Driver: AIN1=L, AIN2=L (stop/coast) -> ESP pins inverted
    digitalWrite(AIN1_PIN, HIGH);
    digitalWrite(AIN2_PIN, HIGH);
    digitalWrite(LED_PIN, LOW);
    pwmDuty = 0;
  }
  Serial.println(throttleValue);
  // PC817 flips the PWM, so write the complement of the wanted duty
  ledcWrite(PWMA_PIN, PWM_MAX - pwmDuty);
}

// ------------------------------------------------------------------
// WebSocket event handler (data path unchanged; disconnect now calls goIdle())
// ------------------------------------------------------------------
void onWsEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type,
               void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    Serial.printf("WS client #%u connected\n", client->id());
    lastCommandTime = millis();

  } else if (type == WS_EVT_DISCONNECT) {
    Serial.printf("WS client #%u disconnected\n", client->id());
    goIdle();

  } else if (type == WS_EVT_DATA) {
    AwsFrameInfo *info = (AwsFrameInfo*)arg;
    if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
#if RAW_DEBUG
      Serial.printf("[RAW] %lu ", millis());
      Serial.write(data, len);
      Serial.println();
#endif
      StaticJsonDocument<128> doc;
      DeserializationError err = deserializeJson(doc, data, len);
      if (!err) {
        unsigned long now = millis();
        unsigned long gap = now - lastCommandTime;
        if (gap > 200) Serial.printf("[GAP] %lu ms since previous command\n", gap);

        // Only accept an axis if its key was actually received. A missing key
        // would otherwise be read as 0; a real "0" sent by the phone still passes.
        if (!doc["s"].isNull()) steerValue    = constrain((int)doc["s"], -100, 100);
        if (!doc["t"].isNull()) throttleValue = constrain((int)doc["t"], -100, 100);
        lastCommandTime = now;
        applyControls();
      }
    }
  }
}

// ------------------------------------------------------------------
// Camera init — tuned for low latency
// ------------------------------------------------------------------
bool initCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = STREAM_GRAYSCALE ? PIXFORMAT_GRAYSCALE : PIXFORMAT_JPEG;
  config.frame_size   = STREAM_FRAMESIZE;
  config.jpeg_quality = STREAM_JPEG_QUALITY;
  config.fb_count     = 2;
  config.grab_mode    = CAMERA_GRAB_LATEST; // always newest frame — key latency lever, drops stale frames
  config.fb_location  = CAMERA_FB_IN_DRAM;

  if (psramFound()) {
    config.fb_location = CAMERA_FB_IN_PSRAM;
    config.fb_count    = 2;
    config.grab_mode   = CAMERA_GRAB_LATEST; // always newest frame — key latency lever
  } else if (STREAM_FRAMESIZE > FRAMESIZE_SVGA) {
    config.frame_size = FRAMESIZE_SVGA; // safety clamp if no PSRAM
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x\n", err);
    return false;
  }

  sensor_t *s = esp_camera_sensor_get();
  if (s->id.PID == OV3660_PID) {
    s->set_vflip(s, 1);
    s->set_brightness(s, 1);
    s->set_saturation(s, -2);
  }
  if (!STREAM_GRAYSCALE) {
    s->set_framesize(s, STREAM_FRAMESIZE);
  }

  return true;
}
