# ESP32-C3 Homelab & Solar Weather Monitor (InfluxDB v2)

Dieses Projekt besteht aus zwei kompakten IoT-Knoten auf Basis des **ESP32-C3 SuperMini**, die ohne zusätzliche Middleware (wie Home Assistant) direkt mit einer lokalen **InfluxDB v2** kommunizieren:

1. **Docker Status Monitor (0,96" I²C OLED):** Fragt regelmäßig den Status sowie CPU- und RAM-Verbrauch aller laufenden Docker-Container (über Telegraf) aus der InfluxDB ab und blättert diese übersichtlich auf einem 128×64 OLED-Display durch.
2. **Solar-Außensensor (SHT31-D):** Misst im Deep-Sleep-Intervall Außentemperatur und Luftfeuchtigkeit, wird über ein 80-mm-Solarpanel und einen Akku autark versorgt und schreibt die Messwerte direkt per HTTP Line Protocol in die InfluxDB (z. B. zur Weiterverwendung auf einem EVCC-Statusdisplay).

---

## 📋 Inhaltsverzeichnis
- [Hardware & Einkaufsliste](#-hardware--einkaufsliste)
- [3D-Druck-Gehäuse](#-3d-druck-gehäuse)
- [Server-Setup (Telegraf & InfluxDB v2)](#-server-setup-telegraf--influxdb-v2)
- [Verkabelung (Pinout)](#-verkabelung-pinout)
- [Software & Installation (Arduino IDE)](#-software--installation-arduino-ide)
- [Credits, Lizenzen & Erwähnungen](#-credits-lizenzen--erwähnungen)

---

## 🛠️ Hardware & Einkaufsliste

### Gemeinsame Basis
* **Mikrocontroller:** ESP32-C3 SuperMini
* **Verbindung:** Dupont-Jumperkabel (Buchse-Buchse)

### Node 1: Docker Status Monitor
* **Display:** 0,96" I²C OLED Display (128×64 Pixel, SSD1306-Controller, 3,3 V)

### Node 2: Solar-Außensensor
* **Sensor:** Sensirion SHT31-D Breakout Board (Temperatur & Luftfeuchtigkeit, I²C)
* **Solar-Laderegler:** DFRobot Solar Power Manager 5V (SKU: `DFR0559`, MPPT)
* **Solarpanel:** Rundes 80 mm Solarmodul (5 V / 6 V, Epoxidharz)
* **Akku:** 3,7 V Li-Ion (z. B. 18650 oder kompakter LiPo mit JST-PH 2.0 Stecker – *Polung vor dem Einstecken prüfen!*)
* **Wetterschutz:** Kontakt Chemie Plastik 70 Schutzlack (für die ESP-Platine, Sensoröffnung beim Sprühen abkleben)

---

## 🖨️ 3D-Druck-Gehäuse
* **Außensensor (Wetterhütte / Stevenson Screen):** [Stevenson screen von Teunderbolt auf Printables](https://printables.com) (ausgelegt für runde 80-mm-Solarpanels oben auf dem Deckel).
* **Druck-Empfehlung:** Unbedingt in **weißem PETG oder ASA** drucken (PLA verformt sich in der Sommersonne; dunkle Farben verfälschen die Temperaturmessung).

---

## 🖥️ Server-Setup (Telegraf & InfluxDB v2)

Damit der Docker-Monitor die Container-Daten auslesen kann, sammelt **Telegraf** die Metriken vom Docker-Socket und schreibt sie in ein bestehendes **InfluxDB v2 Bucket**.

### 1. InfluxDB v2 vorbereiten
1. In der InfluxDB-Weboberfläche (`http://<SERVER-IP>:8086`) unter **Load Data → Buckets** sicherstellen, dass ein Ziel-Bucket (z. B. `monitoring`) existiert.
2. Unter **Load Data → API Tokens** einen Token mit **Read- und Write-Rechten** für dieses Bucket generieren.

### 2. Telegraf per Docker Compose starten (z. B. über Arcane oder Portainer)
> **Hinweis zu Telegraf v1.38+:** Da neuere Telegraf-Versionen striktes Umgebungsvariablen-Parsing aktivieren (was bei `$`-Zeichen in Tokens zu Startfehlern führt) und die alten Docker-Felder `perdevice`/`total` entfernt wurden, wird Telegraf direkt mit `--non-strict-env-handling` gestartet:

```yaml
services:
  telegraf:
    image: telegraf:latest
    container_name: telegraf
    restart: unless-stopped
    user: root
    entrypoint: ["/usr/bin/telegraf"]
    command: ["--config", "/etc/telegraf/telegraf.conf", "--non-strict-env-handling"]
    volumes:
      - /var/run/docker.sock:/var/run/docker.sock:ro
    configs:
      - source: telegraf_conf
        target: /etc/telegraf/telegraf.conf

configs:
  telegraf_conf:
    content: |
      [agent]
        interval = "30s"
        round_interval = true
        flush_interval = "30s"

      [[inputs.docker]]
        endpoint = "unix:///var/run/docker.sock"
        gather_services = false
        source_tag = false
        timeout = "5s"

      [[outputs.influxdb_v2]]
        urls = ["http://<DEINE_SERVER_IP>:8086"]
        token = "<DEIN_INFLUXDB_TOKEN>"
        organization = "<DEINE_ORG>"
        bucket = "<DEIN_BUCKET>"
```

---

## 🔌 Verkabelung (Pinout)

### Node 1: ESP32-C3 SuperMini ↔ 0,96" OLED (I²C)
*(Hinweis: Bei vielen blauen 0,96"-OLED-Modulen ist die Pin-Reihenfolge `GND - VCC - SCL - SDA` – bitte vor dem Anschließen auf den Platinenaufdruck achten!)*

| OLED Pin | ESP32-C3 SuperMini Pin | Position (USB-C links, Antenne rechts) |
| :--- | :--- | :--- |
| **GND** | `GND` | Obere Reihe, 2. Pin von links |
| **VCC** | `3V3` | Obere Reihe, 3. Pin von links |
| **SDA** | `GPIO 8` (Aufdruck `8`) | Untere Reihe, 4. Pin von links |
| **SCL** | `GPIO 9` (Aufdruck `9`) | Untere Reihe, 5. Pin von links |

### Node 2: ESP32-C3 SuperMini ↔ SHT31-D & Solar Manager
* **SHT31-D → ESP32-C3:** `VIN` → `3V3`, `GND` → `GND`, `SDA` → `GPIO 8`, `SCL` → `GPIO 9`
* **Solar & Akku → DFRobot DFR0559:**
  * 80 mm Solarpanel (`+` / `-`) → Schraubklemme `SOLAR IN`
  * Akku → `BAT` (JST-PH 2.0)
  * DFRobot `5V` / `GND` (oder USB-Out) → ESP32-C3 `5V` / `GND` (oder USB-C)

---

## 💻 Software & Installation (Arduino IDE)

### 1. Board-Einstellungen (wichtig für ESP32-C3!)
* **Board:** `ESP32C3 Dev Module` (oder `Nologo ESP32C3 Super Mini`)
* **USB CDC On Boot:** **`Enabled`** *(zwingend erforderlich für Ausgaben im Seriellen Monitor bei `115200 Baud`)*

### 2. Benötigte Bibliotheken (Library Manager)
* Für Node 1 (OLED): `Adafruit SSD1306` + `Adafruit GFX Library`
* Für Node 2 (Sensor): `Adafruit SHT31 Library` + `Adafruit BusIO`

### 3. Konfiguration im Sketch
Vor dem Flashen in den jeweiligen `.ino`-Dateien anpassen:
* `WIFI_SSID` & `WIFI_PASSWORD`
* `INFLUX_URL` / `INFLUX_WRITE_URL`, `INFLUX_TOKEN`, `INFLUX_BUCKET`
* Beim Solar-Außensensor nach dem Schreibtisch-Test `TEST_MODUS = false` setzen, um den stromsparenden Deep-Sleep zu aktivieren.

---

## 📄 Credits, Lizenzen & Erwähnungen

Dieses Projekt nutzt folgende Open-Source-Software, Bibliotheken und Community-Designs:

* **Verwendete Arduino-Bibliotheken (Adafruit Industries):**
  * [Adafruit_SSD1306](https://github.com) & [Adafruit-GFX-Library](https://github.com) (BSD-Lizenz)
  * [Adafruit_SHT31](https://github.com) (BSD-Lizenz)
* **Server-Komponenten:**
  * [InfluxDB](https://github.com) & [Telegraf](https://github.com) von InfluxData (MIT-Lizenz)
  * Inspiriert durch die Integration mit [evcc](https://github.com) (MIT-Lizenz)
* **3D-Druck-Modell:**
  * *Stevenson Screen* Design von **Teunderbolt** auf [Printables (#270827)](https://printables.com) – bitte beachte die jeweilige Creative-Commons-Lizenz des Designers beim Teilen oder Remixes von STL-Dateien.
* **Eigener Code:**
  * Freigegeben unter der **MIT-Lizenz** – frei nutzbar, anpassbar und erweiterbar.
