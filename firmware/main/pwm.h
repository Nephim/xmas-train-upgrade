#pragma once
#include "driver/ledc.h"

// Each channel has one writer. ESP-IDF 5.2.1's combined thread-safe
// ledc_set_duty_and_update requires the fade service even for zero duty.
inline void writePwm(ledc_channel_t channel, uint32_t duty, uint32_t hpoint = 0) {
  constexpr auto mode = LEDC_LOW_SPEED_MODE;
  ESP_ERROR_CHECK(ledc_set_duty_with_hpoint(mode, channel, duty, hpoint));
  ESP_ERROR_CHECK(ledc_update_duty(mode, channel));
}
