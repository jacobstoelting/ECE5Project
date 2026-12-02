#include "heart.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <string.h>

#include "config.h"
#include "heart_math.h"

// Garmin watch over Bluetooth LE, read directly by the CYD's ESP32.
// The watch broadcasts the standard Heart Rate service (0x180D); each
// notification on Heart Rate Measurement (0x2A37) carries the current BPM,
// about once per second. The watch already smooths its BPM, so the latest
// reading is used directly.
//
// Scanning and connecting block for up to a few seconds, so all BLE work runs
// in its own FreeRTOS task on core 0. The game loop (core 1) only reads the
// shared values below and never waits on the radio.

static const NimBLEUUID HR_SERVICE((uint16_t)0x180D);
static const NimBLEUUID HR_MEASUREMENT((uint16_t)0x2A37);

// Written by the BLE task, read by the game loop. Each is one aligned word,
// so reads and writes are atomic on the ESP32.
static volatile int16_t sharedBpm = -1;      // latest plausible BPM, -1 = none
static volatile uint32_t sharedReadingAt;    // millis() of that reading
static volatile uint32_t sharedSeq;          // +1 per plausible reading
static volatile bool sharedConnected;

static NimBLEClient *client;
static NimBLEAddress targetAddr;
static volatile bool haveTarget;

// Seen by the game loop.
static int16_t lastBpm = -1;
static uint32_t lastReading;
static uint32_t seenSeq;

// Calibration averages BPM readings.
static bool calibrating;
static bool calEvaluated;
static uint32_t calStart;
static uint32_t calSum;
static uint8_t calCount;
static int16_t restBpm = -1;

static bool fixedTimer;

// Heart Rate Measurement: byte 0 = flags; bit 0 set means a 16-bit BPM.
static void onMeasurement(NimBLERemoteCharacteristic *, uint8_t *data, size_t len, bool) {
  if (len < 2) return;
  uint16_t bpm = data[1];
  if ((data[0] & 0x01) && len >= 3) bpm = data[1] | (uint16_t)(data[2] << 8);
  if (bpm < BLE_BPM_MIN || bpm > BLE_BPM_MAX) {
    sharedBpm = -1;  // watch has no reading yet
    return;
  }
  sharedReadingAt = millis();
  sharedBpm = (int16_t)bpm;
  sharedSeq = sharedSeq + 1;
}

class ScanCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice *dev) override {
    if (haveTarget || !dev->isAdvertisingService(HR_SERVICE)) return;
    std::string name = dev->getName();
    Serial.printf("[heart] found heart-rate device \"%s\" %s\n", name.c_str(),
                  dev->getAddress().toString().c_str());
    if (WATCH_NAME[0] && strstr(name.c_str(), WATCH_NAME) == nullptr) return;
    targetAddr = dev->getAddress();
    haveTarget = true;
    NimBLEDevice::getScan()->stop();
  }
};

static ScanCallbacks scanCallbacks;

static bool connectAndSubscribe() {
  Serial.printf("[heart] connecting to %s\n", targetAddr.toString().c_str());
  if (!client->connect(targetAddr)) return false;
  NimBLERemoteService *svc = client->getService(HR_SERVICE);
  NimBLERemoteCharacteristic *chr = svc ? svc->getCharacteristic(HR_MEASUREMENT) : nullptr;
  if (!chr || !chr->canNotify() || !chr->subscribe(true, onMeasurement)) {
    client->disconnect();
    return false;
  }
  return true;
}

static void bleTask(void *) {
  NimBLEDevice::init("");
  client = NimBLEDevice::createClient();
  NimBLEScan *scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&scanCallbacks, false);
  scan->setActiveScan(true);  // ask for scan responses, which carry the name

  for (;;) {
    if (client->isConnected()) {
      if (!sharedConnected) Serial.println("[heart] connected, streaming heart rate");
      sharedConnected = true;
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
    if (sharedConnected) {
      Serial.println("[heart] watch disconnected, scanning again");
      sharedConnected = false;
      sharedBpm = -1;
      haveTarget = false;
    }
    if (haveTarget) {
      if (scan->isScanning()) {  // wait for stop() to take effect
        vTaskDelay(pdMS_TO_TICKS(20));
        continue;
      }
      if (connectAndSubscribe()) continue;
      Serial.println("[heart] connect failed, scanning again");
      haveTarget = false;
    }
    if (!scan->isScanning()) {
      Serial.println("[heart] scanning for a heart-rate broadcast...");
      scan->start(5000, false, true);  // 5 s, non-blocking; results via callback
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

void heartInit() {
  // Core 0 is where the ESP32's Bluetooth stack runs; loop() runs on core 1.
  xTaskCreatePinnedToCore(bleTask, "ble_hr", 6144, nullptr, 1, nullptr, 0);
}

bool heartConnected() { return sharedConnected; }

void heartUpdate() {
  uint32_t now = millis();

  uint32_t seq = sharedSeq;
  if (seq != seenSeq) {
    seenSeq = seq;
    int16_t bpm = sharedBpm;
    if (bpm > 0) {
      lastBpm = bpm;
      lastReading = sharedReadingAt;
      if (calibrating) {
        calSum += (uint16_t)bpm;
        if (calCount < 255) calCount++;
      }
    }
  }
  if (sharedBpm < 0) lastBpm = -1;

  if (calibrating && now - calStart >= CAL_MS) {
    calibrating = false;
    calEvaluated = false;
  }
}

bool heartValid() {
  return lastBpm >= 0 && millis() - lastReading < HR_LOST_MS;
}

int16_t heartBpm() { return heartValid() ? lastBpm : -1; }

int16_t heartRawSignal() { return lastBpm < 0 ? 0 : lastBpm; }

void heartCalStart() {
  calibrating = true;
  calEvaluated = false;
  calStart = millis();
  calSum = 0;
  calCount = 0;
}

bool heartCalibrating() { return calibrating; }

uint16_t heartCalProgress() {
  if (!calibrating) return 1000;
  uint32_t t = millis() - calStart;
  return t >= CAL_MS ? 1000 : (uint16_t)(t * 1000 / CAL_MS);
}

uint8_t heartCalBeats() { return calCount; }

bool heartCalSucceeded() {
  bool ok = calCount >= HEART_CAL_MIN;
  if (ok && !calEvaluated) restBpm = (int16_t)((calSum + calCount / 2) / calCount);
  calEvaluated = true;
  return ok;
}

int16_t heartRestBpm() { return restBpm; }

void heartSetFixedTimer(bool fixed) { fixedTimer = fixed; }

bool heartUsingFallback() {
  return fixedTimer || restBpm < 0 || !heartValid();
}

static uint32_t tMaxMs = T_MAX_MS, tMinMs = T_MIN_MS, fixedMs = FIXED_MOVE_MS;

void heartSetMoveTimes(uint32_t maxMs, uint32_t minMs, uint32_t fixed) {
  tMaxMs = maxMs;
  tMinMs = minMs;
  fixedMs = fixed;
}

uint32_t heartMoveTimeMs() {
  if (heartUsingFallback()) return fixedMs;
  return (uint32_t)moveTimeMs(heartBpm(), restBpm, (int32_t)tMaxMs, (int32_t)tMinMs);
}
