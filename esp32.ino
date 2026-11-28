/*
  RescueBot — phone controller (local) + sensors → AWS API Gateway
  ESP32 joins your phone hotspot. Phone opens the IP printed in Serial Monitor.

  Libraries: DHT sensor library (Adafruit) + Adafruit Unified Sensor,
             TinyGPSPlus, ArduinoJson (v7)
  Board: ESP32 Dev Module
*/

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <DHT.h>
#include <TinyGPSPlus.h>
#include <ArduinoJson.h>

// ======================= CONFIG =======================
const char* WIFI_SSID     = "aditya1032";      // hotspot must be 2.4 GHz
const char* WIFI_PASSWORD = "12345678";
const char* API_URL = "https://xl27u4uai8.execute-api.ap-southeast-2.amazonaws.com/sensor-data";
const char* API_KEY = "";
const char* DEVICE_ID = "rescuebot-01";

// Sensors (unchanged from your code)
#define DHT_PIN      14
#define DHT_TYPE     DHT11
#define TRIG_PIN     5
#define ECHO_PIN     18     // via voltage divider!
#define GPS_RX_PIN   16
#define GPS_TX_PIN   17
#define GPS_BAUD     9600
#define MQ3_PIN      34

// Motors (L298N)
const int IN1 = 25, IN2 = 26;
const int IN3 = 27, IN4 = 33;

const unsigned long SEND_INTERVAL_MS = 5000;   // AWS upload
const unsigned long SENSOR_INTERVAL_MS = 1000; // local dashboard refresh
// ======================================================

DHT dht(DHT_PIN, DHT_TYPE);
TinyGPSPlus gps;
HardwareSerial gpsSerial(2);
WebServer server(80);

// Latest readings (shared between both cores)
volatile float gTemp = NAN, gHum = NAN, gDist = -1;
volatile int   gGas = 0, gLastHttp = 0;
volatile bool  gFix = false;
volatile double gLat = 0, gLng = 0;
volatile uint32_t gSats = 0;

// Motor state
unsigned long lastCmd = 0;
char current = 'S';

// ---------------- Motors ----------------
void setMotors(int a, int b, int c, int d) {
  digitalWrite(IN1, a); digitalWrite(IN2, b);
  digitalWrite(IN3, c); digitalWrite(IN4, d);
}

void drive(char c) {
  switch (c) {
    case 'F': setMotors(1,0,1,0); break;   // forward
    case 'B': setMotors(0,1,0,1); break;   // backward
    case 'L': setMotors(1,0,0,1); break;   // left  (swapped naming)
    case 'R': setMotors(0,1,1,0); break;   // right (swapped naming)
    default:  setMotors(0,0,0,0); c = 'S';
  }
  if (c != current) { Serial.print("CMD: "); Serial.println(c); }
  current = c;
}

// ---------------- Wi-Fi ----------------
void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.printf("Connecting to %s", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(500);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    WiFi.setSleep(false);
    Serial.printf("\nWiFi OK. Controller: http://%s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("\nWiFi FAILED — check SSID/password and that hotspot is 2.4 GHz");
  }
}

// ---------------- Sensors (your friend's functions) ----------------
float readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW);  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration == 0) return -1;
  float cm = duration * 0.0343f / 2.0f;
  if (cm < 2 || cm > 400) return -1;
  return cm;
}

int readGasRaw() {
  long sum = 0;
  for (int i = 0; i < 10; i++) { sum += analogRead(MQ3_PIN); delay(5); }
  return sum / 10;
}

void readSensors() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t)) gTemp = t;
  if (!isnan(h)) gHum = h;
  gDist = readDistanceCm();
  gGas  = readGasRaw();
}

