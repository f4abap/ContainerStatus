#pragma once

const char* WIFI_SSID     = "DEIN_WLAN_NAME";
const char* WIFI_PASSWORD = "DEIN_WLAN_PASSWORT";

const char* INFLUX_URL    = "http://192.168.178";
const char* INFLUX_TOKEN  = "DEIN_INFLUXDB_TOKEN";
const char* INFLUX_BUCKET = "DEIN_BUCKET";

const unsigned long FETCH_INTERVAL = 30000; // Alle 30 Sek. neue Daten abrufen
const unsigned long SLIDE_INTERVAL = 3000;  // Alle 3 Sek. zum naechsten Container wechseln
