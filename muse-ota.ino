#include <WiFi.h>
#include <ArduinoOTA.h>
#include <WebServer.h>
#include <Update.h>
#include "secrets.h"

static const char* FW_VERSION = "0.1.4";
static const char* HOSTNAME = "dan-esp32";

WebServer server(80);

// Onboard blue LED (ESP32-C3 dev boards: GPIO8, active low).
static const int LED_PIN = 8;
static const bool LED_ACTIVE_LOW = true;

static uint32_t ledOffAt = 0;
static int ledBlinksLeft = 0;
static uint32_t ledNextToggle = 0;
static bool ledOn = false;

static void ledWrite(bool on) {
  ledOn = on;
  digitalWrite(LED_PIN, (on != LED_ACTIVE_LOW) ? HIGH : LOW);
}

// Non-blocking blink: n pulses of 90ms on / 90ms off.
static void ledBlink(int n) {
  ledBlinksLeft = n;
  ledWrite(true);
  ledNextToggle = millis() + 90;
}

static void ledService() {
  if (ledBlinksLeft <= 0) return;
  if ((int32_t)(millis() - ledNextToggle) < 0) return;
  if (ledOn) {
    ledWrite(false);
    ledBlinksLeft--;
    ledNextToggle = millis() + 90;
  } else if (ledBlinksLeft > 0) {
    ledWrite(true);
    ledNextToggle = millis() + 90;
  }
}

static bool updateOk = false;
static String updateErr;

void handleRoot() {
  ledBlink(1);
  String body = "dan-esp32 fw=";
  body += FW_VERSION;
  body += " ip=";
  body += WiFi.localIP().toString();
  body += " uptime_s=";
  body += String(millis() / 1000);
  body += "\n";
  server.send(200, "text/plain", body);
}

void handleUpdateUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    updateOk = false;
    updateErr = "";
    if (!server.authenticate("bagel", OTA_PASSWORD)) {
      updateErr = "unauthorized";
      return;
    }
    Serial.printf("Update start: %s\n", up.filename.c_str());
    updateOk = Update.begin(UPDATE_SIZE_UNKNOWN);
    if (!updateOk) updateErr = Update.errorString();
  } else if (up.status == UPLOAD_FILE_WRITE && updateOk) {
    if (Update.write(up.buf, up.currentSize) != up.currentSize) {
      updateOk = false;
      updateErr = Update.errorString();
    }
  } else if (up.status == UPLOAD_FILE_END && updateOk) {
    updateOk = Update.end(true);
    if (!updateOk) updateErr = Update.errorString();
    Serial.printf("Update end: %u bytes, ok=%d\n", up.totalSize, updateOk);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    updateOk = false;
    updateErr = "aborted";
  }
}

void handleUpdateDone() {
  ledBlink(3);
  if (!server.authenticate("bagel", OTA_PASSWORD)) {
    return server.requestAuthentication();
  }
  if (updateOk) {
    server.send(200, "text/plain", "OK rebooting\n");
    delay(250);
    ESP.restart();
  } else {
    server.send(500, "text/plain", "FAIL " + updateErr + "\n");
  }
}

void handleReboot() {
  ledBlink(3);
  if (!server.authenticate("bagel", OTA_PASSWORD)) {
    return server.requestAuthentication();
  }
  server.send(200, "text/plain", "OK rebooting\n");
  delay(250);
  ESP.restart();
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  ledWrite(false);
  Serial.begin(115200);
  delay(500);
  Serial.printf("\n%s fw=%s booting\n", HOSTNAME, FW_VERSION);

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("Connecting to %s", WIFI_SSID);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.printf("\nConnected: %s  IP: %s  FW: %s\n",
                WIFI_SSID, WiFi.localIP().toString().c_str(), FW_VERSION);

  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() { Serial.println("ArduinoOTA start"); });
  ArduinoOTA.onEnd([]() { Serial.println("ArduinoOTA end"); });
  ArduinoOTA.onError([](ota_error_t e) { Serial.printf("ArduinoOTA error %u\n", e); });
  ArduinoOTA.begin();

  server.on("/", HTTP_GET, handleRoot);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
  server.on("/reboot", HTTP_POST, handleReboot);
  server.begin();
  Serial.println("HTTP server started");
}

void loop() {
  ArduinoOTA.handle();
  server.handleClient();
  ledService();

  static uint32_t lastBeat = 0;
  if (millis() - lastBeat >= 5000) {
    lastBeat = millis();
    ledBlink(1);
    Serial.printf("alive fw=%s ip=%s rssi=%d\n",
                  FW_VERSION, WiFi.localIP().toString().c_str(), WiFi.RSSI());
  }

  // Scheduled reboot after 24 hours of uptime.
  if (millis() >= 24UL * 60UL * 60UL * 1000UL) {
    Serial.println("24h uptime reached, rebooting");
    delay(100);
    ESP.restart();
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi lost, reconnecting");
    WiFi.reconnect();
    delay(1000);
  }
}