#include "driver/ledc.h"
#include "esp_timer.h"
#include "motion.h"
#include "pinout.h"
#include "train.h"

static constexpr auto mode = LEDC_LOW_SPEED_MODE;
static void output(ledc_channel_t ch, int value) {
  ESP_ERROR_CHECK(ledc_set_duty_and_update(mode, ch, value, 0));
}

void controlTask(void *) {
  ledc_timer_config_t timer{};
  timer.speed_mode = mode;
  timer.timer_num = LEDC_TIMER_0;
  timer.duty_resolution = LEDC_TIMER_10_BIT;
  timer.freq_hz = 20000;
  timer.clk_cfg = LEDC_AUTO_CLK;
  ESP_ERROR_CHECK(ledc_timer_config(&timer));
  int pins[] = {pin::forward, pin::reverse, pin::lamp};
  for (int i = 0; i < 3; i++) {
    ledc_channel_config_t c{};
    c.gpio_num = pins[i];
    c.speed_mode = mode;
    c.channel = ledc_channel_t(i);
    c.timer_sel = timer.timer_num;
    ESP_ERROR_CHECK(ledc_channel_config(&c));
  }
  float speed = 0;
  int idle = 0, ticks = 0;
  bool fault = true;
  TickType_t last = xTaskGetTickCount();
  SwitchMonitor power;
  for (;;) {
    int mv = batteryMv();
    if (power.off(mv)) {
      mute = true;
      awake = false;
      gpio_set_level(pin::wake, 0);
      for (int i = 0; i < 3; ++i)
        ledc_stop(mode, ledc_channel_t(i), 0);
      vTaskDelay(pdMS_TO_TICKS(30));
      returnToStandby();
    }
    fault = mv < (fault ? 3500 : 3300) || mv > 4250;
    bool lamp;
    {
      std::lock_guard guard(state.lock);
      state.watchdog(fault, esp_timer_get_time());
      const auto p = state.profile;
      const int goal = std::clamp(state.target, -int(p.cap), int(p.cap));
      speed = state.emergency
                  ? 0
                  : advance(speed, goal, p.accel, state.armed ? p.decel : 250,
                            state.armed ? p.curve : 0);
      state.emergency = false;
      lamp = state.lamp;
      mute = !state.armed;
    }
    pace = std::lround(std::abs(speed));
    if (speed || playing) {
      idle = 0;
      if (!awake) {
        gpio_set_level(pin::wake, 1);
        vTaskDelay(pdMS_TO_TICKS(3));
        awake = true;
      }
    } else if (awake && ++idle >= 25) {
      awake = false;
      gpio_set_level(pin::wake, 0);
    }
    output(LEDC_CHANNEL_0, speed > 0 ? duty(speed) : 0);
    output(LEDC_CHANNEL_1, speed < 0 ? duty(speed) : 0);
    output(LEDC_CHANNEL_2, lamp ? 1023 : 0);
    {
      std::lock_guard guard(state.lock);
      state.data = {
          int8_t(std::lround(speed)), uint8_t(percentage(mv)), uint16_t(mv),
          uint8_t(lamp ? 255 : 0),
          uint8_t(playing | (awake << 1) | (fault << 2) | (!state.armed << 3))};
    }
    if (++ticks >= (speed ? 10 : 50)) {
      ticks = 0;
      notify();
    }
    vTaskDelayUntil(&last, pdMS_TO_TICKS(20));
  }
}
