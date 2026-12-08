/*
  esp32_robot.ino
  ----------------------------------------------------------------------
  WiFi-controlled robot car driven by the JARVIS Python voice assistant.

  The ESP32 joins your WiFi and runs a small web server. The Python side
  sends HTTP GET requests such as:

      http://<esp32-ip>/cmd?action=forward
      http://<esp32-ip>/cmd?action=backward&speed=180
      http://<esp32-ip>/cmd?action=left
      http://<esp32-ip>/cmd?action=right
      http://<esp32-ip>/cmd?action=stop

  Other endpoints:
      /          -> on-screen buttons, for testing without voice
      /status    -> plain-text state of the robot

  HARDWARE (L298N motor driver, 2 DC gear motors)
  ----------------------------------------------------------------------
      ESP32 GPIO 25  -> ENA  (left motor PWM / speed)
      ESP32 GPIO 26  -> IN1
      ESP32 GPIO 27  -> IN2
      ESP32 GPIO 14  -> IN3
      ESP32 GPIO 12  -> IN4
      ESP32 GPIO 13  -> ENB  (right motor PWM / speed)

      L298N GND      -> ESP32 GND        (COMMON GROUND IS MANDATORY)
      L298N +12V     -> battery + (2x18650 or 9-12V pack)
      L298N GND      -> battery -
      L298N 5V out   -> ESP32 VIN        (only if the 5V jumper is fitted)
      Motor A        -> OUT1 / OUT2
      Motor B        -> OUT3 / OUT4

  Never power the motors from the ESP32's own 3.3V/5V pin -- the current
  spike will brown out the board. Use a separate battery pack and tie the
  grounds together.

  ARDUINO IDE
  ----------------------------------------------------------------------
      Board: "ESP32 Dev Module". Works on ESP32 Arduino core 2.x and 3.x
      (the PWM calls differ between them; both are handled below).
  ----------------------------------------------------------------------
*/

#include <WiFi.h>
#include <WebServer.h>

#if __has_include(<esp_arduino_version.h>)
#include <esp_arduino_version.h>
#endif
#ifndef ESP_ARDUINO_VERSION_MAJOR
#define ESP_ARDUINO_VERSION_MAJOR 2
#endif

// ------------------------- EDIT THESE -------------------------
const char* WIFI_SSID     = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* HOSTNAME      = "esp32-robot";   // reachable as esp32-robot.local
// --------------------------------------------------------------

// ------------------------- PIN MAP ---------------------------
#define ENA 25
#define IN1 26
#define IN2 27
#define IN3 14
#define IN4 12
#define ENB 13
// --------------------------------------------------------------

const int PWM_FREQ      = 1000;
const int PWM_RES       = 8;      // 8-bit: duty 0..255
const int DEFAULT_SPEED = 200;    // 0..255
const int TURN_SPEED    = 190;

// Safety: if no command arrives for this long, stop the motors.
// Set to 0 to disable (robot then runs until it is told to stop).
// The Python side re-sends the current movement once a second, so 3000 ms
// leaves room for two lost packets before the robot halts.
const unsigned long DEADMAN_MS = 3000;

WebServer server(80);

String  currentAction = "stop";
int     currentSpeed  = DEFAULT_SPEED;
unsigned long lastCmdMs = 0;
unsigned long lastWifiRetry = 0;

// ------------------------------------------------------------------
// PWM helpers -- ESP32 core 2.x and 3.x use different APIs
// ------------------------------------------------------------------
#if ESP_ARDUINO_VERSION_MAJOR >= 3
void pwmSetup() {
  ledcAttach(ENA, PWM_FREQ, PWM_RES);
  ledcAttach(ENB, PWM_FREQ, PWM_RES);
}
void pwmWrite(uint8_t pin, int duty) {
  ledcWrite(pin, duty);
}
#else
void pwmSetup() {
  ledcSetup(0, PWM_FREQ, PWM_RES);   // channel 0 -> ENA
  ledcAttachPin(ENA, 0);
  ledcSetup(1, PWM_FREQ, PWM_RES);   // channel 1 -> ENB
  ledcAttachPin(ENB, 1);
}
void pwmWrite(uint8_t pin, int duty) {
  ledcWrite(pin == ENA ? 0 : 1, duty);
}
#endif

// ------------------------------------------------------------------
// Motor driving
// ------------------------------------------------------------------
// speed: -255..255. Positive = forward, negative = reverse, 0 = free stop.
void setMotor(int inA, int inB, uint8_t pwmPin, int speed) {
  speed = constrain(speed, -255, 255);
  if (speed > 0) {
    digitalWrite(inA, HIGH);
    digitalWrite(inB, LOW);
  } else if (speed < 0) {
    digitalWrite(inA, LOW);
    digitalWrite(inB, HIGH);
    speed = -speed;
  } else {
    digitalWrite(inA, LOW);
    digitalWrite(inB, LOW);
  }
  pwmWrite(pwmPin, speed);
}

