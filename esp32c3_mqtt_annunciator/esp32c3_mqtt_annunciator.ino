#include <WiFi.h>
#include <PubSubClient.h>
#include <ESP_I2S.h>
#include <math.h>

/* =========================================================
   DEBUG SWITCH
   ========================================================= */
#define DEBUG true   // set false to disable all Serial output

#if DEBUG
  #define DBG(x)   Serial.print(x)
  #define DBGL(x)  Serial.println(x)
#else
  #define DBG(x)
  #define DBGL(x)
#endif

/* =========================================================
   WiFi
   ========================================================= */
const char* WIFI_SSID = "nnn";
const char* WIFI_PASS = "nnn";

/* =========================================================
   MQTT
   ========================================================= */
const char* MQTT_HOST = "nnn";
const int   MQTT_PORT = 1883;

const char* MQTT_SUB        = "speaker/true";
const char* MQTT_HEARTBEAT  = "speaker/heartbeat";

/* =========================================================
   Heartbeat
   ========================================================= */
constexpr unsigned long HEARTBEAT_MS = 15000;
unsigned long lastHeartbeat = 0;

/* =========================================================
   I2S pins (ESP32-C3 -> MAX98357A)
   ========================================================= */
#define I2S_BCLK 4
#define I2S_LRC  5
#define I2S_DOUT 6

/* =========================================================
   Chirp parameters
   ========================================================= */
constexpr int   SR   = 44100;
constexpr float F0   = 800.0f;     // start freq (Hz)
constexpr float F1   = 2000.0f;    // end freq (Hz)
constexpr float DUR  = 0.08f;      // duration (seconds)
constexpr int16_t AMP = 12000;     // amplitude (0..32767)
constexpr float PI2  = 6.28318530718f;

/* =========================================================
   Objects
   ========================================================= */
WiFiClient wifi;
PubSubClient mqtt(wifi);
I2SClass i2s;

/* =========================================================
   Audio: chirp (buffered I2S writes)
   ========================================================= */
void playChirp() {
  DBGL("[AUDIO] Chirp");

  const int total = (int)(SR * DUR);
  constexpr int N = 256;           // frames per chunk
  int16_t buf[N * 2];              // interleaved stereo (L,R)

  float phase = 0.0f;

  for (int i = 0; i < total; i += N) {
    int frames = (total - i < N) ? (total - i) : N;

    for (int k = 0; k < frames; k++) {
      float t = (float)(i + k) / (float)total;      // 0..1
      float f = F0 + (F1 - F0) * t;                  // linear sweep

      phase += PI2 * f / (float)SR;
      if (phase >= PI2) phase -= PI2;

      int16_t s = (int16_t)(sinf(phase) * (float)AMP);

      // Duplicate mono into both L/R slots (MAX98357A is mono but often expects stereo frames)
      buf[k * 2 + 0] = s; // L
      buf[k * 2 + 1] = s; // R
    }

    i2s.write((uint8_t*)buf, frames * 2 * sizeof(int16_t));
  }

  // short tail silence to avoid pop/garbage if anything stalls after the chirp
  static int16_t z[N * 2] = {0};
  i2s.write((uint8_t*)z, sizeof(z));
}

/* =========================================================
   MQTT callback
   ========================================================= */
void onMessage(char* topic, byte* payload, unsigned int len) {
  DBG("[MQTT] RX ");
  DBGL(topic);

  // Optional: print payload (bounded)
#if DEBUG
  DBG("[MQTT] Payload: ");
  for (unsigned int i = 0; i < len; i++) Serial.print((char)payload[i]);
  Serial.println();
#endif

  playChirp();
}

/* =========================================================
   Connect helpers
   ========================================================= */
void connectWiFi() {
  DBG("[WIFI] Connecting to ");
  DBGL(WIFI_SSID);

  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    DBG(".");
  }

  DBGL("\n[WIFI] Connected");
  DBG("[WIFI] IP: ");
  DBGL(WiFi.localIP());
}

void connectMQTT() {
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);

  DBG("[MQTT] Connecting to ");
  DBGL(MQTT_HOST);

  while (!mqtt.connect("esp32c3-speaker")) {
    delay(500);
    DBG(".");
  }

  DBGL("\n[MQTT] Connected");

  mqtt.subscribe(MQTT_SUB);
  DBG("[MQTT] Subscribed: ");
  DBGL(MQTT_SUB);
}

/* =========================================================
   Setup
   ========================================================= */
void setup() {
#if DEBUG
  Serial.begin(115200);
  delay(300);
  DBGL("\n[BOOT] Starting");
#endif

  connectWiFi();
  connectMQTT();

  i2s.setPins(I2S_BCLK, I2S_LRC, I2S_DOUT);
  i2s.begin(I2S_MODE_STD, SR, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  DBGL("[I2S] Initialized");
}

/* =========================================================
   Loop
   ========================================================= */
void loop() {
  // Keep MQTT alive; reconnect if needed.
  if (!mqtt.connected()) {
    DBGL("[MQTT] Disconnected; reconnecting...");
    connectMQTT();
  }
  mqtt.loop();

  // Heartbeat publish every 15s (retained)
  unsigned long now = millis();
  if (now - lastHeartbeat >= HEARTBEAT_MS) {
    lastHeartbeat = now;
    mqtt.publish(MQTT_HEARTBEAT, "alive", true);
    DBGL("[MQTT] Heartbeat");
  }
}
