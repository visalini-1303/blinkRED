/*
 * BLINK TO SPEAK - ESP32 firmware (v3, finds the sensor pin itself)
 * ------------------------------------------------------------
 * Wiring:
 *   IR sensor VCC -> 3.3V   |  GND -> GND  |  OUT -> GPIO 27
 *   Resistor: ESP32 GND <-> GPIO 23 (unused pin; harmless)
 *
 * Blink patterns:
 *   2 quick blinks            -> WATER REQUESTED
 *   3 quick blinks            -> ASSISTANCE REQUIRED
 *   1 long blink (1.5 - 5 s)  -> EMERGENCY
 *
 * v2 fixes:
 *  - No fixed "LOW = eye closed" guess. The sensor's resting level
 *    (eye open) is learned automatically, so it works with any IR module.
 *  - Putting on / adjusting the frame no longer causes a false EMERGENCY:
 *    any change that lasts longer than 5 s is treated as the new resting
 *    level ("SENSOR:RECALIBRATED") instead of a blink.
 *  - Every raw sensor change is printed ("SENSOR:...") so you can see
 *    in the Serial Monitor whether the sensor actually sees your blinks.
 *
 * Outputs:
 *   1) Arduino IDE Serial Monitor @ 115200 baud
 *   2) Wi-Fi "BlinkToSpeak" (password Blink@12345) -> http://192.168.4.1
 *   3) Lines starting with "EVENT:" are read by the web dashboard
 */
#include <WiFi.h>
#include <WebServer.h>

const char* AP_SSID = "BlinkToSpeak";
const char* AP_PASS = "Blink@12345";

// The sensor OUT wire may be on GPIO 27 or GPIO 23 - the program finds it itself.
const int PINS[2] = {27, 23};
int pinLast[2];
int IR_PIN = 27;

const unsigned long DEBOUNCE_MS    = 30;    // ignore electrical noise
const unsigned long MIN_BLINK_MS   = 60;    // shorter than this = flicker
const unsigned long LONG_BLINK_MS  = 1500;  // 1.5 s or more = emergency
const unsigned long REBASE_MS      = 5000;  // longer than this = frame moved, recalibrate
const unsigned long PATTERN_GAP_MS = 1200;  // silence that ends a blink pattern
const unsigned long COOLDOWN_MS    = 2000;  // pause after a request
const unsigned long SETTLE_MS      = 3000;  // learn resting level at start-up

WebServer server(80);

int restLevel;                 // sensor level while the eye is OPEN
int lastRaw, stableState;
unsigned long lastChange = 0, awayStart = 0, lastBlinkEnd = 0, cooldownUntil = 0;
bool away = false;             // sensor is away from rest level (eye closed)
bool calibrated = false;
int blinkCount = 0;

String lastEvent = "NONE";
unsigned long lastEventAt = 0;
unsigned long eventId = 0;

void announce(const char* code, const char* label) {
  eventId++;
  lastEvent = code;
  lastEventAt = millis();
  Serial.println();
  Serial.println("********************************");
  Serial.print  ("   "); Serial.println(label);
  Serial.println("********************************");
  Serial.print("EVENT:"); Serial.println(code);
  cooldownUntil = millis() + COOLDOWN_MS;
  blinkCount = 0;
}

void handleRoot() {
  server.send(200, "text/html",
    "<!doctype html><meta name=viewport content='width=device-width'>"
    "<title>Blink to Speak</title><body style='font-family:sans-serif;text-align:center;background:#111;color:#eee'>"
    "<h2>Blink to Speak</h2><div id=s style='font-size:2.5em;margin:40px;padding:30px;border-radius:16px;background:#333'>Waiting...</div>"
    "<p id=t></p><script>"
    "const L={WATER:['WATER REQUESTED','#1d6fd6'],ASSISTANCE:['ASSISTANCE REQUIRED','#d68a1d'],EMERGENCY:['EMERGENCY','#c62828'],NONE:['Waiting...','#333']};"
    "setInterval(async()=>{const r=await fetch('/status');const j=await r.json();const v=L[j.event]||L.NONE;"
    "s.textContent=v[0];s.style.background=v[1];t.textContent=j.event=='NONE'?'':Math.round(j.agoMs/1000)+' s ago';},500);"
    "</script>");
}

