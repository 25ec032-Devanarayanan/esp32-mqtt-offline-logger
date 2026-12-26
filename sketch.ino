#include <WiFi.h>
#include <PubSubClient.h>
#include <DHTesp.h>

// ---- Settings ----
const char* WIFI_SSID = "Wokwi-GUEST";   // Wokwi's simulated WiFi (no password)
const char* WIFI_PASS = "";
const char* MQTT_HOST = "broker.hivemq.com";  // free public broker
const int   MQTT_PORT = 1883;
const char* TOPIC     = "upstart/task03/change-me-7391/readings";  // make this unique

const int DHT_PIN    = 15;
const int BUTTON_PIN = 4;   // press to cut / restore the network (for testing)

// ---- Offline buffer (ring buffer) ----
struct Reading {
  unsigned long seq;
  unsigned long ms;
  float temp;
  float hum;
};

const int BUFFER_SIZE = 50;
Reading buffer[BUFFER_SIZE];
int head = 0;    // position of the oldest reading
int count = 0;   // how many readings are waiting

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
DHTesp dht;

unsigned long seqNo = 0;
unsigned long lastRead = 0, lastWifiTry = 0, lastMqttTry = 0, lastSend = 0, lastPress = 0;
bool forcedOffline = false;
int lastButton = HIGH;

void addToBuffer(Reading r) {
  if (count == BUFFER_SIZE) {          // full: drop the oldest
    Serial.printf("Buffer full, dropping #%lu\n", buffer[head].seq);
    head = (head + 1) % BUFFER_SIZE;
    count--;
  }
  buffer[(head + count) % BUFFER_SIZE] = r;
  count++;
}

void checkButton() {
  int now = digitalRead(BUTTON_PIN);
  if (now == LOW && lastButton == HIGH && millis() - lastPress > 300) {
    lastPress = millis();
    forcedOffline = !forcedOffline;
    if (forcedOffline) {
      Serial.println("*** Network CUT (button) ***");
      mqtt.disconnect();
      WiFi.disconnect();
    } else {
      Serial.println("*** Network RESTORED (button) ***");
    }
  }
  lastButton = now;
}

void keepConnected() {
  if (forcedOffline) return;

  if (WiFi.status() != WL_CONNECTED) {
    if (lastWifiTry == 0 || millis() - lastWifiTry >= 10000) {
      lastWifiTry = millis();
      Serial.println("Connecting WiFi...");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS, 6);
    }
    return;
  }

  if (!mqtt.connected() && (lastMqttTry == 0 || millis() - lastMqttTry >= 5000)) {
    lastMqttTry = millis();
    String id = "esp32-" + String((uint32_t)esp_random(), HEX);
    Serial.print("Connecting MQTT... ");
    if (mqtt.connect(id.c_str())) Serial.println("connected");
    else Serial.printf("failed, state=%d\n", mqtt.state());
  }
}

void takeReading() {
  if (millis() - lastRead < 3000) return;
  lastRead = millis();

  TempAndHumidity d = dht.getTempAndHumidity();
  if (isnan(d.temperature) || isnan(d.humidity)) {
    Serial.println("Sensor read failed");
    return;
  }

  Reading r = { ++seqNo, millis(), d.temperature, d.humidity };
  addToBuffer(r);
  Serial.printf("Read #%lu  T=%.1f  H=%.1f  (waiting: %d)\n", r.seq, r.temp, r.hum, count);
}

// Sends the oldest reading first. It leaves the buffer only if publish succeeds.
void sendBuffered() {
  if (count == 0 || !mqtt.connected() || millis() - lastSend < 200) return;
  lastSend = millis();

  Reading r = buffer[head];
  char msg[128];
  snprintf(msg, sizeof(msg), "{\"seq\":%lu,\"ms\":%lu,\"temp\":%.1f,\"hum\":%.1f}",
           r.seq, r.ms, r.temp, r.hum);

  if (mqtt.publish(TOPIC, msg)) {
    Serial.printf("Sent %s\n", msg);
    head = (head + 1) % BUFFER_SIZE;
    count--;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  dht.setup(DHT_PIN, DHTesp::DHT22);
  WiFi.mode(WIFI_STA);
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setSocketTimeout(5);
}

void loop() {
  checkButton();
  keepConnected();
  mqtt.loop();
  takeReading();
  sendBuffered();
  delay(10);
}
