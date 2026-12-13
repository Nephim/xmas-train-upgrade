#pragma once
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "motion.h"
#include <atomic>
#include <cstdint>
#include <mutex>

namespace feat {
constexpr uint8_t keepRunning = 1 << 0;
constexpr uint8_t autoChug = 1 << 1;
constexpr uint8_t departArrival = 1 << 2;
constexpr uint8_t jukebox = 1 << 3;
constexpr uint8_t autopilot = 1 << 4;
} // namespace feat

struct Profile {
  uint8_t accel = 30, decel = 50, curve = 2, cap = 80;
};
struct Settings {
  uint8_t flags = feat::autoChug;
  uint8_t autopilotSpeed = 45;
  uint8_t reserved0 = 0;
  uint8_t reserved1 = 0;
};
struct Sound {
  uint8_t command, id, volume; // volume == 255 keeps current volume
};
struct Telemetry {
  int8_t speed = 0;
  uint8_t percent = 0;
  uint16_t mv = 0;
  uint8_t lamp = 0, flags = 4, song = 0, reserved = 0;
};
static_assert(sizeof(Profile) == 4 && sizeof(Settings) == 4 &&
              sizeof(Sound) == 3 && sizeof(Telemetry) == 8);

struct Shared : Drive {
  std::mutex lock;
  Profile profile;
  Settings settings;
  Telemetry data;
};
inline Shared state;
inline QueueHandle_t sounds;
inline std::atomic<bool> playing{false}, musicPlaying{false}, awake{false},
    mute{true}, advertising{false}, jukeboxOn{false};
inline std::atomic<uint8_t> currentSong{0};
inline std::atomic<int> pace{0};
void setupBattery();
[[noreturn]] void returnToStandby();
int batteryMv();
int percentage(int mv);
void startBle();
void notify();
void audioTask(void *);
void controlTask(void *);

#include "autopilot.h"
#include "library.h"
inline Playlist playlist;
inline Journey journey;
inline uint8_t phase = 0;
inline uint16_t phaseSeconds = 0, tripSeconds = 0;
inline uint16_t durations[8]{};
inline std::atomic<unsigned> underruns{0}, clipped{0}, elapsedSamples{0};
[[noreturn]] void idleStandby();
