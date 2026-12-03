
/*
 * SmartHatch - ESP32-CAM
 * Live Incubator Monitoring System
 *
 * Hardware: AI-Thinker ESP32-CAM / OV2640
 * Framework: Arduino ESP32 3.x
 *
 * Features:
 * - Continuous MJPEG live video
 * - JPEG snapshot endpoint
 * - Wi-Fi station connection
 * - Automatic Wi-Fi reconnection
 * - mDNS hostname
 * - Local browser monitoring
 *
 * Recreated firmware.
 * Hardware validation pending.
 */

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include "esp_camera.h"
#include "esp_http_server.h"

// ==========================================
// WIFI CONFIGURATION
// ==========================================

// Must match the main SmartHatch ESP32 AP.
// Replace these placeholders locally.
// Never commit actual Wi-Fi passwords.

const char* WIFI_SSID = "YOUR_SMARTHATCH_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

const char* HOSTNAME = "eggincubator-cam";

// ==========================================
// AI-THINKER ESP32-CAM PINS
// ==========================================

#define PWDN_GPIO_NUM   32
#define RESET_GPIO_NUM  -1
#define XCLK_GPIO_NUM    0
#define SIOD_GPIO_NUM   26
#define SIOC_GPIO_NUM   27

#define Y9_GPIO_NUM     35
#define Y8_GPIO_NUM     34
#define Y7_GPIO_NUM     39
#define Y6_GPIO_NUM     36
#define Y5_GPIO_NUM     21
#define Y4_GPIO_NUM     19
#define Y3_GPIO_NUM     18
#define Y2_GPIO_NUM      5

#define VSYNC_GPIO_NUM  25
#define HREF_GPIO_NUM   23
#define PCLK_GPIO_NUM   22

// ==========================================
// SERVER CONFIGURATION
// ==========================================

httpd_handle_t cameraServer = NULL;
httpd_handle_t streamServer = NULL;

bool cameraReady = false;
bool networkReady = false;

unsigned long lastReconnect = 0;

const unsigned long RECONNECT_INTERVAL = 10000;

const char* STREAM_TYPE =
    "multipart/x-mixed-replace; boundary=frame";

const char* FRAME_BOUNDARY =
    "\r\n--frame\r\n";

// ==========================================
// CAMERA INITIALIZATION
// ==========================================

bool initializeCamera() {

    camera_config_t config = {};

    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer = LEDC_TIMER_0;

    config.pin_d0 = Y2_GPIO_NUM;
    config.pin_d1 = Y3_GPIO_NUM;
    config.pin_d2 = Y4_GPIO_NUM;
    config.pin_d3 = Y5_GPIO_NUM;
    config.pin_d4 = Y6_GPIO_NUM;
    config.pin_d5 = Y7_GPIO_NUM;
    config.pin_d6 = Y8_GPIO_NUM;
    config.pin_d7 = Y9_GPIO_NUM;

    config.pin_xclk = XCLK_GPIO_NUM;
    config.pin_pclk = PCLK_GPIO_NUM;
    config.pin_vsync = VSYNC_GPIO_NUM;
    config.pin_href = HREF_GPIO_NUM;

    config.pin_sccb_sda = SIOD_GPIO_NUM;
    config.pin_sccb_scl = SIOC_GPIO_NUM;

    config.pin_pwdn = PWDN_GPIO_NUM;
    config.pin_reset = RESET_GPIO_NUM;

    config.xclk_freq_hz = 20000000;
    config.pixel_format = PIXFORMAT_JPEG;

    if (psramFound()) {

        config.frame_size = FRAMESIZE_VGA;
        config.jpeg_quality = 12;
        config.fb_count = 2;
        config.fb_location = CAMERA_FB_IN_PSRAM;
        config.grab_mode = CAMERA_GRAB_LATEST;

    } else {

        config.frame_size = FRAMESIZE_QVGA;
        config.jpeg_quality = 15;
        config.fb_count = 1;
        config.fb_location = CAMERA_FB_IN_DRAM;
        config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

    }

    esp_err_t result = esp_camera_init(&config);

    if (result != ESP_OK) {

        Serial.printf(
            "Camera initialization failed: 0x%x\n",
            result
        );

        return false;
    }

    Serial.println("Camera initialized successfully.");

    return true;
}

// ==========================================
// HTTP SNAPSHOT ENDPOINT
// ==========================================

esp_err_t captureHandler(httpd_req_t* request) {

    if (!cameraReady) {

        httpd_resp_send_err(
            request,
            HTTPD_500_INTERNAL_SERVER_ERROR,
            "Camera unavailable"
        );

        return ESP_FAIL;
    }

    camera_fb_t* frame = esp_camera_fb_get();

    if (!frame) {

        httpd_resp_send_err(
            request,
            HTTPD_500_INTERNAL_SERVER_ERROR,
            "Image capture failed"
        );

        return ESP_FAIL;
    }

    httpd_resp_set_type(request, "image/jpeg");

    httpd_resp_set_hdr(
        request,
        "Cache-Control",
        "no-store"
    );

    esp_err_t result = httpd_resp_send(
        request,
        reinterpret_cast<const char*>(frame->buf),
        frame->len
    );

    esp_camera_fb_return(frame);

    return result;
}

