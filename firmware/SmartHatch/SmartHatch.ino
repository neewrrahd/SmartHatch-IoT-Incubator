#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <Preferences.h>

// WiFi Configuration - Access Point mode
const char* ssid = "***********";
const char* password = "*********";

// Web server on port 80
WebServer server(80);

// Pin configuration (change if you wire differently)
#define DHTPIN 4        // DHT11 data pin
#define DHTTYPE DHT11
#define RELAY_PIN 5     // Relay input pin
#define LCD_ADDR 0x27   // I2C address for the 16x2 LCD backpack
#define LCD_COLS 16
#define LCD_ROWS 2

// Control setpoints (hysteresis)
const float TEMP_ON_C = 35;   // turn heater on below this
float TEMP_OFF_C = 38.8;  // turn heater off above this (adjustable via web interface)
const float TEMP_MAX_SAFE_C = 39.0; // safety: force heater off above this (sensor error protection)
const float TEMP_MIN = 35;   // minimum allowed max temp
const float TEMP_MAX = 39.0;   // maximum allowed max temp (below safety limit)

// Timing
const unsigned long SAMPLE_MS = 2000;     // read/update every 2s (DHT11 needs min 2s between reads)
const unsigned long MIN_SWITCH_MS = 5000; // minimum time between relay changes

LiquidCrystal_I2C lcd(LCD_ADDR, LCD_COLS, LCD_ROWS);
DHT dht(DHTPIN, DHTTYPE);
Preferences prefs;

bool relayOn = false;
bool manualMode = false;  // When true, automatic control is disabled
unsigned long lastSwitch = 0;
unsigned long lastSample = 0;

// Sensor data storage
float currentTemp = NAN;
float currentHumidity = NAN;
unsigned long uptimeSeconds = 0;

