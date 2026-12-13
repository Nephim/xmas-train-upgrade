#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "motion.h"
#include <atomic>
#include <cstdint>
#include <mutex>

struct Profile {
  uint8_t accel = 30, decel = 50, curve = 2, cap = 80;
};
struct Sound {
  uint8_t command, id, volume;
};
struct Telemetry {
  int8_t speed = 0;
  uint8_t percent = 0;
  uint16_t mv = 0;
  uint8_t lamp = 0, flags = 4;
};
static_assert(sizeof(Profile) == 4 && sizeof(Sound) == 3 &&
              sizeof(Telemetry) == 6);

struct Shared : Drive {
  std::mutex lock;
  Profile profile;
  Telemetry data;
};
inline Shared state;
inline QueueHandle_t sounds;
inline std::atomic<bool> playing{false}, awake{false}, mute{true},
    advertising{false};
inline std::atomic<int> pace{0};
void setupBattery();
[[noreturn]] void returnToStandby();
int batteryMv();
int percentage(int mv);
void startBle();
void notify();
void audioTask(void *);
void controlTask(void *);
