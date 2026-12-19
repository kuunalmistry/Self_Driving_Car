// =====================================================================
//  IRIS-CV1 — ESP32-CAM firmware (AI-Thinker board)
//
//  Joins the car's hotspot "IRIS-CV1" as a station with a FIXED IP and
//  serves MJPEG video:
//     http://192.168.4.100:81/stream    live video (one viewer at a time)
//     http://192.168.4.100/capture      single JPEG
//     http://192.168.4.100/status       JSON (resolution, quality, rssi)
//     http://192.168.4.100/control?framesize=vga&quality=12&led=0
//
//  Board settings (Arduino IDE): "AI Thinker ESP32-CAM", PSRAM enabled,
//  Partition "Huge APP (3MB No OTA/1MB SPIFFS)". See SETUP.md.
// =====================================================================
#include <WiFi.h>
#include "esp_camera.h"
#include "esp_http_server.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

// ---------------- settings (keep SSID/password in sync with iris_main/config.h)
#define WIFI_SSID   "IRIS-CV1"
#define WIFI_PASS   "iriscv1-change-me"
static const IPAddress CAM_IP(192, 168, 4, 100);   // fixed address on the car's network
static const IPAddress GATEWAY(192, 168, 4, 1);    // the main ESP32
static const IPAddress SUBNET(255, 255, 255, 0);

#define START_FRAMESIZE FRAMESIZE_QVGA  // 320x240 (smooth through the car's hotspot). VGA = 640x480.
#define START_QUALITY   12              // 10 (best) .. 63 (worst)
// Picture orientation for how the camera is mounted on the car (checked on the real car):
#define FLIP_VERTICAL   1               // 1 = turn the picture upside-down (camera is mounted inverted)
#define MIRROR          0               // 1 = swap left/right. 0 = left on screen is left of the car
#define MAX_FPS         15              // cap so the video never swamps the main board's Wi-Fi
#define DISABLE_BROWNOUT 0              // set 1 ONLY if the cam keeps rebooting on battery

// ---------------- AI-Thinker pinout (standard)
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
#define FLASH_LED_PIN    4

httpd_handle_t webHttpd = NULL;
httpd_handle_t streamHttpd = NULL;
// Bumped by /kick: the running stream sees it changed and ends, so the next viewer
// (who is queued behind it - the stream server handles one connection at a time) gets the video.
volatile uint32_t streamGen = 0;
volatile int32_t activeGen = -1;      // gen of the stream being served now, -1 = none
volatile uint32_t streamFrames = 0;   // frames sent on the current stream (dashboard watchdog)

#define PART_BOUNDARY "123456789000000000000987654321"
static const char* STREAM_CONTENT_TYPE = "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;
static const char* STREAM_BOUNDARY = "\r\n--" PART_BOUNDARY "\r\n";
static const char* STREAM_PART = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

// ------------------------------------------------------------ handlers
static esp_err_t streamHandler(httpd_req_t* req) {
  char partBuf[64];
  esp_err_t res = httpd_resp_set_type(req, STREAM_CONTENT_TYPE);
  if (res != ESP_OK) return res;
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  Serial.println("[cam] stream viewer connected");

  uint32_t lastFrame = 0;
  const uint32_t myGen = streamGen;
  activeGen = (int32_t)myGen;
  streamFrames = 0;
  while (true) {
    uint32_t gap = millis() - lastFrame;
    if (gap < 1000 / MAX_FPS) delay(1000 / MAX_FPS - gap);
    lastFrame = millis();
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) { Serial.println("[cam] frame grab failed"); res = ESP_FAIL; break; }
    size_t hlen = snprintf(partBuf, sizeof(partBuf), STREAM_PART, fb->len);
    res = httpd_resp_send_chunk(req, STREAM_BOUNDARY, strlen(STREAM_BOUNDARY));
    if (res == ESP_OK) res = httpd_resp_send_chunk(req, partBuf, hlen);
    if (res == ESP_OK) res = httpd_resp_send_chunk(req, (const char*)fb->buf, fb->len);
    esp_camera_fb_return(fb);
    if (res == ESP_OK) streamFrames++;
    if (res != ESP_OK) break;   // viewer closed the page
    if (streamGen != myGen) { Serial.println("[cam] stream handed to a new viewer"); break; }
  }
  if (activeGen == (int32_t)myGen) activeGen = -1;
  Serial.println("[cam] stream viewer left");
  return res;
}

