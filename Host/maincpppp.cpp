#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

// =====================================================
// 1. WIFI CONFIGURATION
// =====================================================

const char* WIFI_SSID = "Manish";
const char* WIFI_PASSWORD = "66666666";

// =====================================================
// 2. SYSTEM CONFIGURATION
// =====================================================

#define TOTAL_REAL_ROOMS 7

const unsigned long OFFLINE_TIMEOUT = 8000;
const unsigned long WIFI_RETRY_INTERVAL = 5000;

WebServer server(80);

String clientData[TOTAL_REAL_ROOMS];

unsigned long lastSeen[TOTAL_REAL_ROOMS] = {0};

bool clientReceived[TOTAL_REAL_ROOMS] = {false};

unsigned long lastWiFiAttempt = 0;

// =====================================================
// 3. COMPLETE WEB DASHBOARD
// =====================================================

const char DASHBOARD[] PROGMEM = R"MONITOR(

<!DOCTYPE html>
<html lang="en">

<head>

<meta charset="UTF-8">

<meta name="viewport"
content="width=device-width, initial-scale=1.0">

<meta name="theme-color" content="#101d31">

<title>Smart Monitoring | Command Center</title>

<style>

:root {
    --bg: #f3f6fa;
    --white: #ffffff;
    --navy: #14243b;
    --navy2: #1c304c;
    --text: #25364c;
    --muted: #8794a6;
    --border: #e6ebf1;

    --green: #168657;
    --green-bg: #eaf7f0;

    --red: #dc4545;
    --red-bg: #fff0f0;

    --blue: #3478d4;
    --blue-bg: #edf4ff;

    --orange: #d68b25;
    --orange-bg: #fff6e8;
}

* {
    box-sizing: border-box;
    margin: 0;
    padding: 0;
}

body {
    font-family: Inter, Arial, sans-serif;
    background: var(--bg);
    color: var(--text);
    min-height: 100vh;
}

button {
    font-family: inherit;
    cursor: pointer;
}

/* ================= HEADER ================= */

.header {
    background: var(--navy);
    color: white;
    padding: 17px 4%;
    display: flex;
    justify-content: space-between;
    align-items: center;
    gap: 18px;
    flex-wrap: wrap;
}

.brand {
    display: flex;
    align-items: center;
    gap: 13px;
}

.brand-icon {
    width: 42px;
    height: 42px;
    background: #ffffff15;
    border: 1px solid #ffffff20;
    border-radius: 11px;
    display: grid;
    place-items: center;
    font-size: 21px;
}

.brand h1 {
    font-size: 17px;
    letter-spacing: .7px;
}

.brand p {
    font-size: 10px;
    color: #b5c2d3;
    margin-top: 5px;
    letter-spacing: 1px;
}

.header-right {
    display: flex;
    gap: 10px;
    align-items: center;
    flex-wrap: wrap;
}

.header-chip {
    background: #ffffff12;
    border: 1px solid #ffffff1a;
    padding: 9px 12px;
    border-radius: 8px;
    font-size: 11px;
    color: #e0e8f2;
}

/* ================= MAIN ================= */

main {
    max-width: 1550px;
    margin: auto;
    padding: 27px 4%;
}

.top-line {
    display: flex;
    justify-content: space-between;
    align-items: center;
    gap: 15px;
    flex-wrap: wrap;
    margin-bottom: 23px;
}

.heading h2 {
    font-size: 23px;
    color: var(--navy);
}

.heading p {
    font-size: 12px;
    color: var(--muted);
    margin-top: 6px;
}

.live-indicator {
    display: flex;
    align-items: center;
    gap: 8px;
    font-size: 11px;
    font-weight: bold;
    color: var(--green);
}

.live-dot {
    width: 8px;
    height: 8px;
    background: #20a76a;
    border-radius: 50%;
    box-shadow: 0 0 0 4px #20a76a20;
    animation: pulse 1.5s infinite;
}

@keyframes pulse {
    50% { opacity: .35; }
}

/* ================= OVERVIEW ================= */

.summary {
    display: grid;
    grid-template-columns: repeat(4, 1fr);
    gap: 13px;
    margin-bottom: 25px;
}

.summary-card {
    background: white;
    padding: 19px;
    border: 1px solid var(--border);
    border-radius: 12px;
}

.summary-label {
    font-size: 11px;
    color: var(--muted);
    letter-spacing: .5px;
}

.summary-value {
    font-size: 29px;
    font-weight: 750;
    margin-top: 10px;
    color: var(--navy);
}

.summary-note {
    font-size: 10px;
    color: var(--muted);
    margin-top: 5px;
}

.red-text { color: var(--red); }
.green-text { color: var(--green); }

/* ================= TOOLBAR ================= */

.toolbar {
    background: white;
    border: 1px solid var(--border);
    border-radius: 12px;
    padding: 15px 17px;
    margin-bottom: 22px;

    display: flex;
    justify-content: space-between;
    align-items: center;
    gap: 14px;
    flex-wrap: wrap;
}

.toolbar-title {
    font-size: 13px;
    font-weight: bold;
    color: var(--navy);
}

.toolbar-subtitle {
    font-size: 10px;
    color: var(--muted);
    margin-top: 4px;
}

.toggle {
    display: flex;
    align-items: center;
    gap: 10px;
    font-size: 11px;
    color: var(--text);
    font-weight: bold;
}

.switch {
    position: relative;
    width: 43px;
    height: 24px;
    display: inline-block;
}

.switch input {
    opacity: 0;
    width: 0;
    height: 0;
}

.slider {
    position: absolute;
    inset: 0;
    background: #ccd4df;
    border-radius: 20px;
    transition: .2s;
}

.slider:before {
    content: "";
    position: absolute;
    width: 18px;
    height: 18px;
    left: 3px;
    top: 3px;
    border-radius: 50%;
    background: white;
    transition: .2s;
}

.switch input:checked + .slider {
    background: var(--blue);
}

.switch input:checked + .slider:before {
    transform: translateX(19px);
}

/* ================= ROOM GRID ================= */

.room-heading {
    font-size: 16px;
    color: var(--navy);
    margin-bottom: 13px;
    display: flex;
    justify-content: space-between;
    align-items: center;
    gap: 10px;
}

.room-heading small {
    font-size: 10px;
    color: var(--muted);
    font-weight: normal;
}

.room-grid {
    display: grid;
    grid-template-columns: repeat(4, minmax(0, 1fr));
    gap: 15px;
}

.room-card {
    background: white;
    border: 1px solid var(--border);
    border-left: 4px solid var(--green);
    border-radius: 11px;
    padding: 18px;
    cursor: pointer;
    min-width: 0;
    transition: transform .2s, box-shadow .2s;
    position: relative;
}

.room-card:hover {
    transform: translateY(-3px);
    box-shadow: 0 8px 22px #172b4510;
}

.room-card.normal {
    border: 1px solid #b9e4c9;
    border-left: 6px solid var(--green);
    background: #e7f7ed;
}