// ---------------- AWS (runs on core 0) ----------------
void sendReading() {
  JsonDocument doc;
  doc["device_id"] = DEVICE_ID;
  if (isnan(gTemp)) doc["temperature"] = nullptr; else doc["temperature"] = (float)gTemp;
  if (isnan(gHum))  doc["humidity"]    = nullptr; else doc["humidity"]    = (float)gHum;
  if (gDist < 0)    doc["distance"]    = nullptr; else doc["distance"]    = (float)gDist;
  doc["gas_value"] = (int)gGas;
  doc["gps_fix"]   = (bool)gFix;
  if (gFix) {
    doc["latitude"]   = serialized(String((double)gLat, 6));
    doc["longitude"]  = serialized(String((double)gLng, 6));
    doc["satellites"] = (uint32_t)gSats;
  } else {
    doc["latitude"]  = nullptr;
    doc["longitude"] = nullptr;
  }

  String body;
  serializeJson(doc, body);
  Serial.println("POST " + body);

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(client, API_URL)) { Serial.println("http.begin failed"); return; }
  http.addHeader("Content-Type", "application/json");
  if (strlen(API_KEY) > 0) http.addHeader("x-api-key", API_KEY);

  int code = http.POST(body);
  gLastHttp = code;
  Serial.printf("HTTP %d  %s\n", code, http.getString().c_str());
  if (code == 403) Serial.println("  -> 403: wrong/missing API key, or wrong URL/stage");
  if (code == 404) Serial.println("  -> 404: route path or stage name wrong");
  if (code >= 500) Serial.println("  -> 5xx: Lambda errored — check CloudWatch logs");
  if (code < 0)    Serial.printf("  -> client error: %s\n", http.errorToString(code).c_str());
  http.end();
}

void awsTask(void*) {
  unsigned long lastSend = 0;
  for (;;) {
    readSensors();                                   // every 1 s
    if (millis() - lastSend >= SEND_INTERVAL_MS) {
      lastSend = millis();
      connectWiFi();
      if (WiFi.status() == WL_CONNECTED) sendReading();
      if (gps.charsProcessed() < 10) Serial.println("GPS: no data — swap TX/RX or check baud");
    }
    vTaskDelay(pdMS_TO_TICKS(SENSOR_INTERVAL_MS));
  }
}

