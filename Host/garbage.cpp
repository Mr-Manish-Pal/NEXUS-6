#include <Arduino.h>
#include <WiFi.h>

#include <WebServer.h>

#include <ArduinoJson.h>

#include <SPI.h>

#include <Adafruit_GFX.h>

#include <Adafruit_ST7735.h>

#include <math.h>

// ================= NETWORK =================

const char* WIFI_SSID = "Manish";

const char* WIFI_PASSWORD = "8888888888";

WebServer server(80);

// ================= TFT DISPLAY ==============

// 1.8-inch SPI TFT, 128x160 (ST7735/ST7735S)

#define TFT_SCK   26

#define TFT_MOSI  27

#define TFT_CS     5

#define TFT_DC    16

#define TFT_RST   17

#define TFT_WIDTH 128

#define TFT_HEIGHT 160

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

bool tftReady = false;

uint8_t tftStage = 0;

unsigned long tftStageStarted = 0;

unsigned long tftFrameAt = 0;

int hostX = TFT_WIDTH;

int hostDirection = -1;

// ================= LOCATIONS ===============

struct Village {

  const char* id;

  const char* name;

  const char* district;

};

Village villages[] = {

  {"maliyana", "Maliyana", "Meerut"},

  {"shamli", "Shamli", "Shamli"},

  {"partapur", "Partapur", "Meerut"},

  {"meerut", "Meerut", "Meerut"},

  {"muzaffarnagar", "Muzaffarnagar", "Muzaffarnagar"},

  {"baghpat", "Baghpat", "Baghpat"},

  {"hapur", "Hapur", "Hapur"},

  {"ghaziabad", "Ghaziabad", "Ghaziabad"},

  {"modinagar", "Modinagar", "Ghaziabad"},

  {"sardhana", "Sardhana", "Meerut"},

  {"kairana", "Kairana", "Shamli"},

  {"kandhla", "Kandhla", "Shamli"},

  {"khatauli", "Khatauli", "Muzaffarnagar"},

  {"sikandrabad", "Sikandrabad", "Bulandshahr"},

  {"bulandshahr", "Bulandshahr", "Bulandshahr"},

  {"hapur_pilkhua", "Pilkhua", "Hapur"},

  {"noida", "Noida", "Gautam Buddha Nagar"},

  {"greater_noida", "Greater Noida", "Gautam Buddha Nagar"},

  {"lucknow", "Lucknow", "Lucknow"},

  {"kanpur", "Kanpur", "Kanpur Nagar"}

};

const int VILLAGE_COUNT =

    sizeof(villages) / sizeof(villages[0]);

// ================= BIN DATABASE =============

struct BinRecord {

  String id;

  String villageId;

  int fill;

  float distanceCm;

  bool physical;

  unsigned long lastSeen;

};

const int MAX_BINS = 120;

BinRecord bins[MAX_BINS];

int binCount = 0;

// ================= HELPERS ==================

String normalizeId(String s) {

  s.trim();

  s.toLowerCase();

  s.replace(" ", "");

  s.replace("-", "");

  s.replace("_", "");

  return s;

}

int villageIndex(String id) {

  String key = normalizeId(id);

  for (int i = 0; i < VILLAGE_COUNT; i++) {

    if (key == normalizeId(villages[i].id) ||

        key == normalizeId(villages[i].name)) {

      return i;

    }

  }

  return -1;

}

int binIndex(String id) {

  for (int i = 0; i < binCount; i++) {

    if (bins[i].id.equalsIgnoreCase(id)) {

      return i;

    }

  }

  return -1;

}

bool isOnline(const BinRecord& b) {

  return b.physical &&

         b.lastSeen != 0 &&

         millis() - b.lastSeen < 60000UL;

}

void addBin(

    const String& id,

    const String& village,

    int fill,

    bool physical

) {

  if (binCount >= MAX_BINS) {

    return;

  }

  bins[binCount] = {

    id,

    village,

    fill,

    -1.0f,

    physical,

    0

  };

  binCount++;

}

void initializeBins() {

  binCount = 0;

  // Actual physical bins

  addBin("BIN-01", "maliyana", 0, true);

  addBin("BIN-02", "maliyana", 0, true);

  // Maliyana demo bins

  for (int n = 3; n <= 10; n++) {

    addBin(

      "MLY-" + String(n),

      "maliyana",

      (n * 17 + 11) % 96,

      false

    );

  }

  // Demo inventory for other locations

  for (int v = 0; v < VILLAGE_COUNT; v++) {

    if (String(villages[v].id) == "maliyana") {

      continue;

    }

    for (int n = 1; n <= 5; n++) {

      String prefix = String(villages[v].id);

      prefix.toUpperCase();

      if (prefix.length() > 3) {

        prefix = prefix.substring(0, 3);

      }

      addBin(

        prefix + "-" + String(n),

        villages[v].id,

        (v * 13 + n * 19 + 7) % 96,

        false

      );

    }

  }

}

const char* statusFor(const BinRecord& b) {

  if (!b.physical) return "DEMO";

  if (!isOnline(b)) return "OFFLINE";

  if (b.fill >= 90) return "CRITICAL";

  if (b.fill >= 70) return "ATTENTION";

  return "NORMAL";

}

// ================= TFT SCREENS ==============

void drawCentered(

    const String& text,

    uint8_t size,

    int y

) {

  tft.setTextSize(size);

  int16_t x1, y1;

  uint16_t w, h;

  tft.getTextBounds(text.c_str(), 0, y, &x1, &y1, &w, &h);

  int x = (TFT_WIDTH - (int)w) / 2;

  if (x < 0) x = 0;

  tft.setCursor(x, y);

  tft.print(text);

}

void updateTft() {
  if (!tftReady) return;

  const unsigned long now = millis();

  // Draw each startup screen only once; avoid clearing the TFT on every loop.
  static int8_t drawnStage = -1;
  if (tftStage < 2) {
    const unsigned long stageDuration = (tftStage == 0) ? 2600UL : 2200UL;
    if (now - tftStageStarted >= stageDuration) {
      ++tftStage;
      tftStageStarted = now;
      drawnStage = -1;
    }

    if (drawnStage != (int8_t)tftStage) {
      tft.fillScreen(ST7735_BLACK);
      tft.setTextColor(ST7735_WHITE);
      if (tftStage == 0) {
        drawCentered("GARBAGE", 2, 38);
        drawCentered("MANAGEMENT", 1, 68);
        drawCentered("SYSTEM", 2, 88);
      } else {
        drawCentered("BY", 2, 52);
        drawCentered("MANISH PAL", 2, 78);
      }
      drawnStage = (int8_t)tftStage;
    }
    return;
  }

  // Lightweight moving HOST label after the startup screens.
  if (now - tftFrameAt < 45UL) return;
  tftFrameAt = now;

  tft.fillScreen(ST7735_BLACK);
  tft.setTextColor(ST7735_WHITE);
  tft.setTextSize(3);
  tft.setCursor(hostX, 65);
  tft.print("HOST");

  hostX += hostDirection * 2;
  if (hostX < -78) hostDirection = 1;
  if (hostX > TFT_WIDTH) hostDirection = -1;
}

// ================= API: GET /api =============

void handleApi() {

  JsonDocument doc;

  doc["system"] = "Garbage Management System";

  doc["owner"] = "Manish Pal";

  doc["host"] = WiFi.localIP().toString();

  doc["uptimeSeconds"] = millis() / 1000;

  JsonArray va = doc["villages"].to<JsonArray>();

  for (int v = 0; v < VILLAGE_COUNT; v++) {

    JsonObject vo = va.add<JsonObject>();

    vo["id"] = villages[v].id;

    vo["name"] = villages[v].name;

    vo["district"] = villages[v].district;

    JsonArray ba = vo["bins"].to<JsonArray>();

    for (int i = 0; i < binCount; i++) {

      if (bins[i].villageId != villages[v].id) {

        continue;

      }

      BinRecord& b = bins[i];

      JsonObject bo = ba.add<JsonObject>();

      bo["id"] = b.id;

      bo["fill"] = b.fill;

      bo["distanceCm"] = b.distanceCm;

      bo["source"] = b.physical ? "LIVE" : "DEMO";

      bo["online"] = isOnline(b);

      bo["status"] = statusFor(b);

      bo["lastSeenSecondsAgo"] =

          b.lastSeen == 0

              ? -1

              : (long)((millis() - b.lastSeen) / 1000);

    }

  }

  String out;

  serializeJson(doc, out);

  server.send(200, "application/json", out);

}

// ================= API: POST /update =========

void handleUpdate() {

  if (!server.hasArg("plain")) {

    server.send(

      400,

      "application/json",

      "{\"ok\":false,\"error\":\"Missing JSON body\"}"

    );

    return;

  }

  JsonDocument doc;

  DeserializationError err =

      deserializeJson(doc, server.arg("plain"));

  if (err) {

    server.send(

      400,

      "application/json",

      "{\"ok\":false,\"error\":\"Invalid JSON\"}"

    );

    return;

  }

  String id = doc["id"] | "";

  String village = doc["village"] | "maliyana";

  int fill = doc["fill"] | -1;

  float distance = doc["distance"] | -1.0f;

  if ((id != "BIN-01" && id != "BIN-02") ||

      fill < 0 ||

      fill > 100 ||

      !isfinite(distance) ||

      distance < 0 ||

      villageIndex(village) < 0) {

    server.send(

      400,

      "application/json",

      "{\"ok\":false,\"error\":\"Invalid fields or unregistered bin\"}"

    );

    return;

  }

  if (normalizeId(village) != "maliyana") {

    server.send(

      403,

      "application/json",

      "{\"ok\":false,\"error\":\"Physical bins are registered to Maliyana\"}"

    );

    return;

  }

  int idx = binIndex(id);

  if (idx < 0) {

    server.send(

      404,

      "application/json",

      "{\"ok\":false,\"error\":\"Bin not found\"}"

    );

    return;

  }

  bins[idx].fill = fill;

  bins[idx].distanceCm = distance;

  bins[idx].lastSeen = millis();

  server.send(

    200,

    "application/json",

    "{\"ok\":true}"

  );

}

// ================= WEB DASHBOARD =============

const char PAGE[] PROGMEM = R"HTML(