.room-card.normal h3 { color: #11633f; }
.room-card.normal p { color: #39785a; }

.room-card.alert {
    border: 1px solid #f1b2b2;
    border-left: 6px solid #d92727;
    background: #ffe1e1;
    box-shadow: 0 5px 18px #d9272720;
}

.room-card.alert h3 { color: #8f1717; }
.room-card.alert p { color: #a33b3b; }
.room-card.alert .room-card-bottom {
    border-top-color: #efb5b5;
    color: #a52d2d;
    font-weight: 700;
}

.room-card.offline {
    border: 1px solid #d9dee6;
    border-left: 6px solid #8b96a5;
    background: #eef1f5;
}

.servo-stage {
    height: 104px;
    margin-top: 14px;
    position: relative;
    overflow: hidden;
    border-radius: 9px;
    background: linear-gradient(180deg,#f7f9fc,#edf2f7);
    border: 1px solid #e5ebf2;
}
.servo-base {
    position: absolute;
    width: 54px;
    height: 13px;
    left: 50%;
    bottom: 8px;
    transform: translateX(-50%);
    border-radius: 5px;
    background: #334b68;
}
.servo-arm {
    position: absolute;
    width: 7px;
    height: 43px;
    left: calc(50% - 3.5px);
    bottom: 18px;
    border-radius: 7px;
    background: linear-gradient(90deg,#2465b6,#5b9bea);
    transform-origin: 50% 100%;
    transition: transform .75s cubic-bezier(.2,.75,.25,1);
    box-shadow: 0 2px 5px #173b6628;
}
.servo-center {
    position: absolute;
    width: 15px;
    height: 15px;
    left: calc(50% - 7.5px);
    bottom: 12px;
    border-radius: 50%;
    background: #1c3553;
    border: 3px solid #9db8d8;
    z-index: 2;
}
.servo-angle-label {
    position: absolute;
    right: 9px;
    top: 8px;
    color: #52647a;
    font-size: 10px;
    font-weight: 700;
}

.room-card.demo {
    border-left-color: var(--blue);
    background: #fbfdff;
}

.room-card.attention {
    border-left-color: var(--orange);
}

.room-card-top {
    display: flex;
    justify-content: space-between;
    align-items: flex-start;
    gap: 8px;
}

.room-card h3 {
    font-size: 14px;
    color: var(--navy);
}

.room-card p {
    color: var(--muted);
    font-size: 10px;
    margin-top: 6px;
}

.room-symbol {
    font-size: 23px;
    margin-top: 12px;
}

.room-status {
    font-size: 9px;
    font-weight: bold;
    border-radius: 20px;
    padding: 6px 9px;
    white-space: nowrap;
}

.status-online {
    background: var(--green-bg);
    color: var(--green);
}

.status-alert {
    background: var(--red-bg);
    color: var(--red);
}

.status-offline {
    background: #f0f1f3;
    color: #737e8e;
}

.status-attention {
    background: var(--orange-bg);
    color: var(--orange);
}

.status-demo {
    background: var(--blue-bg);
    color: var(--blue);
}

.room-card-bottom {
    border-top: 1px solid var(--border);
    padding-top: 11px;
    margin-top: 14px;
    font-size: 10px;
    color: var(--muted);
    display: flex;
    justify-content: space-between;
    gap: 5px;
}

/* ================= ALERT BANNER ================= */

.alert-banner {
    display: none;
    background: var(--red-bg);
    border: 1px solid #ffd4d4;
    border-radius: 10px;
    padding: 14px 17px;
    color: var(--red);
    font-size: 12px;
    font-weight: bold;
    margin-bottom: 20px;
}

/* ================= DETAIL PAGE ================= */

.back-button {
    background: white;
    border: 1px solid var(--border);
    color: var(--navy);
    padding: 10px 15px;
    border-radius: 8px;
    font-size: 11px;
    font-weight: bold;
}

.back-button:hover {
    background: var(--blue-bg);
}

.detail-title {
    margin: 23px 0;
}

.detail-title h2 {
    color: var(--navy);
    font-size: 25px;
}

.detail-title p {
    font-size: 11px;
    color: var(--muted);
    margin-top: 7px;
}

.detail-status {
    display: flex;
    gap: 10px;
    align-items: center;
    flex-wrap: wrap;
    margin-top: 13px;
}

.detail-status span {
    font-size: 10px;
    padding: 7px 10px;
    border-radius: 20px;
    font-weight: bold;
}

.sensor-grid {
    display: grid;
    grid-template-columns: repeat(3, minmax(0, 1fr));
    gap: 14px;
    margin-bottom: 23px;
}

.sensor-box {
    background: white;
    border: 1px solid var(--border);
    border-radius: 12px;
    padding: 18px;
    min-width: 0;
}

.sensor-box small {
    font-size: 10px;
    color: var(--muted);
}

.sensor-box strong {
    display: block;
    color: var(--navy);
    font-size: 28px;
    margin-top: 10px;
    overflow-wrap: anywhere;
}

.sensor-box .unit {
    font-size: 11px;
    color: var(--muted);
    margin-top: 5px;
}

.sensor-box .sensor-state {
    font-size: 13px;
    margin-top: 12px;
    font-weight: bold;
}

.good { color: var(--green); }
.bad { color: var(--red); }
.warning { color: var(--orange); }

/* ================= PROGRESS VISUAL ================= */

.progress-track {
    height: 7px;
    background: #edf0f4;
    border-radius: 20px;
    overflow: hidden;
    margin-top: 12px;
}

.progress-fill {
    height: 100%;
    background: var(--blue);
    border-radius: 20px;
    transition: width .5s ease;
}

/* ================= PANELS ================= */

.panel {
    background: white;
    border: 1px solid var(--border);
    border-radius: 12px;
    padding: 20px;
    margin-bottom: 17px;
    min-width: 0;
}

.panel-header {
    display: flex;
    justify-content: space-between;
    align-items: center;
    gap: 10px;
    flex-wrap: wrap;
    margin-bottom: 17px;
}

.panel-header h3 {
    font-size: 14px;
    color: var(--navy);
}

.panel-header small {
    color: var(--muted);
    font-size: 10px;
}

.chart-wrap {
    height: 205px;
    width: 100%;
    position: relative;
}

canvas {
    width: 100%;
    height: 100%;
    display: block;
}

.chart-empty {
    height: 160px;
    display: grid;
    place-items: center;
    color: var(--muted);
    font-size: 11px;
    background: #f8fafc;
    border-radius: 9px;
}

/* ================= RECORD TABLE ================= */

.table-wrap {
    overflow-x: auto;
}

table {
    width: 100%;
    border-collapse: collapse;
    min-width: 430px;
}

th, td {
    text-align: left;
    padding: 12px;
    border-bottom: 1px solid var(--border);
    font-size: 10px;
}

th {
    color: var(--muted);
    font-weight: bold;
    background: #f8fafc;
}

td {
    color: var(--text);
}

/* ================= ACTIONS ================= */

.action-row {
    display: flex;
    flex-wrap: wrap;
    gap: 9px;
}

.action-button {
    padding: 10px 14px;
    border: 1px solid var(--border);
    background: white;
    color: var(--navy);
    border-radius: 8px;
    font-size: 10px;
    font-weight: bold;
}

.action-button:hover {
    background: var(--blue-bg);
    border-color: #c8daf8;
}

/* ================= DEMO NOTICE ================= */

.demo-notice {
    background: var(--blue-bg);
    border: 1px solid #d8e6ff;
    border-radius: 10px;
    padding: 15px;
    font-size: 11px;
    color: #315f9e;
    margin-bottom: 18px;
}

/* ================= FOOTER ================= */

.footer {
    border-top: 1px solid var(--border);
    padding: 23px 10px;
    text-align: center;
    color: var(--muted);
    font-size: 10px;
    margin-top: 30px;
}

.hidden {
    display: none !important;
}

/* ================= RESPONSIVE ================= */

@media(max-width: 1100px) {
    .room-grid {
        grid-template-columns: repeat(3, 1fr);
    }
}

@media(max-width: 750px) {
    .room-grid {
        grid-template-columns: repeat(2, 1fr);
    }

    .summary {
        grid-template-columns: repeat(2, 1fr);
    }

    .sensor-grid {
        grid-template-columns: repeat(2, 1fr);
    }

    main {
        padding: 22px 3%;
    }
}

@media(max-width: 450px) {
    .room-grid {
        grid-template-columns: 1fr;
    }

    .sensor-grid {
        grid-template-columns: 1fr 1fr;
    }

    .header {
        padding: 15px 4%;
    }

    .brand h1 {
        font-size: 14px;
    }

    .heading h2 {
        font-size: 20px;
    }

    .sensor-box {
        padding: 13px;
    }

    .sensor-box strong {
        font-size: 22px;
    }
}

</style>
</head>

<body>

<!-- ================= HEADER ================= -->

<header class="header">

    <div class="brand">

        <div class="brand-icon">◈</div>

        <div>
            <h1>SMART MONITORING SYSTEM</h1>
            <p>INDUSTRIAL COMMAND & CONTROL CENTER</p>
        </div>

    </div>

    <div class="header-right">

        <div class="header-chip" id="networkStatus">
            ● CONNECTING
        </div>

        <div class="header-chip" id="clock">
            --:--:--
        </div>

    </div>

</header>

<main>

<!-- ================= OVERVIEW ================= -->

<section id="overviewPage">

    <div class="top-line">

        <div class="heading">
            <h2>Monitoring Overview</h2>
            <p>Centralized monitoring of all 27 rooms</p>
        </div>

        <div class="live-indicator">
            <span class="live-dot"></span>
            LIVE SYSTEM
        </div>

    </div>

    <section class="summary">

        <div class="summary-card">
            <div class="summary-label">TOTAL ROOMS</div>
            <div class="summary-value">27</div>
            <div class="summary-note">7 Real + 20 Demo</div>
        </div>

        <div class="summary-card">
            <div class="summary-label">ONLINE ROOMS</div>
            <div class="summary-value green-text" id="onlineCount">0</div>
            <div class="summary-note">Active hardware nodes</div>
        </div>

        <div class="summary-card">
            <div class="summary-label">ACTIVE ALERTS</div>
            <div class="summary-value red-text" id="alertCount">0</div>
            <div class="summary-note">Rooms requiring attention</div>
        </div>

        <div class="summary-card">
            <div class="summary-label">OFFLINE ROOMS</div>
            <div class="summary-value" id="offlineCount">7</div>
            <div class="summary-note">Hardware connection status</div>
        </div>

    </section>

    <div class="alert-banner" id="alertBanner"></div>

    <!-- VIEW SWITCH -->

    <section class="toolbar">

        <div>
            <div class="toolbar-title">
                DISPLAY CONFIGURATION
            </div>

            <div class="toolbar-subtitle">
                Switch between room overview and detailed monitoring
            </div>
        </div>

        <label class="toggle">

            <span id="toggleLabel">ROOM OVERVIEW</span>

            <span class="switch">
                <input type="checkbox" id="allDataToggle">
                <span class="slider"></span>
            </span>

        </label>

    </section>

    <div class="room-heading">
        <span id="gridHeading">ALL MONITORING ROOMS</span>
        <small id="gridSubheading">Select a room to inspect</small>
    </div>

    <section class="room-grid" id="roomGrid"></section>

</section>

<!-- ================= DETAIL PAGE ================= -->

<section id="detailPage" class="hidden">

    <button class="back-button" onclick="goHome()">
        ← BACK TO OVERVIEW
    </button>

    <div id="detailContent"></div>

</section>

</main>

<footer class="footer">

    SMART MONITORING SYSTEM
    &nbsp; | &nbsp;
    ESP32 CENTRAL GATEWAY
    &nbsp; | &nbsp;
    7 LIVE NODES + 20 DEMO ROOMS

    <div style="margin-top:6px" id="footerTime">
        Initializing monitoring...
    </div>

</footer>

<script>

// =====================================================
// 4. SYSTEM VARIABLES
// =====================================================

const TOTAL_REAL = 7;
const TOTAL_DEMO = 20;

const OFFLINE_TIMEOUT = 8000;

// Adjust MQ2 raw ADC alert threshold here.
const MQ2_ALERT_THRESHOLD = 1800;

// Record interval and limit.
const RECORD_INTERVAL = 2000;
const MAX_RECORDS = 120;

let roomData = {};
let historyData = {};

let selectedRoom = 0;
let allDataMode = false;

let lastRecordTime = {};

let demoData = {};

// =====================================================
// 5. ROOM CONFIGURATION
// =====================================================

const realRooms = [

    {id:1, name:"Room 1", type:"Gas & IR Monitoring", icon:"◉"},
    {id:2, name:"Room 2", type:"Gas & IR Monitoring", icon:"◉"},
    {id:3, name:"Room 3", type:"Gas & IR Monitoring", icon:"◉"},
    {id:4, name:"Room 4", type:"Gas & IR Monitoring", icon:"◉"},

    {id:5, name:"Room 5", type:"Fire & Distance Monitoring", icon:"⌁"},

    {id:6, name:"Room 6", type:"Temperature & Fire Monitoring", icon:"♨"},

    {id:7, name:"Room 7", type:"Dual Servo Control", icon:"⚙"}

];

const demoRooms = Array.from(
    {length:TOTAL_DEMO},
    (_,i) => ({
        id:i+8,
        name:"Demo Room "+(i+1),
        type:"Simulated Monitoring Room",
        icon:"◇"
    })
);

// =====================================================
// 6. HISTORY STORAGE
// =====================================================

function loadHistory() {

    try {

        const saved = localStorage.getItem("smartMonitorHistory");

        historyData = saved ? JSON.parse(saved) : {};

    }

    catch(e) {

        historyData = {};

    }

}

function saveHistory() {

    try {

        localStorage.setItem(
            "smartMonitorHistory",
            JSON.stringify(historyData)
        );

    }

    catch(e) {

        console.warn("History storage unavailable");

    }

}

function recordRoom(id, data) {

    const now = Date.now();

    if (!historyData[id]) {
        historyData[id] = [];
    }

    if (
        lastRecordTime[id] &&
        now-lastRecordTime[id] < RECORD_INTERVAL
    ) {
        return;
    }

    const record = {
        time: now,
        ...data
    };

    historyData[id].push(record);

    if(historyData[id].length > MAX_RECORDS) {
        historyData[id].shift();
    }

    lastRecordTime[id] = now;

    saveHistory();

}

// =====================================================
// 7. SENSOR VALUE HELPERS
// =====================================================

function num(value) {

    if(value === undefined || value === null) {
        return null;
    }

    const n = Number(value);

    return Number.isFinite(n) ? n : null;

}

function display(value, unit="") {

    if(value === undefined || value === null) {
        return "--";
    }

    return value + unit;

}

function isDetected(value) {

    return Number(value) === 1 || value === true;

}

// Servo display remembers the previous angle so the visual arm can animate
// smoothly toward the latest angle received from the physical ESP32.
let displayedServoAngles = {};

function isAboveThreshold(value, threshold) {
    const n = num(value);
    return n !== null && n >= threshold;
}

// =====================================================
// 8. ALERT ENGINE
// =====================================================

function getRoomState(id, data, online) {

    if(!online) {
        return "offline";
    }

    if(!data) {
        return "normal";
    }

    if(id >= 1 && id <= 4) {

        if(num(data.mq2) !== null &&
           num(data.mq2) >= MQ2_ALERT_THRESHOLD) {

            return "alert";

        }

        // Client firmware normalizes IR output: 1 = object detected.
        if(isDetected(data.ir)) {
            return "alert";
        }

    }

    if(id === 5) {

        if(isDetected(data.flame)) {
            return "alert";
        }

        if(num(data.distance) !== null &&
           num(data.distance) < 10) {

            return "alert";

        }

    }

    if(id === 6) {

        if(isDetected(data.flame)) {
            return "alert";
        }

        if(num(data.temperature) !== null &&
           num(data.temperature) > 35) {

            return "alert";

        }

    }

    return "normal";

}

function getRoomStatusText(state) {

    if(state === "alert") return "● ALERT";

    if(state === "offline") return "● OFFLINE";

    if(state === "demo") return "● DEMO";

    if(state === "attention") return "● ATTENTION";

    return "● NORMAL";

}

// =====================================================
// 9. DEMO ROOM SIMULATION
// =====================================================

function initializeDemo() {

    for(let i=0;i<TOTAL_DEMO;i++) {

        const id = i+8;

        demoData[id] = {
            temperature: 25+Math.random()*7,
            humidity: 40+Math.random()*20,
            gas: 300+Math.random()*400,
            vibration: 1+Math.random()*4
        };

    }

}

function updateDemo() {

    for(let id=8;id<=27;id++) {

        const d = demoData[id];

        d.temperature += (Math.random()-.5)*.8;

        d.humidity += (Math.random()-.5)*1.5;

        d.gas += (Math.random()-.5)*15;

        d.vibration += (Math.random()-.5)*.2;

        d.temperature = Math.max(20,Math.min(42,d.temperature));

        d.humidity = Math.max(30,Math.min(85,d.humidity));

        d.gas = Math.max(100,Math.min(1000,d.gas));

        d.vibration = Math.max(0,Math.min(8,d.vibration));

    }

}

// =====================================================
// 10. ROOM CARD GENERATOR
// =====================================================

function makeRoomCard(room, data, online, demo=false) {

    const state = demo ? "demo" :
        getRoomState(room.id,data,online);

    const cardClass = state === "alert" ? "alert" :
        state === "offline" ? "offline" :
        state === "demo" ? "demo" : "normal";

    const statusClass = state === "alert" ? "status-alert" :
        state === "offline" ? "status-offline" :
        state === "demo" ? "status-demo" : "status-online";

    let bottom = demo ?
        "SIMULATED DATA" :
        online ? "HARDWARE CONNECTED" : "NO COMMUNICATION";

    if(!demo && state === "alert") {
        bottom = "ATTENTION REQUIRED";
    }

    return `

        <article class="room-card ${cardClass}"
            onclick="openRoom(${room.id})">

            <div class="room-card-top">

                <div>
                    <h3>${room.name}</h3>
                    <p>${room.type}</p>
                </div>

                <span class="room-status ${statusClass}">
                    ${getRoomStatusText(state)}
                </span>

            </div>

            <div class="room-symbol">
                ${room.icon}
            </div>

            <div class="room-card-bottom">

                <span>${demo ? "DEMO NODE" : "ESP32 NODE "+room.id}</span>

                <span>${bottom}</span>

            </div>

        </article>

    `;

}

// =====================================================
// 11. SUMMARY AND OVERVIEW
// =====================================================

function renderOverview() {

    if(!allDataMode) {
        document.getElementById("gridHeading").textContent = "ALL MONITORING ROOMS";
        document.getElementById("gridSubheading").textContent = "Select a room to inspect";
    }

    let online=0;
    let offline=0;
    let alerts=0;

    let alertNames=[];

    realRooms.forEach(room=>{

        const d = roomData[room.id] || {};

        const isOnline = d.online === true;

        const state = getRoomState(room.id,d,isOnline);

        if(isOnline) online++;
        else offline++;

        if(state==="alert") {

            alerts++;

            alertNames.push(room.name);

        }

    });

    document.getElementById("onlineCount").textContent = online;

    document.getElementById("offlineCount").textContent = offline;

    document.getElementById("alertCount").textContent = alerts;

    const banner = document.getElementById("alertBanner");

    if(alerts>0) {

        banner.style.display="block";

        banner.textContent =
            "ACTIVE ALERTS: "+alertNames.join("  |  ");

    }

    else {

        banner.style.display="none";

    }

    const rooms = [...realRooms,...demoRooms];

    let html="";

    rooms.forEach(room=>{

        const isDemo=room.id>7;

        const data=isDemo ?
            demoData[room.id] :
            roomData[room.id]?.data || {};

        const online=isDemo ?
            true :
            roomData[room.id]?.online===true;

        html+=makeRoomCard(room,data,online,isDemo);

    });

    document.getElementById("roomGrid").innerHTML=html;

    document.getElementById("networkStatus").textContent =
        "● HOST CONNECTED";

    if(allDataMode) {

        renderAllData();

    }

    document.getElementById("footerTime").textContent =
        "Last system update: "+new Date().toLocaleString();

}

// =====================================================
// 12. DETAILED ALL-ROOM VIEW
// =====================================================

function detailedReading(label,value,unit="") {

    return `

        <div class="sensor-box">

            <small>${label}</small>

            <strong>${display(value,unit)}</strong>

        </div>

    `;

}

function renderAllData() {

    const grid=document.getElementById("roomGrid");

    document.getElementById("gridHeading").textContent =
        "ALL ROOM SENSOR DATA";

    document.getElementById("gridSubheading").textContent =
        "Live readings from all rooms · Demo data clearly identified";

    let html="";

    realRooms.forEach(room=>{

        const id=room.id;

        const d=roomData[id]?.data || {};

        const online=roomData[id]?.online===true;

        const state=getRoomState(id,d,online);

        html+=`

            <article class="room-card ${state}"
                style="cursor:pointer"
                onclick="openRoom(${id})">

                <div class="room-card-top">

                    <div>
                        <h3>${room.name}</h3>
                        <p>${room.type}</p>
                    </div>

                    <span class="room-status ${
                        state==="alert"?"status-alert":
                        state==="offline"?"status-offline":
                        "status-online"
                    }">

                        ${getRoomStatusText(state)}

                    </span>

                </div>

                <div class="readings-mini"
                    style="display:grid;grid-template-columns:1fr 1fr;gap:8px;margin-top:14px">

                    ${miniReadings(id,d)}

                </div>

                <div class="room-card-bottom">
                    <span>REAL ESP32</span>
                    <span>OPEN DETAILS →</span>
                </div>

            </article>

        `;

    });

    demoRooms.forEach(room=>{

        const d=demoData[room.id];

        html+=`

            <article class="room-card demo">

                <div class="room-card-top">
                    <div>
                        <h3>${room.name}</h3>
                        <p>Simulated monitoring</p>
                    </div>

                    <span class="room-status status-demo">
                        DEMO
                    </span>
                </div>

                <div style="margin-top:14px;font-size:11px;line-height:2">

                    Temperature: ${d.temperature.toFixed(1)} °C<br>

                    Humidity: ${d.humidity.toFixed(1)} %<br>

                    Gas: ${d.gas.toFixed(0)} ADC

                </div>

                <div class="room-card-bottom">
                    <span>SIMULATED</span>
                    <span>NOT HARDWARE DATA</span>
                </div>

            </article>

        `;

    });

    grid.innerHTML=html;

}

function miniReadings(id,d) {

    if(id<=4) {

        return `
            ${mini("MQ-2",d.mq2)}
            ${mini("IR",d.ir===undefined?"--":isDetected(d.ir)?"DETECTED":"NORMAL")}
        `;

    }

    if(id===5) {

        return `
            ${mini("DISTANCE",d.distance,"cm")}
            ${mini("FLAME",d.flame===undefined?"--":isDetected(d.flame)?"DETECTED":"NORMAL")}
            ${mini("RELAY",d.relay===undefined?"--":isDetected(d.relay)?"ON":"OFF")}
        `;

    }

    if(id===6) {

        return `
            ${mini("TEMPERATURE",d.temperature,"°C")}
            ${mini("HUMIDITY",d.humidity,"%")}
            ${mini("FLAME",d.flame===undefined?"--":isDetected(d.flame)?"DETECTED":"NORMAL")}
            ${mini("RELAY",d.relay===undefined?"--":isDetected(d.relay)?"ON":"OFF")}
        `;

    }

    return `
        ${mini("SERVO 1",d.servo1,"°")}
        ${mini("SERVO 2",d.servo2,"°")}
    `;

}

function mini(label,value,unit="") {

    return `

        <div style="background:#f5f7fa;padding:10px;border-radius:7px">

            <div style="font-size:9px;color:#8794a6">
                ${label}
            </div>

            <div style="font-size:15px;font-weight:bold;margin-top:5px">
                ${display(value,unit)}
            </div>

        </div>

    `;

}

// =====================================================
// 13. ROOM DETAIL PAGE
// =====================================================

function openRoom(id) {

    selectedRoom=id;

    document.getElementById("overviewPage").classList.add("hidden");

    document.getElementById("detailPage").classList.remove("hidden");

    if(id>7) {

        renderDemoDetail(id);

    }

    else {

        renderDetail();

    }

    window.scrollTo(0,0);

}

function goHome() {

    selectedRoom=0;

    document.getElementById("detailPage").classList.add("hidden");

    document.getElementById("overviewPage").classList.remove("hidden");

    renderOverview();

    window.scrollTo(0,0);

}

function renderDetail() {

    const id=selectedRoom;

    const room=realRooms[id-1];

    if(!room) return;

    const info=roomData[id] || {};

    const d=info.data || {};

    const online=info.online===true;

    const state=getRoomState(id,d,online);

    const content=document.getElementById("detailContent");

    content.innerHTML=`

        <div class="detail-title">

            <h2>${room.name} — Monitoring Details</h2>

            <p>${room.type} · ESP32 Client ${id}</p>

            <div class="detail-status">

                <span class="${online?'status-online':'status-offline'}">

                    ${online?'● HARDWARE ONLINE':'● HARDWARE OFFLINE'}

                </span>

                <span class="${state==='alert'?'status-alert':state==='offline'?'status-offline':'status-online'}">

                    ${state==='alert'?'● ALERT ACTIVE':state==='offline'?'● WAITING FOR DATA':'● NORMAL CONDITION'}

                </span>

                <span class="status-demo">

                    LIVE SENSOR MONITORING

                </span>

            </div>

        </div>

        <div class="sensor-grid">

            ${sensorCards(id,d)}

        </div>

        <div class="panel">

            <div class="panel-header">

                <h3>LIVE SENSOR TREND</h3>

                <small>Last ${MAX_RECORDS} recorded samples</small>

            </div>

            <div id="chartsContainer"></div>

        </div>

        <div class="panel">

            <div class="panel-header">

                <h3>HISTORICAL RECORDS</h3>

                <small>Date and time of readings</small>

            </div>

            <div class="action-row" style="margin-bottom:15px">

                <button class="action-button" onclick="downloadHistory(${id})">
                    EXPORT CSV
                </button>

                <button class="action-button" onclick="clearHistory(${id})">
                    CLEAR HISTORY
                </button>

            </div>

            <div class="table-wrap">

                <table>

                    <thead>
                        <tr>
                            <th>DATE</th>
                            <th>TIME</th>
                            <th>SENSOR DATA</th>
                        </tr>
                    </thead>

                    <tbody id="historyTable"></tbody>

                </table>

            </div>

        </div>

        <div class="panel">

            <div class="panel-header">

                <h3>ROOM COMMUNICATION</h3>

                <small>Host connection details</small>

            </div>

            <div style="font-size:12px;line-height:2;color:#53647a">

                Client ID: ESP32-${id}<br>

                Connection: ${online?'Connected':'Disconnected'}<br>

                Last communication:
                ${info.age_ms!==undefined ?
                    (info.age_ms/1000).toFixed(1)+' seconds ago':
                    'No data received'}<br>

                Record storage: Browser local history

            </div>

        </div>

    `;

    animateServoArms();
    renderCharts(id);

    renderHistoryTable(id);

}

// =====================================================
// 14. SENSOR CARDS
// =====================================================

function sensorCards(id,d) {

    if(id>=1 && id<=4) {

        return `

            ${sensorBox("MQ-2 GAS / SMOKE",d.mq2,"ADC",
                d.mq2>=MQ2_ALERT_THRESHOLD?"bad":"good")}

            ${stateBox("IR SENSOR",d.ir,"DETECTION")}

        `;

    }

    if(id===5) {

        return `

            ${sensorBox("DISTANCE",d.distance,"cm",
                d.distance<10?"bad":"good")}

            ${stateBox("FLAME SENSOR",d.flame,"FIRE")}

            ${stateBox("RELAY",d.relay,"OUTPUT")}

        `;

    }

    if(id===6) {

        return `

            ${sensorBox("DHT11 TEMPERATURE",d.temperature,"°C",
                d.temperature>35?"bad":"good")}

            ${sensorBox("HUMIDITY",d.humidity,"%","good")}

            ${stateBox("FLAME SENSOR",d.flame,"FIRE")}

            ${stateBox("RELAY",d.relay,"OUTPUT")}

        `;

    }

    return `

        ${servoBox("SERVO MOTOR 1",d.servo1,1)}

        ${servoBox("SERVO MOTOR 2",d.servo2,2)}

    `;

}

function sensorBox(label,value,unit,color) {

    let n=num(value);

    let progress=n===null?0:Math.max(0,Math.min(100,n/4095*100));

    return `

        <div class="sensor-box">

            <small>${label}</small>

            <strong class="${color}">
                ${display(value)}
            </strong>

            <div class="unit">${unit}</div>

            <div class="progress-track">

                <div class="progress-fill"
                    style="width:${progress}%">
                </div>

            </div>

        </div>

    `;

}

function stateBox(label,value,type) {

    const active=value!==undefined && isDetected(value);

    return `

        <div class="sensor-box">

            <small>${label}</small>

            <div class="sensor-state ${value===undefined?'warning':active?'bad':'good'}">

                ${value===undefined?'NO DATA':
                    active?(type==="FIRE"?"FIRE DETECTED":"ON"):
                    type==="FIRE"?"NO FIRE":"OFF"}

            </div>

        </div>

    `;

}

function servoBox(label,value,index) {

    let angle=num(value);
    let valid=angle!==null;
    angle=valid?Math.max(0,Math.min(180,angle)):0;
    const previous=displayedServoAngles[index]===undefined ? angle : displayedServoAngles[index];
    const percent=valid?Math.round(angle/180*100):0;

    return `

        <div class="sensor-box">

            <small>${label}</small>

            <strong>${valid?angle.toFixed(0)+"°":"--"}</strong>

            <div class="unit">LIVE POSITION: ${valid?percent+"%":"NO SERVO DATA"}</div>

            <div class="servo-stage">
                <span class="servo-angle-label">${valid?angle.toFixed(0)+"°":"OFFLINE"}</span>
                <div class="servo-base"></div>
                <div class="servo-arm" data-servo-index="${index}"
                     data-target-angle="${angle}"
                     style="transform:rotate(${previous}deg)"></div>
                <div class="servo-center"></div>
            </div>

            <div class="progress-track">
                <div class="progress-fill" style="width:${percent}%"></div>
            </div>

        </div>

    `;

}

function animateServoArms() {
    document.querySelectorAll(".servo-arm[data-servo-index]").forEach(arm=>{
        const index=Number(arm.dataset.servoIndex);
        const target=Number(arm.dataset.targetAngle);
        if(!Number.isFinite(target)) return;
        requestAnimationFrame(()=>{
            arm.style.transform="rotate("+target+"deg)";
        });
        displayedServoAngles[index]=target;
    });
}

// =====================================================
// 15. CHART ENGINE
// =====================================================

function getChartFields(id) {

    if(id<=4) {

        return [
            {key:"mq2",label:"MQ-2 RAW ADC",color:"#168657",threshold:MQ2_ALERT_THRESHOLD,direction:"high"},
            {key:"ir",label:"IR OBJECT DETECTION (0/1)",color:"#168657",threshold:1,direction:"high"}
        ];

    }

    if(id===5) {

        return [
            {key:"distance",label:"Distance (cm)",color:"#168657",threshold:10,direction:"low"},
            {key:"flame",label:"FLAME STATUS (0/1)",color:"#168657",threshold:1,direction:"high"}
        ];

    }

    if(id===6) {

        return [
            {key:"temperature",label:"DHT11 Temperature °C",color:"#168657",threshold:35,direction:"above"},
            {key:"humidity",label:"DHT11 Humidity %",color:"#168657"},
            {key:"flame",label:"FLAME STATUS (0/1)",color:"#168657",threshold:1,direction:"high"}
        ];

    }

    return [
        {key:"servo1",label:"Servo 1 Angle",color:"#3478d4"},
        {key:"servo2",label:"Servo 2 Angle",color:"#168657"}
    ];

}

function renderCharts(id) {

    const container=document.getElementById("chartsContainer");

    const fields=getChartFields(id);

    let html="";

    fields.forEach((field,i)=>{

        html+=`

            <div style="margin-bottom:22px">

                <div class="panel-header">

                    <h3>${field.label}</h3>

                    <small>REAL-TIME TREND</small>

                </div>

                <div class="chart-wrap">

                    <canvas id="chart${i}"></canvas>

                </div>

            </div>

        `;

    });

    container.innerHTML=html;

    fields.forEach((field,i)=>{

        drawChart(
            "chart"+i,
            id,
            field.key,
            field.color,
            field.threshold,
            field.direction
        );

    });

}

function drawChart(canvasId,id,key,color,threshold=null,direction="high") {

    const canvas=document.getElementById(canvasId);
    if(!canvas) return;

    const ctx=canvas.getContext("2d");
    const rect=canvas.getBoundingClientRect();
    const ratio=window.devicePixelRatio || 1;
    canvas.width=Math.max(1,Math.round(rect.width*ratio));
    canvas.height=Math.max(1,Math.round(rect.height*ratio));
    ctx.setTransform(ratio,0,0,ratio,0,0);

    const w=rect.width, h=rect.height;
    const records=historyData[id] || [];
    const points=records.map(r=>({
        value:Number(r[key]),
        time:r.time
    })).filter(p=>Number.isFinite(p.value));

    ctx.clearRect(0,0,w,h);
    if(points.length<2) {
        ctx.fillStyle="#8794a6";
        ctx.font="12px Arial";
        ctx.fillText("Collecting sensor history...",15,35);
        return;
    }

    const values=points.map(p=>p.value);
    let min=Math.min(...values), max=Math.max(...values);
    if(threshold!==null) {
        min=Math.min(min,threshold);
        max=Math.max(max,threshold);
    }
    if(min===max) { max+=1; min-=1; }

    const pad=25, chartW=w-pad*2, chartH=h-pad*2;
    const xAt=i=>pad+(i/(points.length-1))*chartW;
    const yAt=v=>h-pad-((v-min)/(max-min))*chartH;
    const isAlert=v=>threshold!==null &&
        (direction==="low" ? v<threshold : direction==="above" ? v>threshold : v>=threshold);

    // Grid lines.
    ctx.strokeStyle="#e9edf2";
    ctx.lineWidth=1;
    for(let i=0;i<4;i++) {
        const y=pad+i*(chartH/3);
        ctx.beginPath(); ctx.moveTo(pad,y); ctx.lineTo(w-pad,y); ctx.stroke();
    }

    // Threshold reference line.
    if(threshold!==null) {
        const ty=yAt(threshold);
        ctx.save();
        ctx.setLineDash([5,4]);
        ctx.strokeStyle="#d92727";
        ctx.lineWidth=1.2;
        ctx.beginPath(); ctx.moveTo(pad,ty); ctx.lineTo(w-pad,ty); ctx.stroke();
        ctx.restore();
    }

    // Colour each segment and its filled area independently.
    for(let i=1;i<points.length;i++) {
        const x1=xAt(i-1), y1=yAt(points[i-1].value);
        const x2=xAt(i), y2=yAt(points[i].value);
        const alert=isAlert(points[i-1].value) || isAlert(points[i].value);
        const segmentColor=alert?"#dc4545":"#168657";

        ctx.beginPath();
        ctx.moveTo(x1,y1); ctx.lineTo(x2,y2);
        ctx.strokeStyle=segmentColor;
        ctx.lineWidth=2.7;
        ctx.lineJoin="round";
        ctx.stroke();

        ctx.beginPath();
        ctx.moveTo(x1,y1); ctx.lineTo(x2,y2);
        ctx.lineTo(x2,h-pad); ctx.lineTo(x1,h-pad);
        ctx.closePath();
        ctx.globalAlpha=.07;
        ctx.fillStyle=segmentColor;
        ctx.fill();
        ctx.globalAlpha=1;
    }

    // Latest sample marker.
    const last=points[points.length-1];
    ctx.beginPath();
    ctx.arc(xAt(points.length-1),yAt(last.value),4,0,Math.PI*2);
    ctx.fillStyle=isAlert(last.value)?"#dc4545":"#168657";
    ctx.fill();

    ctx.fillStyle="#8794a6";
    ctx.font="10px Arial";
    ctx.fillText("MIN "+Math.min(...values).toFixed(1),pad,12);
    ctx.fillText("MAX "+Math.max(...values).toFixed(1),w-75,12);
    ctx.fillText("OLDEST",pad,h-5);
    ctx.fillText("LATEST",w-65,h-5);
    if(threshold!==null) {
        ctx.fillStyle="#dc4545";
        ctx.fillText("LIMIT "+threshold,pad+72,12);
    }

}

// =====================================================
// 16. HISTORICAL TABLE
// =====================================================

function renderHistoryTable(id) {

    const tbody=document.getElementById("historyTable");

    if(!tbody) return;

    const records=historyData[id] || [];

    const recent=[...records].reverse().slice(0,30);

    if(recent.length===0) {

        tbody.innerHTML=`
            <tr>
                <td colspan="3">Waiting for sensor records...</td>
            </tr>
        `;

        return;

    }

    tbody.innerHTML=recent.map(r=>{

        const date=new Date(r.time);

        let values=Object.keys(r)
            .filter(k=>k!=="time")
            .map(k=>k+": "+r[k])
            .join(" | ");

        return `

            <tr>

                <td>${date.toLocaleDateString()}</td>

                <td>${date.toLocaleTimeString()}</td>

                <td>${values}</td>

            </tr>

        `;

    }).join("");

}

// =====================================================
// 17. DEMO ROOM DETAIL
// =====================================================

function renderDemoDetail(id) {

    const room=demoRooms[id-8];

    const d=demoData[id];

    document.getElementById("detailContent").innerHTML=`

        <div class="demo-notice">

            DEMONSTRATION MODE: This room uses simulated readings.
            No physical ESP32 hardware is connected to this room.

        </div>

        <div class="detail-title">

            <h2>${room.name}</h2>

            <p>Simulated Industrial Monitoring</p>

            <div class="detail-status">

                <span class="status-demo">DEMO ROOM</span>

                <span class="status-demo">SIMULATED DATA</span>

            </div>

        </div>

        <div class="sensor-grid">

            ${sensorBox("TEMPERATURE",d.temperature.toFixed(1),"°C","good")}

            ${sensorBox("HUMIDITY",d.humidity.toFixed(1),"%","good")}

            ${sensorBox("GAS LEVEL",d.gas.toFixed(0),"ADC","good")}

            ${sensorBox("VIBRATION",d.vibration.toFixed(2),"units","good")}

        </div>

        <div class="panel">

            <h3>SIMULATION INFORMATION</h3>

            <p style="font-size:12px;color:#8794a6;margin-top:12px">

                These values are generated by the browser for exhibition
                demonstration only. They are not real sensor measurements.

            </p>

        </div>

    `;

}

// =====================================================
// 18. EXPORT HISTORY CSV
// =====================================================

function downloadHistory(id) {

    const records=historyData[id] || [];

    if(records.length===0) {

        alert("No historical records available.");

        return;

    }

    const keys=[...new Set(
        records.flatMap(r=>Object.keys(r))
    )];

    let csv=keys.join(",")+"\n";

    records.forEach(record=>{

        csv+=keys.map(k=>{

            if(k==="time") {

                return '"'+new Date(record[k]).toLocaleString()+'"';

            }

            return record[k]===undefined?"":record[k];

        }).join(",")+"\n";

    });

    const blob=new Blob([csv],{type:"text/csv"});

    const url=URL.createObjectURL(blob);

    const a=document.createElement("a");

    a.href=url;

    a.download="Room_"+id+"_History.csv";

    a.click();

    URL.revokeObjectURL(url);

}

function clearHistory(id) {

    if(!confirm("Clear historical records for this room?")) {
        return;
    }

    historyData[id]=[];

    lastRecordTime[id]=0;

    saveHistory();

    renderHistoryTable(id);

    renderCharts(id);

}

// =====================================================
// 19. LIVE DATA FETCH
// =====================================================

async function updateDashboard() {

    try {

        const response=await fetch("/api/status",{
            cache:"no-store"
        });

        if(!response.ok) {
            throw new Error("Host unavailable");
        }

        const result=await response.json();

        result.rooms.forEach(room=>{

            const id=Number(room.client_id);

            const data=room.data || {};

            roomData[id]={
                online:room.online,
                age_ms:room.age_ms,
                data:data
            };

            if(room.online) {

                recordRoom(id,data);

            }

        });

        document.getElementById("networkStatus").textContent =
            "● HOST CONNECTED";

        if(selectedRoom>0 && selectedRoom<=7) {

            renderDetail();

        }

        else if(selectedRoom===0) {

            renderOverview();

        }

    }

    catch(error) {

        document.getElementById("networkStatus").textContent =
            "● HOST CONNECTION ERROR";

    }

}

// =====================================================
// 20. VIEW SWITCH
// =====================================================

document.getElementById("allDataToggle").addEventListener(
    "change",
    function() {

        allDataMode=this.checked;

        document.getElementById("toggleLabel").textContent =
            allDataMode?"ALL ROOM DATA":"ROOM OVERVIEW";

        if(selectedRoom===0) {

            renderOverview();

        }

    }
);

// =====================================================
// 21. CLOCK AND STARTUP
// =====================================================

function updateClock() {

    const now=new Date();

    document.getElementById("clock").textContent =
        now.toLocaleTimeString();

}

loadHistory();

initializeDemo();

updateClock();

updateDashboard();

setInterval(updateDashboard,1000);

setInterval(updateDemo,2000);

setInterval(updateClock,1000);

setInterval(()=>{

    if(selectedRoom===0 && allDataMode) {

        renderAllData();

    }

    if(selectedRoom>=8) {

        renderDemoDetail(selectedRoom);

    }

},2000);

window.addEventListener("resize",()=>{

    if(selectedRoom>0 && selectedRoom<=7) {

        renderCharts(selectedRoom);

    }

});

</script>

</body>
</html>

)MONITOR";

// =====================================================
// 22. RECEIVE CLIENT DATA
// =====================================================

void handleClientData() {

    if (!server.hasArg("plain")) {

        server.send(
            400,
            "application/json",
            "{\"success\":false,\"error\":\"Missing JSON\"}"
        );

        return;

    }

    JsonDocument doc;

    DeserializationError error =
        deserializeJson(doc,server.arg("plain"));

    if(error) {

        server.send(
            400,
            "application/json",
            "{\"success\":false,\"error\":\"Invalid JSON\"}"
        );

        return;

    }

    int id=doc["client_id"] | 0;

    if(id<1 || id>TOTAL_REAL_ROOMS) {

        server.send(
            400,
            "application/json",
            "{\"success\":false,\"error\":\"Invalid client ID\"}"
        );

        return;

    }

    String payload;

    serializeJson(doc,payload);

    int index=id-1;

    clientData[index]=payload;

    lastSeen[index]=millis();

    clientReceived[index]=true;

    Serial.printf(
        "\n[ROOM %02d] DATA RECEIVED\n",
        id
    );

    Serial.println(payload);

    server.send(
        200,
        "application/json",
        "{\"success\":true}"
    );

}

// =====================================================
// 23. SEND ROOM DATA TO BROWSER
// =====================================================

void handleStatus() {

    String response;

    response.reserve(3500);

    response="{\"rooms\":[";

    for(int i=0;i<TOTAL_REAL_ROOMS;i++) {

        if(i>0) {
            response+=",";
        }

        bool online=clientReceived[i] &&
            (millis()-lastSeen[i]<=OFFLINE_TIMEOUT);

        unsigned long age=clientReceived[i]?
            millis()-lastSeen[i]:0;

        response+="{\"client_id\":";
        response+=String(i+1);

        response+=",\"online\":";
        response+=online?"true":"false";

        response+=",\"age_ms\":";
        response+=String(age);

        response+=",\"data\":";

        response+=clientReceived[i]?
            clientData[i]:"{}";

        response+="}";

    }

    response+="]}";

    server.sendHeader("Cache-Control","no-store");

    server.send(
        200,
        "application/json",
        response
    );

}

// =====================================================
// 24. WEB SERVER ROUTES
// =====================================================

void startServer() {

    server.on("/",HTTP_GET,[](){

        server.send_P(
            200,
            "text/html",
            DASHBOARD
        );

    });

    server.on("/api/data",HTTP_POST,handleClientData);

    server.on("/api/status",HTTP_GET,handleStatus);

    server.onNotFound([](){

        server.send(
            404,
            "text/plain",
            "Page not found"
        );

    });

    server.begin();

    Serial.println("HTTP SERVER STARTED");

}

// =====================================================
// 25. WIFI CONNECTION
// =====================================================

void connectWiFi() {

    WiFi.mode(WIFI_STA);

    WiFi.setSleep(false);

    WiFi.setHostname("SMART-MONITOR-HOST");

    WiFi.begin(WIFI_SSID,WIFI_PASSWORD);

    Serial.println();
    Serial.println("Connecting to mobile hotspot...");

    unsigned long start=millis();

    while(WiFi.status()!=WL_CONNECTED &&
          millis()-start<20000) {

        delay(500);

        Serial.print(".");

    }

    Serial.println();

    if(WiFi.status()==WL_CONNECTED) {

        Serial.println("==============================");

        Serial.println("WIFI CONNECTED SUCCESSFULLY");

        Serial.print("SSID: ");
        Serial.println(WiFi.SSID());

        Serial.print("HOST IP: ");
        Serial.println(WiFi.localIP());

        Serial.print("RSSI: ");
        Serial.println(WiFi.RSSI());

        Serial.println("==============================");

    }

    else {

        Serial.println("WIFI CONNECTION FAILED");

        Serial.println("Automatic retry enabled");

    }

}

// =====================================================
// 26. SETUP
// =====================================================

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println();

    Serial.println("================================");

    Serial.println(" SMART MONITORING SYSTEM");

    Serial.println(" INDUSTRIAL COMMAND CENTER");

    Serial.println(" ESP32 CENTRAL HOST");

    Serial.println("================================");

    for(int i=0;i<TOTAL_REAL_ROOMS;i++) {

        clientData[i]="{}";

    }

    connectWiFi();

    startServer();

    Serial.println();

    Serial.println("HOST READY");

    if(WiFi.status()==WL_CONNECTED) {

        Serial.print("OPEN DASHBOARD: http://");

        Serial.println(WiFi.localIP());

    }

    Serial.println("================================");

}

// =====================================================
// 27. MAIN LOOP
// =====================================================

void loop() {

    server.handleClient();

    if(WiFi.status()!=WL_CONNECTED) {

        if(millis()-lastWiFiAttempt>=WIFI_RETRY_INTERVAL) {

            lastWiFiAttempt=millis();

            Serial.println("WiFi reconnecting...");

            WiFi.disconnect();

            WiFi.begin(WIFI_SSID,WIFI_PASSWORD);

        }

    }

    static unsigned long lastStatus=0;

    if(millis()-lastStatus>=15000) {

        lastStatus=millis();

        Serial.println();

        Serial.println("------ ROOM STATUS ------");

        for(int i=0;i<TOTAL_REAL_ROOMS;i++) {

            bool online=clientReceived[i] &&
                (millis()-lastSeen[i]<=OFFLINE_TIMEOUT);

            Serial.printf(
                "ROOM %d : %s\n",
                i+1,
                online?"ONLINE":"OFFLINE"
            );

        }

        Serial.println("-------------------------");

    }

    delay(2);

}