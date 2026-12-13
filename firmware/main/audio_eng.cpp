#include <sys/stat.h>
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#include "driver/gptimer.h"
#include "esp_littlefs.h"
#include "esp_rom_gpio.h"
#include "esp_timer.h"
#include "hal/ledc_ll.h"
#include "minimp3.h"
#include "pinout.h"
#include "pwm.h"
#include "soc/gpio_sig_map.h"
#include "soc/ledc_struct.h"
#include "train.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {
constexpr auto mode = LEDC_LOW_SPEED_MODE;
constexpr auto channel = LEDC_CHANNEL_3;
constexpr const char *names[] = {
    "",
    "/audio/whistle.wav",
    "/audio/bell.wav",
    "/audio/chug.wav",
    "/audio/jingle.wav",
    "/audio/merry.wav",
    "/audio/silent.wav",
    "/audio/deck.wav",
    "/audio/banjomus.mp3",
    "/audio/rudolf.mp3",
    "/audio/driving.mp3",
    "/audio/lastxmas.mp3",
};
constexpr int kClipCount = int(sizeof(names) / sizeof(names[0])) - 1;
constexpr int kFirstSong = 4;
constexpr int kLastSong = kClipCount;

// Canonical 16 kHz PCM WAV voice (used for chug & one-shot SFX).
struct WavVoice {
  FILE *file = nullptr;
  unsigned bits = 0, remaining = 0, length = 0, phase = 0;
  unsigned bufPos = 0, bufLen = 0;
  int sample = 0;
  bool loop = false;
  uint8_t buf[512]{};

  void close() {
    if (file)
      fclose(file);
    file = nullptr;
    bufPos = bufLen = 0;
    sample = 0;
  }
  bool open(int id, bool repeat) {
    close();
    if (id < 1 || id > kClipCount)
      return false;
    file = fopen(names[id], "rb");
    uint32_t h[11]{};
    if (!file || fread(h, 1, 44, file) != 44 || memcmp(h, "RIFF", 4) ||
        memcmp(h + 2, "WAVEfmt ", 8) || h[4] != 16 || h[5] != 0x10001 ||
        h[6] != 16000 || memcmp(h + 9, "data", 4) || !h[10]) {
      close();
      return false;
    }
    bits = h[8] >> 16;
    if (bits != 8 && bits != 16) {
      close();
      return false;
    }
    remaining = length = h[10] / (bits / 8);
    bufPos = bufLen = 0;
    phase = 100;
    loop = repeat;
    return true;
  }
  bool readSample(int16_t &out) {
    const unsigned step = bits / 8;
    if (bufPos + step > bufLen) {
      bufLen = static_cast<unsigned>(fread(buf, 1, sizeof(buf), file));
      bufPos = 0;
      if (bufLen < step)
        return false;
    }
    if (step == 1) {
      out = int16_t((int(buf[bufPos]) - 128) * 256);
    } else {
      out = int16_t(uint16_t(buf[bufPos]) | (uint16_t(buf[bufPos + 1]) << 8));
    }
    bufPos += step;
    return true;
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
        bufPos = bufLen = 0;
      }
      int16_t v = 0;
      if (!readSample(v)) {
        close();
        break;
      }
      sample = v;
      --remaining;
    }
    phase += step;
    return sample;
  }
};

// Streaming music voice: supports both canonical WAV and 16 kHz mono MP3
// using ~13 KB of fixed static RAM (never loads whole songs into memory).
struct MusicVoice {
  WavVoice wav;
  FILE *mp3File = nullptr;
  int currentId = 0;
  unsigned position = 0, total = 0;
  bool isMp3 = false;
  bool loop = false;
  bool eof = false;
  unsigned inBytes = 0;
  unsigned pcmPos = 0, pcmLen = 0;
  mp3dec_t dec{};
  uint8_t inBuf[4096]{};
  int16_t pcmBuf[MINIMP3_MAX_SAMPLES_PER_FRAME]{};

  bool isOpen() const {
    return isMp3 ? (mp3File != nullptr) : (wav.file != nullptr);
  }

  void close() {
    wav.close();
    if (mp3File)
      fclose(mp3File);
    mp3File = nullptr;
    isMp3 = false;
    eof = false;
    inBytes = pcmPos = pcmLen = 0;
  }