// API endpoint handlers
void handleRoot() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html", "");
  
  server.sendContent("<!DOCTYPE html><html><head><meta charset='utf-8'>");
  server.sendContent("<meta name='viewport' content='width=device-width, initial-scale=1'>");
  server.sendContent("<title>SmartHatch</title>");
  server.sendContent("<style>");
  server.sendContent("* { margin: 0; padding: 0; box-sizing: border-box; }");
  server.sendContent("body { font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); min-height: 100vh; padding: 20px; }");
  server.sendContent(".container { max-width: 800px; margin: 0 auto; background: white; border-radius: 20px; box-shadow: 0 10px 40px rgba(0,0,0,0.2); overflow: hidden; }");
  server.sendContent(".header { background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); color: white; padding: 30px; text-align: center; }");
  server.sendContent(".header h1 { font-size: 2em; margin-bottom: 10px; }");
  server.sendContent(".header p { opacity: 0.9; }");
  server.sendContent(".content { padding: 30px; }");
  server.sendContent(".stats-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(200px, 1fr)); gap: 20px; margin-bottom: 30px; }");
  server.sendContent(".stat-card { background: #f8f9fa; border-radius: 15px; padding: 25px; text-align: center; border: 2px solid #e9ecef; transition: transform 0.2s; }");
  server.sendContent(".stat-card:hover { transform: translateY(-5px); box-shadow: 0 5px 15px rgba(0,0,0,0.1); }");
  server.sendContent(".stat-label { font-size: 0.9em; color: #6c757d; text-transform: uppercase; letter-spacing: 1px; margin-bottom: 10px; }");
  server.sendContent(".stat-value { font-size: 2.5em; font-weight: bold; color: #667eea; }");
  server.sendContent(".stat-unit { font-size: 0.6em; color: #6c757d; }");
  server.sendContent(".status-badge { display: inline-block; padding: 8px 16px; border-radius: 20px; font-weight: bold; margin-top: 10px; }");
  server.sendContent(".status-on { background: #28a745; color: white; }");
  server.sendContent(".status-off { background: #dc3545; color: white; }");
  server.sendContent(".status-auto { background: #17a2b8; color: white; }");
  server.sendContent(".control-section { background: #f8f9fa; border-radius: 15px; padding: 25px; margin-bottom: 20px; }");
  server.sendContent(".control-section h2 { margin-bottom: 20px; color: #333; }");
  server.sendContent(".button-group { display: flex; gap: 15px; flex-wrap: wrap; }");
  server.sendContent("button { padding: 15px 30px; border: none; border-radius: 10px; font-size: 1em; font-weight: bold; cursor: pointer; transition: all 0.3s; }");
  server.sendContent("button:hover { transform: scale(1.05); box-shadow: 0 5px 15px rgba(0,0,0,0.2); }");
  server.sendContent("button:active { transform: scale(0.95); }");
  server.sendContent(".btn-on { background: #28a745; color: white; }");
  server.sendContent(".btn-off { background: #dc3545; color: white; }");
  server.sendContent(".btn-auto { background: #17a2b8; color: white; }");
  server.sendContent(".btn-up { background: #ffc107; color: #333; }");
  server.sendContent(".btn-down { background: #ff9800; color: white; }");
  server.sendContent(".btn-on:disabled, .btn-off:disabled, .btn-auto:disabled { opacity: 0.5; cursor: not-allowed; }");
  server.sendContent(".temp-control { display: flex; align-items: center; justify-content: center; gap: 15px; margin: 15px 0; }");
  server.sendContent(".temp-display { font-size: 2em; font-weight: bold; color: #667eea; min-width: 80px; text-align: center; }");
  server.sendContent(".info-section { background: #e7f3ff; border-left: 4px solid #17a2b8; padding: 20px; border-radius: 10px; margin-top: 20px; }");
  server.sendContent(".info-section h3 { margin-bottom: 15px; color: #17a2b8; }");
  server.sendContent(".info-section p { margin: 8px 0; color: #555; }");
  server.sendContent(".uptime { font-size: 1.2em; color: #667eea; font-weight: bold; }");
  server.sendContent(".camera-section { background: #f8f9fa; border-radius: 15px; padding: 25px; margin-bottom: 20px; }");
  server.sendContent(".camera-section h2 { margin-bottom: 20px; color: #333; }");
  server.sendContent(".camera-status { display: inline-block; padding: 6px 12px; border-radius: 12px; font-size: 0.85em; font-weight: bold; margin-left: 10px; }");
  server.sendContent(".camera-status-connected { background: #28a745; color: white; }");
  server.sendContent(".camera-status-disconnected { background: #dc3545; color: white; }");
  server.sendContent(".camera-status-checking { background: #ffc107; color: #333; }");
  server.sendContent(".camera-container { position: relative; width: 100%; max-width: 100%; background: #000; border-radius: 10px; overflow: hidden; }");
  server.sendContent(".camera-stream { width: 100%; height: auto; display: block; }");
  server.sendContent(".camera-placeholder { width: 100%; padding: 60px 20px; text-align: center; color: #999; background: #f0f0f0; }");
  server.sendContent("@media (max-width: 600px) { .stats-grid { grid-template-columns: 1fr; } .button-group { flex-direction: column; } button { width: 100%; } }");
  server.sendContent("</style></head><body>");
  server.sendContent("<div class='container'>");
  server.sendContent("<div class='header'><h1>🥚 SmartHatch</h1><p>Real-time Monitoring & Control</p></div>");
  server.sendContent("<div class='content'>");
  server.sendContent("<div id='js-test' style='display:none; background:#28a745; color:white; padding:10px; text-align:center; margin-bottom:10px; border-radius:5px;'>JavaScript is running!</div>");
  server.sendContent("<div class='stats-grid'>");
  server.sendContent("<div class='stat-card'><div class='stat-label'>Temperature</div><div class='stat-value' id='temp'>--</div><div class='stat-unit'>°C</div></div>");
  server.sendContent("<div class='stat-card'><div class='stat-label'>Humidity</div><div class='stat-value' id='humidity'>--</div><div class='stat-unit'>%</div></div>");
  server.sendContent("<div class='stat-card'><div class='stat-label'>Heater</div><div class='stat-value' id='relay-status'>--</div><div id='relay-badge'></div></div>");
  server.sendContent("</div>");
  server.sendContent("<div class='control-section'><h2>Manual Control</h2>");
  server.sendContent("<div class='button-group'>");
  server.sendContent("<button class='btn-on' onclick='controlRelay(true)'>Turn Heater ON</button>");
  server.sendContent("<button class='btn-off' onclick='controlRelay(false)'>Turn Heater OFF</button>");
  server.sendContent("<button class='btn-auto' onclick='setAuto()'>Auto Mode</button>");
  server.sendContent("</div></div>");
  server.sendContent("<div class='control-section'><h2>Max Temperature Setting</h2>");
  server.sendContent("<p style='text-align: center; color: #666; margin-bottom: 15px;'>Adjust the maximum temperature (heater turns off above this)</p>");
  server.sendContent("<div class='temp-control'>");
  server.sendContent("<button id='btn-temp-down' class='btn-temp btn-down'>▼</button>");
  server.sendContent("<div class='temp-display' id='max-temp'>--</div>");
  server.sendContent("<button id='btn-temp-up' class='btn-temp btn-up'>▲</button>");
  server.sendContent("</div>");
  server.sendContent("<p style='text-align: center; color: #999; font-size: 0.9em; margin-top: 10px;'>Range: 35°C - 39°C</p>");
  server.sendContent("</div>");
  server.sendContent("<div class='camera-section'><h2>📷 Camera View <span id='camera-status' class='camera-status camera-status-checking'>Checking...</span></h2>");
  server.sendContent("<div class='camera-container'>");
  server.sendContent("<img id='camera-image' class='camera-stream' src='' alt='Camera image' style='display:none;'>");
  server.sendContent("<div id='camera-placeholder' class='camera-placeholder'>Camera not available<br><small>Set ESP32_CAM_IP in JavaScript or ensure ESP32-CAM is connected</small></div>");
  server.sendContent("</div>");
  server.sendContent("<p style='text-align: center; color: #666; margin-top: 10px; font-size: 0.9em;'>Live preview updates every 0.5 seconds</p></div>");
  server.sendContent("<div class='info-section'>");
  server.sendContent("<h3>System Information</h3>");
  server.sendContent("<p><strong>Uptime:</strong> <span class='uptime' id='uptime'>--</span></p>");
  String tempRange = "<p><strong>Temperature Range:</strong> " + String(TEMP_ON_C) + "°C - <span id='current-max-temp'>" + String(TEMP_OFF_C) + "</span>°C</p>";
  server.sendContent(tempRange);
  String maxTemp = "<p><strong>Max Safe Temp:</strong> " + String(TEMP_MAX_SAFE_C) + "°C</p>";
  server.sendContent(maxTemp);
  // In AP mode, use softAPIP()
  String ipAddr = "<p><strong>IP Address:</strong> " + WiFi.softAPIP().toString() + "</p>";
  server.sendContent(ipAddr);
  server.sendContent("</div></div></div>");
  server.sendContent("<script>");
  server.sendContent("try {");
  server.sendContent("var testEl = document.getElementById('js-test');");
  server.sendContent("if (testEl) { testEl.style.display = 'block'; setTimeout(function() { testEl.style.display = 'none'; }, 3000); }");
  // ESP32-CAM fixed IP on the incubator AP network
  server.sendContent("var ESP32_CAM_IP = 'eggincubator-cam.local';");
  server.sendContent("var CAMERA_REFRESH_INTERVAL = 500;");
  server.sendContent("function updateCameraStatus(status, text) {");
  server.sendContent("  var statusEl = document.getElementById('camera-status');");
  server.sendContent("  if (statusEl) {");
  server.sendContent("    statusEl.className = 'camera-status camera-status-' + status;");
  server.sendContent("    statusEl.textContent = text;");
  server.sendContent("  }");
  server.sendContent("}");
  server.sendContent("function checkCameraConnection() {");
  server.sendContent("  if (!ESP32_CAM_IP) { updateCameraStatus('disconnected', 'Not Configured'); return; }");
  server.sendContent("  updateCameraStatus('checking', 'Checking...');");
  server.sendContent("  var img = new Image();");
  server.sendContent("  var to = setTimeout(function() { updateCameraStatus('disconnected', 'Disconnected'); }, 3000);");
  server.sendContent("  img.onload = function() { clearTimeout(to); updateCameraStatus('connected', 'Connected'); };");
  server.sendContent("  img.onerror = function() { clearTimeout(to); updateCameraStatus('disconnected', 'Disconnected'); };");
  server.sendContent("  img.src = 'http://' + ESP32_CAM_IP + '/capture?t=' + new Date().getTime();");
  server.sendContent("}");
  server.sendContent("function updateCameraImage() {");
  server.sendContent("  if (!ESP32_CAM_IP) { updateCameraStatus('disconnected', 'Not Configured'); return; }");
  server.sendContent("  var img = document.getElementById('camera-image');");
  server.sendContent("  if (!img) return;");
  server.sendContent("  img.src = 'http://' + ESP32_CAM_IP + '/capture?t=' + new Date().getTime();");
  server.sendContent("  img.style.display = 'block';");
  server.sendContent("  img.onload = function() { var p = document.getElementById('camera-placeholder'); if (p) p.style.display = 'none'; updateCameraStatus('connected', 'Connected'); };");
  server.sendContent("  img.onerror = function() { img.style.display = 'none'; var p = document.getElementById('camera-placeholder'); if (p) p.style.display = 'block'; updateCameraStatus('disconnected', 'Disconnected'); };");
  server.sendContent("}");
  server.sendContent("if (ESP32_CAM_IP) {");
  server.sendContent("  checkCameraConnection();");
  server.sendContent("  updateCameraImage();");
  server.sendContent("  setInterval(updateCameraImage, CAMERA_REFRESH_INTERVAL);");
  server.sendContent("  setInterval(checkCameraConnection, 10000);");
  server.sendContent("} else {");
  server.sendContent("  updateCameraStatus('disconnected', 'Not Configured');");
  server.sendContent("}");
  server.sendContent("var autoMode = true;");
  server.sendContent("function setUiError(err) {");
  server.sendContent("  var t = document.getElementById('temp'); if (t) t.textContent = 'ERR';");
  server.sendContent("  var h = document.getElementById('humidity'); if (h) h.textContent = 'ERR';");
  server.sendContent("  var r = document.getElementById('relay-status'); if (r) r.textContent = 'ERR';");
  server.sendContent("  var b = document.getElementById('relay-badge'); if (b) { b.className = 'status-badge status-off'; b.textContent = 'ERR'; }");
  server.sendContent("}");
  server.sendContent("var isAdjustingTemp = false;");
  server.sendContent("function updateStatus() {");
  server.sendContent("  fetch('/api/status').then(function(r) { if (!r.ok) throw new Error('HTTP ' + r.status); return r.json(); }).then(function(d) {");
  server.sendContent("    if (!d || typeof d !== 'object') throw new Error('Invalid JSON');");
  server.sendContent("    var t = parseFloat(d.temperature), h = parseFloat(d.humidity);");
  server.sendContent("    if (isNaN(t) || isNaN(h)) throw new Error('Invalid data');");
  server.sendContent("    var te = document.getElementById('temp'); if (te) te.textContent = t.toFixed(1);");
  server.sendContent("    var he = document.getElementById('humidity'); if (he) he.textContent = h.toFixed(0);");
  server.sendContent("    var ro = d.relay_on ? true : false, rs = ro ? 'ON' : 'OFF';");
  server.sendContent("    var re = document.getElementById('relay-status'); if (re) re.textContent = rs;");
  server.sendContent("    var b = document.getElementById('relay-badge');");
  server.sendContent("    if (d.manual_mode !== undefined) autoMode = !d.manual_mode;");
  server.sendContent("    if (b) { b.className = 'status-badge ' + (autoMode ? 'status-auto' : (ro ? 'status-on' : 'status-off')); b.textContent = autoMode ? 'AUTO' : rs; }");
  server.sendContent("    var mt = parseFloat(d.temp_off_threshold);");
  server.sendContent("    if (!isNaN(mt) && !isAdjustingTemp) { var mte = document.getElementById('max-temp'); var cme = document.getElementById('current-max-temp'); if (mte) mte.textContent = mt.toFixed(1); if (cme) cme.textContent = mt.toFixed(1); }");
  server.sendContent("    var u = parseInt(d.uptime_seconds) || 0, hh = Math.floor(u / 3600), mm = Math.floor((u % 3600) / 60), ss = Math.floor(u % 60);");
  server.sendContent("    var ue = document.getElementById('uptime');");
  server.sendContent("    if (ue) ue.textContent = (hh < 10 ? '0' : '') + hh + ':' + (mm < 10 ? '0' : '') + mm + ':' + (ss < 10 ? '0' : '') + ss;");
  server.sendContent("  }).catch(function(e) { setUiError(e); });");
  server.sendContent("}");
  server.sendContent("function controlRelay(s) { autoMode = false; fetch('/api/control', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ relay: s }) }).then(function() { setTimeout(updateStatus, 500); }); }");
  server.sendContent("function setAuto() { autoMode = true; fetch('/api/control', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ auto_mode: true }) }).then(function() { updateStatus(); }); }");
  server.sendContent("function adjustTemp(d) { var c = parseFloat(document.getElementById('max-temp').textContent); var n = Math.round((c + d) * 10) / 10; if (n >= 34.5 && n <= 40.0) { document.getElementById('max-temp').textContent = n.toFixed(1); fetch('/api/control', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ temp_off_threshold: n }) }); } }");
  server.sendContent("var tempAdjustInterval = null;");
  server.sendContent("function startAdjustTemp(step) { isAdjustingTemp = true; adjustTemp(step); tempAdjustInterval = setInterval(function() { adjustTemp(step); }, 200); }");
  server.sendContent("function stopAdjustTemp() { if (tempAdjustInterval) { clearInterval(tempAdjustInterval); tempAdjustInterval = null; } isAdjustingTemp = false; setTimeout(updateStatus, 300); }");
  server.sendContent("function setupTempButtons() {");
  server.sendContent("  function bindHold(btnId, step) {");
  server.sendContent("    var el = document.getElementById(btnId);");
  server.sendContent("    if (!el) return;");
  server.sendContent("    var start = function(e) { e.preventDefault(); startAdjustTemp(step); };");
  server.sendContent("    var stop = function() { stopAdjustTemp(); };");
  server.sendContent("    el.addEventListener('mousedown', start);");
  server.sendContent("    el.addEventListener('touchstart', start, { passive: false });");
  server.sendContent("    ['mouseup','mouseleave','touchend','touchcancel'].forEach(function(ev) { el.addEventListener(ev, stop); });");
  server.sendContent("  }");
  server.sendContent("  bindHold('btn-temp-down', -0.1);");
  server.sendContent("  bindHold('btn-temp-up', 0.1);");
  server.sendContent("}");
  server.sendContent("updateStatus();");
  server.sendContent("setInterval(function() { updateStatus(); }, 2000);");
  server.sendContent("setupTempButtons();");
  server.sendContent("} catch(e) {");
  server.sendContent("  console.error('JS Error:', e);");
  server.sendContent("  alert('Error: ' + e.message);");
  server.sendContent("}");
  server.sendContent("</script></body></html>");
}

