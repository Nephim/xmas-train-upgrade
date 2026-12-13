#include "pinout.h"
#include "session.h"
#include "pwm.h"
#include "hal/gpio_ll.h"
#include "hal/usb_serial_jtag_ll.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_random.h"
#include <algorithm>
#include <cstdio>
#include <unistd.h>

namespace {
using check::Test;
constexpr auto mode = LEDC_LOW_SPEED_MODE;
constexpr gpio_num_t pins[] = {pin::forward, pin::reverse, pin::audioPlus, pin::audioMinus};
adc_oneshot_unit_handle_t unit;
adc_cali_handle_t cal;
esp_timer_handle_t cutoff;
struct Report { char text[250]; };
QueueHandle_t reports;
check::Session session;
Test running = Test::None;
int vm = -1, minimum = -1;
char pads[] = "----";
unsigned bootId;
const char *resetName() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "interrupt-watchdog";
    case ESP_RST_TASK_WDT: return "task-watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_USB: return "usb-reset";
    case ESP_RST_EXT: return "external";
    default: return "other";
  }
}
int64_t nowMs() { return esp_timer_get_time() / 1000; }

void setupAdc() {
  static_assert(pin::battery == GPIO_NUM_1);
  adc_oneshot_unit_init_cfg_t config{};
  config.unit_id = ADC_UNIT_1;
  ESP_ERROR_CHECK(adc_oneshot_new_unit(&config, &unit));
  adc_oneshot_chan_cfg_t channel{};
  channel.atten = ADC_ATTEN_DB_12;
  channel.bitwidth = ADC_BITWIDTH_DEFAULT;
  ESP_ERROR_CHECK(adc_oneshot_config_channel(unit, ADC_CHANNEL_0, &channel));
  adc_cali_curve_fitting_config_t curve{};
  curve.unit_id = config.unit_id;
  curve.chan = ADC_CHANNEL_0;
  curve.atten = channel.atten;
  curve.bitwidth = channel.bitwidth;
  ESP_ERROR_CHECK(adc_cali_create_scheme_curve_fitting(&curve, &cal));
}

int voltage() {
  int sum = 0;
  for (int i = 0; i < 4; ++i) {
    int raw, mv;
    if (adc_oneshot_read(unit, ADC_CHANNEL_0, &raw) != ESP_OK ||
        adc_cali_raw_to_voltage(cal, raw, &mv) != ESP_OK) return -1;
    sum += mv;
  }
  return sum * 2 / 4;
}

void sleepDriver(void *) { gpio_set_level(pin::wake, 0); }

void clearPwm() {
  for (int i = 0; i < 4; ++i) writePwm(ledc_channel_t(i), 0);
}

void setupOutputs() {
  // D9 and all radios are unused. The external STBY pulldown covers reset.
  ESP_ERROR_CHECK(gpio_set_level(pin::wake, 0));
  ESP_ERROR_CHECK(gpio_set_direction(pin::wake, GPIO_MODE_INPUT_OUTPUT));
  esp_timer_create_args_t args{};
  args.callback = sleepDriver;
  args.name = "test_cutoff";
  ESP_ERROR_CHECK(esp_timer_create(&args, &cutoff));
  for (int i = 0; i < 2; ++i) {
    ledc_timer_config_t timer{};
    timer.speed_mode = mode;
    timer.timer_num = ledc_timer_t(i);
    timer.duty_resolution = LEDC_TIMER_10_BIT;
    // Longer individual drive pulses for the geared motor startup test.
    timer.freq_hz = 1000;
    timer.clk_cfg = LEDC_AUTO_CLK;
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
  }
  for (int i = 0; i < 4; ++i) {
    ledc_channel_config_t c{};
    c.speed_mode = mode;
    c.channel = ledc_channel_t(i);
    c.timer_sel = ledc_timer_t(i / 2);
    c.gpio_num = pins[i];
    ESP_ERROR_CHECK(ledc_channel_config(&c));
    // IDF 5.2 gpio_set_direction reconnects the output to plain GPIO,
    // overriding LEDC. Enable only the input buffer for pad monitoring.
    gpio_ll_input_enable(&GPIO, pins[i]);
  }
  // Exercise the same cleanup path before accepting any commands, STBY low.
  clearPwm();
}

// Use the same IDF console as the passive diagnostic. Keep even a slow or
// unplugged serial console out of the task that enforces the pulse deadline.
void writer(void *) {
  Report report;
  for (;;) {
    if (xQueueReceive(reports, &report, portMAX_DELAY) == pdTRUE)
      write(STDOUT_FILENO, report.text, strlen(report.text));
  }
}

