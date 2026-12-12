#include "driver/ledc.h"
#include "esp_littlefs.h"
#include "esp_rom_gpio.h"
#include "esp_timer.h"
#include "pinout.h"
#include "soc/gpio_sig_map.h"
#include "train.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {
constexpr auto mode = LEDC_LOW_SPEED_MODE;
constexpr auto channel = LEDC_CHANNEL_3;
constexpr const char *names[] = {"", "/audio/whistle.wav", "/audio/bell.wav",
                                 "/audio/chug.wav", "/audio/jingle.wav"};

// Canonical PCM files with 44-byte headers. Each voice streams independently.
struct Voice {
  FILE *file = nullptr;
  unsigned bits = 0, remaining = 0, length = 0, phase = 0;
  int sample = 0;
  bool loop = false;
  void close() {
    if (file)
      fclose(file);
    file = nullptr;
    sample = 0;
  }
  void open(int id, bool repeat) {
    close();
    file = fopen(names[id], "rb");
    uint32_t h[11]{};
    if (!file || fread(h, 1, 44, file) != 44 || memcmp(h, "RIFF", 4) ||
        memcmp(h + 2, "WAVEfmt ", 8) || h[4] != 0x10001 || h[6] != 16000 ||
        memcmp(h + 9, "data", 4) || !h[10]) {
      close();
      return;
    }
    bits = h[8] >> 16;
    if (bits != 8 && bits != 16) {
      close();
      return;
    }
    remaining = length = h[10] / (bits / 8);
    phase = 100;
    loop = repeat;
  }
  int next(int step) {
    while (file && phase >= 100) {
      phase -= 100;
      if (!remaining) {
        if (!loop || fseek(file, 44, SEEK_SET)) {
          close();
          break;
        }
        remaining = length;
      }
      int16_t v = 0;
      if (fread(&v, bits / 8, 1, file) != 1) {
        close();
        break;
      }
      sample = bits == 8 ? (v - 128) * 256 : v;
      --remaining;
    }
    phase += step;
    return sample;
  }
};
Voice voices[3];
uint8_t ring[1024];
std::atomic<unsigned> head{0}, tail{0};
bool routed = false;
int64_t last = 0;
int fraction = 0;

// ESP timer task on core 0. Account for the half microsecond in each period.
void render(void *) {
  auto now = esp_timer_get_time();
  if (!playing || mute || !awake) {
    if (routed) {
      ledc_stop(mode, channel, 0);
      gpio_set_level(pin::audioMinus, 0);
      esp_rom_gpio_connect_out_signal(pin::audioMinus, SIG_GPIO_OUT_IDX, false,
                                      false);
      routed = false;
    }
    last = now;
    return;
  }
  fraction += int(std::min<int64_t>(now - last, 1000)) * 2;
  last = now;
  if (fraction < 125)
    return;
  fraction %= 125;
  unsigned r = tail.load();
  int value = 128;
  if (r != head) {
    value = ring[r % 1024];
    tail = r + 1;
  }
  ledc_set_duty_and_update(mode, channel, value, 0);
  if (!routed) {
    esp_rom_gpio_connect_out_signal(
        pin::audioMinus, LEDC_LS_SIG_OUT0_IDX + channel, true, false);
    routed = true;
  }
}
} // namespace
void audioTask(void *) {
  esp_vfs_littlefs_conf_t fs{};
  fs.base_path = "/audio";
  fs.partition_label = "audio";
  ESP_ERROR_CHECK(esp_vfs_littlefs_register(&fs));
  gpio_set_direction(pin::audioMinus, GPIO_MODE_OUTPUT);
  gpio_set_level(pin::audioMinus, 0);
  ledc_timer_config_t t{};
  t.speed_mode = mode;
  t.timer_num = LEDC_TIMER_1;
  t.duty_resolution = LEDC_TIMER_8_BIT;
  t.freq_hz = 62500;
  t.clk_cfg = LEDC_AUTO_CLK;
  ESP_ERROR_CHECK(ledc_timer_config(&t));
  ledc_channel_config_t out{};
  out.speed_mode = mode;
  out.channel = channel;
  out.timer_sel = t.timer_num;
  out.gpio_num = pin::audioPlus;
  ESP_ERROR_CHECK(ledc_channel_config(&out));
  esp_timer_handle_t clock;
  esp_timer_create_args_t args{};
  args.callback = render;
  args.name = "pcm";
  ESP_ERROR_CHECK(esp_timer_create(&args, &clock));
  int volume = 30, slot = 1;
  bool running = false;
  for (;;) {
    Sound s;
    while (xQueueReceive(sounds, &s, 0)) {
      volume = s.volume;
      if (s.command == 1) {
        voices[slot].open(s.id, false);
        slot = 3 - slot;
      }
      if (s.command == 2)
        voices[0].open(s.id, true);
      if (s.command == 3)
        voices[0].close();
      if (s.command == 4)
        for (auto &v : voices)
          v.close();
    }
    if (mute)
      for (auto &v : voices)
        v.close();
    auto active = []() {
      return voices[0].file || voices[1].file || voices[2].file;
    };
    while (active() && head - tail < (volume ? 512u : 64u)) {
      int mix =
          voices[0].next(50 + pace) + voices[1].next(100) + voices[2].next(100);
      unsigned w = head.load();
      ring[w % 1024] = 128 + std::clamp(mix * volume / 25600, -110, 110);
      head = w + 1;
    }
    if (!volume)
      tail = head.load();
    playing = !mute && volume && (active() || head != tail);
    if (playing && !running) {
      ESP_ERROR_CHECK(esp_timer_start_periodic(clock, 62));
      running = true;
    } else if (!playing && running) {
      ESP_ERROR_CHECK(esp_timer_stop(clock));
      render(nullptr);
      running = false;
    }
    if (mute)
      tail = head.load();
    vTaskDelay(pdMS_TO_TICKS(4));
  }
}