void handleStatus() {
  String json = "{\"event\":\"" + lastEvent + "\",\"id\":" + String(eventId) +
                ",\"agoMs\":" + String(millis() - lastEventAt) + "}";
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", json);
}

void setRest(int level, const char* why) {
  restLevel = level;
  away = false;
  blinkCount = 0;
  Serial.print("SENSOR:"); Serial.print(why);
  Serial.print(" (eye-open level = "); Serial.print(level == HIGH ? "HIGH" : "LOW");
  Serial.println(")");
}

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 2; i++) { pinMode(PINS[i], INPUT_PULLDOWN); pinLast[i] = digitalRead(PINS[i]); }
  lastRaw = stableState = digitalRead(IR_PIN);

  Serial.println("\n================================");
  Serial.println("        BLINK TO SPEAK v3");
  Serial.println("================================");

  WiFi.mode(WIFI_AP);
  if (WiFi.softAP(AP_SSID, AP_PASS)) {
    Serial.print("Wi-Fi: "); Serial.print(AP_SSID);
    Serial.print("  Password: "); Serial.println(AP_PASS);
    Serial.print("Open http://"); Serial.println(WiFi.softAPIP());
  } else {
    Serial.println("Wi-Fi creation failed!");
  }
  server.on("/", handleRoot);
  server.on("/status", handleStatus);
  server.begin();

  Serial.println("Wear the frame and keep eyes OPEN for 3 seconds...");
}

void loop() {
  server.handleClient();
  unsigned long now = millis();
  // ---- Find which pin the sensor is really on ----
  for (int i = 0; i < 2; i++) {
    int r = digitalRead(PINS[i]);
    if (r != pinLast[i]) {
      pinLast[i] = r;
      Serial.print("RAW:GPIO"); Serial.print(PINS[i]); Serial.println(r == HIGH ? "=HIGH" : "=LOW");
      if (PINS[i] != IR_PIN) {
        IR_PIN = PINS[i];
        Serial.print("SENSOR:FOUND ON GPIO "); Serial.println(IR_PIN);
        Serial.println("Keep eyes OPEN for 3 seconds...");
        calibrated = false; lastRaw = stableState = r; lastChange = now;
      }
    }
  }
  int raw = digitalRead(IR_PIN);

  if (raw != lastRaw) { lastRaw = raw; lastChange = now; }

  // ---- Start-up calibration: wait until the level is steady for 3 s ----
  if (!calibrated) {
    if (now - lastChange >= SETTLE_MS) {
      stableState = raw;
      setRest(raw, "CALIBRATED");
      calibrated = true;
      Serial.println("2 blinks = WATER | 3 blinks = ASSISTANCE | long blink = EMERGENCY");
      Serial.println("STATUS:READY");
    }
    return;
  }

  // ---- Debounced level change ----
  if (now - lastChange >= DEBOUNCE_MS && raw != stableState) {
    stableState = raw;
    Serial.print("SENSOR:"); Serial.println(raw == HIGH ? "HIGH" : "LOW");

    if (raw != restLevel && !away) {          // eye closed
      away = true;
      awayStart = now;
    } else if (raw == restLevel && away) {    // eye opened again
      away = false;
      unsigned long dur = now - awayStart;
      if (now >= cooldownUntil && dur >= MIN_BLINK_MS) {
        if (dur >= LONG_BLINK_MS) {
          Serial.print("BLINK:LONG:"); Serial.println(dur);
          announce("EMERGENCY", "EMERGENCY - COME NOW!");
        } else {
          blinkCount++;
          lastBlinkEnd = now;
          Serial.print("BLINK:"); Serial.print(blinkCount);
          Serial.print(" ("); Serial.print(dur); Serial.println(" ms)");
        }
      }
    }
  }

  // ---- Stuck away from rest too long: frame moved -> recalibrate ----
  if (away && now - awayStart >= REBASE_MS) {
    setRest(stableState, "RECALIBRATED - frame moved or sensor stuck");
  }

  // ---- Pattern finished ----
  if (blinkCount > 0 && !away && now - lastBlinkEnd > PATTERN_GAP_MS) {
    if (blinkCount == 2)      announce("WATER", "WATER REQUESTED");
    else if (blinkCount == 3) announce("ASSISTANCE", "ASSISTANCE REQUIRED");
    else { Serial.print("Pattern ignored: "); Serial.print(blinkCount); Serial.println(" blink(s)"); blinkCount = 0; }
  }
}