static esp_err_t captureHandler(httpd_req_t* req) {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) { httpd_resp_send_500(req); return ESP_FAIL; }
  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  esp_err_t res = httpd_resp_send(req, (const char*)fb->buf, fb->len);
  esp_camera_fb_return(fb);
  return res;
}

static const char* frameName(framesize_t f) {
  switch (f) {
    case FRAMESIZE_QQVGA: return "qqvga";
    case FRAMESIZE_QVGA:  return "qvga";
    case FRAMESIZE_CIF:   return "cif";
    case FRAMESIZE_VGA:   return "vga";
    case FRAMESIZE_SVGA:  return "svga";
    default:              return "other";
  }
}

static esp_err_t statusHandler(httpd_req_t* req) {
  sensor_t* s = esp_camera_sensor_get();
  char json[320];
  snprintf(json, sizeof(json),
           "{\"ip\":\"%s\",\"framesize\":\"%s\",\"quality\":%d,\"vflip\":%d,\"hmirror\":%d,"
           "\"gen\":%ld,\"frames\":%lu,\"rssi\":%d,\"psram\":%s,\"up\":%lu}",
           WiFi.localIP().toString().c_str(), frameName(s->status.framesize), s->status.quality,
           s->status.vflip, s->status.hmirror, (long)activeGen, (unsigned long)streamFrames,
           WiFi.RSSI(), psramFound() ? "true" : "false", (unsigned long)millis());
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  return httpd_resp_send(req, json, strlen(json));
}

// /control?framesize=qvga|vga|svga|cif|qqvga&quality=10..63&led=0|1&vflip=0|1&hmirror=0|1
static esp_err_t controlHandler(httpd_req_t* req) {
  char query[128], val[16];
  sensor_t* s = esp_camera_sensor_get();
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK) {
    if (httpd_query_key_value(query, "framesize", val, sizeof(val)) == ESP_OK) {
      framesize_t f = FRAMESIZE_INVALID;
      if (!strcmp(val, "qqvga")) f = FRAMESIZE_QQVGA;
      else if (!strcmp(val, "qvga")) f = FRAMESIZE_QVGA;
      else if (!strcmp(val, "cif")) f = FRAMESIZE_CIF;
      else if (!strcmp(val, "vga")) f = FRAMESIZE_VGA;
      else if (!strcmp(val, "svga")) f = FRAMESIZE_SVGA;
      if (f != FRAMESIZE_INVALID) s->set_framesize(s, f);
    }
    if (httpd_query_key_value(query, "quality", val, sizeof(val)) == ESP_OK)
      s->set_quality(s, constrain(atoi(val), 10, 63));
    if (httpd_query_key_value(query, "vflip", val, sizeof(val)) == ESP_OK) s->set_vflip(s, atoi(val) ? 1 : 0);
    if (httpd_query_key_value(query, "hmirror", val, sizeof(val)) == ESP_OK) s->set_hmirror(s, atoi(val) ? 1 : 0);
    if (httpd_query_key_value(query, "led", val, sizeof(val)) == ESP_OK)
      digitalWrite(FLASH_LED_PIN, atoi(val) ? HIGH : LOW);
  }
  return statusHandler(req);
}

// /kick - end the current stream (if any) so a new viewer can take over
static esp_err_t kickHandler(httpd_req_t* req) {
  streamGen++;
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  char buf[16];
  int n = snprintf(buf, sizeof(buf), "%lu", (unsigned long)streamGen);   // the next stream will use this gen
  return httpd_resp_send(req, buf, n);
}

static esp_err_t indexHandler(httpd_req_t* req) {
  const char* html =
      "<!doctype html><meta name=viewport content='width=device-width'><title>IRIS cam</title>"
      "<body style='margin:0;background:#111;color:#ddd;font-family:sans-serif;text-align:center'>"
      "<p>IRIS-CV1 camera &middot; <a style='color:#8cf' href='/status'>status</a></p>"
      "<img style='max-width:100%' id=v><script>"
      "document.getElementById('v').src='http://'+location.hostname+':81/stream'</script>";
  httpd_resp_set_type(req, "text/html");
  return httpd_resp_send(req, html, strlen(html));
}

static void addRoute(httpd_handle_t h, const char* uri, esp_err_t (*fn)(httpd_req_t*)) {
  httpd_uri_t u = {};
  u.uri = uri;
  u.method = HTTP_GET;
  u.handler = fn;
  u.user_ctx = NULL;
  httpd_register_uri_handler(h, &u);
}

