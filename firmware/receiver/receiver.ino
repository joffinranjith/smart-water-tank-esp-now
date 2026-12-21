#include <WiFi.h>
#include <esp_now.h>
#include "BluetoothSerial.h"

// ==========================================
// 1. MOTOR RELAY & SAFETY CONFIGURATION
// ==========================================
#define PUMP_RELAY_PIN       23      // Connects via 1k resistor to 2N2222A Base
#define STATUS_LED_PIN       2       // Onboard blue LED mirrors pump state

// Set to true if ESP32 #1 sends packets continuously every 1-2 seconds.
// Set to false ONLY if ESP32 #1 sends packets only when a float switch changes.
#define ENABLE_SIGNAL_TIMEOUT true
#define SIGNAL_TIMEOUT_MS     5000   // Cut pump if Tank ESP32 goes offline > 5s
#define MAX_PUMP_RUN_MS       120000 // 2-minute max run safety cutoff

// ==========================================
// 2. BLUETOOTH & ESP-NOW SETUP
// ==========================================
BluetoothSerial SerialBT;

// ESP32 #1 (Tank Transmitter) MAC address
uint8_t transmitterMAC[] = {
  0x4C, 0xC3, 0x82, 0xEC, 0xC9, 0x70
};

// Data structure must match ESP32 #1 identically
typedef struct {
  bool low;
  bool medium;
  bool high;
} WaterData;

WaterData receivedData;
WaterData latestData;

bool newDataAvailable = false;
bool haveData = false;
bool phoneWasConnected = false;
unsigned long lastPacketTime = 0;

// Motor state variables
bool pumpRunning = false;
bool sensorFault = false;
bool watchdogTripped = false;
unsigned long pumpStartTime = 0;
String pumpReason = "System Boot (Standby)";

portMUX_TYPE dataMux = portMUX_INITIALIZER_UNLOCKED;

// ==========================================
// 3. ESP-NOW RECEIVE CALLBACK
// ==========================================
void OnDataRecv(const esp_now_recv_info_t *info,
                const uint8_t *incomingData,
                int len) {

  // Accept data only from our Tank ESP32 (#1)
  if (memcmp(info->src_addr, transmitterMAC, 6) != 0) {
    return;
  }

  if (len != sizeof(WaterData)) {
    return;
  }

  portENTER_CRITICAL(&dataMux);
  memcpy(&receivedData, incomingData, sizeof(WaterData));
  newDataAvailable = true;
  lastPacketTime = millis();
  portEXIT_CRITICAL(&dataMux);
}

// ==========================================
// 4. WATER LEVEL & PUMP CONTROL FUNCTIONS
// ==========================================
String getWaterLevel(WaterData data) {
  // Transmitter sends raw digitalRead values:
  // HIGH = OPEN (water lifted float), LOW = CLOSED (dry/dropped)
  if (data.high == HIGH) {
    return "FULL";
  }
  else if (data.medium == HIGH) {
    return "MEDIUM";
  }
  else if (data.low == HIGH) {
    return "LOW";
  }
  else {
    return "EMPTY";
  }
}

void applyPumpOutput() {
  // 2N2222A NPN transistor driver:
  // GPIO HIGH -> Transistor ON -> Pulls active-low relay IN to GND -> Pump ON
  // GPIO LOW  -> Transistor OFF -> Relay released -> Pump OFF
  digitalWrite(PUMP_RELAY_PIN, pumpRunning ? HIGH : LOW);
  digitalWrite(STATUS_LED_PIN, pumpRunning ? HIGH : LOW);
}

// Send latest information to mobile & Serial Monitor
void sendWaterStatus(WaterData data) {
  String message = "";

  message += "WATER LEVEL: ";
  message += getWaterLevel(data);

  message += "\nPUMP STATUS: ";
  message += pumpRunning ? "ON" : "OFF";
  message += " (" + pumpReason + ")";

  message += "\nLOW SWITCH: ";
  message += (data.low == HIGH) ? "OPEN" : "CLOSED";

  message += "\nMEDIUM SWITCH: ";
  message += (data.medium == HIGH) ? "OPEN" : "CLOSED";

  message += "\nHIGH SWITCH: ";
  message += (data.high == HIGH) ? "OPEN" : "CLOSED";

  message += "\n----------------------";

  if (SerialBT.hasClient()) {
    SerialBT.println(message);
  }
  Serial.println(message);
}