// ==========================================
// CONTINUOUS MJPEG LIVE STREAM
// ==========================================

esp_err_t streamHandler(httpd_req_t* request) {

    if (!cameraReady) {

        httpd_resp_send_err(
            request,
            HTTPD_500_INTERNAL_SERVER_ERROR,
            "Camera unavailable"
        );

        return ESP_FAIL;
    }

    esp_err_t result = httpd_resp_set_type(
        request,
        STREAM_TYPE
    );

    if (result != ESP_OK) {
        return result;
    }

    httpd_resp_set_hdr(
        request,
        "Cache-Control",
        "no-store"
    );

    Serial.println("Live monitoring client connected.");

    while (WiFi.status() == WL_CONNECTED) {

        camera_fb_t* frame = esp_camera_fb_get();

        if (!frame) {

            Serial.println("Frame capture failed.");
            result = ESP_FAIL;
            break;
        }

        char header[100];

        int headerLength = snprintf(
            header,
            sizeof(header),
            "Content-Type: image/jpeg\r\n"
            "Content-Length: %u\r\n\r\n",
            static_cast<unsigned int>(frame->len)
        );

        result = httpd_resp_send_chunk(
            request,
            FRAME_BOUNDARY,
            strlen(FRAME_BOUNDARY)
        );

        if (result == ESP_OK) {

            result = httpd_resp_send_chunk(
                request,
                header,
                headerLength
            );
        }

        if (result == ESP_OK) {

            result = httpd_resp_send_chunk(
                request,
                reinterpret_cast<const char*>(
                    frame->buf
                ),
                frame->len
            );
        }

        esp_camera_fb_return(frame);

        if (result != ESP_OK) {
            break;
        }

        delay(50);
    }

    Serial.println("Live monitoring client disconnected.");

    if (result == ESP_OK) {
        httpd_resp_send_chunk(request, NULL, 0);
    }

    return result;
}

// ==========================================
// CAMERA STATUS ENDPOINT
// ==========================================

esp_err_t statusHandler(httpd_req_t* request) {

    String response = "{";

    response += "\"camera_ready\":";
    response += cameraReady ? "true" : "false";

    response += ",\"wifi_connected\":";
    response += WiFi.status() == WL_CONNECTED
        ? "true" : "false";

    response += ",\"ip_address\":\"";
    response += WiFi.localIP().toString();

    response += "\",\"hostname\":\"";
    response += HOSTNAME;

    response += "\",\"stream_port\":81";

    response += ",\"uptime_seconds\":";
    response += String(millis() / 1000UL);

    response += "}";

    httpd_resp_set_type(
        request,
        "application/json"
    );

    return httpd_resp_send(
        request,
        response.c_str(),
        response.length()
    );
}

// ==========================================
// STANDALONE MONITORING WEB PAGE
// ==========================================

const char MONITOR_PAGE[] = R"HTML(
<!DOCTYPE html>
<html lang="en">
<head>

    <meta charset="UTF-8">

    <meta name="viewport"
          content="width=device-width,
                   initial-scale=1">

    <title>SmartHatch Live Monitoring</title>

    <style>

        * {
            box-sizing: border-box;
        }

        body {
            margin: 0;
            background: #f3f4f6;
            font-family: Arial, sans-serif;
        }

        .container {
            max-width: 850px;
            margin: 30px auto;
            padding: 20px;
        }

        .header {
            background: #6657c8;
            color: white;
            padding: 25px;
            border-radius: 12px;
            text-align: center;
        }

        .camera {
            margin-top: 20px;
            padding: 15px;
            background: white;
            border-radius: 12px;
        }

        img {
            width: 100%;
            display: block;
            border-radius: 8px;
            background: #111;
        }

        button, a {
            display: inline-block;
            background: #6657c8;
            color: white;
            border: none;
            border-radius: 8px;
            padding: 12px 18px;
            margin: 8px 4px 0;
            text-decoration: none;
            cursor: pointer;
        }

        #status {
            color: #555;
        }

    </style>

</head>

<body>

<div class="container">

    <div class="header">

        <h1>SmartHatch</h1>

        <p>Live Incubator Monitoring</p>

    </div>

    <div class="camera">

        <h2>Incubator Camera</h2>

        <p id="status">Connecting to camera...</p>

        <img id="stream"
             alt="Live incubator video feed">

        <button onclick="startStream()">
            Reconnect
        </button>

        <button onclick="stopStream()">
            Stop Feed
        </button>

        <a href="/capture" target="_blank"
           rel="noopener">
            View Snapshot
        </a>

    </div>

</div>

