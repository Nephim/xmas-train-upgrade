#include "pwm.h"
#include "esp_timer.h"
#include "motion.h"
#include "pinout.h"
#include "train.h"

static constexpr auto mode = LEDC_LOW_SPEED_MODE;

void controlTask(void *) {
  ledc_timer_config_t timer{};
  timer.speed_mode = mode;
  timer.timer_num = LEDC_TIMER_0;
  timer.duty_resolution = LEDC_TIMER_10_BIT;
  // 100 Hz gives longer ON pulses to overcome gearbox stiction and EMI cap
  // losses while avoiding the piercing 1 kHz motor whine.
  timer.freq_hz = 100;
  timer.clk_cfg = LEDC_AUTO_CLK;
  ESP_ERROR_CHECK(ledc_timer_config(&timer));
  // The lamp is virtual only on the assembled train. Leave D9 unconfigured.
  int pins[] = {pin::forward, pin::reverse};
  for (int i = 0; i < 2; i++) {
    ledc_channel_config_t c{};
    c.gpio_num = pins[i];
    c.speed_mode = mode;
    c.channel = ledc_channel_t(i);
    c.timer_sel = timer.timer_num;
    ESP_ERROR_CHECK(ledc_channel_config(&c));
  }
  float speed = 0;
  int idle = 0, ticks = 0, ledTick = 0, adcTick = 0, offTicks = 0, faultTicks = 0;
  int initialMv = batteryMv();
  float filteredMv = (initialMv >= 3000 && initialMv <= 4300) ? float(initialMv) : 3700.f;
  bool fault = false;
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    // Sample ADC every 100 ms (5 ticks) using median-of-5 burst.
    // Smooth slowly under motor/audio load so startup sag doesn't bounce the
    // battery readout or false-trip the low-battery cutoff.
    if (adcTick == 0) {
      int rawMv = batteryMv();
      if (rawMv < 1500) {
        if (++offTicks >= 3) { // ~300 ms below 1.5 V = physical switch OFF
          mute = true;
          awake = false;
          gpio_set_level(pin::wake, 0);
          for (int i = 0; i < 2; ++i)
            ledc_stop(mode, ledc_channel_t(i), 0);
          vTaskDelay(pdMS_TO_TICKS(30));
          returnToStandby();
        }
      } else {
        offTicks = 0;
        const bool underLoad = (speed != 0.f) || playing.load();
        const float alpha = underLoad ? 0.02f : 0.15f;
        filteredMv += alpha * (float(rawMv) - filteredMv);
      }
      const bool bad = (filteredMv < (fault ? 3450.f : 3250.f)) || (rawMv > 4350);
      if (bad) {
        if (++faultTicks >= 20) // 2.0 s continuous low/high voltage
          fault = true;
      } else {
        faultTicks = 0;
        fault = false;
      }
    }
    adcTick = (adcTick + 1) % 5;
    int mv = static_cast<int>(std::lround(filteredMv));
    bool lamp, connected;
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
      connected = state.connected;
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
    writePwm(LEDC_CHANNEL_0, speed > 0 ? duty(speed) : 0);
    writePwm(LEDC_CHANNEL_1, speed < 0 ? duty(speed) : 0);
    {
      std::lock_guard guard(state.lock);
      state.data = {
          int8_t(std::lround(speed)), uint8_t(percentage(mv)), uint16_t(mv),
          uint8_t(lamp ? 255 : 0),
          uint8_t(playing | (awake << 1) | (fault << 2) | (!state.armed << 3))};
    }
    // Orange XIAO user LED (active-low):
    //   fault       -> fast blink (100 ms on / 100 ms off)
    //   connected   -> solid on
    //   advertising -> double-blink every 1.6 s
    //   booting     -> single blink every 1.6 s
    const bool ledOn =
        fault ? ((ledTick / 5) % 2 == 0)
        : connected ? true
        : advertising ? (ledTick < 4 || (ledTick >= 10 && ledTick < 14))
                      : (ledTick < 4);
    gpio_set_level(pin::led, ledOn ? 0 : 1);
    ledTick = (ledTick + 1) % 80;
    if (++ticks >= (speed ? 10 : 50)) {
      ticks = 0;
      notify();
    }
    vTaskDelayUntil(&last, pdMS_TO_TICKS(20));
  }
}