// Evaluate hysteresis & safety rules to decide pump ON/OFF
bool updatePumpLogic(WaterData data) {
  bool previousPumpState = pumpRunning;

  // Safety Check 1: Top float wet (HIGH) while bottom float dry (LOW) = jammed float
  if (data.high == HIGH && data.low == LOW) {
    sensorFault = true;
    pumpRunning = false;
    pumpReason = "FAULT: High open while Low closed";
    applyPumpOutput();
    return (pumpRunning != previousPumpState);
  } else {
    sensorFault = false;
  }

  // Hysteresis Control:
  // 1. Stop immediately when tank reaches FULL
  if (data.high == HIGH) {
    if (pumpRunning) {
      pumpRunning = false;
      pumpReason = "Tank FULL - Auto Cutoff";
    }
  }
  // 2. Start when tank drops to EMPTY (all switches CLOSED/LOW)
  else if (data.low == LOW && data.medium == LOW && data.high == LOW) {
    if (!pumpRunning && !watchdogTripped) {
      pumpRunning = true;
      pumpStartTime = millis();
      pumpReason = "Tank EMPTY - Auto Fill Started";
    }
  }
  // 3. Between LOW and MEDIUM: hold current state (latch ON while filling, OFF while draining)

  applyPumpOutput();
  return (pumpRunning != previousPumpState);
}

// ==========================================
// 5. SETUP
// ==========================================
void setup() {
  // Force pump OFF immediately on power-up
  pinMode(PUMP_RELAY_PIN, OUTPUT);
  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(PUMP_RELAY_PIN, LOW);
  digitalWrite(STATUS_LED_PIN, LOW);

  Serial.begin(115200);

  // Start Bluetooth
  if (!SerialBT.begin("Smart_Water_Tank")) {
    Serial.println("Bluetooth initialization failed!");
    return;
  }

  Serial.println("Bluetooth started.");
  Serial.println("Waiting for mobile connection...");

  // Start ESP-NOW
  WiFi.mode(WIFI_STA);

  Serial.print("Motor/Receiver ESP32 MAC: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW initialization failed!");
    return;
  }

  // Register receiver callback
  esp_now_register_recv_cb(OnDataRecv);

  Serial.println("ESP-NOW + Motor Controller ready.");
  Serial.println("Waiting for ESP32 #1 (Tank) data...");
}

// ==========================================
// 6. MAIN LOOP
// ==========================================
void loop() {
  unsigned long now = millis();

  // 1. Detect mobile Bluetooth connection
  bool phoneConnected = SerialBT.hasClient();

  if (phoneConnected && !phoneWasConnected) {
    Serial.println("Mobile connected!");
    SerialBT.println("SMART WATER TANK & PUMP CONNECTED");
    phoneWasConnected = true;

    if (haveData) {
      sendWaterStatus(latestData);
    }
  }

  if (!phoneConnected && phoneWasConnected) {
    Serial.println("Mobile disconnected.");
    phoneWasConnected = false;
  }

  // 2. Check whether new ESP-NOW data arrived
  WaterData currentData;
  bool dataAvailable = false;
  unsigned long lastRxSnapshot = 0;

  portENTER_CRITICAL(&dataMux);
  if (newDataAvailable) {
    memcpy(&currentData, &receivedData, sizeof(WaterData));
    newDataAvailable = false;
    dataAvailable = true;
  }
  lastRxSnapshot = lastPacketTime;
  portEXIT_CRITICAL(&dataMux);

  if (dataAvailable) {
    bool switchesChanged = !haveData ||
      currentData.low != latestData.low ||
      currentData.medium != latestData.medium ||
      currentData.high != latestData.high;

    latestData = currentData;
    haveData = true;

    // Run pump logic on every received packet
    bool pumpStateChanged = updatePumpLogic(latestData);

    // Notify phone & Serial whenever switches OR pump state changes
    if (switchesChanged || pumpStateChanged) {
      Serial.println("Status updated!");
      sendWaterStatus(latestData);
    }
  }

  // 3. Failsafe A: Cut pump if Tank ESP32 loses power/signal for > 5 seconds
  if (ENABLE_SIGNAL_TIMEOUT && haveData && pumpRunning) {
    if (now - lastRxSnapshot > SIGNAL_TIMEOUT_MS) {
      pumpRunning = false;
      pumpReason = "FAILSAFE: Tank Signal Lost (>5s)";
      applyPumpOutput();
      sendWaterStatus(latestData);
    }
  }

  // 4. Failsafe B: Max continuous run watchdog (prevents dry-run/overflow if hose slips)
  if (pumpRunning && (now - pumpStartTime > MAX_PUMP_RUN_MS)) {
    pumpRunning = false;
    watchdogTripped = true;
    pumpReason = "FAILSAFE: Max Run Time Exceeded";
    applyPumpOutput();
    sendWaterStatus(latestData);
  }

  delay(20);
}
