#pragma once
#include <stdint.h>

// ---- Shared by both boards (reflash both if you change these) ----
constexpr uint8_t WIFI_CHANNEL = 1;
constexpr uint32_t SEND_INTERVAL_MS = 20;
// Marks our packets so the alarm ignores everyone else's.
constexpr uint8_t PACKET_ID[8] = {'T', 'R', 'I', 'P', 'W', 'I', 'R', '1'};

// ---- Alarm board ----
constexpr uint8_t PIEZO_PIN = 25;        // speaker +, through the resistors
constexpr uint8_t PIEZO_PIN_B = 26;      // speaker -
// The siren flips between these two. Picked by ear as the loudest on this speaker.
constexpr uint32_t SIREN_HZ[2] = {4200, 4300};
constexpr uint32_t SIREN_FLIP_MS = 100;
constexpr uint8_t LED_PIN = 2;           // built-in blue LED on most boards
constexpr float TRIP_EVIDENCE = 1.0f;    // lower = more sensitive (max 2)
constexpr uint32_t START_DELAY_MS = 10000; // time to get out of the way
constexpr int CALIBRATION_PACKETS = 150; // about 3 seconds
constexpr float CALM_DB = 2.0f;          // calibration retries if noisier than this
constexpr int CALIBRATION_TRIES = 5;     // then it accepts a noisy one
constexpr uint32_t ALARM_MS = 3000;      // shortest alarm
constexpr uint32_t RELEARN_MS = 15000;   // still disturbed after this = recalibrate
constexpr uint32_t LINK_LOST_MS = 1500;  // sender silent this long = alarm
