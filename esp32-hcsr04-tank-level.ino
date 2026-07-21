/*
 * ESP32 Ultrasonic Water-Tank Level -> MQTT
 * -----------------------------------------
 * Measures the distance to a water surface with an HC-SR04 ultrasonic
 * sensor, converts that distance into a 0-100% tank level using two
 * calibrated endpoints (empty / full), and publishes the result to MQTT
 * as a JSON payload every 30s.
 *
 * Ultrasonic readings are noisy (foam, ripples, stray echoes), so each
 * measurement is a MEDIAN of several pings - the single most useful trick
 * for getting a stable level out of a cheap HC-SR04.
 *
 * Required libraries (install via Library Manager):
 *   - "NewPing" by Tim Eckel
 *   - "PubSubClient" by Nick O'Leary
 *
 * Wiring (HC-SR04 is a 5V sensor):
 *   HC-SR04 VCC  -> ESP32 5V (VIN)
 *   HC-SR04 GND  -> ESP32 GND
 *   HC-SR04 TRIG -> ESP32 GPIO5
 *   HC-SR04 ECHO -> ESP32 GPIO18  *** via a voltage divider ***
 *
 *   ECHO idles at 5V, but ESP32 GPIOs are 3.3V only. Drop it with a
 *   divider:  ECHO --[1k]--+--[2k]-- GND, tap the junction to GPIO18.
 *   (Or any ~1:2 ratio, e.g. 1k/2k, that lands near 3.3V.)
 *
 * Calibration (do this once for YOUR tank):
 *   1. Flash, open Serial Monitor at 115200, watch the "dist_cm" value.
 *   2. With the tank EMPTY, note the distance sensor->bottom  (TANK_EMPTY_CM).
 *   3. With the tank FULL, note the distance sensor->surface  (TANK_FULL_CM).
 *      EMPTY is the LARGER distance; FULL is the SMALLER distance.
 *   4. Put both numbers in config.h.
 *
 * Setup:
 *   1. Copy config.h.example to config.h
 *   2. Fill in WiFi + MQTT broker + your tank calibration values.
 *   3. Flash. Open Serial Monitor at 115200.
 *
 * Sample MQTT payload:
 *   {"level_pct":73.4,"dist_cm":58,"uptime_s":120}
 *
 * (c) 2026 Fluidwire. Released under the MIT License.
 * https://github.com/fluidwire
 */

#include <WiFi.h>
#include <PubSubClient.h>
#include <NewPing.h>
#include "config.h"

const uint32_t PUBLISH_INTERVAL_MS = 30 * 1000UL;
const uint8_t  TRIG_PIN            = 5;
const uint8_t  ECHO_PIN            = 18;
const uint16_t MAX_DISTANCE_CM     = 400;   // HC-SR04 practical ceiling
const uint8_t  PING_SAMPLES        = 7;     // pings per median measurement

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
NewPing sonar(TRIG_PIN, ECHO_PIN, MAX_DISTANCE_CM);

// Median of several pings, in cm. Returns 0 when nothing echoes back
// (out of range / no target), which we treat as "no reading".
int readDistanceCm() {
  unsigned long us = sonar.ping_median(PING_SAMPLES);
  return (int)NewPing::convert_cm(us);
}

// Map a distance to 0-100% tank level.
// EMPTY (far) -> 0%, FULL (near) -> 100%. Clamped to [0,100].
float distanceToLevel(int distCm) {
  float pct = (float)(TANK_EMPTY_CM - distCm) * 100.0f /
              (float)(TANK_EMPTY_CM - TANK_FULL_CM);
  if (pct < 0.0f)   pct = 0.0f;
  if (pct > 100.0f) pct = 100.0f;
  return pct;
}

void connectWiFi() {
  Serial.print(F("[wifi] connecting to "));
  Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print('.');
  }
  Serial.println();
  Serial.print(F("[wifi] IP: "));
  Serial.println(WiFi.localIP());
}

void connectMQTT() {
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  while (!mqtt.connected()) {
    Serial.print(F("[mqtt] connecting... "));
    bool ok = strlen(MQTT_USER) > 0
      ? mqtt.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD)
      : mqtt.connect(MQTT_CLIENT_ID);
    if (ok) {
      Serial.println(F("ok"));
    } else {
      Serial.print(F("failed state="));
      Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  connectWiFi();
}

void loop() {
  static uint32_t lastPublish = 0;

  if (!mqtt.connected()) connectMQTT();
  mqtt.loop();

  uint32_t now = millis();
  if (now - lastPublish >= PUBLISH_INTERVAL_MS || lastPublish == 0) {
    int dist = readDistanceCm();

    if (dist == 0) {
      // No echo: out of range or wiring issue. Report and skip this cycle.
      Serial.println(F("[hcsr04] no echo (out of range?) - skipping"));
    } else {
      float pct = distanceToLevel(dist);

      char buf[128];
      int n = snprintf(buf, sizeof(buf),
        "{\"level_pct\":%.1f,\"dist_cm\":%d,\"uptime_s\":%lu}",
        pct, dist, (unsigned long)(now / 1000UL));

      Serial.print(F("[mqtt] "));
      Serial.println(buf);
      mqtt.publish(MQTT_TOPIC, buf, (unsigned int)n);
    }

    lastPublish = now;
  }

  delay(50);
}