void transmit(const char *event) {
  Report report{};
  const auto now = nowMs();
  const char *state = session.fault ? "PIN_FAULT" :
      running != Test::None ? check::name(running) :
      !session.sawOff ? "NEED_OFF" : now < session.cooldown ? "COOLDOWN" :
      vm > 200 && !session.ready(now) ? "CHECK_RUN" :
      !session.ready(now) ? "WAIT_RUN" : session.armedUntil > now ? "ARMED" : "READY";
  snprintf(report.text, sizeof(report.text),
      "TRAIN-USB %s | %s | D0=%d VM=%d lastMin=%d mV pads=%s boot=%08x up=%lldms reset=%s guard=%s | STBY=%d\n",
      event, state, vm < 0 ? -1 : vm / 2, vm, minimum, pads, bootId,
      static_cast<long long>(now), resetName(), session.guard, gpio_get_level(pin::wake));
  xQueueSend(reports, &report, 0);
}

void apply() {
  if (running == session.active) return;
  if (running != Test::None) {
    sleepDriver(nullptr);
    esp_timer_stop(cutoff); // may already have expired
    clearPwm();
    running = Test::None;
    transmit("OUTPUTS OFF");
    return;
  }
  running = session.active;
  minimum = vm;
  // Change only the motor timer while STBY is low. Every ordinary test
  // restores 1 kHz, even after a comparison at another frequency.
  ESP_ERROR_CHECK(ledc_set_freq(mode, LEDC_TIMER_0, check::motorHz(running)));
  // Independent timer task drops STBY even if the command loop stalls.
  ESP_ERROR_CHECK(esp_timer_start_once(cutoff, check::duration(running) * 1000ULL));
  ESP_ERROR_CHECK(gpio_set_level(pin::wake, 1));
  vTaskDelay(pdMS_TO_TICKS(3));
  const bool stronger = running == Test::Kick || running == Test::Run ||
                        check::motorHz(running) != 1000;
  if (running == Test::Forward || running == Test::Reverse || stronger) {
    const auto channel = running == Test::Reverse ? LEDC_CHANNEL_1 : LEDC_CHANNEL_0;
    writePwm(channel, stronger ? 460 : 256);
  } else if (running == Test::Tone || running == Test::Beep) {
    // Equal, short opposite pulses, half a 1 kHz cycle apart. Both low between.
    const int width = running == Test::Beep ? 192 : 40;
    writePwm(LEDC_CHANNEL_2, width);
    writePwm(LEDC_CHANNEL_3, width, 512);
  }
  // Sample across multiple PWM cycles, independently of the 5 ms task period.
  // These are MCU pad levels only. The independent STBY timer is already running.
  unsigned high = 0, low = 0;
  const auto until = esp_timer_get_time() + 2500;
  do {
    for (int i = 0; i < 4; ++i) {
      if (gpio_get_level(pins[i])) high |= 1U << i;
      else low |= 1U << i;
    }
  } while (esp_timer_get_time() < until);
  for (int i = 0; i < 4; ++i)
    pads[i] = !(high & (1U << i)) ? '0' : (low & (1U << i)) ? 'P' : '1';
}

void receive(char c) {
  static char input[16];
  static size_t length = 0;
  static bool discard = false;
  if (c == '!') {
    session.stop(nowMs());
    apply();
    length = 0;
    discard = false;
    transmit("STOPPED");
    return;
  }
  if (c == '\r') return;
  if (c != '\n') {
    if (discard) return;
    if (length >= sizeof(input)-1 || c < ' ' || c > '~') {
      session.stop(nowMs());
      apply();
      discard = true;
    } else input[length++] = c;
    return;
  }
  input[length] = 0;
  if (!discard && length) {
    auto event = session.command(input, nowMs());
    apply();
    if (event) transmit(event);
  }
  length = 0;
  discard = false;
}
} // namespace

extern "C" void app_main() {
  setupOutputs();
  bootId = esp_random();
  setupAdc();
  reports = xQueueCreate(8, sizeof(Report));
  if (!reports || xTaskCreate(writer, "reports", 4096, nullptr, 1, nullptr) != pdPASS)
    abort();
  vTaskPrioritySet(nullptr, 6);
  int64_t nextReport = 0;
  for (;;) {
    vm = voltage();
    const auto now = nowMs();
    if (running != Test::None && vm >= 0) minimum = std::min(minimum, vm);
    bool fault = running == Test::None && gpio_get_level(pin::wake);
    if (running == Test::None || running == Test::Wake)
      for (auto pin : pins) fault |= gpio_get_level(pin) != 0;
    if (running != Test::None && now < session.end && !gpio_get_level(pin::wake))
      fault = true;
    // The host sends a heartbeat every 100 ms. Use that single link signal.
    session.sample(now, vm, fault);
    apply();
    // Poll the native S3 FIFO. No interrupt-driven USB driver owns this port.
    uint8_t buf[64];
    int count = usb_serial_jtag_ll_read_rxfifo(buf, sizeof(buf));
    for (int i = 0; i < count; ++i) receive(buf[i]);
    if (session.linked(now) && now >= nextReport) {
      transmit("SAMPLE");
      nextReport = now + 500;
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}
