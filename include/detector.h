#pragma once
#include <math.h>

// CUSUM change detector. Every packet is scored by how unusual it is for this
// room. Unusual packets pile up evidence, normal ones drain it, so a real
// change trips within a few packets while a single glitch never can.
class Detector {
 public:
  void begin(float mean, float noise) {
    mean_ = mean;
    noise_ = fmaxf(noise, 1.0f);  // RSSI comes in whole dB, so never trust less
    up_ = down_ = energy_ = 0;
  }

  // Returns the evidence so far: 1.0 or more means something is there.
  float update(float rssi) {
    const float raw = (rssi - mean_) / noise_;
    const float z = fmaxf(-4.0f, fminf(4.0f, raw));  // limit any one packet
    up_ = pile(up_, z - 2.5f, SHIFT_LIMIT);          // signal got stronger
    down_ = pile(down_, -z - 2.5f, SHIFT_LIMIT);     // signal got weaker
    energy_ = pile(energy_, z * z - 6.0f, ENERGY_LIMIT);  // signal is jumping
    const float evidence =
        fmaxf(fmaxf(up_, down_) / SHIFT_LIMIT, energy_ / ENERGY_LIMIT);
    if (evidence < 0.25f) mean_ += 0.01f * z * noise_;  // follow slow drift
    return evidence;
  }

  float mean() const { return mean_; }

 private:
  static constexpr float SHIFT_LIMIT = 8.0f;
  static constexpr float ENERGY_LIMIT = 40.0f;

  // Capped at twice the limit so it clears quickly afterwards.
  static float pile(float sum, float add, float limit) {
    return fmaxf(0.0f, fminf(sum + add, 2 * limit));
  }

  float mean_ = 0, noise_ = 1, up_ = 0, down_ = 0, energy_ = 0;
};