// ---------------- Web page ----------------
const char PAGE[] = R"rawliteral(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<title>RescueBot</title><style>
body{margin:0;background:#0b0f14;color:#e6edf3;font-family:system-ui;height:100vh;display:flex;flex-direction:column;user-select:none;-webkit-user-select:none;touch-action:none}
header{display:flex;justify-content:space-between;padding:8px 16px;font-size:14px;letter-spacing:.08em;border-bottom:1px solid #1f2a36}
#data{display:flex;gap:8px;justify-content:center;flex-wrap:wrap;padding:8px}
.card{background:#16202b;border:1px solid #2b3a4a;border-radius:10px;padding:5px 10px;font-size:12px;min-width:72px;text-align:center}
.card b{display:block;font-size:16px}
main{flex:1;display:flex;align-items:center;justify-content:space-around}
.pad{display:grid;grid-template-columns:repeat(3,72px);grid-template-rows:repeat(3,72px);gap:8px}
button{background:#16202b;border:1px solid #2b3a4a;border-radius:14px;color:#e6edf3;font-size:26px}
button.on{background:#f5a524;color:#0b0f14}
#stop{width:120px;height:120px;border-radius:50%;background:#3a1114;border-color:#e5484d;color:#ff6b6b;font-size:20px;font-weight:600}
</style></head><body>
<header><span>RESCUEBOT</span><span id="st">CONNECTING</span></header>
<div id="data">
 <div class="card">Distance<b id="dist">--</b></div>
 <div class="card">Temp<b id="temp">--</b></div>
 <div class="card">Humidity<b id="hum">--</b></div>
 <div class="card">Gas<b id="gas">--</b></div>
 <div class="card">GPS<b id="gps">--</b></div>
 <div class="card">AWS<b id="aws">--</b></div>
</div>
<main><div class="pad">
<span></span><button data-c="F">&#9650;</button><span></span>
<button data-c="L">&#9664;</button><button data-c="S">&#9632;</button><button data-c="R">&#9654;</button>
<span></span><button data-c="B">&#9660;</button><span></span>
</div><button id="stop" data-c="S">STOP</button></main>
<script>
let t=null,cur='S';const $=id=>document.getElementById(id),st=$('st');
function ok(x){st.textContent=x;st.style.color='#3dd68c'}
function bad(){st.textContent='OFFLINE';st.style.color='#e5484d'}
function send(c){fetch('/cmd?c='+c).catch(bad)}
function start(c,b){stop();cur=c;b.classList.add('on');send(c);if(c!=='S')t=setInterval(()=>send(c),150)}
function stop(){clearInterval(t);t=null;document.querySelectorAll('.on').forEach(e=>e.classList.remove('on'));if(cur!=='S'){cur='S';send('S')}}
document.querySelectorAll('button').forEach(b=>{
 b.addEventListener('pointerdown',e=>{e.preventDefault();b.setPointerCapture(e.pointerId);start(b.dataset.c,b)});
 ['pointerup','pointercancel','lostpointercapture'].forEach(ev=>b.addEventListener(ev,stop))});
function poll(){fetch('/data').then(r=>r.json()).then(d=>{
 $('dist').textContent=d.dist<0?'--':d.dist.toFixed(1)+' cm';
 $('temp').textContent=d.temp===null?'--':d.temp.toFixed(1)+' °C';
 $('hum').textContent=d.hum===null?'--':Math.round(d.hum)+' %';
 $('gas').textContent=d.gas;
 $('gps').textContent=d.fix?d.sats+' sats':'no fix';
 $('aws').textContent=d.http===200?'OK':(d.http===0?'--':d.http);
 ok(d.cmd==='S'?'READY':'DRIVING '+d.cmd);
}).catch(bad)}
setInterval(poll,1000);poll();
</script></body></html>
)rawliteral";

String num(float v, int dp) { return isnan(v) ? "null" : String(v, dp); }

void handleData() {
  String j = "{";
  j += "\"dist\":" + String((float)gDist, 1);
  j += ",\"temp\":" + num(gTemp, 1);
  j += ",\"hum\":" + num(gHum, 0);
  j += ",\"gas\":" + String((int)gGas);
  j += ",\"fix\":" + String(gFix ? "true" : "false");
  j += ",\"sats\":" + String((uint32_t)gSats);
  j += ",\"http\":" + String((int)gLastHttp);
  j += ",\"cmd\":\"" + String(current) + "\"}";
  server.send(200, "application/json", j);
}

// ---------------- Setup / loop ----------------
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== RescueBot boot ===");

  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  drive('S');

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(MQ3_PIN, ADC_11db);
  dht.begin();
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);

  connectWiFi();

  server.on("/", []() { server.send(200, "text/html; charset=utf-8", PAGE); });
  server.on("/cmd", []() {
    String c = server.arg("c");
    if (c.length()) drive(c[0]);
    lastCmd = millis();
    server.send(200, "text/plain", "ok");
  });
  server.on("/data", handleData);
  server.begin();

  // AWS + sensors on core 0, so driving (core 1) never waits
  xTaskCreatePinnedToCore(awsTask, "aws", 16384, NULL, 1, NULL, 0);

  Serial.println("MQ-3 needs a few minutes of warm-up before gas values settle.");
}

void loop() {
  // GPS must be fed constantly
  while (gpsSerial.available()) gps.encode(gpsSerial.read());
  gFix = gps.location.isValid() && gps.location.age() < 5000;
  if (gFix) {
    gLat = gps.location.lat();
    gLng = gps.location.lng();
    gSats = gps.satellites.value();
  }

  server.handleClient();

  // Safety: stop if the phone stops sending for 0.5 s
  if (current != 'S' && millis() - lastCmd > 500) {
    drive('S');
    Serial.println("Safety stop");
  }
}