<script>

    const image =
        document.getElementById("stream");

    const status =
        document.getElementById("status");

    const streamURL =
        "http://" + location.hostname +
        ":81/stream";

    image.onload = function() {
        status.textContent = "Camera feed received";
    };

    image.onerror = function() {
        status.textContent = "Camera unavailable";
    };

    function startStream() {

        status.textContent = "Connecting...";

        image.src = streamURL +
            "?t=" + Date.now();
    }

    function stopStream() {

        image.removeAttribute("src");

        status.textContent = "Monitoring stopped";
    }

    startStream();

</script>

</body>
</html>
)HTML";

esp_err_t indexHandler(httpd_req_t* request) {

    httpd_resp_set_type(
        request,
        "text/html"
    );

    return httpd_resp_send(
        request,
        MONITOR_PAGE,
        HTTPD_RESP_USE_STRLEN
    );
}

// ==========================================
// REGISTER HTTP ENDPOINT
// ==========================================

esp_err_t registerEndpoint(
    httpd_handle_t server,
    const char* path,
    esp_err_t (*handler)(httpd_req_t*)
) {

    httpd_uri_t endpoint = {};

    endpoint.uri = path;
    endpoint.method = HTTP_GET;
    endpoint.handler = handler;
    endpoint.user_ctx = NULL;

    return httpd_register_uri_handler(
        server,
        &endpoint
    );
}

// ==========================================
// START / STOP SERVERS
// ==========================================

void stopServers() {

    if (streamServer != NULL) {

        httpd_stop(streamServer);
        streamServer = NULL;
    }

    if (cameraServer != NULL) {

        httpd_stop(cameraServer);
        cameraServer = NULL;
    }
}

bool startServers() {

    httpd_config_t config =
        HTTPD_DEFAULT_CONFIG();

    config.server_port = 80;
    config.stack_size = 8192;
    config.send_wait_timeout = 5;
    config.recv_wait_timeout = 5;

    if (httpd_start(
        &cameraServer,
        &config
    ) != ESP_OK) {

        Serial.println("HTTP server failed.");
        return false;
    }

    if (
        registerEndpoint(
            cameraServer, "/", indexHandler
        ) != ESP_OK ||

        registerEndpoint(
            cameraServer, "/capture", captureHandler
        ) != ESP_OK ||

        registerEndpoint(
            cameraServer, "/status", statusHandler
        ) != ESP_OK
    ) {

        stopServers();
        return false;
    }

    config.server_port = 81;
    config.ctrl_port += 1;

    if (httpd_start(
        &streamServer,
        &config
    ) != ESP_OK) {

        stopServers();
        return false;
    }

    if (registerEndpoint(
        streamServer,
        "/stream",
        streamHandler
    ) != ESP_OK) {

        stopServers();
        return false;
    }

    Serial.println("Camera servers started.");

    return true;
}

// ==========================================
// NETWORK SERVICES
// ==========================================

bool startNetworkServices() {

    if (!startServers()) {
        return false;
    }

    if (MDNS.begin(HOSTNAME)) {

        MDNS.addService("http", "tcp", 80);

        Serial.println(
            "mDNS hostname: eggincubator-cam.local"
        );

    } else {

        Serial.println(
            "mDNS unavailable. Use IP address instead."
        );
    }

    Serial.println();
    Serial.println("SmartHatch Camera Ready");

    Serial.print("Monitoring page: http://");
    Serial.println(WiFi.localIP());

    Serial.print("Live stream: http://");
    Serial.print(WiFi.localIP());
    Serial.println(":81/stream");

    return true;
}

// ==========================================
// INITIAL SETUP
// ==========================================

void setup() {

    Serial.begin(115200);
    delay(1000);

    Serial.println();
    Serial.println("SmartHatch ESP32-CAM");
    Serial.println("Live Incubator Monitoring");

    cameraReady = initializeCamera();

    if (!cameraReady) {

        Serial.println(
            "Check camera hardware and restart."
        );

        return;
    }

    WiFi.mode(WIFI_STA);
    WiFi.setHostname(HOSTNAME);
    WiFi.setAutoReconnect(true);
    WiFi.setSleep(false);

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    Serial.println(
        "Connecting to SmartHatch Wi-Fi..."
    );
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

    if (!cameraReady) {

        delay(1000);
        return;
    }

    unsigned long now = millis();

    if (WiFi.status() == WL_CONNECTED) {

        if (!networkReady &&
            (lastReconnect == 0 ||
             now - lastReconnect >=
                RECONNECT_INTERVAL)) {

            lastReconnect = now;
            networkReady = startNetworkServices();
        }

    } else {

        if (networkReady) {

            Serial.println("Wi-Fi disconnected.");

            stopServers();
            MDNS.end();

            networkReady = false;
        }

        if (now - lastReconnect >=
            RECONNECT_INTERVAL) {

            lastReconnect = now;

            Serial.println("Reconnecting Wi-Fi...");

            WiFi.reconnect();
        }
    }

    delay(500);
}
