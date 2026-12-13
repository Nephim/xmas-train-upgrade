#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#include "minimp3.h"
#include "esp_littlefs.h"
#include "esp_rom_gpio.h"
#include "esp_timer.h"
#include "pinout.h"
#include "pwm.h"
#include "soc/gpio_sig_map.h"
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
  bool isMp3 = false;
  bool loop = false;
  bool eof = false;
  unsigned inBytes = 0;
  unsigned pcmPos = 0, pcmLen = 0;
  mp3dec_t dec{};
  uint8_t inBuf[4096]{};
  int16_t pcmBuf[MINIMP3_MAX_SAMPLES_PER_FRAME]{};

  bool isOpen() const { return isMp3 ? (mp3File != nullptr) : (wav.file != nullptr); }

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
        size_t got = fread(inBuf + inBytes, 1, sizeof(inBuf) - inBytes, mp3File);
        inBytes += static_cast<unsigned>(got);
        if (got == 0)
          eof = true;
      }
      if (inBytes == 0) {
        if (loop && !fseek(mp3File, 0, SEEK_SET)) {
          mp3dec_init(&dec);
          eof = false;
          continue;
        }
        close();
        return false;
      }
      mp3dec_frame_info_t info{};
      int samples = mp3dec_decode_frame(&dec, inBuf, int(inBytes), pcmBuf, &info);
      if (info.frame_bytes > 0) {
        const unsigned consumed = unsigned(info.frame_bytes);
        if (consumed < inBytes)
          memmove(inBuf, inBuf + consumed, inBytes - consumed);
        inBytes = (consumed <= inBytes) ? (inBytes - consumed) : 0;
      } else if (eof) {
        inBytes = 0;
      }
      if (samples > 0) {
        // Mono output expected; if a stereo file ever sneaks in, downmix in place.
        if (info.channels == 2) {
          for (int i = 0; i < samples; ++i)
            pcmBuf[i] = int16_t((int(pcmBuf[2 * i]) + int(pcmBuf[2 * i + 1])) / 2);
        }
        pcmPos = 0;
        pcmLen = unsigned(samples);
        return true;
      }
    }
  }

  int next() {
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
  writePwm(channel, value);
  if (!routed) {
    esp_rom_gpio_connect_out_signal(
        pin::audioMinus, LEDC_LS_SIG_OUT0_IDX + channel, true, false);
    routed = true;
  }
}

bool openNextJukebox(int startAfter) {
  int id = (startAfter >= kFirstSong && startAfter <= kLastSong) ? startAfter
                                                                 : kLastSong;
  for (int tries = 0; tries <= (kLastSong - kFirstSong); ++tries) {
    id = (id >= kLastSong) ? kFirstSong : (id + 1);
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
  int volume = 70, slot = 0, lastSongId = kFirstSong - 1;
  bool running = false, wasMusicOpen = false;
  int64_t jukeNextUs = 0;
  auto active = []() {
    return chugVoice.file || music.isOpen() || sfxVoices[0].file ||
           sfxVoices[1].file;
  };
  for (;;) {
    Sound s;
    const TickType_t wait = (active() || head != tail) ? 0 : pdMS_TO_TICKS(50);
    if (xQueueReceive(sounds, &s, wait)) {
      do {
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
        }
      } while (xQueueReceive(sounds, &s, 0));
    }
    if (mute) {
      chugVoice.close();
      music.close();
      sfxVoices[0].close();
      sfxVoices[1].close();
      jukeNextUs = 0;
    }
    // Jukebox auto-advance: 1.5 s cozy pause after a song ends, then next song.
    const bool nowMusicOpen = music.isOpen();
    if (!mute && jukeboxOn.load()) {
      const int64_t nowUs = esp_timer_get_time();
      if (wasMusicOpen && !nowMusicOpen && jukeNextUs == 0) {
        jukeNextUs = nowUs + 1500000;
      } else if (!nowMusicOpen && jukeNextUs > 0 && nowUs >= jukeNextUs) {
        jukeNextUs = 0;
        if (openNextJukebox(lastSongId))
          lastSongId = music.currentId;
      }
    } else {
      jukeNextUs = 0;
    }
    wasMusicOpen = music.isOpen();
    musicPlaying = wasMusicOpen;

    static uint32_t ditherRng = 0x9e3779b9u;
    while (active() && head - tail < (volume ? 512u : 64u)) {
      int mix = chugVoice.next(50 + pace) + music.next() +
                sfxVoices[0].next(100) + sfxVoices[1].next(100);
      // TPDF triangular dither before 8-bit PWM quantization eliminates
      // low-level "gramophone scratch" on quiet song decays.
      ditherRng = ditherRng * 1664525u + 1013904223u;
      int r1 = int((ditherRng >> 16) & 0xFF) - 128;
      ditherRng = ditherRng * 1664525u + 1013904223u;
      int r2 = int((ditherRng >> 16) & 0xFF) - 128;
      int scaled = (mix * volume + (r1 + r2) * 50) / 25600;
      unsigned w = head.load();
      ring[w % 1024] = 128 + std::clamp(scaled, -110, 110);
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
    if (active() || head != tail)
      vTaskDelay(pdMS_TO_TICKS(4));
  }
}