<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="theme-color" content="#233D32">
<title>Garbage Management System | Smart Waste Monitoring</title>
<style>
/* Design tokens and reset */
:root {
  color-scheme: light;
  --forest: #233D32;
  --evergreen: #182D25;
  --eucalyptus: #68816B;
  --sage: #9BAF98;
  --mint: #E6EFE7;
  --pale-green: #F0F4EC;
  --page: #F7F6F0;
  --surface: #FFFFFF;
  --surface-soft: #FBFCF9;
  --line: #E2E7DE;
  --text: #24352C;
  --text-soft: #66756A;
  --text-muted: #879188;
  --accent: #2D9B78;
  --accent-light: #C9F0D8;
  --normal: #39845B;
  --normal-bg: #E5F4E9;
  --attention: #C57D19;
  --attention-bg: #FFF2D8;
  --critical: #C5544E;
  --critical-bg: #FCE8E6;
  --offline: #71808B;
  --offline-bg: #EDF0F2;
  --demo: #8A9187;
  --demo-bg: #F0F1ED;
  --radius-sm: 10px;
  --radius-md: 16px;
  --radius-lg: 22px;
  --shadow-card: 0 5px 20px rgba(35, 61, 50, .045);
  --shadow-hover: 0 12px 28px rgba(35, 61, 50, .09);
  --transition: 180ms ease;
  --content-width: 1280px;
}
* { box-sizing: border-box; }
html { scroll-behavior: smooth; }
body {
  margin: 0;
  background:
    radial-gradient(ellipse at 92% 3%, rgba(201, 240, 216, .38), transparent 25rem),
    var(--page);
  color: var(--text);
  font-family: Inter, Manrope, "DM Sans", ui-sans-serif, system-ui, -apple-system, "Segoe UI", sans-serif;
  font-size: 15px;
  line-height: 1.55;
  -webkit-font-smoothing: antialiased;
}
button, input, select { font: inherit; }
button { color: inherit; }
button:focus-visible, input:focus-visible, select:focus-visible {
  outline: 3px solid rgba(104, 129, 107, .55);
  outline-offset: 3px;
}
.hidden { display: none !important; }
.wrap { width: min(var(--content-width), calc(100% - 48px)); margin: 0 auto; }