  bool open(int id, bool repeat) {
    close();
    if (id < 1 || id > kClipCount)
      return false;
    const char *path = names[id];
    const size_t len = strlen(path);
    currentId = id;
    position = 0;
    struct stat st{};
    if (stat(path, &st))
      return false;
    total = id >= 8 ? unsigned(st.st_size) * 4 : unsigned(st.st_size - 44) / 2;
    loop = repeat;
    if (len >= 4 && !strcmp(path + len - 4, ".mp3")) {
      mp3File = fopen(path, "rb");
      if (!mp3File)
        return false;
      mp3dec_init(&dec);
      isMp3 = true;
      eof = false;
      inBytes = pcmPos = pcmLen = 0;
      return true;
    }
    isMp3 = false;
    return wav.open(id, repeat);
  }

  bool decodeFrame() {
    for (;;) {
      if (!eof && inBytes < sizeof(inBuf) / 2) {
        size_t got =
            fread(inBuf + inBytes, 1, sizeof(inBuf) - inBytes, mp3File);
        inBytes += static_cast<unsigned>(got);
        if (got == 0)
          eof = true;
      }
      if (inBytes == 0) {
        if (loop && !fseek(mp3File, 0, SEEK_SET)) {
          position = 0;
          mp3dec_init(&dec);
          eof = false;
          continue;
        }
        close();
        return false;
      }
      mp3dec_frame_info_t info{};
      int samples =
          mp3dec_decode_frame(&dec, inBuf, int(inBytes), pcmBuf, &info);
      if (info.frame_bytes > 0) {
        const unsigned consumed = unsigned(info.frame_bytes);
        if (consumed < inBytes)
          memmove(inBuf, inBuf + consumed, inBytes - consumed);
        inBytes = (consumed <= inBytes) ? (inBytes - consumed) : 0;
      } else if (eof) {
        inBytes = 0;
      }
      if (samples > 0) {
        // Mono output expected; if a stereo file ever sneaks in, downmix in
        // place.
        if (info.channels == 2) {
          for (int i = 0; i < samples; ++i)
            pcmBuf[i] =
                int16_t((int(pcmBuf[2 * i]) + int(pcmBuf[2 * i + 1])) / 2);
        }
        pcmPos = 0;
        pcmLen = unsigned(samples);
        return true;
      }
    }
  }

  int next() {
    if (!isOpen())
      return 0;
    if (!isMp3 && !wav.remaining && wav.loop)
      position = 0;
    int sample = readNext();
    ++position;
    return fadeMusic(sample, position, total);
  }

  int readNext() {
    if (!isMp3)
      return wav.next(100);
    if (!mp3File)
      return 0;
    if (pcmPos >= pcmLen && !decodeFrame())
      return 0;
    return pcmBuf[pcmPos++];
  }
};

WavVoice chugVoice;
WavVoice sfxVoices[2];
MusicVoice music; // static in BSS (~13 KB fixed RAM)

constexpr unsigned kRingSize = 2048;
constexpr unsigned kRingMask = kRingSize - 1;
uint16_t ring[kRingSize];
std::atomic<unsigned> head{0}, tail{0};
bool routed = false;

// Exact 16,000 Hz hardware timer ISR on Core 0: updates 10-bit 78.125 kHz LEDC
// directly with <1 us jitter and zero FreeRTOS task scheduling crackle.
bool IRAM_ATTR onSampleTimer(gptimer_handle_t,
                             const gptimer_alarm_event_data_t *, void *) {
  if (!playing.load(std::memory_order_relaxed) ||
      mute.load(std::memory_order_relaxed) ||
      !awake.load(std::memory_order_relaxed)) {
    return false;
  }
  unsigned r = tail.load(std::memory_order_relaxed);
  uint32_t value = 512;
  if (r != head.load(std::memory_order_acquire)) {
    value = ring[r & kRingMask];
    tail.store(r + 1, std::memory_order_release);
  } else
    ++underruns;
  ledc_ll_set_duty_int_part(&LEDC, mode, channel, value);
  ledc_ll_set_duty_start(&LEDC, mode, channel, true);
  ledc_ll_ls_channel_update(&LEDC, mode, channel);
  return false;
}

void setAudioOutputs(bool enable) {
  if (enable && !routed) {
    writePwm(channel, 512);
    esp_rom_gpio_connect_out_signal(
        pin::audioMinus, LEDC_LS_SIG_OUT0_IDX + channel, true, false);
    routed = true;
  } else if (!enable && routed) {
    ledc_stop(mode, channel, 0);
    gpio_set_level(pin::audioMinus, 0);
    esp_rom_gpio_connect_out_signal(pin::audioMinus, SIG_GPIO_OUT_IDX, false,
                                    false);
    routed = false;
  }
}

