// Sender: broadcasts a small ESP-NOW packet forever.
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

#include "config.h"

static const uint8_t BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, BROADCAST, sizeof(BROADCAST));
  peer.channel = WIFI_CHANNEL;

  if (esp_now_init() != ESP_OK || esp_now_add_peer(&peer) != ESP_OK) {
    Serial.println("ESP-NOW failed, restarting");
    delay(1000);
    ESP.restart();
  }
  Serial.println("Sender running");
}

void loop() {
  esp_now_send(BROADCAST, PACKET_ID, sizeof(PACKET_ID));
  delay(SEND_INTERVAL_MS);
}
