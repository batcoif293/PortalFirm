// Shared by the portal and every program. Put a copy in each sketch folder.
#pragma once
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266HTTPUpdateServer.h>
#include <LittleFS.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <SPI.h>

// ---- CHANGE THESE ----
const char* WIFI_SSID = "Bond. James Bond.";   // 2.4 GHz only
const char* WIFI_PASS = "Classic1";                    // <- your Wi-Fi password
const char* UPDATE_USER = "admin";
const char* UPDATE_PASS = "spin2win";
// ----------------------

Adafruit_ST7789 tft(-1, 0, 2);
ESP8266WebServer server(80);
ESP8266HTTPUpdateServer updater;

struct Boot { uint32_t magic, count; } boot;
void saveBoot() { ESP.rtcUserMemoryWrite(64, (uint32_t*)&boot, sizeof(boot)); }

bool auth() {
  if (server.authenticate(UPDATE_USER, UPDATE_PASS)) return true;
  server.requestAuthentication();
  return false;
}

// copies a stored .bin over the running firmware, then reboots
bool install(const String& path) {
  File f = LittleFS.open(path, "r");
  if (!f || !Update.begin(f.size())) return false;
  if (Update.writeStream(f) != f.size() || !Update.end()) return false;
  boot.count = 0;
  saveBoot();
  return true;
}

void startScreen() {
  pinMode(5, OUTPUT);
  digitalWrite(5, LOW);                 // backlight on
  tft.init(240, 240, SPI_MODE3);
  tft.setSPISpeed(40000000);
  tft.setRotation(2);
  tft.setTextWrap(false);
  tft.fillScreen(ST77XX_BLACK);
}

void startNetwork(const char* apName) {
  WiFi.mode(WIFI_STA);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  for (int i = 0; i < 80 && WiFi.status() != WL_CONNECTED; i++) delay(250);
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(apName);                // then visit 192.168.4.1
  }
  updater.setup(&server, "/update", UPDATE_USER, UPDATE_PASS);
}

String myIP() {
  return (WiFi.status() == WL_CONNECTED ? WiFi.localIP() : WiFi.softAPIP()).toString();
}

// Programs call this first in setup(). It adds /portal and crash recovery.
void programBegin() {
  ESP.rtcUserMemoryRead(64, (uint32_t*)&boot, sizeof(boot));
  if (boot.magic != 0x5B1A2B3C) boot = {0x5B1A2B3C, 0};
  boot.count++;
  saveBoot();
  LittleFS.begin();
  if (boot.count > 3 && install("/portal.bin")) ESP.restart();   // keeps crashing

  startNetwork("SmallTV-Program");
  server.on("/portal", []() {
    if (!auth()) return;
    if (!install("/portal.bin")) return server.send(500, "text/plain", "No portal saved. Use /update");
    server.send(200, "text/html", "<meta http-equiv=refresh content='20;url=/'>Returning to portal...");
    delay(500);
    ESP.restart();
  });
  server.begin();
}

// Programs call this often
void programTick() {
  server.handleClient();
  if (boot.count && millis() > 30000) { boot.count = 0; saveBoot(); }
}