void handleStatus() {
  StaticJsonDocument<200> doc;
  doc["temperature"] = isnan(currentTemp) ? (float)0 : currentTemp;
  doc["humidity"] = isnan(currentHumidity) ? (float)0 : currentHumidity;
  doc["relay_on"] = relayOn;
  doc["manual_mode"] = manualMode;
  doc["uptime_seconds"] = uptimeSeconds;
  doc["temp_on_threshold"] = TEMP_ON_C;
  doc["temp_off_threshold"] = TEMP_OFF_C;
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleControl() {
  if (server.method() != HTTP_POST) {
    server.send(405, "text/plain", "Method Not Allowed");
    return;
  }
  
  String body = server.arg("plain");
  StaticJsonDocument<200> doc;
  deserializeJson(doc, body);
  
  if (doc.containsKey("relay")) {
    bool newState = doc["relay"];
    manualMode = true;  // Enter manual mode when relay is controlled via web
    if (newState != relayOn) {
      relayOn = newState;
      digitalWrite(RELAY_PIN, relayOn ? HIGH : LOW);
      lastSwitch = millis();
      Serial.print("Manual control: Heater ");
      Serial.println(relayOn ? "ON" : "OFF");
    }
  }
  
  if (doc.containsKey("auto_mode")) {
    manualMode = !doc["auto_mode"];  // false when auto_mode is true
    Serial.print("Mode: ");
    Serial.println(manualMode ? "MANUAL" : "AUTO");
  }
  
  if (doc.containsKey("temp_off_threshold")) {
    float newTemp = doc["temp_off_threshold"];
    // Clamp to safe range
    if (newTemp >= TEMP_MIN && newTemp <= TEMP_MAX) {
      TEMP_OFF_C = newTemp;
      // Persist the new max temperature so it survives power cycles
      prefs.putFloat("temp_off_threshold", TEMP_OFF_C);
      Serial.print("Max temperature set to: ");
      Serial.println(TEMP_OFF_C);
    }
  }
  
  server.send(200, "application/json", "{\"status\":\"ok\"}");
}

void handleNotFound() {
  server.send(404, "text/plain", "Not Found");
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  // Initialize relay control pin
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW); 

  // Initialize I2C LCD
  Wire.begin(21, 22); // SDA = 21, SCL = 22 on ESP32
  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.setCursor((LCD_COLS - 10) / 2, 0); // center "SmartHatch"
  lcd.print("SmartHatch");
  lcd.setCursor((LCD_COLS - 4) / 2, 1);  // center "v1.0"
  lcd.print("v1.0");
  delay(2000);
  lcd.clear();
  delay(500);

  // Initialize DHT sensor
  dht.begin();
  delay(1000);

  // Load persisted max temperature if available
  prefs.begin("incubator", false);
  float storedMax = prefs.getFloat("temp_off_threshold", TEMP_OFF_C);
  if (storedMax >= TEMP_MIN && storedMax <= TEMP_MAX) {
    TEMP_OFF_C = storedMax;
  } else {
    // Ensure we store a sane default at least once
    prefs.putFloat("temp_off_threshold", TEMP_OFF_C);
  }

  // Start WiFi in Access Point mode
  Serial.print("Starting WiFi AP: ");
  Serial.println(ssid);
  lcd.setCursor(0, 0);
  lcd.print("Starting WiFi AP");
  lcd.setCursor(0, 1);
  lcd.print(ssid);
  
  WiFi.mode(WIFI_AP);
  bool apStarted = WiFi.softAP(ssid, password);

  if (apStarted) {
    IPAddress apIP = WiFi.softAPIP();
    Serial.println();
    Serial.print("AP started! IP address: ");
    Serial.println(apIP);
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("AP Started");
    lcd.setCursor(0, 1);
    String ip = apIP.toString();
    lcd.print(ip.substring(0, 15)); // Display first 15 chars
    delay(3000);
    lcd.clear();
  } else {
    Serial.println();
    Serial.println("AP start failed!");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("AP Failed!");
  }

  // Setup web server routes
  server.on("/", handleRoot);
  server.on("/api/status", handleStatus);
  server.on("/api/control", handleControl);
  server.onNotFound(handleNotFound);
  
  server.begin();
  Serial.println("HTTP server started");
}

