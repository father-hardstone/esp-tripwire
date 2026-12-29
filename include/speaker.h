#pragma once
#include <Arduino.h>
#include <soc/gpio_sig_map.h>

#include "config.h"

// Drives the speaker from two pins that always do the opposite of each other,
// which doubles the voltage swing compared with one pin and GND.
inline void speakerBegin() {
  pinMode(PIEZO_PIN_B, OUTPUT);
  digitalWrite(PIEZO_PIN_B, LOW);
  ledcSetup(0, SIREN_HZ[0], 10);
  ledcAttachPin(PIEZO_PIN, 0);
  ledcWriteTone(0, 0);
}

// 0 = silent. Both pins then rest at LOW, so no current flows.
inline void speakerTone(uint32_t hz) {
  if (hz == 0) gpio_matrix_out(PIEZO_PIN_B, SIG_GPIO_OUT_IDX, false, false);
  ledcWriteTone(0, hz);
  if (hz != 0) gpio_matrix_out(PIEZO_PIN_B, LEDC_HS_SIG_OUT0_IDX, true, false);
}
