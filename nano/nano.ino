// Nano payment roulette, run from the SmallTV portal
#include "portal.h"
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <ArduinoJson.h>

const char* NANO_ADDR = "nano_3bqackgfopzc55oweehf1pf7tnfky3ouaopmrhncim7b7qfz4uu9pds1ww1s";

const unsigned long CHECK_EVERY = 2500;
BearSSL::WiFiClientSecure client;
BearSSL::Session session;
HTTPClient http;

String lastTotal = "";
unsigned long nextCheck = 0;
int pending = -2;                              // -2 none, -1 random, 0..9 forced

// waits without freezing the web page
void wait(unsigned long ms) {
  unsigned long start = millis();
  do { programTick(); delay(2); } while (millis() - start < ms);
}

// ---------- drawing ----------
uint16_t rainbow(uint8_t h) {
  if (h < 85)  return tft.color565(255 - h * 3, h * 3, 0);
  if (h < 170) { h -= 85; return tft.color565(0, 255 - h * 3, h * 3); }
  h -= 170;    return tft.color565(h * 3, 0, 255 - h * 3);
}

void centre(const String& s, int y, int size, uint16_t colour, uint16_t bg = ST77XX_BLACK) {
  tft.setTextSize(size);
  tft.setTextColor(colour, bg);
  tft.setCursor(max(0, (240 - (int)s.length() * 6 * size) / 2), y);
  tft.print(s);
}

// ---------- roulette ----------
void roulette() {
  const int N = 20;
  int pos = ESP.random() % N;
  int steps = 40 + ESP.random() % N;
  tft.fillScreen(ST77XX_BLACK);
  for (int i = 0; i < N; i++) {
    float a = i * TWO_PI / N;
    tft.fillCircle(120 + 100 * cos(a), 120 + 100 * sin(a), 12, i % 2 ? 0xA000 : 0x4208);
  }
  centre("SPIN!", 108, 4, ST77XX_YELLOW);
  int oldX = -100, oldY = -100;
  uint16_t oldColour = 0;
  for (int i = 0; i <= steps; i++) {
    int p = (pos + i) % N;
    float a = p * TWO_PI / N;
    int x = 120 + 100 * cos(a), y = 120 + 100 * sin(a);
    if (oldX > -100) tft.fillCircle(oldX, oldY, 12, oldColour);
    tft.fillCircle(x, y, 12, ST77XX_WHITE);
    oldX = x; oldY = y; oldColour = p % 2 ? 0xA000 : 0x4208;
    wait(20 + 200L * i * i / ((long)steps * steps));
  }
  for (int i = 0; i < 6; i++) {
    tft.fillCircle(oldX, oldY, 12, i % 2 ? ST77XX_WHITE : ST77XX_YELLOW);
    wait(180);
  }
}

// ---------- effects ----------
void face(bool wink) {
  tft.fillCircle(120, 120, 90, ST77XX_YELLOW);
  tft.fillCircle(90, 95, 12, ST77XX_BLACK);
  if (wink) tft.fillRect(135, 93, 32, 7, ST77XX_BLACK);
  else tft.fillCircle(150, 95, 12, ST77XX_BLACK);
  tft.fillCircle(120, 140, 40, ST77XX_BLACK);
  tft.fillRect(75, 95 + 15, 90, 30, ST77XX_YELLOW);
}

void heart(int r, uint16_t c) {
  tft.fillCircle(120 - r, 100, r, c);
  tft.fillCircle(120 + r, 100, r, c);
  tft.fillTriangle(120 - 2 * r, 100 + r / 3, 120 + 2 * r, 100 + r / 3, 120, 100 + r * 5 / 2, c);
}

void sparkle(int n) {
  for (int i = 0; i < n; i++) {
    tft.fillCircle(ESP.random() % 240, ESP.random() % 240, 2 + ESP.random() % 5, rainbow(ESP.random()));
    wait(15);
  }
}

void rings(int times) {
  tft.fillScreen(ST77XX_BLACK);
  for (int t = 0; t < times; t++)
    for (int r = 10; r < 170; r += 10) {
      tft.drawCircle(120, 120, r, rainbow(r + t * 50));
      tft.drawCircle(120, 120, r + 1, rainbow(r + t * 50));
      wait(20);
    }
}

void fireworks(int count) {
  tft.fillScreen(ST77XX_BLACK);
  for (int n = 0; n < count; n++) {
    int x = 50 + ESP.random() % 140, y = 50 + ESP.random() % 90;
    for (int ry = 239; ry > y; ry -= 12) {
      tft.fillCircle(x, ry, 3, ST77XX_WHITE);
      wait(15);
      tft.fillCircle(x, ry, 3, ST77XX_BLACK);
    }
    uint16_t c = rainbow(ESP.random());
    for (int d = 10; d <= 70; d += 6) {
      for (int k = 0; k < 14; k++) {
        float a = k * TWO_PI / 14;
        tft.fillCircle(x + d * cos(a), y + d * sin(a), 3, c);
      }
      wait(35);
    }
  }
}

void stockChart() {
  const int h[12] = {20,45,40,70,55,95,85,125,110,160,185,220};
  tft.fillScreen(ST77XX_BLACK);
  for (int i = 0; i < 12; i++) {
    tft.fillRect(i * 20 + 2, 240 - h[i], 16, h[i], ST77XX_GREEN);
    wait(150);
  }
  centre("TO THE MOON", 10, 3, ST77XX_WHITE);
  wait(1200);
}

