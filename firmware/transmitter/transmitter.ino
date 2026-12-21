// Tank transmitter - REFERENCE VERSION
// Written after the hackathon to match receiver.ino. It is NOT the sketch used
// in the demo and has not been tested on hardware.
// Needs ESP32 Arduino core 3.x.
#include <WiFi.h>
#include <esp_now.h>

// Change these to match your wiring
#define LOW_PIN    32
#define MEDIUM_PIN 33
#define HIGH_PIN   25

// MAC address printed by receiver.ino on the Serial Monitor
uint8_t receiverMAC[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// Must match receiver.ino
typedef struct {
  bool low;
  bool medium;
  bool high;
} WaterData;

void setup() {
  Serial.begin(115200);
  pinMode(LOW_PIN, INPUT_PULLUP);
  pinMode(MEDIUM_PIN, INPUT_PULLUP);
  pinMode(HIGH_PIN, INPUT_PULLUP);

  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW initialization failed!");
    while (true) delay(1000);
  }

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, receiverMAC, 6);
  if (esp_now_add_peer(&peer) != ESP_OK) {
    Serial.println("Failed to add receiver!");
    while (true) delay(1000);
  }
}

void loop() {
  // Receiver expects raw readings: HIGH = float lifted by water
  WaterData data;
  data.low    = digitalRead(LOW_PIN);
  data.medium = digitalRead(MEDIUM_PIN);
  data.high   = digitalRead(HIGH_PIN);

  esp_now_send(receiverMAC, (uint8_t *)&data, sizeof(data));
  delay(1000);  // heartbeat, well inside the receiver's 5 s timeout
}
