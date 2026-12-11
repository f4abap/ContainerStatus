#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include "Adafruit_SHT31.h"
#include "config.h"

Adafruit_SHT31 sht31 = Adafruit_SHT31();

void sendToInflux(float temp, float hum) {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClient client;
  HTTPClient http;
  http.begin(client, INFLUX_WRITE_URL);
  http.addHeader("Authorization", String("Token ") + INFLUX_TOKEN);
  http.addHeader("Content-Type", "text/plain; charset=utf-8");

  String lineProtocol = "outdoor,location=garten temperature=" + String(temp, 2) + ",humidity=" + String(hum, 2);
  int httpCode = http.POST(lineProtocol);
  Serial.printf("[InfluxDB] HTTP Status: %d\n", httpCode);
  http.end();
}

void measureAndSend() {
  float t = sht31.readTemperature();
  float h = sht31.readHumidity();

  if (isnan(t) || isnan(h)) {
    Serial.println("[SHT31] Lesefehler!");
    return;
  }

  Serial.printf("[SHT31] Temp: %.2f C | Hum: %.2f %%\n", t, h);
  sendToInflux(t, h);
}

void setup() {
  Serial.begin(115200);
  if (TEST_MODUS) delay(1500);

  Wire.begin(8, 9);
  if (!sht31.begin(0x44)) {
    Serial.println("[SHT31] Sensor auf 0x44 nicht gefunden!");
    if (TEST_MODUS) {
      while (1) delay(1000);
    }
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int retries = 0;
  while (WiFi.status() != WL_CONNECTED && retries < 30) {
    delay(300);
    retries++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    measureAndSend();
  }

  if (!TEST_MODUS) {
    Serial.flush();
    WiFi.disconnect(true);
    esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_MINUTES * 60ULL * 1000000ULL);
    esp_deep_sleep_start();
  }
}

void loop() {
  delay(10000);
  measureAndSend();
}