Playlist activeList;
bool openNextJukebox(int startAfter, bool natural = false) {
  if (activeList.count)
    return activeList.next(startAfter, natural,
                           [](int id) { return music.open(id, false); });
  int id = startAfter;
  for (int i = kFirstSong; i <= kLastSong; ++i) {
    id = id < kFirstSong || id >= kLastSong ? kFirstSong : id + 1;
    if (music.open(id, false))
      return true;
  }
  return false;
}
} // namespace

void audioTask(void *) {
  esp_vfs_littlefs_conf_t fs{};
  fs.base_path = "/audio";
  fs.partition_label = "audio";
  ESP_ERROR_CHECK(esp_vfs_littlefs_register(&fs));
  uint16_t catalog[8]{};
  for (int i = 4; i <= 11; ++i) {
    struct stat st{};
    if (!stat(names[i], &st) && st.st_size > 44) {
      unsigned samples =
          i >= 8 ? unsigned(st.st_size) * 4 : unsigned(st.st_size - 44) / 2;
      catalog[i - 4] = std::max(1u, (samples + 8000) / 16000);
    }
  }
  {
    std::lock_guard guard(state.lock);
    memcpy(durations, catalog, sizeof(catalog));
  }
  gpio_set_direction(pin::audioMinus, GPIO_MODE_OUTPUT);
  gpio_set_level(pin::audioMinus, 0);
  ledc_timer_config_t t{};
  t.speed_mode = mode;
  t.timer_num = LEDC_TIMER_1;
  // 80 MHz / 1024 = 78,125 Hz (exact integer divider = 1): zero fractional
  // divider jitter, 10-bit resolution, and cleanest inductive rolloff.
  t.duty_resolution = LEDC_TIMER_10_BIT;
  t.freq_hz = 78125;
  t.clk_cfg = LEDC_AUTO_CLK;
  ESP_ERROR_CHECK(ledc_timer_config(&t));
  ledc_channel_config_t out{};
  out.speed_mode = mode;
  out.channel = channel;
  out.timer_sel = t.timer_num;
  out.gpio_num = pin::audioPlus;
  ESP_ERROR_CHECK(ledc_channel_config(&out));
  ledc_stop(mode, channel, 0);

  // Hardware GPTimer at 2 MHz with 125-tick alarm = exact 16,000.000 Hz ISR.
  gptimer_handle_t clock = nullptr;
  gptimer_config_t tcfg{};
  tcfg.clk_src = GPTIMER_CLK_SRC_DEFAULT;
  tcfg.direction = GPTIMER_COUNT_UP;
  tcfg.resolution_hz = 2000000;
  ESP_ERROR_CHECK(gptimer_new_timer(&tcfg, &clock));
  gptimer_alarm_config_t acfg{};
  acfg.alarm_count = 125;
  acfg.reload_count = 0;
  acfg.flags.auto_reload_on_alarm = true;
  ESP_ERROR_CHECK(gptimer_set_alarm_action(clock, &acfg));
  gptimer_event_callbacks_t cbs{};
  cbs.on_alarm = onSampleTimer;
  ESP_ERROR_CHECK(gptimer_register_event_callbacks(clock, &cbs, nullptr));
  ESP_ERROR_CHECK(gptimer_enable(clock));
  int volume = 70, slot = 0, lastSongId = kFirstSong - 1;
  bool running = false, wasMusicOpen = false;
  int64_t jukeNextUs = 0;
  auto active = []() {
    return chugVoice.file || music.isOpen() || sfxVoices[0].file ||
           sfxVoices[1].file;
  };
  int fade = 0, previousPace = 0, puff = 0;
  Sound pending{};
  for (;;) {
    Sound s;
    const TickType_t wait =
        (pending.command || active() || head != tail) ? 0 : pdMS_TO_TICKS(50);
    bool ready = !fade && pending.command;
    if (ready) {
      s = pending;
      pending = {};
    }
    if (ready || xQueueReceive(sounds, &s, wait)) {
      do {
        const bool transition =
            s.command >= 3 || ((s.command == 1 || s.command == 2) && s.id >= 4);
        if (transition && !(s.id == 3 && s.command == 3)) {
          if (music.isOpen() && !mute && volume) {
            pending = s;
            if (!fade)
              fade = 640;
            continue;
          }
          pending = {};
          fade = 0;
          wasMusicOpen = false;
        }
        if (s.command == 6) {
          {
            std::lock_guard guard(state.lock);
            activeList = playlist;
          }
          if (activeList.count && music.open(activeList.ids[0], false))
            lastSongId = music.currentId;
          jukeNextUs = 0;
          continue;
        }
        if (transition && s.id >= 4 && s.command <= 2) {
          activeList = {};
          std::lock_guard guard(state.lock);
          playlist = {};
        }
        if (s.volume <= 100)
          volume = s.volume;
        if (s.command == 1) {
          if (s.id >= kFirstSong) {
            if (music.open(s.id, false))
              lastSongId = s.id;
            jukeNextUs = 0;
          } else {
            sfxVoices[slot].open(s.id, false);
            slot ^= 1;
          }
        } else if (s.command == 2) {
          if (s.id == 3) {
            chugVoice.open(3, true);
          } else {
            const bool repeatSingle = !jukeboxOn.load();
            if (music.open(s.id, repeatSingle)) {
              lastSongId = s.id;
            } else if (jukeboxOn.load()) {
              if (openNextJukebox(s.id))
                lastSongId = music.currentId;
            }
            jukeNextUs = 0;
          }
        } else if (s.command == 3) {
          if (s.id == 3 || s.id == 0)
            chugVoice.close();
          else {
            music.close();
            jukeNextUs = 0;
          }
        } else if (s.command == 4) {
          chugVoice.close();
          music.close();
          sfxVoices[0].close();
          sfxVoices[1].close();
          jukeNextUs = 0;
        } else if (s.command == 5) {
          if (openNextJukebox(lastSongId))
            lastSongId = music.currentId;
          jukeNextUs = 0;
        }
      } while (xQueueReceive(sounds, &s, 0));
    }
    if (mute) {
      pending = {};
      fade = 0;
      chugVoice.close();
      music.close();
      sfxVoices[0].close();
      sfxVoices[1].close();
      jukeNextUs = 0;
    }
    // Jukebox auto-advance: 1.5 s cozy pause after a song ends, then next song.
    if (jukeboxOn && music.loop) {
      music.loop = false;
      music.wav.loop = false;
    }
    const bool nowMusicOpen = music.isOpen();
    if (!mute && jukeboxOn.load()) {
      const int64_t nowUs = esp_timer_get_time();
      if (!pending.command && wasMusicOpen && !nowMusicOpen &&
          jukeNextUs == 0) {
        jukeNextUs = nowUs + 1500000;
      } else if (!nowMusicOpen && jukeNextUs > 0 && nowUs >= jukeNextUs) {
        jukeNextUs = 0;
        if (openNextJukebox(lastSongId, true))
          lastSongId = music.currentId;
        else {
          std::lock_guard guard(state.lock);
          state.settings.flags &= ~feat::jukebox;
          jukeboxOn = false;
        }
      }
    } else {
      jukeNextUs = 0;
    }
    wasMusicOpen = music.isOpen();
    musicPlaying = wasMusicOpen;
    currentSong = wasMusicOpen ? uint8_t(music.currentId) : 0;

    elapsedSamples = wasMusicOpen ? music.position : 0;
    int rate = pace.load();
    if (rate > previousPace)
      puff = 8;
    else if (puff)
      --puff;
    previousPace = rate;
    while (active() && head - tail < (volume ? 1024u : 64u)) {
      int song = music.next();
      if (fade) {
        song = song * fade / 640;
        if (!--fade || !music.isOpen()) {
          fade = 0;
          music.close();
          break;
        }
      }
      int mix = chugVoice.next(50 + rate + puff) + song +
                sfxVoices[0].next(100) + sfxVoices[1].next(100);
      // Scale 16-bit mixed sample directly to 10-bit LEDC (512 +/- 440).
      int scaled = (mix * volume) / 6400;
      if (scaled < -440 || scaled > 440)
        ++clipped;
      unsigned w = head.load(std::memory_order_relaxed);
      ring[w & kRingMask] = uint16_t(512 + std::clamp(scaled, -440, 440));
      head.store(w + 1, std::memory_order_release);
    }
    if (!volume)
      tail.store(head.load(std::memory_order_acquire),
                 std::memory_order_release);
    const bool wantPlay = !mute && volume && (active() || head != tail);
    playing = wantPlay;
    if (wantPlay && awake.load()) {
      if (!routed)
        setAudioOutputs(true);
      if (!running) {
        ESP_ERROR_CHECK(gptimer_start(clock));
        running = true;
      }
    } else {
      if (running) {
        ESP_ERROR_CHECK(gptimer_stop(clock));
        running = false;
      }
      if (routed)
        setAudioOutputs(false);
    }
    if (mute)
      tail.store(head.load(std::memory_order_acquire),
                 std::memory_order_release);
    if (active() || head != tail)
      vTaskDelay(pdMS_TO_TICKS(4));
  }
}