/* Header and shared controls */
.topbar {
  min-height: 76px;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 20px;
  border-bottom: 1px solid var(--line);
}
.brand { display: flex; align-items: center; gap: 12px; min-width: 0; }
.brand-mark {
  width: 42px;
  height: 42px;
  display: grid;
  place-items: center;
  flex: 0 0 auto;
  border-radius: 13px;
  background: linear-gradient(145deg, var(--forest), var(--accent));
  color: #fff;
  font-size: 13px;
  font-weight: 700;
  letter-spacing: .04em;
  box-shadow: 0 6px 16px rgba(45, 155, 120, .2);
  transition: transform 220ms ease, box-shadow 220ms ease;
}
.brand-mark:hover { transform: rotate(-5deg) scale(1.04); box-shadow: 0 8px 20px rgba(45, 155, 120, .28); }
.brand-title { color: var(--forest); font-size: 14px; font-weight: 600; letter-spacing: .015em; }
.brand-subtitle { color: var(--text-soft); font-size: 12px; }
.topbar-actions { display: flex; align-items: center; gap: 12px; }
.connection {
  display: inline-flex;
  align-items: center;
  gap: 9px;
  min-height: 36px;
  padding: 7px 12px;
  border: 1px solid var(--line);
  border-radius: 99px;
  background: var(--surface);
  color: var(--text-soft);
  font-size: 12px;
  font-weight: 500;
  white-space: nowrap;
}
.connection-dot { width: 8px; height: 8px; flex: 0 0 auto; border-radius: 50%; background: var(--attention); }
.connection[data-state="connected"] .connection-dot { background: var(--normal); }
.connection[data-state="stale"] .connection-dot { background: var(--attention); }
.connection[data-state="disconnected"] .connection-dot { background: var(--offline); }
.connection[data-state="connected"] .connection-dot { animation: status-pulse 2.2s ease-out infinite; }
.icon-button, .button {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 8px;
  min-height: 40px;
  padding: 9px 14px;
  border: 1px solid var(--line);
  border-radius: var(--radius-sm);
  background: var(--surface);
  color: var(--forest);
  font-size: 13px;
  font-weight: 500;
  text-decoration: none;
  transition: background var(--transition), border-color var(--transition), transform var(--transition), box-shadow var(--transition);
  cursor: pointer;
}
.button:hover, .icon-button:hover { transform: translateY(-1px); border-color: var(--accent); background: var(--pale-green); box-shadow: 0 5px 14px rgba(45, 155, 120, .12); }
.button:active, .icon-button:active { transform: translateY(1px) scale(.98); }
.button-primary { border-color: var(--forest); background: linear-gradient(120deg, var(--forest), #2D7659); color: #fff; }
.button-primary:hover { border-color: var(--accent); background: linear-gradient(120deg, #214D3B, var(--accent)); }
.button svg, .icon-button svg { width: 16px; height: 16px; }

/* Page layout and introduction */
main { padding: 26px 0 0; }
.intro {
  position: relative;
  overflow: hidden;
  isolation: isolate;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 28px;
  padding: clamp(22px, 3.2vw, 36px);
  border: 1px solid rgba(35, 61, 50, .08);
  border-radius: var(--radius-lg);
  background:
    radial-gradient(ellipse at 88% 55%, rgba(72, 179, 132, .36), transparent 34%),
    linear-gradient(112deg, var(--evergreen) 0%, var(--forest) 58%, #286A50 100%);
  color: #fff;
  box-shadow: 0 16px 38px rgba(24, 45, 37, .16);
  animation: rise-in 520ms cubic-bezier(.2, .75, .25, 1) both;
}
.intro::after {
  position: absolute;
  z-index: 0;
  top: -150px;
  right: 12%;
  width: 300px;
  height: 300px;
  border: 1px solid rgba(224, 255, 236, .22);
  border-radius: 50%;
  box-shadow: 0 0 0 28px rgba(224, 255, 236, .045), 0 0 0 62px rgba(224, 255, 236, .035);
  content: "";
}
.intro-copy, .intro-side { position: relative; z-index: 1; }
.intro-copy { max-width: 760px; }
.eyebrow { margin: 0 0 8px; color: #C6D5C4; font-size: 11px; font-weight: 500; letter-spacing: .13em; text-transform: uppercase; }
.intro h1 { margin: 0; font-size: clamp(25px, 3.3vw, 38px); font-weight: 600; line-height: 1.16; letter-spacing: -.035em; }
.intro-highlight { display: block; color: var(--accent-light); }
.intro p { max-width: 660px; margin: 10px 0 0; color: #E0E9DF; font-size: 14px; }
.intro-side { min-width: 190px; padding-left: 22px; border-left: 1px solid rgba(255,255,255,.2); }
.intro-side-label { color: #C6D5C4; font-size: 11px; }
.intro-side-value { margin-top: 4px; color: #fff; font-size: 14px; font-weight: 500; }
.intro .button { margin-top: 18px; border-color: #D8F2B0; background: linear-gradient(120deg, #D8F2B0, #BFE9A1); color: var(--forest); box-shadow: 0 6px 18px rgba(10, 25, 18, .18); }
.intro .button:hover { border-color: #F0FFD9; background: #F0FFD9; box-shadow: 0 9px 22px rgba(10, 25, 18, .22); }
.section-heading { display: flex; align-items: end; justify-content: space-between; gap: 16px; margin: 28px 0 14px; }
.section-heading h2, .panel-heading h2 { margin: 0; color: var(--forest); font-size: 19px; font-weight: 600; letter-spacing: -.02em; }
.section-description { margin: 3px 0 0; color: var(--text-soft); font-size: 13px; }
.updated-at { color: var(--text-muted); font-size: 12px; text-align: right; }

/* Overview metrics */
.kpi-grid { display: grid; grid-template-columns: repeat(6, minmax(0, 1fr)); gap: 12px; }
.kpi-card {
  position: relative;
  overflow: hidden;
  min-width: 0;
  padding: 16px;
  border: 1px solid var(--line);
  border-radius: var(--radius-md);
  background: var(--surface);
  box-shadow: var(--shadow-card);
  animation: rise-in 420ms cubic-bezier(.2, .75, .25, 1) both;
  transition: transform var(--transition), border-color var(--transition), box-shadow var(--transition);
}
.kpi-card::before {
  position: absolute;
  top: 0;
  left: 16px;
  width: 38px;
  height: 3px;
  border-radius: 0 0 5px 5px;
  background: var(--accent);
  content: "";
  transition: width 220ms ease;
}
.kpi-card:hover { transform: translateY(-3px); border-color: #B5D9C1; box-shadow: var(--shadow-hover); }
.kpi-card:hover::before { width: 62px; }
.kpi-card[data-tone="critical"]::before { background: var(--critical); }
.kpi-card[data-tone="attention"]::before { background: var(--attention); }
.kpi-grid .kpi-card:nth-child(2) { animation-delay: 45ms; }
.kpi-grid .kpi-card:nth-child(3) { animation-delay: 90ms; }
.kpi-grid .kpi-card:nth-child(4) { animation-delay: 135ms; }
.kpi-grid .kpi-card:nth-child(5) { animation-delay: 180ms; }
.kpi-grid .kpi-card:nth-child(6) { animation-delay: 225ms; }
.kpi-label { color: var(--text-soft); font-size: 12px; font-weight: 500; }
.kpi-value { margin-top: 5px; color: var(--forest); font-size: clamp(23px, 2.4vw, 29px); font-weight: 600; line-height: 1.2; letter-spacing: -.04em; }
.kpi-note { margin-top: 4px; color: var(--text-muted); font-size: 11px; line-height: 1.4; }
.kpi-card[data-tone="critical"] .kpi-value { color: var(--critical); }
.kpi-card[data-tone="attention"] .kpi-value { color: var(--attention); }

/* Search, filters and location cards */
.toolbar {
  display: grid;
  grid-template-columns: minmax(220px, 1fr) repeat(2, minmax(165px, 205px));
  gap: 10px;
  margin: 18px 0 13px;
}
.search-field { position: relative; min-width: 0; }
.search-field svg { position: absolute; top: 50%; left: 13px; width: 17px; height: 17px; color: var(--text-muted); transform: translateY(-50%); pointer-events: none; }
.control {
  width: 100%;
  min-height: 44px;
  padding: 10px 12px;
  border: 1px solid var(--line);
  border-radius: var(--radius-sm);
  background: var(--surface);
  color: var(--text);
  font-size: 13px;
}
.search-field .control { padding-left: 39px; }
.control::placeholder { color: var(--text-muted); }
.location-grid { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 13px; }
.location-card {
  position: relative;
  overflow: hidden;
  display: flex;
  flex-direction: column;
  width: 100%;
  min-width: 0;
  min-height: 205px;
  padding: 16px;
  border: 1px solid var(--line);
  border-radius: var(--radius-md);
  background: linear-gradient(145deg, var(--surface) 72%, #F5FAF5);
  box-shadow: var(--shadow-card);
  text-align: left;
  transition: transform var(--transition), border-color var(--transition), box-shadow var(--transition);
  cursor: pointer;
}
.location-card::before {
  position: absolute;
  top: 0;
  left: 0;
  width: 0;
  height: 3px;
  border-radius: 0 0 5px 0;
  background: linear-gradient(90deg, var(--accent), #9ACB68);
  content: "";
  transition: width 220ms ease;
}
.location-card:hover { transform: translateY(-3px); border-color: #9BC9AA; box-shadow: var(--shadow-hover); }
.location-card:hover::before, .location-card:focus-visible::before { width: 100%; }
.location-card:active { transform: translateY(0); }
.location-title-row { display: flex; align-items: flex-start; justify-content: space-between; gap: 8px; }
.location-name { min-width: 0; overflow-wrap: anywhere; color: var(--forest); font-size: 16px; font-weight: 600; line-height: 1.35; }
.location-arrow { flex: 0 0 auto; color: var(--accent); font-size: 18px; line-height: 1; transition: transform var(--transition); }
.location-card:hover .location-arrow { transform: translate(2px, -2px); }
.location-district { margin-top: 3px; color: var(--text-soft); font-size: 12px; }
.location-chips { display: flex; flex-wrap: wrap; gap: 6px; margin-top: 12px; }
.chip, .status-badge {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  max-width: 100%;
  padding: 4px 8px;
  border-radius: 99px;
  font-size: 10px;
  font-weight: 500;
  line-height: 1.35;
}
.chip-live, .status-normal { background: var(--normal-bg); color: #456B54; }
.chip-demo, .status-demo { background: var(--demo-bg); color: #697169; }
.status-attention { background: var(--attention-bg); color: #896229; }
.status-critical { background: var(--critical-bg); color: #A65049; }
.status-offline { background: var(--offline-bg); color: #596B76; }
.location-stats { display: grid; grid-template-columns: repeat(3, minmax(0, 1fr)); gap: 7px; margin-top: 14px; }
.location-stat { min-width: 0; color: var(--text-muted); font-size: 10px; }
.location-stat strong { display: block; color: var(--text); font-size: 14px; font-weight: 600; }
.location-fill { margin-top: auto; padding-top: 14px; }
.fill-caption { display: flex; justify-content: space-between; gap: 8px; color: var(--text-soft); font-size: 11px; }
.progress-track { display: block; width: 100%; height: 6px; overflow: hidden; border-radius: 99px; background: #E9EDE7; }
.progress-track[role="progressbar"] { margin-top: 6px; }
.progress-fill { display: block; height: 100%; min-width: 0; border-radius: inherit; background: linear-gradient(90deg, var(--normal), #63B77C); transition: width 360ms cubic-bezier(.2, .75, .25, 1); }
.progress-fill.attention { background: linear-gradient(90deg, var(--attention), #E7B84F); }
.progress-fill.critical { background: linear-gradient(90deg, var(--critical), #E47C64); }
.progress-fill.demo { background: var(--sage); }
.empty-state, .error-state {
  padding: 24px;
  border: 1px dashed #C9D2C7;
  border-radius: var(--radius-md);
  background: var(--surface-soft);
  color: var(--text-soft);
  font-size: 13px;
  text-align: center;
}
.location-grid > .empty-state, .location-grid > .error-state { grid-column: 1 / -1; }

/* Connection notices, alerts and data integrity */
.connection-notice {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 14px;
  margin-top: 14px;
  padding: 12px 14px;
  border: 1px solid #E8D8B7;
  border-radius: var(--radius-sm);
  background: #FBF6EA;
  color: #725C35;
  font-size: 12px;
}
.connection-notice[data-state="disconnected"] { border-color: #D7DEE1; background: #F1F4F5; color: #596B76; }
.connection-notice p { margin: 0; }
.data-note { margin: 16px 0 0; padding: 12px 14px; border-left: 3px solid var(--sage); border-radius: 0 var(--radius-sm) var(--radius-sm) 0; background: var(--pale-green); color: var(--text-soft); font-size: 12px; }
.data-note strong { color: var(--forest); font-weight: 600; }
.alert-section { margin-top: 24px; padding: 18px; border: 1px solid var(--line); border-radius: var(--radius-md); background: var(--surface); }
.panel-heading { display: flex; align-items: center; justify-content: space-between; gap: 12px; }
.alert-list { display: grid; gap: 8px; margin-top: 12px; }
.alert-item {
  display: grid;
  grid-template-columns: 8px minmax(0, 1fr) auto;
  align-items: center;
  gap: 10px;
  width: 100%;
  padding: 10px 11px;
  border: 1px solid var(--line);
  border-radius: var(--radius-sm);
  background: var(--surface-soft);
  text-align: left;
  cursor: pointer;
  transition: border-color var(--transition), background var(--transition);
}
.alert-item:hover { border-color: #B7C7B6; background: var(--pale-green); }
.alert-marker { width: 7px; height: 7px; border-radius: 50%; background: var(--attention); }
.alert-marker.critical { background: var(--critical); }
.alert-marker.offline { background: var(--offline); }
.alert-copy { min-width: 0; }
.alert-title { display: block; color: var(--text); font-size: 12px; font-weight: 500; }
.alert-detail { display: block; margin-top: 2px; color: var(--text-soft); font-size: 11px; }
.alert-severity { color: var(--text-muted); font-size: 10px; white-space: nowrap; }

/* Detail view and bin monitoring */
.detail-top { padding-top: 22px; }
.back-button { margin-bottom: 16px; }
.detail-heading { display: flex; align-items: flex-end; justify-content: space-between; gap: 16px; }
.detail-heading h1 { margin: 0; color: var(--forest); font-size: clamp(24px, 3vw, 32px); font-weight: 600; line-height: 1.2; letter-spacing: -.035em; }
.detail-heading .eyebrow { margin-bottom: 5px; color: var(--eucalyptus); }
.detail-status { display: flex; flex-wrap: wrap; gap: 7px; justify-content: flex-end; }
.detail-kpis { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 12px; margin: 20px 0; }
.detail-layout { display: grid; grid-template-columns: minmax(0, 1.45fr) minmax(280px, .85fr); gap: 14px; align-items: start; }
.panel { min-width: 0; padding: 18px; border: 1px solid var(--line); border-radius: var(--radius-md); background: var(--surface); box-shadow: var(--shadow-card); }
.panel + .panel { margin-top: 14px; }
.panel-heading .section-description { margin-top: 2px; }
.bin-grid { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 10px; margin-top: 14px; }
.bin-card { position: relative; min-width: 0; padding: 14px; border: 1px solid var(--line); border-radius: 14px; background: var(--surface-soft); color: var(--text); font: inherit; text-align: left; cursor: pointer; transition: transform var(--transition), border-color var(--transition), box-shadow var(--transition); }
.bin-card:hover, .bin-card:focus-visible { transform: translateY(-2px); border-color: var(--accent); box-shadow: var(--shadow-hover); }
.bin-card::after { position: absolute; right: 12px; bottom: 10px; color: var(--accent); content: "View report ↗"; font-size: 10px; font-weight: 500; opacity: 0; transition: opacity var(--transition); }
.bin-card:hover::after, .bin-card:focus-visible::after { opacity: 1; }
.bin-top { display: flex; align-items: flex-start; justify-content: space-between; gap: 8px; }
.bin-state-row { margin-top: 9px; }
.bin-id { color: var(--forest); font-size: 14px; font-weight: 600; overflow-wrap: anywhere; }
.bin-source { display: flex; flex-wrap: wrap; justify-content: flex-end; gap: 5px; }
.bin-reading { display: flex; align-items: baseline; justify-content: space-between; gap: 8px; margin-top: 13px; }
.bin-fill-value { color: var(--forest); font-size: 32px; font-weight: 600; line-height: 1.1; letter-spacing: -.045em; }
.bin-fill-label { color: var(--text-soft); font-size: 11px; text-align: right; }
.bin-progress { height: 8px; margin-top: 9px; }
.bin-progress .progress-fill { background: var(--normal); }
.bin-progress .progress-fill.attention { background: var(--attention); }
.bin-progress .progress-fill.critical { background: var(--critical); }
.bin-progress .progress-fill.demo { background: var(--sage); }
.bin-meta { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 8px; margin-top: 12px; padding-top: 10px; border-top: 1px solid var(--line); }
.bin-meta-label { display: block; color: var(--text-muted); font-size: 10px; }
.bin-meta-value { display: block; margin-top: 2px; color: var(--text); font-size: 11px; font-weight: 500; overflow-wrap: anywhere; }
.chart-wrap { margin-top: 10px; }
.chart { display: block; width: 100%; height: 230px; }
.chart-legend { display: flex; flex-wrap: wrap; gap: 12px; margin-top: 8px; color: var(--text-soft); font-size: 11px; }
.legend-item { display: inline-flex; align-items: center; gap: 6px; }
.legend-swatch { width: 9px; height: 9px; border-radius: 3px; background: var(--normal); }
.legend-swatch.attention { background: var(--attention); }
.legend-swatch.critical { background: var(--critical); }
.legend-swatch.demo { background: var(--sage); }
.legend-swatch.offline { background: var(--offline); }
.detail-alerts { display: grid; gap: 8px; margin-top: 12px; }
.detail-alert { padding: 10px 11px; border-left: 3px solid var(--attention); border-radius: 0 var(--radius-sm) var(--radius-sm) 0; background: var(--attention-bg); }
.detail-alert.critical { border-color: var(--critical); background: var(--critical-bg); }
.detail-alert.offline { border-color: var(--offline); background: var(--offline-bg); }
.detail-alert strong { display: block; color: var(--text); font-size: 12px; font-weight: 600; }
.detail-alert span { display: block; margin-top: 2px; color: var(--text-soft); font-size: 11px; }
.detail-alert { width: 100%; border-top: 0; border-right: 0; border-bottom: 0; color: inherit; font: inherit; text-align: left; cursor: pointer; transition: transform var(--transition), box-shadow var(--transition); }
.detail-alert { display: block; }
.detail-alert:hover { transform: translateX(2px); box-shadow: 0 4px 12px rgba(35, 61, 50, .08); }

/* Individual bin report */
.report-top { padding: 22px 0 18px; animation: rise-in 420ms ease both; }
.report-back { margin-bottom: 18px; }
.report-heading { display: flex; align-items: flex-end; justify-content: space-between; gap: 16px; }
.report-heading h1 { margin: 0; color: var(--forest); font-size: clamp(26px, 3.2vw, 36px); font-weight: 600; line-height: 1.15; letter-spacing: -.035em; }
.report-heading .eyebrow { margin-bottom: 5px; color: var(--accent); }
.report-heading-right { display: flex; flex-direction: column; align-items: flex-end; gap: 7px; color: var(--text-soft); font-size: 12px; text-align: right; }
.report-layout { display: grid; grid-template-columns: minmax(0, 1.05fr) minmax(0, .95fr); gap: 14px; align-items: start; animation: rise-in 460ms 70ms ease both; }
.report-column { display: grid; gap: 14px; min-width: 0; }
.camera-frame {
  position: relative;
  display: grid;
  min-height: 310px;
  place-items: center;
  overflow: hidden;
  margin-top: 14px;
  border: 1px solid rgba(255,255,255,.1);
  border-radius: 18px;
  background:
    radial-gradient(circle at 50% 30%, rgba(52, 163, 123, .35), transparent 35%),
    linear-gradient(145deg, #172F27, #244A3B 58%, #1B382E);
  color: #fff;
  text-align: center;
}
.camera-frame[data-preview="demo"] { display: flex; flex-direction: column; justify-content: center; }
.camera-frame::before, .camera-frame::after { position: absolute; width: 260px; height: 260px; border: 1px solid rgba(201, 240, 216, .12); border-radius: 50%; content: ""; }
.camera-frame::after { width: 190px; height: 190px; border-color: rgba(201, 240, 216, .16); }
.camera-message { position: relative; z-index: 1; max-width: 330px; padding: 24px; }
.demo-bin-illustration { position: relative; z-index: 1; width: 170px; height: 180px; margin: 8px auto 0; overflow: visible; filter: drop-shadow(0 10px 12px rgba(0,0,0,.2)); }
.demo-bin-illustration[data-stream="wet"] .bin-art-body { fill: #A56B42; }
.demo-bin-illustration[data-stream="dry"] .bin-art-body { fill: #4886B4; }
.demo-bin-illustration[data-stream="mixed"] .bin-art-body { fill: #4C9A6C; }
.bin-art-body { fill: var(--accent); }
.bin-art-lid { fill: #DCECE0; }
.bin-art-detail { fill: rgba(255,255,255,.82); }
.bin-art-wheel { fill: #172F27; }
.bin-art-label { fill: #233D32; font: 600 12px ui-sans-serif, system-ui, sans-serif; }
.bin-art-caption { fill: #E4F2E7; font: 500 9px ui-sans-serif, system-ui, sans-serif; letter-spacing: 1px; }
.camera-icon { display: grid; width: 52px; height: 52px; place-items: center; margin: 0 auto 13px; border: 1px solid rgba(201,240,216,.25); border-radius: 16px; background: rgba(201,240,216,.1); color: #D7F3DF; }
.camera-icon svg { width: 25px; height: 25px; }
.camera-message h3 { margin: 0; color: #fff; font-size: 17px; font-weight: 600; }
.camera-message p { margin: 7px 0 0; color: #D3E5D9; font-size: 12px; }
.camera-caption { display: flex; justify-content: space-between; gap: 10px; margin-top: 10px; color: var(--text-muted); font-size: 11px; }
.report-facts { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 10px; margin-top: 14px; }
.report-fact { min-width: 0; padding: 12px; border: 1px solid var(--line); border-radius: 12px; background: var(--surface-soft); }
.report-fact-label { display: block; color: var(--text-muted); font-size: 11px; }
.report-fact-value { display: block; margin-top: 3px; color: var(--text); font-size: 13px; font-weight: 500; overflow-wrap: anywhere; }
.report-reading { margin-top: 16px; padding: 16px; border: 1px solid #DCE9DF; border-radius: 16px; background: linear-gradient(140deg, #F5FAF5, #FFFFFF); }
.report-reading-top { display: flex; align-items: flex-start; justify-content: space-between; gap: 12px; }
.report-reading-label { color: var(--text-soft); font-size: 12px; }
.report-reading-value { margin-top: 3px; color: var(--forest); font-size: clamp(42px, 6vw, 58px); font-weight: 600; line-height: 1; letter-spacing: -.055em; }
.report-reading-state { text-align: right; }
.report-reading .progress-track { height: 10px; margin-top: 15px; }
.report-reading-meta { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 10px; margin-top: 14px; }
.report-reading-meta .report-fact { background: #fff; }
.report-note { padding: 13px 15px; border-left: 3px solid var(--attention); border-radius: 0 12px 12px 0; background: var(--attention-bg); color: #745B35; font-size: 12px; }
.report-note strong { display: block; margin-bottom: 3px; color: #6C4C1D; font-weight: 600; }
.report-note[data-demo="true"] { border-color: var(--accent); background: #EAF6EC; color: #3D654C; }
.report-note[data-demo="true"] strong { color: var(--forest); }
.report-status-live { background: var(--normal-bg); color: #2E6E49; }
.report-status-muted { background: var(--demo-bg); color: #697169; }

/* Loading states and responsive layout */
.skeleton-card { min-height: 205px; padding: 16px; border: 1px solid var(--line); border-radius: var(--radius-md); background: var(--surface); }
.skeleton-line { height: 11px; margin: 5px 0 12px; border-radius: 8px; background: linear-gradient(90deg, #EEF1EB 25%, #F7F8F4 50%, #EEF1EB 75%); background-size: 200% 100%; animation: skeleton-shimmer 1.5s ease-in-out infinite; }
.skeleton-line.short { width: 42%; }
.skeleton-line.medium { width: 68%; }
.skeleton-line.long { width: 88%; }
.initial-error { margin-top: 14px; }
.retry-initial { margin-top: 12px; }
@keyframes skeleton-shimmer { to { background-position: -200% 0; } }
@keyframes rise-in { from { opacity: 0; transform: translateY(10px); } to { opacity: 1; transform: translateY(0); } }
@keyframes status-pulse { 50% { box-shadow: 0 0 0 5px rgba(57, 132, 91, .16); } }
footer {
  display: flex;
  justify-content: space-between;
  gap: 12px;
  margin-top: 30px;
  padding: 18px 0 24px;
  border-top: 1px solid var(--line);
  color: var(--text-muted);
  font-size: 11px;
}
footer strong { color: var(--text-soft); font-weight: 500; }
@media (max-width: 1120px) {
  .location-grid { grid-template-columns: repeat(3, minmax(0, 1fr)); }
  .kpi-grid { grid-template-columns: repeat(3, minmax(0, 1fr)); }
  .detail-layout { grid-template-columns: minmax(0, 1.2fr) minmax(270px, .8fr); }
}
@media (max-width: 850px) {
  .location-grid { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  .detail-layout { grid-template-columns: 1fr; }
  .report-layout { grid-template-columns: 1fr; }
  .detail-side { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 12px; }
  .detail-side .panel + .panel { margin-top: 0; }
}
@media (max-width: 640px) {
  .wrap { width: min(var(--content-width), calc(100% - 28px)); }
  .topbar { min-height: 68px; gap: 10px; }
  .brand { gap: 9px; }
  .brand-mark { width: 37px; height: 37px; border-radius: 11px; }
  .brand-title { font-size: 12px; }
  .brand-subtitle { font-size: 10px; }
  .topbar-actions { gap: 6px; }
  .connection { gap: 6px; min-height: 34px; padding: 6px 9px; font-size: 10px; }
  .topbar-actions .button { width: 36px; min-width: 36px; height: 36px; min-height: 36px; padding: 0; font-size: 0; }
  main { padding-top: 16px; }
  .intro { align-items: flex-start; padding: 21px 18px; border-radius: 18px; }
  .intro h1 { font-size: clamp(24px, 7vw, 31px); }
  .intro p { font-size: 13px; }
  .intro-side { display: none; }
  .section-heading { align-items: flex-start; flex-direction: column; gap: 4px; margin-top: 22px; }
  .updated-at { text-align: left; }
  .kpi-grid, .detail-kpis { grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 9px; }
  .kpi-card { padding: 12px; }
  .kpi-label { font-size: 11px; }
  .kpi-value { font-size: 24px; }
  .kpi-note { font-size: 10px; }
  .toolbar { grid-template-columns: 1fr 1fr; gap: 8px; margin-top: 14px; }
  .search-field { grid-column: 1 / -1; }
  .control { min-height: 42px; font-size: 12px; }
  .location-grid { gap: 9px; }
  .location-card { min-height: 194px; padding: 12px; }
  .location-name { font-size: 14px; }
  .location-stats { gap: 4px; }
  .location-stat { font-size: 9px; }
  .location-stat strong { font-size: 12px; }
  .location-chips { margin-top: 9px; }
  .chip { font-size: 9px; padding: 4px 6px; }
  .detail-top { padding-top: 14px; }
  .detail-heading { align-items: flex-start; flex-direction: column; gap: 10px; }
  .detail-status { justify-content: flex-start; }
  .detail-kpis { margin: 16px 0; }
  .report-top { padding-top: 14px; }
  .report-heading { align-items: flex-start; flex-direction: column; gap: 9px; }
  .report-heading-right { align-items: flex-start; text-align: left; }
  .camera-frame { min-height: 250px; }
  .report-facts { gap: 8px; }
  .report-fact { padding: 10px; }
  .panel { padding: 14px; }
  .bin-grid { grid-template-columns: 1fr; }
  .detail-side { grid-template-columns: 1fr; }
  .detail-side .panel + .panel { margin-top: 12px; }
  .chart { height: 210px; }
  .connection-notice { align-items: flex-start; }
  footer { flex-direction: column; gap: 5px; padding-bottom: 18px; }
}
@media (max-width: 390px) {
  .location-grid { grid-template-columns: 1fr; }
  .location-card { min-height: 0; }
  .topbar-actions .connection { max-width: 130px; overflow: hidden; text-overflow: ellipsis; }
  .alert-item { grid-template-columns: 8px minmax(0, 1fr); }
  .alert-severity { grid-column: 2; }
}
@media (prefers-reduced-motion: reduce) {
  *, *::before, *::after { scroll-behavior: auto !important; animation-duration: .01ms !important; animation-iteration-count: 1 !important; transition-duration: .01ms !important; }
}
</style>
</head>
<body>
<div class="wrap">
  <header class="topbar">
    <div class="brand" aria-label="Garbage Management System">
      <div class="brand-mark" aria-hidden="true">GM</div>
      <div>
        <div class="brand-title">Garbage Management System</div>
        <div class="brand-subtitle">Smart Waste Monitoring · Uttar Pradesh</div>
      </div>
    </div>
    <div class="topbar-actions">
      <div class="connection" id="connection" data-state="connecting" role="status" aria-live="polite">
        <span class="connection-dot" aria-hidden="true"></span>
        <span id="connectionText">Connecting</span>
      </div>
      <button class="button" id="retryButton" type="button" aria-label="Refresh dashboard data" title="Refresh dashboard data">
        <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M20 7v5h-5M4 17v-5h5"/><path d="M5.6 9a7 7 0 0 1 11.6-2L20 12M4 12l2.8 5a7 7 0 0 0 11.6-2"/></svg>
        <span>Refresh</span>
      </button>
    </div>
  </header>

  <main id="homeView">
    <section class="intro" aria-labelledby="pageTitle">
      <div class="intro-copy">
        <p class="eyebrow">Smart sanitation · Uttar Pradesh</p>
        <h1 id="pageTitle">Cleaner communities.<span class="intro-highlight">Smarter operations.</span></h1>
        <p>Monitor waste capacity, device connectivity, and collection priorities across your registered locations.</p>
        <button class="button" id="exploreButton" type="button">Explore locations <span aria-hidden="true">↓</span></button>
      </div>
      <div class="intro-side" aria-label="Dashboard data source">
        <div class="intro-side-label">Monitoring platform</div>
        <div class="intro-side-value">ESP32 · Local network</div>
      </div>
    </section>

    <section aria-labelledby="overviewTitle">
      <div class="section-heading">
        <div>
          <h2 id="overviewTitle">System overview</h2>
          <p class="section-description">Current inventory and device readings</p>
        </div>
        <div class="updated-at" id="lastUpdated">Waiting for system data</div>
      </div>
      <div class="kpi-grid" id="overviewKpis" aria-live="polite">
        <article class="kpi-card"><div class="kpi-label">Locations</div><div class="kpi-value" id="kpiLocations">—</div><div class="kpi-note">Registered service areas</div></article>
        <article class="kpi-card"><div class="kpi-label">Total bins</div><div class="kpi-value" id="kpiBins">—</div><div class="kpi-note">Live and demo inventory</div></article>
        <article class="kpi-card" data-tone="critical"><div class="kpi-label">Critical live bins</div><div class="kpi-value" id="kpiCritical">—</div><div class="kpi-note">Online readings at 90% or more</div></article>
        <article class="kpi-card" data-tone="attention"><div class="kpi-label">Needs attention</div><div class="kpi-value" id="kpiAttention">—</div><div class="kpi-note">Online readings from 70% to 89%</div></article>
        <article class="kpi-card"><div class="kpi-label">Devices online</div><div class="kpi-value" id="kpiOnline">—</div><div class="kpi-note">Physical devices only</div></article>
        <article class="kpi-card"><div class="kpi-label">Average fill</div><div class="kpi-value" id="kpiAverage">—</div><div class="kpi-note">Demo included; offline excluded</div></article>
      </div>
    </section>

    <section id="locationsSection" aria-labelledby="locationsTitle">
      <div class="section-heading">
        <div>
          <h2 id="locationsTitle">Locations</h2>
          <p class="section-description">Search, filter, and open a location to inspect its bins</p>
        </div>
        <div class="updated-at" id="locationCount" aria-live="polite"></div>
      </div>
      <div class="toolbar" role="search">
        <label class="search-field">
          <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" aria-hidden="true"><circle cx="11" cy="11" r="7"/><path d="m20 20-4-4"/></svg>
          <input class="control" id="locationSearch" type="search" placeholder="Search location, district, or bin ID" aria-label="Search location, district, or bin ID" autocomplete="off">
        </label>
        <label>
          <span class="hidden">Filter locations</span>
          <select class="control" id="locationFilter" aria-label="Filter locations">
            <option value="all">All locations</option>
            <option value="critical">Critical bins</option>
            <option value="attention">Needs attention</option>
            <option value="normal">Normal bins</option>
            <option value="live">Physical devices</option>
            <option value="demo">Demo inventory</option>
          </select>
        </label>
        <label>
          <span class="hidden">Sort locations</span>
          <select class="control" id="locationSort" aria-label="Sort locations">
            <option value="name">Sort: A to Z</option>
            <option value="highest">Highest average fill</option>
            <option value="lowest">Lowest average fill</option>
            <option value="critical">Most critical bins</option>
          </select>
        </label>
      </div>
      <div class="connection-notice hidden" id="connectionNotice" role="status" aria-live="polite" data-state="stale">
        <p id="connectionNoticeText"></p>
        <button class="button" type="button" data-action="retry">Retry connection</button>
      </div>
      <div class="location-grid" id="locationCards" aria-live="polite" aria-busy="true">
        <div class="skeleton-card" aria-hidden="true"><div class="skeleton-line short"></div><div class="skeleton-line medium"></div><div class="skeleton-line long"></div></div>
        <div class="skeleton-card" aria-hidden="true"><div class="skeleton-line short"></div><div class="skeleton-line medium"></div><div class="skeleton-line long"></div></div>
        <div class="skeleton-card" aria-hidden="true"><div class="skeleton-line short"></div><div class="skeleton-line medium"></div><div class="skeleton-line long"></div></div>
        <div class="skeleton-card" aria-hidden="true"><div class="skeleton-line short"></div><div class="skeleton-line medium"></div><div class="skeleton-line long"></div></div>
      </div>
      <aside class="data-note"><strong>Data integrity:</strong> BIN-01 and BIN-02 in Maliyana are physical devices. Other inventory is clearly marked as demo data; its readings are illustrative.</aside>
    </section>

    <section class="alert-section" aria-labelledby="globalAlertsTitle">
      <div class="panel-heading">
        <div>
          <h2 id="globalAlertsTitle">Collection priorities</h2>
          <p class="section-description">Current live-device alerts, ordered by severity</p>
        </div>
      </div>
      <div class="alert-list" id="globalAlerts"><div class="empty-state">Loading current priorities…</div></div>
    </section>
    <div class="error-state initial-error hidden" id="initialError" role="alert">
      Unable to connect to the monitoring system. Check the local network and retry.
      <div><button class="button button-primary retry-initial" type="button" data-action="retry">Retry</button></div>
    </div>
  </main>

  <section id="detailView" class="hidden" aria-labelledby="detailTitle">
    <section class="detail-top" aria-labelledby="detailTitle">
      <button class="button back-button" id="backButton" type="button">← All locations</button>
      <div class="detail-heading">
        <div>
          <p class="eyebrow" id="detailDistrict">Location operations</p>
          <h1 id="detailTitle">Location</h1>
          <p class="section-description">Bin capacity, connectivity, and collection priorities</p>
        </div>
        <div class="detail-status" id="detailStatus" aria-label="Location data sources"></div>
      </div>
    </section>
    <section class="detail-kpis" aria-label="Location summary">
      <article class="kpi-card"><div class="kpi-label">Total bins</div><div class="kpi-value" id="detailTotal">—</div><div class="kpi-note">Registered inventory</div></article>
      <article class="kpi-card"><div class="kpi-label">Average fill</div><div class="kpi-value" id="detailAverage">—</div><div class="kpi-note">Demo included; offline excluded</div></article>
      <article class="kpi-card" data-tone="critical"><div class="kpi-label">Critical live bins</div><div class="kpi-value" id="detailCritical">—</div><div class="kpi-note">Online readings at 90% or more</div></article>
      <article class="kpi-card" data-tone="attention"><div class="kpi-label">Needs attention</div><div class="kpi-value" id="detailAttention">—</div><div class="kpi-note">Online readings from 70% to 89%</div></article>
    </section>
    <section class="detail-layout">
      <div class="panel">
        <div class="panel-heading">
          <div>
            <h2>Bin monitoring</h2>
            <p class="section-description">Fill level and device connection are shown separately</p>
          </div>
        </div>
        <div class="bin-grid" id="binCards"></div>
      </div>
      <div class="detail-side">
        <section class="panel" aria-labelledby="detailAlertsTitle">
          <div class="panel-heading"><div><h2 id="detailAlertsTitle">Collection priorities</h2><p class="section-description">Live readings only</p></div></div>
          <div class="detail-alerts" id="detailAlerts"></div>
        </section>
        <section class="panel" aria-labelledby="chartTitle">
          <div class="panel-heading"><div><h2 id="chartTitle">Current fill comparison</h2><p class="section-description">Latest reported readings, not historical data</p></div></div>
          <div class="chart-wrap">
            <canvas class="chart" id="fillChart" role="img" aria-label="Current bin fill level comparison">Current fill-level chart</canvas>
            <div class="chart-legend" aria-label="Chart legend">
              <span class="legend-item"><span class="legend-swatch"></span>Normal</span>
              <span class="legend-item"><span class="legend-swatch attention"></span>Attention</span>
              <span class="legend-item"><span class="legend-swatch critical"></span>Critical</span>
              <span class="legend-item"><span class="legend-swatch demo"></span>Demo</span>
              <span class="legend-item"><span class="legend-swatch offline"></span>Offline</span>
            </div>
          </div>
        </section>
      </div>
    </section>
  </section>

  <section id="binReportView" class="hidden" aria-labelledby="binReportTitle">
    <section class="report-top" aria-labelledby="binReportTitle">
      <button class="button report-back" id="backToLocation" type="button">← Back to location</button>
      <div class="report-heading">
        <div>
          <p class="eyebrow" id="reportLocationLine">Location · Asset report</p>
          <h1 id="binReportTitle">Bin report</h1>
          <p class="section-description">Sensor readings, asset information, and camera availability</p>
        </div>
        <div class="report-heading-right">
          <span id="reportUpdatedAt">Waiting for latest data</span>
          <div class="detail-status" id="reportBadges" aria-label="Bin status"></div>
        </div>
      </div>
    </section>
    <section class="report-layout">
      <div class="report-column">
        <section class="panel" aria-labelledby="cameraTitle">
          <div class="panel-heading">
            <div>
              <h2 id="cameraTitle">Live bin view</h2>
              <p class="section-description" id="cameraTitleSub">Camera feed availability</p>
            </div>
            <span class="status-badge status-offline" id="cameraFeedStatus">No image feed</span>
          </div>
          <div class="camera-frame" id="cameraFrame">
            <svg class="demo-bin-illustration hidden" id="demoBinIllustration" data-stream="mixed" viewBox="0 0 180 190" role="img" aria-label="Illustrative demo bin preview">
              <ellipse cx="90" cy="174" rx="57" ry="9" fill="rgba(0,0,0,.22)"/>
              <path class="bin-art-lid" d="M37 48h106l-5 13H42z"/>
              <path class="bin-art-lid" d="M70 39h40v7H70z"/>
              <path class="bin-art-body" d="M51 64h78a4 4 0 0 1 4 4l-7 83a5 5 0 0 1-5 4H59a5 5 0 0 1-5-4l-7-83a4 4 0 0 1 4-4z"/>
              <path class="bin-art-detail" d="M62 75v62M118 75v62" stroke="rgba(255,255,255,.45)" stroke-width="4" stroke-linecap="round"/>
              <rect class="bin-art-wheel" x="48" y="146" width="12" height="22" rx="5"/>
              <rect class="bin-art-wheel" x="120" y="146" width="12" height="22" rx="5"/>
              <text class="bin-art-label" id="illustrationBinId" x="90" y="111" text-anchor="middle">BIN</text>
              <text class="bin-art-caption" id="illustrationWasteType" x="90" y="128" text-anchor="middle">WASTE STREAM</text>
            </svg>
            <div class="camera-message">
              <span class="camera-icon" id="cameraIcon" aria-hidden="true">
                <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round"><path d="M4 7h3l1.5-2h7L17 7h3v12H4z"/><circle cx="12" cy="13" r="4"/></svg>
              </span>
              <h3 id="cameraMessageTitle">Live image unavailable</h3>
              <p id="cameraMessageText">The ESP32 API currently provides sensor readings, but no camera image or video stream.</p>
            </div>
          </div>
          <div class="camera-caption"><span>Image status</span><span id="cameraCaptionMessage">Camera endpoint not configured</span></div>
        </section>
        <section class="panel" aria-labelledby="assetInfoTitle">
          <div class="panel-heading">
            <div>
              <h2 id="assetInfoTitle">Asset information</h2>
              <p class="section-description">Location data and clearly labeled sample asset details</p>
            </div>
          </div>
          <div class="report-facts">
            <div class="report-fact"><span class="report-fact-label">Location</span><span class="report-fact-value" id="reportLocation">—</span></div>
            <div class="report-fact"><span class="report-fact-label">District</span><span class="report-fact-value" id="reportDistrict">—</span></div>
            <div class="report-fact"><span class="report-fact-label">Bin type</span><span class="report-fact-value" id="reportBinType">Not provided by API</span></div>
            <div class="report-fact"><span class="report-fact-label">Waste category</span><span class="report-fact-value" id="reportWasteCategory">Not provided by API</span></div>
            <div class="report-fact"><span class="report-fact-label">Bin capacity</span><span class="report-fact-value" id="reportCapacity">Not provided by API</span></div>
            <div class="report-fact"><span class="report-fact-label">Waste quantity / weight</span><span class="report-fact-value" id="reportQuantity">Not measured by current sensors</span></div>
            <div class="report-fact"><span class="report-fact-label">Container material</span><span class="report-fact-value" id="reportMaterial">Not provided by API</span></div>
            <div class="report-fact"><span class="report-fact-label">Placement</span><span class="report-fact-value" id="reportPlacement">Village-level only</span></div>
          </div>
        </section>
      </div>
      <div class="report-column">
        <section class="panel" aria-labelledby="sensorReportTitle">
          <div class="panel-heading">
            <div>
              <h2 id="sensorReportTitle">Sensor report</h2>
              <p class="section-description">Current telemetry for this bin</p>
            </div>
          </div>
          <div class="report-reading">
            <div class="report-reading-top">
              <div>
                <div class="report-reading-label" id="reportFillLabel">Fill level</div>
                <div class="report-reading-value" id="reportFillValue">—%</div>
              </div>
              <div class="report-reading-state">
                <span class="status-badge status-normal" id="reportFillState">Normal</span>
                <div class="report-reading-label" id="reportFillContext">Sensor reading</div>
              </div>
            </div>
            <div class="progress-track" id="reportProgressTrack" role="progressbar" aria-label="Selected bin fill level" aria-valuemin="0" aria-valuemax="100" aria-valuenow="0">
              <div class="progress-fill" id="reportProgress" style="width:0%"></div>
            </div>
            <div class="report-reading-meta">
              <div class="report-fact"><span class="report-fact-label">Sensor distance</span><span class="report-fact-value" id="reportDistance">—</span></div>
              <div class="report-fact"><span class="report-fact-label">Last seen</span><span class="report-fact-value" id="reportLastSeen">—</span></div>
              <div class="report-fact"><span class="report-fact-label">Connectivity</span><span class="report-fact-value" id="reportConnection">—</span></div>
              <div class="report-fact"><span class="report-fact-label">Data source</span><span class="report-fact-value" id="reportSource">—</span></div>
            </div>
          </div>
        </section>
        <aside class="report-note" id="reportNote">
          <strong id="reportNoteTitle">Data availability</strong>
          <span id="reportNoteText">The current <code>/api</code> response has no camera feed, bin capacity, waste weight, waste category, or bin-type fields. These details are left unreported rather than estimated.</span>
        </aside>
      </div>
    </section>
  </section>

  <footer>
    <span><strong>Garbage Management System</strong> · Smart Waste Monitoring · IoT</span>
    <span>Designed &amp; developed by Manish Pal</span>
    <span id="hostAddress">Local network · connecting</span>
  </footer>
</div>
<script>
'use strict';

let data = null;
let selectedVillageId = null;
let selectedBinId = null;
let lastSuccessfulUpdate = 0;
let refreshInProgress = false;
const $ = id => document.getElementById(id);
const MAX_FILL = 100;
const API_TIMEOUT_MS = 4500;
const POLL_INTERVAL_MS = 10000;
const DEMO_ASSET_PROFILES = {
  maliyana: {
    'BIN-01': { capacityLiters: 240, waste: 'Wet / organic', stream: 'wet' },
    'BIN-02': { capacityLiters: 240, waste: 'Dry / recyclable', stream: 'dry' },
    'MLY-3': { capacityLiters: 120, waste: 'Mixed municipal', stream: 'mixed' },
    'MLY-4': { capacityLiters: 240, waste: 'Wet / organic', stream: 'wet' },
    'MLY-5': { capacityLiters: 120, waste: 'Dry / recyclable', stream: 'dry' },
    'MLY-6': { capacityLiters: 240, waste: 'Mixed municipal', stream: 'mixed' },
    'MLY-7': { capacityLiters: 120, waste: 'Wet / organic', stream: 'wet' },
    'MLY-8': { capacityLiters: 240, waste: 'Dry / recyclable', stream: 'dry' },
    'MLY-9': { capacityLiters: 120, waste: 'Mixed municipal', stream: 'mixed' },
    'MLY-10': { capacityLiters: 240, waste: 'Wet / organic', stream: 'wet' }
  },
  noida: {
    'NOI-1': { capacityLiters: 240, waste: 'Wet / organic', stream: 'wet' },
    'NOI-2': { capacityLiters: 240, waste: 'Dry / recyclable', stream: 'dry' },
    'NOI-3': { capacityLiters: 120, waste: 'Mixed municipal', stream: 'mixed' },
    'NOI-4': { capacityLiters: 240, waste: 'Dry / recyclable', stream: 'dry' },
    'NOI-5': { capacityLiters: 120, waste: 'Wet / organic', stream: 'wet' }
  }
};

function escapeHtml(value) {
  return String(value ?? '').replace(/[&<>"']/g, character => ({
    '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'
  })[character]);
}

function validatePayload(payload) {
  if (!payload || typeof payload !== 'object' || !Array.isArray(payload.villages)) {
    throw new Error('Invalid monitoring response');
  }
  const villages = payload.villages.map(village => {
    if (!village || typeof village.id !== 'string' || typeof village.name !== 'string' ||
        typeof village.district !== 'string' || !Array.isArray(village.bins)) {
      throw new Error('Invalid location data');
    }
    const bins = village.bins.map(bin => {
      const fill = Number(bin && bin.fill);
      if (!bin || typeof bin.id !== 'string' || !bin.id || !Number.isFinite(bin.fill) ||
          fill < 0 || fill > MAX_FILL || (bin.source !== 'LIVE' && bin.source !== 'DEMO') ||
          typeof bin.online !== 'boolean') {
        throw new Error('Invalid bin data');
      }
      const distance = bin.distanceCm;
      const lastSeen = bin.lastSeenSecondsAgo;
      return {
        id: bin.id,
        fill,
        source: bin.source,
        online: bin.online,
        distanceCm: Number.isFinite(distance) ? distance : -1,
        lastSeenSecondsAgo: Number.isFinite(lastSeen) ? lastSeen : -1
      };
    });
    return { id: village.id, name: village.name, district: village.district, bins };
  });
  return { host: typeof payload.host === 'string' ? payload.host : '', villages };
}

function getStats(village) {
  const bins = village.bins;
  const liveBins = bins.filter(bin => bin.source === 'LIVE');
  const onlineBins = liveBins.filter(bin => bin.online);
  const averageBins = bins.filter(bin => bin.source === 'DEMO' || bin.online);
  return {
    total: bins.length,
    live: liveBins.length,
    demo: bins.filter(bin => bin.source === 'DEMO').length,
    online: onlineBins.length,
    offline: liveBins.length - onlineBins.length,
    critical: onlineBins.filter(bin => bin.fill >= 90).length,
    attention: onlineBins.filter(bin => bin.fill >= 70 && bin.fill < 90).length,
    normal: onlineBins.filter(bin => bin.fill < 70).length,
    average: averageBins.length
      ? Math.round(averageBins.reduce((sum, bin) => sum + bin.fill, 0) / averageBins.length)
      : 0
  };
}

function fillState(fill) {
  if (fill >= 90) return 'critical';
  if (fill >= 70) return 'attention';
  return 'normal';
}

function timeAgo(seconds) {
  if (!Number.isFinite(seconds) || seconds < 0) return 'No readings yet';
  if (seconds < 5) return 'Just now';
  if (seconds < 60) return `${Math.floor(seconds)} sec ago`;
  const minutes = Math.floor(seconds / 60);
  if (minutes < 60) return `${minutes} min ago`;
  const hours = Math.floor(minutes / 60);
  return `${hours} hr ago`;
}

function updateConnection(state, message) {
  const connection = $('connection');
  connection.dataset.state = state;
  $('connectionText').textContent = message;
  const notice = $('connectionNotice');
  if (state === 'stale' || state === 'disconnected') {
    notice.dataset.state = state;
    $('connectionNoticeText').textContent = data
      ? `${state === 'disconnected' ? 'Network disconnected' : 'Connection interrupted'}. Showing the last successful update from ${new Date(lastSuccessfulUpdate).toLocaleTimeString()}; readings may be outdated.`
      : 'Unable to connect to the monitoring system. Check the local network and retry.';
    notice.classList.remove('hidden');
    $('initialError').classList.toggle('hidden', Boolean(data));
  } else {
    notice.classList.add('hidden');
    $('initialError').classList.add('hidden');
  }
}

function renderOverview() {
  const villages = data.villages;
  const allBins = villages.flatMap(village => village.bins);
  const allStats = villages.map(getStats);
  const totalCritical = allStats.reduce((sum, stats) => sum + stats.critical, 0);
  const totalAttention = allStats.reduce((sum, stats) => sum + stats.attention, 0);
  const online = allStats.reduce((sum, stats) => sum + stats.online, 0);
  const averageBins = allBins.filter(bin => bin.source === 'DEMO' || bin.online);
  const average = averageBins.length
    ? Math.round(averageBins.reduce((sum, bin) => sum + bin.fill, 0) / averageBins.length)
    : 0;
  $('kpiLocations').textContent = villages.length;
  $('kpiBins').textContent = allBins.length;
  $('kpiCritical').textContent = totalCritical;
  $('kpiAttention').textContent = totalAttention;
  $('kpiOnline').textContent = online;
  $('kpiAverage').textContent = `${average}%`;
  $('lastUpdated').textContent = `Updated ${new Date(lastSuccessfulUpdate).toLocaleTimeString()}`;
  $('hostAddress').textContent = data.host ? `Host: ${data.host}` : 'Host address unavailable';
}

function matchesFilter(village, filter) {
  const stats = getStats(village);
  if (filter === 'critical') return stats.critical > 0;
  if (filter === 'attention') return stats.attention > 0;
  if (filter === 'normal') return stats.normal > 0;
  if (filter === 'live') return stats.live > 0;
  if (filter === 'demo') return stats.demo > 0;
  return true;
}

function renderLocationCards() {
  const term = $('locationSearch').value.trim().toLocaleLowerCase();
  const filter = $('locationFilter').value;
  const sort = $('locationSort').value;
  let visible = data.villages.filter(village => {
    const nameMatches = `${village.name} ${village.district}`.toLocaleLowerCase().includes(term);
    const binMatches = village.bins.some(bin => bin.id.toLocaleLowerCase().includes(term));
    return (!term || nameMatches || binMatches) && matchesFilter(village, filter);
  });
  visible.sort((a, b) => {
    const aStats = getStats(a);
    const bStats = getStats(b);
    if (sort === 'highest') return bStats.average - aStats.average || a.name.localeCompare(b.name);
    if (sort === 'lowest') return aStats.average - bStats.average || a.name.localeCompare(b.name);
    if (sort === 'critical') return bStats.critical - aStats.critical || a.name.localeCompare(b.name);
    return a.name.localeCompare(b.name);
  });
  $('locationCount').textContent = `${visible.length} of ${data.villages.length} locations`;
  const cards = visible.map(village => {
    const stats = getStats(village);
    const fillClass = stats.average >= 90 ? 'critical' : stats.average >= 70 ? 'attention' : '';
    const chips = [
      stats.live ? `<span class="chip chip-live">${stats.online}/${stats.live} devices online</span>` : '',
      stats.demo ? `<span class="chip chip-demo">${stats.demo} demo</span>` : ''
    ].filter(Boolean).join('');
    return `<button class="location-card" type="button" data-village-id="${escapeHtml(village.id)}" aria-label="Open ${escapeHtml(village.name)}, ${escapeHtml(village.district)}">
      <span class="location-title-row"><span class="location-name">${escapeHtml(village.name)}</span><span class="location-arrow" aria-hidden="true">↗</span></span>
      <span class="location-district">${escapeHtml(village.district)} district</span>
      <span class="location-chips">${chips || '<span class="chip chip-demo">No registered bins</span>'}</span>
      <span class="location-stats">
        <span class="location-stat"><strong>${stats.total}</strong> bins</span>
        <span class="location-stat"><strong>${stats.critical}</strong> critical</span>
        <span class="location-stat"><strong>${stats.attention}</strong> attention</span>
      </span>
      <span class="location-fill"><span class="fill-caption"><span>Average fill</span><span>${stats.average}%</span></span>
        <span class="progress-track" role="progressbar" aria-label="${escapeHtml(village.name)} average fill" aria-valuemin="0" aria-valuemax="100" aria-valuenow="${stats.average}"><span class="progress-fill ${fillClass}" style="width:${stats.average}%"></span></span>
      </span>
    </button>`;
  });
  $('locationCards').innerHTML = cards.join('') || '<div class="empty-state">No locations match your search and filters. Try changing your search or filter.</div>';
  $('locationCards').setAttribute('aria-busy', 'false');
}

function collectAlerts(villages) {
  const alerts = [];
  villages.forEach(village => village.bins.forEach(bin => {
    if (bin.source !== 'LIVE') return;
    if (!bin.online) {
      alerts.push({ severity: 3, type: 'offline', village, bin, title: 'Device offline', detail: `Last seen ${timeAgo(bin.lastSeenSecondsAgo)}` });
    } else if (bin.fill >= 90) {
      alerts.push({ severity: 1, type: 'critical', village, bin, title: 'Critical fill level', detail: `${bin.fill}% full · collection required` });
    } else if (bin.fill >= 70) {
      alerts.push({ severity: 2, type: 'attention', village, bin, title: 'Collection attention', detail: `${bin.fill}% full · plan collection` });
    }
  }));
  return alerts.sort((a, b) => a.severity - b.severity || b.bin.fill - a.bin.fill);
}

function renderGlobalAlerts() {
  const alerts = collectAlerts(data.villages);
  if (!alerts.length) {
    $('globalAlerts').innerHTML = '<div class="empty-state">No critical, attention, or offline live bins detected.</div>';
    return;
  }
  $('globalAlerts').innerHTML = alerts.slice(0, 6).map(alert => `<button class="alert-item" type="button" data-village-id="${escapeHtml(alert.village.id)}" data-bin-id="${escapeHtml(alert.bin.id)}" aria-label="Open ${escapeHtml(alert.bin.id)} report in ${escapeHtml(alert.village.name)}">
    <span class="alert-marker ${alert.type}" aria-hidden="true"></span>
    <span class="alert-copy"><span class="alert-title">${escapeHtml(alert.title)} · ${escapeHtml(alert.bin.id)} · ${escapeHtml(alert.village.name)}</span><span class="alert-detail">${escapeHtml(alert.detail)}</span></span>
    <span class="alert-severity">${alert.type === 'critical' ? 'Critical' : alert.type === 'attention' ? 'Warning' : 'Offline'}</span>
  </button>`).join('');
}

function renderHome() {
  if (!data) return;
  renderOverview();
  renderLocationCards();
  renderGlobalAlerts();
}

function openVillage(id) {
  const village = data && data.villages.find(item => item.id === id);
  if (!village) return;
  selectedVillageId = id;
  selectedBinId = null;
  $('homeView').classList.add('hidden');
  $('binReportView').classList.add('hidden');
  $('detailView').classList.remove('hidden');
  renderDetail();
  window.scrollTo({ top: 0, behavior: 'smooth' });
}

function openBin(villageId, binId) {
  const village = data && data.villages.find(item => item.id === villageId);
  const bin = village && village.bins.find(item => item.id === binId);
  if (!village || !bin) return;
  selectedVillageId = villageId;
  selectedBinId = binId;
  $('homeView').classList.add('hidden');
  $('detailView').classList.add('hidden');
  $('binReportView').classList.remove('hidden');
  renderBinReport();
  window.scrollTo({ top: 0, behavior: 'smooth' });
}

function returnToLocation() {
  selectedBinId = null;
  $('binReportView').classList.add('hidden');
  $('detailView').classList.remove('hidden');
  renderDetail();
  window.scrollTo({ top: 0, behavior: 'smooth' });
}

function returnHome() {
  selectedVillageId = null;
  selectedBinId = null;
  $('detailView').classList.add('hidden');
  $('binReportView').classList.add('hidden');
  $('homeView').classList.remove('hidden');
  window.scrollTo({ top: 0, behavior: 'smooth' });
}

function renderDetail() {
  if (!data || !selectedVillageId) return;
  const village = data.villages.find(item => item.id === selectedVillageId);
  if (!village) {
    returnHome();
    return;
  }
  const stats = getStats(village);
  $('detailTitle').textContent = village.name;
  $('detailDistrict').textContent = `${village.district} district · location operations`;
  $('detailTotal').textContent = stats.total;
  $('detailAverage').textContent = `${stats.average}%`;
  $('detailCritical').textContent = stats.critical;
  $('detailAttention').textContent = stats.attention;
  $('detailStatus').innerHTML = [
    stats.live ? `<span class="chip chip-live">${stats.online} of ${stats.live} live devices online</span>` : '',
    stats.demo ? `<span class="chip chip-demo">${stats.demo} demo bins</span>` : ''
  ].filter(Boolean).join('');
  const binMarkup = village.bins.map(bin => {
    const state = fillState(bin.fill);
    const connection = bin.source === 'LIVE'
      ? `<span class="status-badge ${bin.online ? 'status-normal' : 'status-offline'}">${bin.online ? 'Online' : 'Offline'}</span>`
      : '<span class="status-badge status-demo">Demo data</span>';
    const source = bin.source === 'LIVE'
      ? '<span class="status-badge status-normal">Live</span>'
      : '<span class="status-badge status-demo">Demo</span>';
    const fillBadge = bin.source === 'DEMO'
      ? '<span class="status-badge status-demo">Illustrative fill</span>'
      : `<span class="status-badge status-${state}">${state[0].toUpperCase()}${state.slice(1)}</span>`;
    const distance = Number.isFinite(bin.distanceCm) && bin.distanceCm >= 0 ? `${bin.distanceCm.toFixed(1)} cm` : 'Not available';
    const lastSeen = bin.source === 'DEMO' ? 'Demo reading' : timeAgo(bin.lastSeenSecondsAgo);
    const fillLabel = bin.source === 'LIVE' && !bin.online ? 'Last reported fill' : 'Fill level';
    return `<button class="bin-card" type="button" data-village-id="${escapeHtml(village.id)}" data-bin-id="${escapeHtml(bin.id)}" aria-label="View full report for ${escapeHtml(bin.id)} in ${escapeHtml(village.name)}">
      <span class="bin-top"><span class="bin-id">${escapeHtml(bin.id)}</span><span class="bin-source">${source}${connection}</span></span>
      <span class="bin-reading"><span class="bin-fill-value">${bin.fill}%</span><span class="bin-fill-label">${fillLabel}</span></span>
      <span class="progress-track bin-progress" role="progressbar" aria-label="${escapeHtml(bin.id)} fill level" aria-valuemin="0" aria-valuemax="100" aria-valuenow="${bin.fill}"><span class="progress-fill ${bin.source === 'DEMO' ? 'demo' : state}" style="width:${bin.fill}%"></span></span>
      <span class="bin-top bin-state-row">${fillBadge}</span>
      <span class="bin-meta">
        <span><span class="bin-meta-label">Distance</span><span class="bin-meta-value">${distance}</span></span>
        <span><span class="bin-meta-label">Last seen</span><span class="bin-meta-value">${escapeHtml(lastSeen)}</span></span>
      </span>
    </button>`;
  });
  $('binCards').innerHTML = binMarkup.join('') || '<div class="empty-state">No bins are registered for this location.</div>';
  renderDetailAlerts(village);
  drawChart(village.bins);
}

function renderBinReport() {
  if (!data || !selectedVillageId || !selectedBinId) return;
  const village = data.villages.find(item => item.id === selectedVillageId);
  const bin = village && village.bins.find(item => item.id === selectedBinId);
  if (!village || !bin) {
    returnToLocation();
    return;
  }
  const villageProfiles = DEMO_ASSET_PROFILES[village.id];
  const demoProfile = villageProfiles && villageProfiles[bin.id];
  const state = fillState(bin.fill);
  const isLive = bin.source === 'LIVE';
  const fillContext = !isLive
    ? 'Demo value; not live sensor data'
    : bin.online
      ? 'Current sensor reading'
      : 'Last reported; device is offline';
  const sourceBadge = isLive
    ? '<span class="chip chip-live">LIVE DATA</span>'
    : '<span class="chip chip-demo">DEMO DATA</span>';
  const connectionBadge = isLive
    ? `<span class="status-badge ${bin.online ? 'status-normal' : 'status-offline'}">${bin.online ? 'ONLINE' : 'OFFLINE'}</span>`
    : '<span class="status-badge status-demo">NOT CONNECTED</span>';
  const demoProfileBadge = demoProfile
    ? '<span class="chip chip-demo">DEMO PROFILE</span>'
    : '';

  $('reportLocationLine').textContent = `${village.name} · ASSET REPORT`;
  $('binReportTitle').textContent = bin.id;
  $('reportUpdatedAt').textContent = lastSuccessfulUpdate
    ? `System updated ${new Date(lastSuccessfulUpdate).toLocaleTimeString()}`
    : 'Waiting for latest data';
  $('reportBadges').innerHTML = `${sourceBadge}${connectionBadge}${demoProfileBadge}`;
  $('reportLocation').textContent = village.name;
  $('reportDistrict').textContent = village.district;
  $('reportBinType').textContent = demoProfile
    ? `${isLive ? 'Sensor-equipped' : 'Municipal'} wheelie bin · demo profile`
    : 'Not provided by API';
  $('reportWasteCategory').textContent = demoProfile ? `${demoProfile.waste} · demo profile` : 'Not provided by API';
  $('reportCapacity').textContent = demoProfile
    ? `${demoProfile.capacityLiters} L · demo profile`
    : 'Not provided by API';
  $('reportQuantity').textContent = demoProfile
    ? `~${Math.round(demoProfile.capacityLiters * bin.fill / 100)} L · demo estimate`
    : 'Not measured by current sensors';
  $('reportMaterial').textContent = demoProfile ? 'HDPE · demo profile' : 'Not provided by API';
  $('reportPlacement').textContent = `${village.name} · exact placement unavailable`;
  $('reportFillLabel').textContent = !isLive
    ? 'Demonstration fill'
    : bin.online ? 'Live fill level' : 'Last reported fill';
  $('reportFillValue').textContent = `${bin.fill}%`;
  $('reportFillContext').textContent = fillContext;
  $('reportFillState').className = `status-badge ${isLive ? `status-${state}` : 'status-demo'}`;
  $('reportFillState').textContent = isLive
    ? `${state[0].toUpperCase()}${state.slice(1)}`
    : 'Illustrative';
  $('reportProgress').className = `progress-fill ${isLive ? state : 'demo'}`;
  $('reportProgress').style.width = `${bin.fill}%`;
  $('reportProgressTrack').setAttribute('aria-valuenow', bin.fill);
  $('reportDistance').textContent = Number.isFinite(bin.distanceCm) && bin.distanceCm >= 0
    ? `${bin.distanceCm.toFixed(1)} cm`
    : 'Not available';
  $('reportLastSeen').textContent = isLive
    ? timeAgo(bin.lastSeenSecondsAgo)
    : 'Demo data; no heartbeat';
  $('reportConnection').textContent = isLive
    ? bin.online ? 'Online' : 'Offline'
    : 'Demo inventory';
  $('reportSource').textContent = isLive ? 'Physical sensor' : 'Demonstration data';
  const cameraFrame = $('cameraFrame');
  const illustration = $('demoBinIllustration');
  const cameraIcon = $('cameraIcon');
  const reportNote = $('reportNote');
  reportNote.dataset.demo = String(Boolean(demoProfile));
  if (demoProfile) {
    cameraFrame.dataset.preview = 'demo';
    illustration.dataset.stream = demoProfile.stream;
    illustration.setAttribute(
      'aria-label',
      `${bin.id} illustrative ${demoProfile.waste} bin preview, not a live camera image`
    );
    illustration.classList.remove('hidden');
    cameraIcon.classList.add('hidden');
    $('illustrationBinId').textContent = bin.id;
    $('illustrationWasteType').textContent = demoProfile.waste.toUpperCase();
    $('cameraFeedStatus').className = 'status-badge status-demo';
    $('cameraFeedStatus').textContent = 'Demo preview';
    $('cameraTitle').textContent = 'Sample bin illustration';
    $('cameraTitleSub').textContent = 'No live camera connection';
    $('cameraMessageTitle').textContent = 'Illustrative bin preview';
    $('cameraMessageText').textContent = 'Sample visual only. This is not a live camera image or video feed.';
    $('cameraCaptionMessage').textContent = 'Illustration · not a live image';
    $('reportNoteTitle').textContent = 'Demo profile · not verified equipment data';
    $('reportNoteText').textContent = 'Type, capacity, waste stream, and material are sample values. Estimated volume is calculated from fill percentage; it is not measured by a weight or volume sensor. Live fill, distance, and connectivity still come from the ESP32 API.';
  } else {
    cameraFrame.removeAttribute('data-preview');
    illustration.classList.add('hidden');
    cameraIcon.classList.remove('hidden');
    $('cameraFeedStatus').className = 'status-badge status-offline';
    $('cameraFeedStatus').textContent = 'No image feed';
    $('cameraTitle').textContent = 'Live bin view';
    $('cameraTitleSub').textContent = 'Camera feed availability';
    $('cameraMessageTitle').textContent = 'Live image unavailable';
    $('cameraMessageText').textContent = 'The ESP32 API currently provides sensor readings, but no camera image or video stream.';
    $('cameraCaptionMessage').textContent = 'Camera endpoint not configured';
    $('reportNoteTitle').textContent = 'Data availability';
    $('reportNoteText').textContent = 'The current API does not provide camera feed, bin capacity, waste weight, waste category, or bin-type fields. These details are left unreported rather than estimated.';
  }
}

function renderDetailAlerts(village) {
  const alerts = collectAlerts([village]);
  if (!alerts.length) {
    $('detailAlerts').innerHTML = '<div class="empty-state">All monitored live bins are operating within normal limits.</div>';
    return;
  }
  $('detailAlerts').innerHTML = alerts.map(alert => `<button class="detail-alert ${alert.type}" type="button" data-village-id="${escapeHtml(village.id)}" data-bin-id="${escapeHtml(alert.bin.id)}" aria-label="Open ${escapeHtml(alert.bin.id)} report">
    <strong>${escapeHtml(alert.title)} · ${escapeHtml(alert.bin.id)}</strong>
    <span>${escapeHtml(alert.detail)}</span>
  </button>`).join('');
}

function drawChart(bins) {
  const canvas = $('fillChart');
  const width = canvas.clientWidth;
  if (!width) return;
  const height = canvas.clientHeight || 230;
  const ratio = window.devicePixelRatio || 1;
  canvas.width = Math.round(width * ratio);
  canvas.height = Math.round(height * ratio);
  const context = canvas.getContext('2d');
  if (!context) return;
  context.setTransform(ratio, 0, 0, ratio, 0, 0);
  context.clearRect(0, 0, width, height);
  canvas.setAttribute('aria-label', bins.length
    ? `Current fill levels for ${bins.length} bins in ${$('detailTitle').textContent}`
    : 'No bin readings available');
  if (!bins.length) {
    context.fillStyle = '#66756A';
    context.font = '13px system-ui, sans-serif';
    context.textAlign = 'center';
    context.fillText('No bin readings available', width / 2, height / 2);
    return;
  }
  const left = 34;
  const right = 10;
  const top = 12;
  const bottom = 48;
  const chartHeight = height - top - bottom;
  const chartWidth = Math.max(1, width - left - right);
  [0, 25, 50, 75, 100].forEach(value => {
    const y = top + chartHeight * (1 - value / 100);
    context.strokeStyle = '#E5E9E2';
    context.lineWidth = 1;
    context.beginPath();
    context.moveTo(left, y);
    context.lineTo(width - right, y);
    context.stroke();
    context.fillStyle = '#879188';
    context.font = '10px system-ui, sans-serif';
    context.textAlign = 'left';
    context.fillText(`${value}%`, 0, y - 3);
  });
  const slot = chartWidth / bins.length;
  const barWidth = Math.max(4, Math.min(28, slot * .58));
  bins.forEach((bin, index) => {
    const barHeight = chartHeight * bin.fill / 100;
    const x = left + index * slot + (slot - barWidth) / 2;
    const y = top + chartHeight - barHeight;
    context.fillStyle = bin.source === 'DEMO' ? '#9BAF98'
      : !bin.online ? '#71808B'
      : bin.fill >= 90 ? '#C7655D'
      : bin.fill >= 70 ? '#C18A43'
      : '#5F8A70';
    context.fillRect(x, y, barWidth, Math.max(2, barHeight));
    context.save();
    context.translate(x + barWidth / 2, height - 12);
    context.rotate(-Math.PI / 4);
    context.fillStyle = '#66756A';
    context.font = '10px system-ui, sans-serif';
    context.textAlign = 'right';
    context.fillText(bin.id, 0, 0, 70);
    context.restore();
  });
}

async function refresh() {
  if (refreshInProgress) return;
  refreshInProgress = true;
  if (!data) updateConnection('connecting', 'Connecting');
  const controller = new AbortController();
  const timeout = window.setTimeout(() => controller.abort(), API_TIMEOUT_MS);
  try {
    const response = await fetch('/api', { cache: 'no-store', signal: controller.signal });
    if (!response.ok) throw new Error('Monitoring API request failed');
    const payload = validatePayload(await response.json());
    data = payload;
    lastSuccessfulUpdate = Date.now();
    updateConnection('connected', 'Connected');
    renderHome();
    if (selectedBinId) renderBinReport();
    else if (selectedVillageId) renderDetail();
  } catch (error) {
    const state = data && navigator.onLine ? 'stale' : 'disconnected';
    updateConnection(state, state === 'stale' ? 'Stale data' : 'Disconnected');
    if (!data) {
      $('locationCards').setAttribute('aria-busy', 'false');
      $('locationCards').innerHTML = '<div class="empty-state">Location data is not available until the ESP32 connection is restored.</div>';
      $('globalAlerts').innerHTML = '<div class="empty-state">Current priorities are unavailable while disconnected.</div>';
    }
  } finally {
    window.clearTimeout(timeout);
    refreshInProgress = false;
  }
}

$('locationSearch').addEventListener('input', () => { if (data) renderLocationCards(); });
$('locationFilter').addEventListener('change', () => { if (data) renderLocationCards(); });
$('locationSort').addEventListener('change', () => { if (data) renderLocationCards(); });
$('locationCards').addEventListener('click', event => {
  const card = event.target.closest('[data-village-id]');
  if (card) openVillage(card.dataset.villageId);
});
$('binCards').addEventListener('click', event => {
  const card = event.target.closest('[data-bin-id]');
  if (card) openBin(card.dataset.villageId, card.dataset.binId);
});
$('globalAlerts').addEventListener('click', event => {
  const alert = event.target.closest('[data-village-id]');
  if (!alert) return;
  if (alert.dataset.binId) openBin(alert.dataset.villageId, alert.dataset.binId);
  else openVillage(alert.dataset.villageId);
});
$('detailAlerts').addEventListener('click', event => {
  const alert = event.target.closest('[data-bin-id]');
  if (alert) openBin(alert.dataset.villageId, alert.dataset.binId);
});
$('backButton').addEventListener('click', returnHome);
$('backToLocation').addEventListener('click', returnToLocation);
$('retryButton').addEventListener('click', refresh);
document.querySelectorAll('[data-action="retry"]').forEach(button => button.addEventListener('click', refresh));
$('exploreButton').addEventListener('click', () => $('locationsSection').scrollIntoView({ behavior: 'smooth' }));
window.addEventListener('resize', () => {
  const village = data && data.villages.find(item => item.id === selectedVillageId);
  if (village && !selectedBinId) drawChart(village.bins);
});
window.addEventListener('online', refresh);
window.addEventListener('offline', () => updateConnection('disconnected', 'Disconnected'));
document.addEventListener('visibilitychange', () => { if (!document.hidden) refresh(); });

refresh();
window.setInterval(() => { if (!document.hidden) refresh(); }, POLL_INTERVAL_MS);
</script>
</body>
</html>
)HTML";

// ================= SETUP ====================

void setup() {

  Serial.begin(115200);

  delay(250);

  // TFT initialization (SPI: SCK=26, MOSI=27)

  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);

  tft.initR(INITR_BLACKTAB);  // Change tab constant if your panel uses another ST7735 tab

  tft.setRotation(0);         // Portrait: 128 wide x 160 high

  tft.fillScreen(ST7735_BLACK);

  tft.setTextWrap(false);

  tftReady = true;  // Retain existing state flag/function names

  tftStage = 0;

  tftStageStarted = millis();

  updateTft();

  // Initialize live and demo bin records

  initializeBins();

  // Connect to Wi-Fi

  WiFi.mode(WIFI_STA);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to Wi-Fi");

  unsigned long start = millis();

  while (WiFi.status() != WL_CONNECTED &&

         millis() - start < 25000UL) {

    delay(400);

    Serial.print('.');

  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.print("HOST IP: ");

    Serial.println(WiFi.localIP());

  } else {

    Serial.println(

      "Wi-Fi not connected yet; reconnecting in loop."

    );

  }

  // HTTP routes

  server.on("/", HTTP_GET, []() {

    server.send_P(200, "text/html", PAGE);

  });

  server.on("/api", HTTP_GET, handleApi);

  server.on("/update", HTTP_POST, handleUpdate);

  server.onNotFound([]() {

    server.send(404, "text/plain", "Not found");

  });

  server.begin();

  Serial.println("GMS host server started.");

}

// ================= MAIN LOOP =================

void loop() {

  server.handleClient();

  updateTft();

  static unsigned long reconnectAt = 0;

  if (WiFi.status() != WL_CONNECTED &&

      millis() - reconnectAt > 5000UL) {

    reconnectAt = millis();

    WiFi.reconnect();

  }

}
