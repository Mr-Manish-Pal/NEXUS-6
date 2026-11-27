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

const char* WIFI_PASSWORD = "66666666";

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

<meta name="viewport" content="width=device-width,initial-scale=1">

<meta name="theme-color" content="#064734">

<title>Garbage Management System | Manish Pal</title>

<style>
:root{--forest:#064734;--forest2:#0b6248;--lime:#E0FFC2;--lime2:#c9f3a5;--bg:#f4f7f2;--surface:#fff;--surface2:#f7faf5;--line:#dce7dc;--ink:#15382c;--muted:#60766a;--amber:#d78b22;--red:#c74747;--shadow:0 14px 38px rgba(6,71,52,.07);--radius:20px}
*{box-sizing:border-box}html{scroll-behavior:smooth}body{margin:0;background:radial-gradient(ellipse at 88% 0%,rgba(224,255,194,.48),transparent 30%),var(--bg);color:var(--ink);font-family:Inter,ui-sans-serif,system-ui,-apple-system,"Segoe UI",sans-serif;line-height:1.5;letter-spacing:.005em}button,input,select{font:inherit}button{cursor:pointer}button:focus-visible,input:focus-visible,select:focus-visible{outline:3px solid #91c878;outline-offset:3px}.hidden{display:none!important}.wrap{width:min(1440px,calc(100% - 48px));margin:auto}.top{display:flex;justify-content:space-between;align-items:center;gap:16px;padding:17px 0;border-bottom:1px solid var(--line);position:relative}.brand{display:flex;align-items:center;gap:12px}.logo{width:46px;height:46px;display:grid;place-items:center;border-radius:15px;background:var(--forest);color:var(--lime);font-weight:950;font-size:17px;box-shadow:0 7px 18px #06473425}.brandname{font-size:12px;font-weight:950;letter-spacing:.13em;color:var(--forest)}.brandsub{font-size:11px;color:var(--muted)}.pill{display:flex;align-items:center;gap:8px;border:1px solid var(--line);border-radius:99px;padding:8px 13px;background:#ffffffc9;color:var(--muted);font-size:11px;font-weight:700}.dot{width:8px;height:8px;border-radius:50%;background:#c78a2a;box-shadow:0 0 0 4px #d78b2218}.hero{position:relative;overflow:hidden;margin:24px 0 34px;padding:clamp(28px,5vw,62px);border-radius:28px;background:linear-gradient(115deg,#063e2e 0%,#064734 58%,#0c6248 100%);color:white;box-shadow:0 22px 55px #06473424}.hero:after{content:"";position:absolute;width:390px;height:390px;border:1px solid #ffffff1c;border-radius:50%;right:-100px;top:-190px;box-shadow:0 0 0 35px #ffffff08,0 0 0 75px #ffffff06}.hero .eyebrow{color:var(--lime);font-size:10px;letter-spacing:.22em;text-transform:uppercase;font-weight:900}.hero h1{font-size:clamp(34px,5.4vw,66px);line-height:1.02;letter-spacing:-.055em;margin:15px 0 12px;max-width:780px}.grad{color:var(--lime)}.hero p{color:#d7e9dc;max-width:700px;font-size:15px}.owner{margin-top:22px;color:#c2d9ca;font-size:12px}.owner strong{display:block;color:white;font-size:20px}.btn{position:relative;z-index:1;margin-top:20px;padding:12px 17px;border:0;border-radius:12px;background:var(--lime);color:var(--forest);font-weight:900;box-shadow:0 8px 22px #0002;transition:.2s}.btn:hover{transform:translateY(-2px);background:#efffdf}.head{display:flex;align-items:end;justify-content:space-between;gap:18px;margin:22px 0 16px}h2{font-size:clamp(22px,2.5vw,29px);letter-spacing:-.045em;margin:0;color:var(--forest)}.sub{font-size:12px;color:var(--muted);margin-top:5px}.overview{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:13px;margin:0 0 24px}.overview-card,.metric{padding:17px 19px;border:1px solid var(--line);border-radius:17px;background:var(--surface);box-shadow:var(--shadow)}.ov-label,.mlabel{font-size:11px;color:var(--muted);font-weight:700}.ov-value{font-size:29px;line-height:1.2;font-weight:950;color:var(--forest);letter-spacing:-.05em;margin-top:7px}.ov-note,.mfoot{font-size:10px;color:var(--muted);margin-top:4px}.section-tools{display:flex;align-items:center;gap:10px;flex-wrap:wrap;margin:17px 0}.searchbox{flex:1;min-width:220px;position:relative}.searchbox input{width:100%;padding:12px 14px 12px 40px;border:1px solid var(--line);border-radius:12px;background:white;color:var(--ink);font-size:12px}.searchbox:before{content:"⌕";position:absolute;left:14px;top:5px;font-size:23px;color:var(--muted)}.filter{padding:12px 13px;border:1px solid var(--line);border-radius:12px;background:white;color:var(--ink);font-size:12px}.grid{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:14px}.vcard{text-align:left;color:var(--ink);padding:19px;border:1px solid var(--line);border-radius:18px;background:linear-gradient(150deg,#fff,#fbfdf9);box-shadow:0 5px 18px #06473408;transition:transform .2s,border-color .2s,box-shadow .2s;min-width:0}.vcard:hover{transform:translateY(-4px);border-color:#83b58e;box-shadow:var(--shadow)}.place{display:grid;place-items:center;width:40px;height:40px;border-radius:13px;background:var(--lime);color:var(--forest);font-size:19px;margin-bottom:15px}.vcard h3{margin:0;color:var(--forest);font-size:17px}.vcard p{font-size:11px;color:var(--muted);margin:4px 0 0}.foot{display:flex;justify-content:space-between;gap:8px;margin-top:16px;color:var(--muted);font-size:10px}.arrow{color:var(--forest);font-size:16px}.vcard .muted{margin-top:9px;color:var(--muted);font-size:10px}.notice{border:1px solid #d9e8c7;background:#f0f9e7;color:#45633b;border-radius:14px;padding:13px 15px;font-size:11px;margin:18px 0 32px}.back{border:1px solid var(--line);border-radius:11px;background:white;color:var(--forest);padding:10px 14px;font-size:12px;font-weight:800;transition:.2s}.back:hover{background:var(--lime)}.metrics{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:13px;margin:19px 0}.metric{position:relative;overflow:hidden}.metric:after{content:"";position:absolute;width:70px;height:70px;right:-26px;bottom:-28px;border-radius:50%;background:var(--lime);opacity:.55}.mval{font-size:clamp(26px,3vw,36px);font-weight:950;color:var(--forest);letter-spacing:-.055em;margin-top:7px}.cols{display:grid;grid-template-columns:1.2fr .8fr;gap:15px}.panel{background:var(--surface);border:1px solid var(--line);border-radius:20px;padding:20px;min-width:0;box-shadow:var(--shadow)}.bins{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:11px}.bin{background:var(--surface2);border:1px solid var(--line);border-radius:15px;padding:14px;min-width:0;transition:.2s}.bin:hover{border-color:#9abe9d;transform:translateY(-2px)}.btop,.frow,.meta{display:flex;align-items:center;justify-content:space-between;gap:8px}.bid{font-size:12px;font-weight:900;color:var(--forest);overflow-wrap:anywhere}.tag{font-size:9px;font-weight:950;letter-spacing:.07em;border-radius:99px;padding:5px 8px;white-space:nowrap}.live,.normal{background:#e2f5dc;color:#145c3e}.demo{background:#f1f3ec;color:#66745d}.offline,.critical{background:#fde7e5;color:#a32c2c}.attention{background:#fff0d1;color:#795000}.frow{margin-top:18px;align-items:baseline}.fnum{font-size:27px;font-weight:950;letter-spacing:-.06em;color:var(--forest)}.muted{color:var(--muted);font-size:10px}.track{height:8px;border-radius:99px;background:#e7eee5;overflow:hidden;margin-top:8px}.bar{height:100%;border-radius:99px;background:linear-gradient(90deg,#0b6248,#72a95c);transition:width .4s}.bar.amber{background:var(--amber)}.bar.red{background:var(--red)}.meta{margin-top:12px}.chart{width:100%;height:230px;display:block;margin-top:10px}.alerts{display:grid;gap:9px;margin-top:14px}.alert{border-left:3px solid var(--amber);padding:11px 12px;background:#fff7e8;border-radius:0 11px 11px 0}.alert.redline{border-color:var(--red);background:#fff0ef}.alert strong{display:block;font-size:11px;color:var(--ink)}.alert small{font-size:10px;color:var(--muted)}.empty{padding:17px 0;color:var(--muted);font-size:12px}footer{border-top:1px solid var(--line);margin-top:35px;padding:23px 0 30px;display:flex;flex-wrap:wrap;justify-content:space-between;gap:10px;font-size:10px;color:var(--muted)}
@media(max-width:1100px){.grid{grid-template-columns:repeat(3,minmax(0,1fr))}.bins{grid-template-columns:repeat(2,minmax(0,1fr))}.cols{grid-template-columns:1fr}}
@media(max-width:720px){.wrap{width:calc(100% - 24px)}.top{align-items:flex-start}.brandname{font-size:10px}.pill{font-size:10px;padding:7px 9px}.hero{padding:27px 22px;border-radius:21px}.overview,.metrics{grid-template-columns:repeat(2,minmax(0,1fr));gap:9px}.grid{grid-template-columns:repeat(2,minmax(0,1fr));gap:9px}.vcard{padding:14px}.vcard h3{font-size:15px}.bins{grid-template-columns:1fr}.panel{padding:15px}.head{align-items:flex-start;flex-direction:column}footer{flex-direction:column}}
@media(max-width:390px){.grid{grid-template-columns:1fr}.vcard{min-height:unset}.section-tools{align-items:stretch}.filter{width:100%}}
@media(prefers-reduced-motion:reduce){*{animation:none!important;transition:none!important;scroll-behavior:auto!important}}
</style>

</head>

<body>

<div class="wrap">

<header class="top">

  <div class="brand">

    <div class="logo">GM</div>

    <div>

      <div class="brandname">GARBAGE MANAGEMENT SYSTEM</div>

      <div class="brandsub">Smart sanitation · Uttar Pradesh</div>

    </div>

  </div>

  <div class="pill">

    <span class="dot" id="dot"></span>

    <span id="conn">Connecting to host</span>

  </div>

</header>

<main id="home">

  <section class="hero">

    <div class="eyebrow">Clean communities. Better operations.</div>

    <h1>

      GARBAGE<br>

      <span class="grad">MANAGEMENT</span><br>

      SYSTEM

    </h1>

    <p>

      A unified operational dashboard for village-wise bin fill levels,

      device connectivity and collection priorities across Uttar Pradesh.

    </p>

    <div class="owner">

      Designed and developed by

      <strong>Manish Pal</strong>

    </div>

    <button class="btn"

      onclick="document.getElementById('villages').scrollIntoView({behavior:'smooth'})">

      Explore locations\  ↗

    </button>

  </section>

  <section id="villages">

    <div class="head">

      <div>

        <h2>Locations across Uttar Pradesh</h2>

        <div class="sub">

          Select a location to inspect its registered bins and status.

        </div>

      </div>

      <div class="muted" id="refresh">Waiting for host data</div>

    </div>

    <div class="overview">
      <div class="overview-card"><div class="ov-label">TOTAL LOCATIONS</div><div class="ov-value" id="ovLocations">—</div><div class="ov-note">Registered service areas</div></div>
      <div class="overview-card"><div class="ov-label">TOTAL BINS</div><div class="ov-value" id="ovBins">—</div><div class="ov-note">Live + demo inventory</div></div>
      <div class="overview-card"><div class="ov-label">LIVE DEVICES ONLINE</div><div class="ov-value" id="ovOnline">—</div><div class="ov-note">Heartbeat within 60 seconds</div></div>
      <div class="overview-card"><div class="ov-label">AVERAGE FILL LEVEL</div><div class="ov-value" id="ovFill">—</div><div class="ov-note">Across registered inventory</div></div>
    </div>
    <div class="section-tools">
      <div class="searchbox"><input id="locationSearch" type="search" placeholder="Search location or district..." oninput="renderCards()" aria-label="Search locations"></div>
      <select class="filter" id="locationFilter" onchange="renderCards()" aria-label="Filter locations"><option value="all">All locations</option><option value="live">Locations with live devices</option><option value="demo">Demo inventory</option></select>
    </div>
    <div class="grid" id="cards"></div>

    <div class="notice">

      <b>DATA INTEGRITY:</b>

      Only BIN-01 and BIN-02 in Maliyana are configured as physical devices.

      Other inventory and fill levels are demo data until sensors are

      installed and registered.

    </div>

  </section>

</main>

<main id="detail" class="hidden">

  <section style="padding-top:28px">

    <button class="back" onclick="home()">← All locations</button>

    <div class="head">

      <div>

        <div class="eyebrow" id="district">LOCATION OPERATIONS</div>

        <h2 id="vtitle">Location</h2>

        <div class="sub">

          Bin inventory, telemetry and collection priorities

        </div>

      </div>

      <div class="pill" id="updated">Updating…</div>

    </div>

  </section>

  <section class="metrics">

    <div class="metric">

      <div class="mlabel">Registered bins</div>

      <div class="mval" id="mtotal">—</div>

      <div class="mfoot">Live and demo inventory</div>

    </div>

    <div class="metric">

      <div class="mlabel">Devices online</div>

      <div class="mval" id="monline">—</div>

      <div class="mfoot">Heartbeat in last 60 seconds</div>

    </div>

    <div class="metric">

      <div class="mlabel">Critical live bins</div>

      <div class="mval" id="mcritical">—</div>

      <div class="mfoot">At least 90% full</div>

    </div>

    <div class="metric">

      <div class="mlabel">Average fill</div>

      <div class="mval" id="mavg">—</div>

      <div class="mfoot">Includes demo inventory</div>

    </div>

  </section>

  <section class="cols">

    <div class="panel">

      <div class="head">

        <div>

          <h2>Bin status</h2>

          <div class="sub">Source label is shown on every bin</div>

        </div>

      </div>

      <div class="bins" id="bins"></div>

    </div>

    <div>

      <div class="panel">

        <h2>Collection priorities</h2>

        <div class="sub">Live alerts are separated from demo notices.</div>

        <div class="alerts" id="alerts"></div>

      </div>

      <div class="panel" style="margin-top:14px">

        <h2>Fill-level comparison</h2>

        <div class="sub">All registered bins in this location</div>

        <canvas id="chart" class="chart" height="220"></canvas>

      </div>

    </div>

  </section>

</main>

<footer>

  <span>Garbage Management System · By Manish Pal</span>

  <span id="host">Host: connecting</span>

  <span>Prototype dashboard · local network</span>

</footer>

</div>

<script>

let data = null;

let selected = null;

const $ = id => document.getElementById(id);

const esc = s =>

  String(s ?? '').replace(/[&<>"']/g, c => ({

    '&': '&amp;',

    '<': '&lt;',

    '>': '&gt;',

    '"': '&quot;',

    "'": '&#39;'

  }[c]));

function stats(v) {

  let b = v.bins || [];

  let live = b.filter(x => x.source === 'LIVE');

  let online = live.filter(x => x.online).length;

  let critical = live.filter(x => x.online && x.fill >= 90).length;

  return {

    total: b.length,

    online,

    critical,

    avg: b.length

      ? Math.round(

          b.reduce((a, x) => a + (+x.fill || 0), 0) / b.length

        )

      : 0

  };

}

function renderCards() {
  const all = data?.villages || [];
  const allBins = all.flatMap(v => v.bins || []);
  const liveOnline = allBins.filter(b => b.source === 'LIVE' && b.online).length;
  const average = allBins.length
    ? Math.round(allBins.reduce((sum, b) => sum + (+b.fill || 0), 0) / allBins.length)
    : 0;
  $('ovLocations').textContent = all.length;
  $('ovBins').textContent = allBins.length;
  $('ovOnline').textContent = liveOnline;
  $('ovFill').textContent = average + '%';

  const term = ($('locationSearch')?.value || '').trim().toLowerCase();
  const filter = $('locationFilter')?.value || 'all';
  const visible = all.filter(v => {
    const matches = (v.name + ' ' + v.district).toLowerCase().includes(term);
    const hasLive = (v.bins || []).some(b => b.source === 'LIVE');
    const hasDemo = (v.bins || []).some(b => b.source === 'DEMO');
    return matches && (filter === 'all' || (filter === 'live' && hasLive) || (filter === 'demo' && hasDemo));
  });

  $('cards').innerHTML = visible.map(v => {
    let s = stats(v);
    let demo = v.bins.filter(b => b.source === 'DEMO').length;
    return `
      <button class="vcard" onclick="openVillage('${esc(v.id)}')">
        <div class="place">⌖</div>
        <h3>${esc(v.name)}</h3>
        <p>District: ${esc(v.district)}</p>
        <div class="foot">
          <span>${s.total} bins · ${s.online} online</span>
          <span class="arrow">↗</span>
        </div>
        <div class="muted">${demo} demo entries · ${s.critical} critical live</div>
      </button>
    `;
  }).join('') || '<div class="empty">No matching locations. Try another search or filter.</div>';
}

function label(b) {

  if (b.source === 'DEMO') return 'DEMO';

  if (!b.online) return 'OFFLINE';

  if (b.fill >= 90) return 'CRITICAL';

  if (b.fill >= 70) return 'ATTENTION';

  return 'NORMAL';

}

function cls(b) {

  if (b.source === 'DEMO') return 'demo';

  if (!b.online) return 'offline';

  if (b.fill >= 90) return 'critical';

  if (b.fill >= 70) return 'attention';

  return 'normal';

}

function bar(b) {

  return b.fill >= 90 ? 'red' : b.fill >= 70 ? 'amber' : '';

}

function openVillage(id) {

  selected = id;

  $('home').classList.add('hidden');

  $('detail').classList.remove('hidden');

  renderDetail();

  window.scrollTo({top: 0, behavior: 'smooth'});

}

function home() {

  selected = null;

  $('detail').classList.add('hidden');

  $('home').classList.remove('hidden');

  window.scrollTo({top: 0, behavior: 'smooth'});

}

function renderDetail() {

  let v = data?.villages?.find(x => x.id === selected);

  if (!v) {

    home();

    return;

  }

  let b = v.bins || [];

  let s = stats(v);

  $('vtitle').textContent = v.name;

  $('district').textContent =

    v.district + ' DISTRICT · LOCATION OPERATIONS';

  $('mtotal').textContent = s.total;

  $('monline').textContent = s.online;

  $('mcritical').textContent = s.critical;

  $('mavg').textContent = s.avg + '%';

  $('updated').textContent = 'Updated ' + new Date().toLocaleTimeString();

  $('bins').innerHTML = b.map(x => {

    let f = Math.max(0, Math.min(100, +x.fill || 0));

    let d = Number(x.distanceCm);

    let distance =

      Number.isFinite(d) && d >= 0

        ? d.toFixed(1) + ' cm'

        : '—';

    return `

      <article class="bin">

        <div class="btop">

          <span class="bid">${esc(x.id)}</span>

          <span class="tag ${

            x.source === 'DEMO' ? 'demo' :

            x.online ? 'live' : 'offline'

          }">

            ${

              x.source === 'DEMO' ? 'DEMO DATA' :

              x.online ? 'LIVE' : 'OFFLINE'

            }

          </span>

        </div>

        <div class="frow">

          <span class="muted">Fill level</span>

          <span class="fnum">${f}%</span>

        </div>

        <div class="track">

          <div class="bar ${bar(x)}" style="width:${f}%"></div>

        </div>

        <div class="meta">

          <span class="tag ${cls(x)}">${label(x)}</span>

          <span class="muted">Distance ${distance}</span>

        </div>

      </article>

    `;

  }).join('');

  let critical = b.filter(

    x => x.source === 'LIVE' && x.online && x.fill >= 90

  );

  let attention = b.filter(

    x => x.source === 'LIVE' &&

         x.online &&

         x.fill >= 70 &&

         x.fill < 90

  );

  let offline = b.filter(

    x => x.source === 'LIVE' && !x.online

  );

  let demo = b.filter(

    x => x.source === 'DEMO' && x.fill >= 90

  );

  let out = '';

  critical.forEach(x => {

    out += `

      <div class="alert redline">

        <strong>${esc(x.id)} · Critical live reading</strong>

        <small>${x.fill}% full. Arrange inspection and collection.</small>

      </div>

    `;

  });

  attention.forEach(x => {

    out += `

      <div class="alert">

        <strong>${esc(x.id)} · Collection attention</strong>

        <small>${x.fill}% full. Plan collection.</small>

      </div>

    `;

  });

  offline.forEach(x => {

    out += `

      <div class="alert">

        <strong>${esc(x.id)} · Device offline</strong>

        <small>No recent heartbeat. Check power and network.</small>

      </div>

    `;

  });

  demo.forEach(x => {

    out += `

      <div class="alert">

        <strong>${esc(x.id)} · Demo-only notice</strong>

        <small>Illustrative value, not a real collection alert.</small>

      </div>

    `;

  });

  $('alerts').innerHTML =

    out || '<div class="empty">No current live collection alerts.</div>';

  drawChart(b);

}

function drawChart(b) {

  let c = $('chart');

  let w = c.clientWidth || 300;

  let h = 220;

  let dpr = window.devicePixelRatio || 1;

  c.width = w * dpr;

  c.height = h * dpr;

  let x = c.getContext('2d');

  x.scale(dpr, dpr);

  x.clearRect(0, 0, w, h);

  let left = 25;

  let top = 10;

  let bottom = 42;

  let hh = h - top - bottom;

  for (let p = 0; p <= 100; p += 25) {

    let y = top + hh - hh * p / 100;

    x.strokeStyle = '#dce7dc';

    x.beginPath();

    x.moveTo(left, y);

    x.lineTo(w - 5, y);

    x.stroke();

    x.fillStyle = '#60766a';

    x.font = '10px system-ui';

    x.fillText(p + '%', 0, y - 3);

  }

  let usable = w - left - 6;

  let slot = usable / Math.max(1, b.length);

  let bw = Math.max(3, Math.min(20, slot - 4));

  b.forEach((v, i) => {

    let val = Math.max(0, Math.min(100, +v.fill || 0));

    let bh = hh * val / 100;

    let xx = left + i * slot + 2;

    x.fillStyle =

      v.source === 'DEMO' ? '#a7b39f' :

      val >= 90 ? '#B42332' :

      val >= 70 ? '#D08A18' :

      '#0b6248';

    x.fillRect(xx, top + hh - bh, bw, bh);

    x.save();

    x.translate(xx + bw / 2, h - 21);

    x.rotate(-Math.PI / 4);

    x.fillStyle = '#60766a';

    x.textAlign = 'right';

    x.fillText(v.id, 0, 0);

    x.restore();

  });

}

async function refresh() {

  try {

    let r = await fetch('/api', {cache: 'no-store'});

    if (!r.ok) {

      throw Error();

    }

    data = await r.json();

    $('conn').textContent = 'Host connected';

    $('dot').style.background = 'var(--green)';

    $('host').textContent = 'Host: ' + data.host;

    $('refresh').textContent =

      'Updated ' + new Date().toLocaleTimeString();

    renderCards();

    if (selected) {

      renderDetail();

    }

  } catch (e) {

    $('conn').textContent = 'Host unavailable';

    $('dot').style.background = 'var(--red)';

    $('host').textContent = 'Host: reconnecting';

  }

}

window.addEventListener('resize', () => {

  if (selected && data) {

    renderDetail();

  }

});

refresh();

setInterval(refresh, 2500);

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