void startServers() {
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = 80;
  cfg.ctrl_port = 32768;
  if (httpd_start(&webHttpd, &cfg) == ESP_OK) {
    addRoute(webHttpd, "/", indexHandler);
    addRoute(webHttpd, "/capture", captureHandler);
    addRoute(webHttpd, "/status", statusHandler);
    addRoute(webHttpd, "/control", controlHandler);
    addRoute(webHttpd, "/kick", kickHandler);
  }
  // Stream runs on its own server/port so a long-lived stream never blocks /capture etc.
  cfg.server_port = 81;
  cfg.ctrl_port = 32769;
  cfg.send_wait_timeout = 2;   // a viewer that vanished (phone locked, Wi-Fi drop) frees the camera in ~2 s
  if (httpd_start(&streamHttpd, &cfg) == ESP_OK) addRoute(streamHttpd, "/stream", streamHandler);
}

// --------------------------------------------------------------- setup
bool initCamera() {
  camera_config_t c = {};
  c.ledc_channel = LEDC_CHANNEL_0;
  c.ledc_timer = LEDC_TIMER_0;
  c.pin_d0 = Y2_GPIO_NUM;  c.pin_d1 = Y3_GPIO_NUM;  c.pin_d2 = Y4_GPIO_NUM;  c.pin_d3 = Y5_GPIO_NUM;
  c.pin_d4 = Y6_GPIO_NUM;  c.pin_d5 = Y7_GPIO_NUM;  c.pin_d6 = Y8_GPIO_NUM;  c.pin_d7 = Y9_GPIO_NUM;
  c.pin_xclk = XCLK_GPIO_NUM;
  c.pin_pclk = PCLK_GPIO_NUM;
  c.pin_vsync = VSYNC_GPIO_NUM;
  c.pin_href = HREF_GPIO_NUM;
  c.pin_sccb_sda = SIOD_GPIO_NUM;
  c.pin_sccb_scl = SIOC_GPIO_NUM;
  c.pin_pwdn = PWDN_GPIO_NUM;
  c.pin_reset = RESET_GPIO_NUM;
  c.xclk_freq_hz = 20000000;
  c.pixel_format = PIXFORMAT_JPEG;
  if (psramFound()) {
    c.frame_size = START_FRAMESIZE;
    c.jpeg_quality = START_QUALITY;
    c.fb_count = 2;
    c.fb_location = CAMERA_FB_IN_PSRAM;
    c.grab_mode = CAMERA_GRAB_LATEST;     // always hand out the newest frame (lowest lag)
  } else {
    Serial.println("[cam] WARNING: no PSRAM found - falling back to QVGA");
    c.frame_size = FRAMESIZE_QVGA;
    c.jpeg_quality = 15;
    c.fb_count = 1;
    c.fb_location = CAMERA_FB_IN_DRAM;
    c.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  }
  esp_err_t err = esp_camera_init(&c);
  if (err != ESP_OK) {
    Serial.printf("[cam] camera init failed 0x%x - check ribbon cable / board type\n", err);
    return false;
  }
  sensor_t* s = esp_camera_sensor_get();
  s->set_vflip(s, FLIP_VERTICAL);
  s->set_hmirror(s, MIRROR);
  return true;
}

void connectWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);                       // power-save adds big video lag
  WiFi.config(CAM_IP, GATEWAY, SUBNET);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.printf("[wifi] joining \"%s\"", WIFI_SSID);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) { delay(500); Serial.print("."); }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("[wifi] connected. CAM IP: %s  stream: http://%s:81/stream\n",
                  WiFi.localIP().toString().c_str(), WiFi.localIP().toString().c_str());
  } else {
    Serial.println("[wifi] could not join yet (is the car's main board on?) - will keep retrying");
  }
}

void setup() {
#if DISABLE_BROWNOUT
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
#endif
  Serial.begin(115200);
  Serial.println("\n[cam] IRIS-CV1 camera booting");
  pinMode(FLASH_LED_PIN, OUTPUT);
  digitalWrite(FLASH_LED_PIN, LOW);

  if (!initCamera()) { delay(3000); ESP.restart(); }
  connectWifi();
  startServers();
}

uint32_t lastCheck = 0, lastAnnounce = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastCheck > 5000) {
    lastCheck = now;
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("[wifi] not connected - retrying");
      WiFi.disconnect();
      WiFi.config(CAM_IP, GATEWAY, SUBNET);
      WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
  }
  if (now - lastAnnounce > 30000 && WiFi.status() == WL_CONNECTED) {
    lastAnnounce = now;
    Serial.printf("[cam] IP %s  rssi %d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  }
  delay(50);
}
