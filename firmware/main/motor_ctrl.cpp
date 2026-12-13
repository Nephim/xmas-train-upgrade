#include "autopilot.h"
#include "esp_timer.h"
#include "motion.h"
#include "pinout.h"
#include "pwm.h"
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
  int unattendedTicks = 0, currentDuty = 0;
  int initialMv = batteryMv();
  float filteredMv = (initialMv >= 3000 && initialMv <= 4300) ? float(initialMv) : 3700.f;
  float idleAnchorMv = filteredMv;
  int idleStableTicks = 0;
  bool fault = false;
  bool wasMoving = false, chugActive = false, prevAutopilot = false;
  int64_t lastWhistleUs = -10000000, moveStartUs = 0;
  Autopilot autopilot;
  auto postSound = [](uint8_t cmd, uint8_t id) {
    Sound s{cmd, id, 255};
    xQueueSend(sounds, &s, 0);
  };
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    const int64_t nowUs = esp_timer_get_time();
    const int64_t nowMs = nowUs / 1000;
    // Sample ADC every 100 ms (5 ticks) using median-of-5 burst.
    // Anchor to true resting OCV when idle; while moving, drift very slowly
    // downward with gentle load compensation and never jump above resting OCV.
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
        const bool motorOn = currentDuty > 0;
        if (!motorOn && !playing.load()) {
          if (idleStableTicks < 10) {
            ++idleStableTicks; // wait ~1 s for LiPo voltage rebound
          } else {
            filteredMv += 0.10f * (float(rawMv) - filteredMv);
            idleAnchorMv = filteredMv;
          }
        } else {
          idleStableTicks = 0;
          // At low duty (high stall current, low back-EMF) PWM pulses sag more
          // than at 100% (high back-EMF). Use gentle flat compensation, clamp
          // to resting anchor, and smooth slowly (~25 s) so gauge stays steady.
          const float compMv = std::min(
              idleAnchorMv,
              float(rawMv) + (motorOn ? 90.f : 0.f) + (playing.load() ? 30.f : 0.f));
          filteredMv += 0.004f * (compMv - filteredMv);
        }
      }
      const bool bad = (filteredMv < (fault ? 3450.f : 3300.f)) ||
                       (rawMv > 0 && rawMv < 2950) || (rawMv > 4350);
      if (bad) {
        if (++faultTicks >= 30) // 3.0 s continuous low/high voltage
          fault = true;
      } else {
        faultTicks = 0;
        fault = false;
      }
    }
    adcTick = (adcTick + 1) % 5;
    int mv = static_cast<int>(std::lround(filteredMv));
    bool lamp, connected, armedNow, keepRun, autoChug, depArr, juke, autoOn;
    int autoBase = 45, capNow = 80;
    {
      std::lock_guard guard(state.lock);
      if (fault)
        state.settings.flags &= ~feat::autopilot;
      const uint8_t sf = state.settings.flags;
      keepRun = (sf & feat::keepRunning) != 0;
      autoChug = (sf & feat::autoChug) != 0;
      depArr = (sf & feat::departArrival) != 0;
      juke = (sf & feat::jukebox) != 0;
      autoOn = (sf & feat::autopilot) != 0;
      autoBase = state.settings.autopilotSpeed;
      capNow = state.profile.cap;
      state.watchdog(fault, nowUs, keepRun || autoOn);
      const auto p = state.profile;
      int goal = std::clamp(state.target, -int(p.cap), int(p.cap));
      if (autoOn && !state.emergency) {
        if (!prevAutopilot) {
          auto act = autopilot.start(nowMs, uint32_t(nowUs));
          if (act.sfxClip)
            postSound(1, act.sfxClip);
          if (act.ensureMusic && !musicPlaying.load()) {
            jukeboxOn = true;
            state.settings.flags |= feat::jukebox;
            juke = true;
            postSound(2, 8); // kick off playlist (falls back cleanly if absent)
          }
        }
        auto act = autopilot.tick(nowMs, speed, autoBase, capNow);
        goal = act.targetSpeed;
        state.target = goal;
        if (act.sfxClip)
          postSound(1, act.sfxClip);
      } else if (prevAutopilot) {
        autopilot.stop();
        jukeboxOn = false;
        state.settings.flags &= ~feat::jukebox;
        juke = false;
        postSound(4, 0); // stop autopilot song immediately
      }
      prevAutopilot = autoOn;
      const bool useAutoCurve = autoOn && !state.emergency;
      speed = state.emergency
                  ? 0
                  : advance(speed, goal, useAutoCurve ? 28 : p.accel,
                            useAutoCurve ? 45 : (state.armed ? p.decel : 250),
                            useAutoCurve ? 2 : (state.armed ? p.curve : 0));
      state.emergency = false;
      lamp = state.lamp;
      connected = state.connected;
      armedNow = state.armed || autoOn;
      // Only mute audio on battery fault or when disconnected without keep-running.
      // Motor STOP disarms drive without interrupting the playing song.
      mute = fault || (!connected && !keepRun && !autoOn);
    }
    const bool moving = std::abs(speed) >= 1.f;
    const bool wantChug = (autoChug || autoOn) && moving && armedNow;
    if (wantChug && !chugActive) {
      postSound(2, 3);
      chugActive = true;
    } else if (!wantChug && chugActive) {
      postSound(3, 3);
      chugActive = false;
    }
    if (moving && !wasMoving) {
      moveStartUs = nowUs;
      if (depArr && !autoOn && armedNow && nowUs - lastWhistleUs >= 8000000) {
        postSound(1, 1);
        lastWhistleUs = nowUs;
      }
    } else if (!moving && wasMoving) {
      if (depArr && !autoOn && armedNow && nowUs - moveStartUs >= 3000000) {
        postSound(1, 2);
      }
    }
    wasMoving = moving;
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
    if (!connected && !autoOn && !moving && !playing.load()) {
      if (++unattendedTicks >= 45000) { // 15 min idle without BLE -> sleep
        mute = true;
        awake = false;
        gpio_set_level(pin::wake, 0);
        returnToStandby();
      }
    } else {
      unattendedTicks = 0;
    }
    currentDuty = duty(speed);
    writePwm(LEDC_CHANNEL_0, speed > 0 ? currentDuty : 0);
    writePwm(LEDC_CHANNEL_1, speed < 0 ? currentDuty : 0);
    {
      std::lock_guard guard(state.lock);
      state.data = {
          int8_t(std::lround(speed)),
          uint8_t(percentage(mv)),
          uint16_t(mv),
          uint8_t(lamp ? 255 : 0),
          uint8_t(playing | (awake << 1) | (fault << 2) | (!armedNow << 3) |
                  (autoOn << 4) | (juke << 5) | (keepRun << 6)),
          currentSong.load(),
          0};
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
