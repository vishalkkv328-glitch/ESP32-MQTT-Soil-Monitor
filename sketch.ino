// Soil moisture over MQTT with reconnect and offline buffering (ESP32)
#include <WiFi.h>
#include <PubSubClient.h>

// ---- Settings (never push your real WiFi password to GitHub) ----
const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASS = "";
const char* BROKER    = "broker.hivemq.com";
const uint16_t PORT   = 1883;
const char* TOPIC     = "soilproj-vk-7f3a/readings";

const int SENSOR_PIN = 34;
const int DRY_RAW = 4095;   // calibrate: raw value in dry soil
const int WET_RAW = 0;      // calibrate: raw value in wet soil

const uint32_t SAMPLE_MS = 5000;
const uint32_t ACK_TIMEOUT_MS = 5000;
const uint32_t MAX_BACKOFF_MS = 30000;
const int BUF_SIZE = 200;   // about 16 minutes of readings

struct Reading { uint32_t seq; uint32_t takenMs; int raw; int percent; };
Reading buf[BUF_SIZE];
int head = 0, count = 0;
uint32_t nextSeq = 1, dropped = 0, bootId = 0;

WiFiClient net;
PubSubClient mqtt(net);

bool netEnabled = true;     // serial 'o' = offline, 'n' = online
bool waitingAck = false;
uint32_t sentAt = 0, lastSample = 0;
uint32_t lastWifiTry = 0, lastMqttTry = 0;
uint32_t mqttBackoff = 1000;

void takeReading() {
  if (count == BUF_SIZE) {            // full: drop the oldest
    head = (head + 1) % BUF_SIZE;
    count--;
    dropped++;
    waitingAck = false;
  }
  int raw = analogRead(SENSOR_PIN);
  int pct = constrain(map(raw, DRY_RAW, WET_RAW, 0, 100), 0, 100);
  buf[(head + count) % BUF_SIZE] = { nextSeq++, millis(), raw, (int)pct };
  count++;
  Serial.printf("[sample] seq=%u moisture=%d%% buffered=%d dropped=%u\n",
                nextSeq - 1, pct, count, dropped);
}

// The broker echoes our own message back. Only then is it removed.
void onMessage(char* topic, byte* payload, unsigned int len) {
  char msg[200];
  unsigned int n = min(len, (unsigned int)sizeof(msg) - 1);
  memcpy(msg, payload, n);
  msg[n] = '\0';
  unsigned long boot, seq;
  if (sscanf(msg, "{\"boot\":%lu,\"seq\":%lu", &boot, &seq) != 2) return;
  if (count > 0 && boot == bootId && seq == buf[head].seq) {
    head = (head + 1) % BUF_SIZE;
    count--;
    waitingAck = false;
    Serial.printf("[ack] seq=%lu delivered, %d left\n", seq, count);
  }
}

void keepConnected() {
  if (!netEnabled) return;

  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - lastWifiTry >= 10000 || lastWifiTry == 0) {
      lastWifiTry = millis();
      Serial.println("[wifi] connecting...");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
    return;
  }

  if (!mqtt.connected() && millis() - lastMqttTry >= mqttBackoff) {
    String id = "soil-" + String(bootId, HEX);
    Serial.println("[mqtt] connecting...");
    if (mqtt.connect(id.c_str()) && mqtt.subscribe(TOPIC)) {
      Serial.println("[mqtt] connected");
      mqttBackoff = 1000;
      waitingAck = false;             // resend anything unconfirmed
    } else {
      mqttBackoff = min(mqttBackoff * 2, MAX_BACKOFF_MS);
      Serial.printf("[mqtt] failed rc=%d, retry in %u ms\n",
                    mqtt.state(), mqttBackoff);
    }
    lastMqttTry = millis();
  }
}

void sendOldest() {
  if (!netEnabled || !mqtt.connected() || count == 0) return;
  if (waitingAck && millis() - sentAt < ACK_TIMEOUT_MS) return;

  const Reading& r = buf[head];
  char msg[160];
  snprintf(msg, sizeof(msg),
           "{\"boot\":%u,\"seq\":%u,\"age_s\":%u,\"raw\":%d,\"moisture\":%d,\"dropped\":%u}",
           bootId, r.seq, (uint32_t)((millis() - r.takenMs) / 1000),
           r.raw, r.percent, dropped);
  if (mqtt.publish(TOPIC, msg)) {
    waitingAck = true;
    sentAt = millis();
  }
}

void handleSerial() {
  if (!Serial.available()) return;
  char c = Serial.read();
  if (c == 'o') {
    netEnabled = false;
    mqtt.disconnect();
    WiFi.disconnect();
    waitingAck = false;
    Serial.println("[test] network OFF");
  } else if (c == 'n') {
    netEnabled = true;
    lastWifiTry = 0;
    mqttBackoff = 1000;
    Serial.println("[test] network ON");
  }
}

void setup() {
  Serial.begin(115200);
  bootId = esp_random();
  WiFi.mode(WIFI_STA);
  mqtt.setServer(BROKER, PORT);
  mqtt.setCallback(onMessage);
  mqtt.setSocketTimeout(3);
  mqtt.setKeepAlive(10);
}

void loop() {
  handleSerial();
  if (lastSample == 0 || millis() - lastSample >= SAMPLE_MS) {
    lastSample = millis();
    takeReading();
  }
  keepConnected();
  mqtt.loop();
  sendOldest();
  delay(10);
}