// ---------- ranks ----------
void banner(const String& s, uint16_t colour) {
  tft.fillScreen(colour);
  centre(s, 108, 3, ST77XX_BLACK, colour);
  wait(1200);
  tft.fillScreen(ST77XX_BLACK);
}

void common() {
  for (int i = 0; i < 3; i++) { face(false); wait(500); face(true); wait(250); }
}

void uncommon() {
  for (int i = 0; i < 5; i++) {
    heart(45, ST77XX_RED); wait(250);
    tft.fillScreen(ST77XX_BLACK);
    heart(25, ST77XX_MAGENTA); wait(150);
    tft.fillScreen(ST77XX_BLACK);
  }
  sparkle(80);
}

void rare() {
  rings(2);
  fireworks(3);
}

void legendary() {
  for (int i = 0; i < 16; i++) { tft.fillScreen(rainbow(i * 48)); wait(70); }
  rings(3);
  stockChart();
  fireworks(5);
  sparkle(150);
  for (int i = 0; i < 24; i++) {
    centre("JACKPOT!", 100, 5, rainbow(i * 30));
    wait(120);
  }
}

// ---------- payments ----------
void idle() {
  tft.fillScreen(ST77XX_BLACK);
  centre("SPIN", 40, 7, ST77XX_WHITE);
  centre("2 WIN!!", 110, 5, ST77XX_WHITE);
  centre(myIP(), 220, 1, 0x7BEF);
}

void spin(const String& xno, int forced) {
  int roll = forced >= 0 ? forced : ESP.random() % 10;
  roulette();
  if (roll < 4)      { banner("COMMON", ST77XX_WHITE);        common(); }
  else if (roll < 7) { banner("UNCOMMON", ST77XX_GREEN);      uncommon(); }
  else if (roll < 9) { banner("RARE!", ST77XX_CYAN);          rare(); }
  else               { banner("LEGENDARY!!!", ST77XX_YELLOW); legendary(); }

  tft.fillScreen(ST77XX_BLACK);
  int size = constrain(240 / (6 * ((int)xno.length() + 1)), 2, 6);
  centre("+" + xno, 85, size, ST77XX_GREEN);
  centre("XNO", 150, 4, ST77XX_WHITE);
  wait(4000);
  idle();
}

// Nano "raw" numbers are too big for normal maths, so work on the digits
String pad(String s) {
  while (s.length() < 40) s = "0" + s;
  return s;
}

String addRaw(String a, String b) {
  a = pad(a); b = pad(b);
  int carry = 0;
  for (int i = 39; i >= 0; i--) {
    int d = (a[i] - '0') + (b[i] - '0') + carry;
    a.setCharAt(i, '0' + d % 10);
    carry = d / 10;
  }
  return a;
}

String subRaw(String a, String b) {   // a must be bigger than b
  int borrow = 0;
  for (int i = 39; i >= 0; i--) {
    int d = (a[i] - '0') - (b[i] - '0') - borrow;
    borrow = d < 0;
    if (d < 0) d += 10;
    a.setCharAt(i, '0' + d);
  }
  return a;
}

String rawToXno(const String& raw) {   // 1 XNO = 10^30 raw
  String whole = raw.substring(0, 10);
  while (whole.length() > 1 && whole[0] == '0') whole.remove(0, 1);
  String frac = raw.substring(10, 16);
  while (frac.endsWith("0")) frac.remove(frac.length() - 1);
  if (whole == "0" && frac.length() == 0) return "<0.000001";
  return frac.length() ? whole + "." + frac : whole;
}

bool checkBalance() {
  if (!http.begin(client, "https://nanoslo.0x.no/proxy")) return false;
  http.addHeader("Content-Type", "application/json");
  String body = String("{\"action\":\"account_balance\",\"account\":\"") + NANO_ADDR + "\"}";
  int code = http.POST(body);
  String reply = code > 0 ? http.getString() : "";
  http.end();

  JsonDocument doc;
  if (code != 200 || deserializeJson(doc, reply) || doc["balance"].isNull()) return false;

  String total = addRaw(doc["balance"].as<String>(), doc["receivable"] | (doc["pending"] | "0"));
  String previous = lastTotal;
  lastTotal = total;
  if (previous != "" && total > previous) spin(rawToXno(subRaw(total, previous)), -1);
  return true;
}

void setup() {
  programBegin();
  server.on("/", []() {
    if (!auth()) return;
    server.send(200, "text/html",
      "<meta name=viewport content='width=device-width'><body style='font:18px system-ui;text-align:center'>"
      "<h2>Nano roulette</h2><p><a href='/spin'>Test random</a><p><a href='/spin?rank=1'>Common</a> "
      "<a href='/spin?rank=2'>Uncommon</a> <a href='/spin?rank=3'>Rare</a> "
      "<a href='/spin?rank=4'>Legendary</a><p><a href='/portal'>Back to portal</a>");
  });
  server.on("/spin", []() {
    if (!auth()) return;
    const int forced[4] = {0, 4, 7, 9};
    int r = server.arg("rank").toInt();
    pending = (r >= 1 && r <= 4) ? forced[r - 1] : -1;
    server.sendHeader("Location", "/");
    server.send(303);
  });
  startScreen();
  client.setInsecure();
  client.setSession(&session);
  http.setReuse(true);
  http.setTimeout(5000);
  idle();
}

void loop() {
  programTick();
  if (pending != -2) {
    int p = pending;
    pending = -2;
    spin("1.2345", p);
  }
  if (WiFi.status() == WL_CONNECTED && millis() >= nextCheck) {
    bool ok = checkBalance();
    nextCheck = millis() + (ok ? CHECK_EVERY : 15000);
  }
}