void stopMotors() {
  setMotor(IN1, IN2, ENA, 0);
  setMotor(IN3, IN4, ENB, 0);
}

void moveRobot(String action, int speed) {
  action.toLowerCase();
  speed = constrain(speed, 0, 255);
  int turn = (speed * TURN_SPEED) / max(DEFAULT_SPEED, 1);

  if (action == "forward") {
    setMotor(IN1, IN2, ENA, speed);
    setMotor(IN3, IN4, ENB, speed);
  } else if (action == "backward") {
    setMotor(IN1, IN2, ENA, -speed);
    setMotor(IN3, IN4, ENB, -speed);
  } else if (action == "left") {           // pivot turn, left wheel back
    setMotor(IN1, IN2, ENA, -turn);
    setMotor(IN3, IN4, ENB, turn);
  } else if (action == "right") {          // pivot turn, right wheel back
    setMotor(IN1, IN2, ENA, turn);
    setMotor(IN3, IN4, ENB, -turn);
  } else {                                  // "stop" and anything unknown
    action = "stop";
    stopMotors();
  }

  currentAction = action;
  currentSpeed  = speed;
  lastCmdMs     = millis();
  Serial.printf("CMD: %-9s speed=%d\n", action.c_str(), speed);
}

// ------------------------------------------------------------------
// HTTP handlers
// ------------------------------------------------------------------
void handleCmd() {
  if (!server.hasArg("action")) {
    server.send(400, "text/plain", "ERR missing action");
    return;
  }
  String action = server.arg("action");
  action.trim();
  action.toLowerCase();

  if (action != "forward" && action != "backward" && action != "left" &&
      action != "right" && action != "stop") {
    server.send(400, "text/plain", "ERR unknown action");
    return;
  }

  int speed = server.hasArg("speed") ? server.arg("speed").toInt() : currentSpeed;
  moveRobot(action, speed);
  server.send(200, "text/plain", "OK " + action);
}

void handleStatus() {
  String body = "action=" + currentAction +
                " speed=" + String(currentSpeed) +
                " ip=" + WiFi.localIP().toString() +
                " rssi=" + String(WiFi.RSSI());
  server.send(200, "text/plain", body);
}

void handleRoot() {
  static const char PAGE[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32 Robot</title>
<style>
 body{font-family:system-ui,sans-serif;background:#111;color:#eee;
      display:flex;flex-direction:column;align-items:center;
      justify-content:center;height:100vh;margin:0;gap:14px}
 .row{display:flex;gap:14px}
 button{width:110px;height:80px;font-size:18px;border:0;border-radius:14px;
        background:#2b6cb0;color:#fff;font-weight:600}
 button.stop{background:#c53030;width:240px;height:70px}
 button:active{transform:scale(.96)}
 #s{opacity:.6;font-size:14px}
</style></head><body>
<div class="row"><button onclick="c('forward')">FORWARD</button></div>
<div class="row"><button onclick="c('left')">LEFT</button>
<button onclick="c('stop')" class="stop">STOP</button>
<button onclick="c('right')">RIGHT</button></div>
<div class="row"><button onclick="c('backward')">BACKWARD</button></div>
<div id="s">tap a button</div>
<script>
function c(a){fetch('/cmd?action='+a).then(r=>r.text())
 .then(t=>document.getElementById('s').textContent=t);}
</script></body></html>
)HTML";
  server.send_P(200, "text/html", PAGE);
}

void handleNotFound() {
  server.send(404, "text/plain", "Not found");
}

// ------------------------------------------------------------------
// WiFi
// ------------------------------------------------------------------
void connectWiFi() {
  Serial.printf("Connecting to %s ", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Connected. Open this in the Python file -> ROBOT_IP = ");
    Serial.println(WiFi.localIP());
    Serial.printf("Or use: http://%s.local\n", HOSTNAME);
  } else {
    Serial.println("WiFi failed. Motors stay off; retrying in loop().");
  }
}

// ------------------------------------------------------------------
// setup / loop
// ------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(300);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  pinMode(ENA, OUTPUT);
  pinMode(ENB, OUTPUT);
  pwmSetup();
  stopMotors();

  connectWiFi();

  server.on("/", handleRoot);
  server.on("/cmd", handleCmd);
  server.on("/status", handleStatus);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("Web server started");
}

void loop() {
  // Reconnect if WiFi drops, and never drive with no link.
  if (WiFi.status() != WL_CONNECTED) {
    stopMotors();
    currentAction = "stop";
    if (millis() - lastWifiRetry > 10000) {
      lastWifiRetry = millis();
      Serial.println("WiFi lost, reconnecting...");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
  } else {
    server.handleClient();

    // Dead-man switch: stop if commands stop arriving.
    if (DEADMAN_MS > 0 && currentAction != "stop" &&
        millis() - lastCmdMs > DEADMAN_MS) {
      Serial.println("Dead-man timeout -> stop");
      moveRobot("stop", 0);
    }
  }
}
