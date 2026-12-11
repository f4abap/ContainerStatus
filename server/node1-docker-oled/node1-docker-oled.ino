#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <ESP8266HTTPClient.h>
#elif defined(ESP32)
  #include <WiFi.h>
  #include <HTTPClient.h>
#endif

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config.h"

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

struct ContainerInfo {
  String name;
  String status;
  int cpu;
  int ramMB;
};

ContainerInfo containers[30];
int containerCount = 0;
int currentIndex = 0;
bool hasDisplay = false;

unsigned long lastFetch = 0;
unsigned long lastSlide = 0;

int findOrCreateContainer(ContainerInfo* list, int& count, const String& name) {
  for (int i = 0; i < count; i++) {
    if (list[i].name == name) return i;
  }
  if (count < 30) {
    list[count].name = name;
    list[count].status = "unknown";
    list[count].cpu = 0;
    list[count].ramMB = 0;
    return count++;
  }
  return -1;
}

String formatRam(int mb) {
  if (mb >= 1024) {
    return String(mb / 1024.0, 1) + "G";
  }
  return String(mb) + "M";
}

void fetchContainers() {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClient client;
  HTTPClient http;
  http.begin(client, INFLUX_URL);
  http.addHeader("Authorization", String("Token ") + INFLUX_TOKEN);
  http.addHeader("Content-Type", "application/vnd.flux");
  http.addHeader("Accept", "application/csv");

  String fluxQuery =
    "from(bucket: \"" + String(INFLUX_BUCKET) + "\") "
    "|> range(start: -5m) "
    "|> filter(fn: (r) => "
    "(r._measurement == \"docker_container_status\" and (r._field == \"container_status\" or r._field == \"state\")) or "
    "(r._measurement == \"docker_container_cpu\" and r._field == \"usage_percent\") or "
    "(r._measurement == \"docker_container_mem\" and r._field == \"usage\")) "
    "|> last() "
    "|> keep(columns: [\"container_name\", \"_measurement\", \"_field\", \"_value\"])";

  int httpCode = http.POST(fluxQuery);

  if (httpCode == 200) {
    String payload = http.getString();
    ContainerInfo tempList[30];
    int tempCount = 0;

    int colName = -1, colMeas = -1, colField = -1, colVal = -1;
    int start = 0;

    while (start < payload.length()) {
      int end = payload.indexOf('\n', start);
      if (end == -1) end = payload.length();
      String line = payload.substring(start, end);
      line.trim();
      start = end + 1;

      if (line.length() == 0 || line.startsWith("#")) continue;

      String cols[12];
      int cIdx = 0;
      int pStart = 0;
      while (pStart <= line.length() && cIdx < 12) {
        int comma = line.indexOf(',', pStart);
        if (comma == -1) comma = line.length();
        cols[cIdx++] = line.substring(pStart, comma);
        pStart = comma + 1;
      }

      if (cIdx > 1 && cols[1] == "result") {
        colName = -1; colMeas = -1; colField = -1; colVal = -1;
      }

      if (colName == -1) {
        for (int i = 0; i < cIdx; i++) {
          if (cols[i] == "container_name") colName  = i;
          if (cols[i] == "_measurement")   colMeas  = i;
          if (cols[i] == "_field")         colField = i;
          if (cols[i] == "_value")         colVal   = i;
        }
        continue;
      }

      if (colName >= 0 && colMeas >= 0 && colField >= 0 && colVal >= 0 &&
          cIdx > max(max(colName, colMeas), max(colField, colVal))) {
        String cName = cols[colName];
        if (cName.length() == 0) continue;

        int idx = findOrCreateContainer(tempList, tempCount, cName);
        if (idx >= 0) {
          String meas  = cols[colMeas];
          String field = cols[colField];
          String val   = cols[colVal];

          if (meas == "docker_container_status") {
            tempList[idx].status = val;
          } else if (meas == "docker_container_cpu" && field == "usage_percent") {
            tempList[idx].cpu = round(val.toFloat());
            if (tempList[idx].status == "unknown") tempList[idx].status = "running";
          } else if (meas == "docker_container_mem" && field == "usage") {
            tempList[idx].ramMB = round(val.toDouble() / 1048576.0);
          }
        }
      }
    }

    if (tempCount > 0) {
      for (int i = 0; i < tempCount; i++) {
        containers[i] = tempList[i];
      }
      containerCount = tempCount;
      if (currentIndex >= containerCount) currentIndex = 0;
    }
  }
  http.end();
}

void drawScreen() {
  if (containerCount == 0) {
    if (hasDisplay) {
      display.clearDisplay();
      display.setTextColor(SSD1306_WHITE);
      display.setTextSize(1);
      display.setCursor(0, 20);
      display.println("Warte auf Daten");
      display.println("von InfluxDB...");
      display.display();
    }
    return;
  }

  ContainerInfo c = containers[currentIndex];
  String ramStr = formatRam(c.ramMB);

  Serial.printf("[OLED %d/%d] %-18s | Status: %-8s | CPU: %2d%% | RAM: %s\n",
                currentIndex + 1, containerCount, c.name.c_str(), c.status.c_str(), c.cpu, ramStr.c_str());

  if (!hasDisplay) return;

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("CPU:" + String(c.cpu) + "% RAM:" + ramStr);

  String counter = String(currentIndex + 1) + "/" + String(containerCount);
  display.setCursor(128 - (counter.length() * 6), 0);
  display.print(counter);
  display.drawLine(0, 10, 128, 10, SSD1306_WHITE);

  String dispName = c.name;
  if (dispName.length() <= 10) {
    display.setTextSize(2);
    display.setCursor(0, 20);
  } else {
    display.setTextSize(1);
    display.setCursor(0, 24);
    if (dispName.length() > 21) dispName = dispName.substring(0, 20) + ".";
  }
  display.print(dispName);

  String st = c.status;
  st.toUpperCase();
  if (c.status == "running") {
    display.fillRect(0, 48, 128, 16, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setTextSize(1);
    display.setCursor(43, 52);
    display.print("RUNNING");
  } else {
    display.drawRect(0, 48, 128, 16, SSD1306_WHITE);
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(10, 52);
    display.print("! " + st);
  }

  display.display();
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  #if defined(ESP32)
    Wire.begin(8, 9);
  #else
    Wire.begin();
  #endif

  if (display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    hasDisplay = true;
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 24);
    display.println("Verbinde WLAN...");
    display.display();
  }

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
  }

  fetchContainers();
  lastFetch = millis();
  drawScreen();
  lastSlide = millis();
}

void loop() {
  unsigned long now = millis();

  if (now - lastFetch >= FETCH_INTERVAL) {
    fetchContainers();
    lastFetch = now;
  }

  if (now - lastSlide >= SLIDE_INTERVAL) {
    if (containerCount > 0) {
      currentIndex = (currentIndex + 1) % containerCount;
    }
    drawScreen();
    lastSlide = now;
  }
}
