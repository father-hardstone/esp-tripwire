// Alarm: watches the sender's signal strength and sounds the piezo when it
// shifts (someone in the way) or disappears (sender unplugged).
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>

#include "config.h"
#include "detector.h"
#include "speaker.h"

enum class State { Starting, Calibrating, Armed, Alarm };

static State state = State::Starting;
static uint32_t stateSince = 0;
static uint32_t lastPacket = 0;
static QueueHandle_t rssiQueue;

static Detector detector;
static float evidence = 0;
static float peak = 0;  // most evidence since the last print
static float calibrationSum = 0;
static float calibrationSumSq = 0;
static int calibrationCount = 0;
static int calibrationTries = 0;
static bool hasArmed = false;  // heartbeat loss only counts after first arming

// This Arduino core's ESP-NOW callback doesn't report RSSI, so read the raw
// frame instead. ESP-NOW data starts 39 bytes in: 24 MAC header, 8 action
// header, 7 vendor element header.
static void onFrame(void *buf, wifi_promiscuous_pkt_type_t type) {
  constexpr int DATA_OFFSET = 39;
  if (type != WIFI_PKT_MGMT) return;
  const auto *pkt = static_cast<const wifi_promiscuous_pkt_t *>(buf);
  if (pkt->rx_ctrl.sig_len < DATA_OFFSET + sizeof(PACKET_ID)) return;
  if (memcmp(pkt->payload + DATA_OFFSET, PACKET_ID, sizeof(PACKET_ID)) != 0) return;
  const int8_t rssi = pkt->rx_ctrl.rssi;
  xQueueSend(rssiQueue, &rssi, 0);
}

static void enter(State next) {
  state = next;
  stateSince = millis();
  if (next == State::Calibrating) {
    calibrationSum = 0;
    calibrationSumSq = 0;
    calibrationCount = 0;
    Serial.println("Calibrating, keep clear...");
  } else if (next == State::Armed) {
    hasArmed = true;
    Serial.printf("ARMED, baseline %.1f dBm\n", detector.mean());
  }
}

static void trip(const char *reason) {
  Serial.printf("\n*** ALARM: %s ***\n", reason);
  enter(State::Alarm);
}

static void calibrate(int8_t rssi) {
  calibrationSum += rssi;
  calibrationSumSq += float(rssi) * rssi;
  if (++calibrationCount < CALIBRATION_PACKETS) return;

  const float mean = calibrationSum / calibrationCount;
  const float noise = sqrtf(fmaxf(0, calibrationSumSq / calibrationCount - mean * mean));
  Serial.printf("Calibration noise %.1f dB\n", noise);
  if (noise > CALM_DB && ++calibrationTries < CALIBRATION_TRIES) {
    Serial.println("Something is moving, trying again");
    enter(State::Calibrating);
    return;
  }
  calibrationTries = 0;
  detector.begin(mean, noise);
  evidence = peak = 0;
  enter(State::Armed);
}

static void onRssi(int8_t rssi) {
  if (state == State::Starting) return;
  if (state == State::Calibrating) {
    calibrate(rssi);
    return;
  }
  Serial.printf("%d ", rssi);  // raw signal, for tuning
  evidence = detector.update(rssi);
  peak = fmaxf(peak, evidence);
  if (state == State::Armed && evidence >= TRIP_EVIDENCE) {
    trip("something crossed the beam");
  }
}

static void updateOutputs() {
  static uint32_t current = 0;
  uint32_t wanted = 0;
  const uint32_t now = millis();
  const bool alarm = state == State::Alarm;
  if (alarm) wanted = SIREN_HZ[(now / SIREN_FLIP_MS) % 2];
  digitalWrite(LED_PIN, alarm && (now / 200) % 2 ? HIGH : LOW);
  if (wanted != current) {
    current = wanted;
    speakerTone(wanted);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);  // on briefly at startup: LED works
  speakerBegin();
  speakerTone(SIREN_HZ[0]);  // short beep: piezo works
  delay(100);
  speakerTone(0);
  delay(400);
  digitalWrite(LED_PIN, LOW);

  rssiQueue = xQueueCreate(64, sizeof(int8_t));
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  wifi_promiscuous_filter_t filter = {.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT};
  esp_wifi_set_promiscuous_filter(&filter);
  esp_wifi_set_promiscuous_rx_cb(onFrame);
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);

  Serial.printf("Arming in %lu seconds, get clear\n", (unsigned long)(START_DELAY_MS / 1000));
  enter(State::Starting);
}

void loop() {
  int8_t rssi;
  while (xQueueReceive(rssiQueue, &rssi, 0) == pdTRUE) {
    lastPacket = millis();
    onRssi(rssi);
  }

  const uint32_t now = millis();
  if (state == State::Starting && now - stateSince >= START_DELAY_MS) {
    enter(State::Calibrating);
  } else if (hasArmed && state != State::Alarm && now - lastPacket >= LINK_LOST_MS) {
    trip("sender heartbeat lost");
  } else if (state == State::Alarm && now - stateSince >= ALARM_MS &&
             now - lastPacket < LINK_LOST_MS) {
    // Keep the old baseline so whoever is still nearby isn't learned as normal.
    if (evidence < TRIP_EVIDENCE * 0.25f) {
      enter(State::Armed);
    } else if (now - stateSince >= RELEARN_MS) {
      enter(State::Calibrating);  // something was moved for good
    }
  }
  updateOutputs();

  static uint32_t lastPrint = 0;
  if (now - lastPrint >= 250) {
    lastPrint = now;
    if (state == State::Armed || state == State::Alarm) {
      Serial.printf("| baseline %.1f  evidence %.2f\n", detector.mean(), peak);
      peak = 0;
    } else if (state == State::Calibrating && now - lastPacket >= LINK_LOST_MS) {
      Serial.println("No sender heard. Is it powered?");
    }
  }
  delay(2);
}