void loop() {
  unsigned long now = millis();
  
  // Handle web server requests
  server.handleClient();

  // Sample sensor on interval
  static float lastT = NAN, lastH = NAN;
  if (now - lastSample >= SAMPLE_MS) {
    lastSample = now;
    lastH = dht.readHumidity();
    lastT = dht.readTemperature();
    currentTemp = lastT;
    currentHumidity = lastH;
    uptimeSeconds = now / 1000UL;
  }

  // Update LCD first line
  if (isnan(lastT) || isnan(lastH)) {
    lcd.setCursor(0, 0);
    lcd.print("DHT error      ");
    // Safety: turn heater off on sensor error
    if (relayOn) {
      relayOn = false;
      digitalWrite(RELAY_PIN, LOW);
      lastSwitch = now;
    }
  } else {
    char line1[17];
    snprintf(line1, sizeof(line1), "T:%4.1fC H:%2.0f%%", lastT, lastH);
    lcd.setCursor(0, 0);
    lcd.print(line1);
  }

  // Control heater with hysteresis and a minimum switch time (AUTO mode only).
  // In MANUAL mode, the relay follows the web buttons directly (except for safety below).
  if (!manualMode && !isnan(lastT) && !isnan(lastH)) {
    bool wantOn = relayOn;
    // Safety inside auto control: never exceed TEMP_MAX_SAFE_C
    if (lastT > TEMP_MAX_SAFE_C) {
      wantOn = false;
    } else if (!relayOn && lastT < TEMP_ON_C) {
      wantOn = true;
    } else if (relayOn && lastT > TEMP_OFF_C) {
      wantOn = false;
    }

    // Apply min switch interval to avoid chatter
    if (wantOn != relayOn && (now - lastSwitch) >= MIN_SWITCH_MS) {
      relayOn = wantOn;
      digitalWrite(RELAY_PIN, relayOn ? HIGH : LOW); // flip if your module is opposite
      lastSwitch = now;
    }
  }
  
  // Safety override:
  // - In AUTO mode: use the lower of TEMP_OFF_C and TEMP_MAX_SAFE_C
  // - In MANUAL mode: allow user control up to TEMP_MAX_SAFE_C only
  if (!isnan(lastT) && relayOn) {
    float safetyLimit;
    if (manualMode) {
      safetyLimit = TEMP_MAX_SAFE_C;
    } else {
      safetyLimit = TEMP_OFF_C;
      if (safetyLimit > TEMP_MAX_SAFE_C) {
        safetyLimit = TEMP_MAX_SAFE_C;
      }
    }

    if (lastT > safetyLimit) {
      relayOn = false;
      digitalWrite(RELAY_PIN, LOW);
      lastSwitch = now;
      Serial.print("SAFETY: Forced heater OFF at ");
      Serial.print(lastT);
      Serial.print(" C (limit ");
      Serial.print(safetyLimit);
      Serial.print(" C, mode=");
      Serial.println(manualMode ? "MANUAL" : "AUTO");
    }
  }

  // Update LCD second line with elapsed time HH:MM:SS
  unsigned long seconds = now / 1000UL;
  unsigned int hh = (seconds / 3600UL) % 100; // up to 99h
  unsigned int mm = (seconds / 60UL) % 60;
  unsigned int ss = seconds % 60;
  char line2[17];
  snprintf(line2, sizeof(line2), "Time %02u:%02u:%02u", hh, mm, ss);
  lcd.setCursor(0, 1);
  lcd.print(line2);

  // Log to serial for debugging
  Serial.print("Temp: "); Serial.print(lastT);
  Serial.print(" C  Hum: "); Serial.print(lastH);
  Serial.print(" %  Relay: "); Serial.println(relayOn ? "ON" : "OFF");

  delay(200);
}
