#include <algorithm>
#include <cstdio>
#include "pinout.h"
#include "reading.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali_scheme.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {
constexpr gpio_num_t led = GPIO_NUM_21; // XIAO user LED, active low
struct Line { gpio_num_t pin; const char *name; };
constexpr Line lines[] = {{pin::wake, "D3/STBY"}, {pin::forward, "D1/AIN1"},
                          {pin::reverse, "D8/AIN2"}, {pin::audioPlus, "D4/BIN1"},
                          {pin::audioMinus, "D5/BIN2"}};

void senseOnly() {
  // Do not actively drive even LOW into a possible solder bridge to power.
  // The installed 10k STBY pulldown must hold the driver asleep from reset.
  gpio_config_t inputs{};
  for (auto line : lines)
    inputs.pin_bit_mask |= 1ULL << line.pin;
  inputs.mode = GPIO_MODE_INPUT;
  inputs.pull_down_en = GPIO_PULLDOWN_ENABLE;
  ESP_ERROR_CHECK(gpio_config(&inputs));
  ESP_ERROR_CHECK(gpio_set_level(led, 1));
  ESP_ERROR_CHECK(gpio_set_direction(led, GPIO_MODE_OUTPUT));
}

void blink(Reading status) {
  for (int i = 0; i < static_cast<int>(status); ++i) {
    gpio_set_level(led, 0);
    vTaskDelay(pdMS_TO_TICKS(120));
    gpio_set_level(led, 1);
    vTaskDelay(pdMS_TO_TICKS(180));
  }
  vTaskDelay(pdMS_TO_TICKS(1100));
}
} // namespace

extern "C" void app_main() {
  senseOnly();
  adc_oneshot_unit_handle_t unit{};
  adc_cali_handle_t cal{};
  adc_oneshot_unit_init_cfg_t config{};
  config.unit_id = ADC_UNIT_1;
  adc_oneshot_chan_cfg_t channel{};
  channel.atten = ADC_ATTEN_DB_12;
  channel.bitwidth = ADC_BITWIDTH_DEFAULT;
  adc_cali_curve_fitting_config_t curve{};
  curve.unit_id = config.unit_id;
  curve.chan = ADC_CHANNEL_0;
  curve.atten = channel.atten;
  curve.bitwidth = channel.bitwidth;
  static_assert(pin::battery == GPIO_NUM_1, "Check D0 ADC channel mapping");
  const bool ready = adc_oneshot_new_unit(&config, &unit) == ESP_OK &&
      adc_oneshot_config_channel(unit, curve.chan, &channel) == ESP_OK &&
      adc_cali_create_scheme_curve_fitting(&curve, &cal) == ESP_OK;
  for (;;) {
    int lo = 5000, hi = 0, sum = 0;
    bool error = !ready;
    unsigned high = 0;
    constexpr int samples = 32;
    for (int n = 0; n < samples; ++n) {
      for (const auto &line : lines)
        if (gpio_get_level(line.pin)) high |= 1u << line.pin;
      int raw, mv;
      if (!ready || adc_oneshot_read(unit, curve.chan, &raw) != ESP_OK ||
          adc_cali_raw_to_voltage(cal, raw, &mv) != ESP_OK) {
        error = true;
      } else {
        sum += mv;
        lo = std::min(lo, mv);
        hi = std::max(hi, mv);
      }
      vTaskDelay(pdMS_TO_TICKS(10));
    }
    const auto status = classify(lo, hi, error, high);
    printf("\nTRAIN CHECK | driver pins input only | ");
    if (error)
      printf("D0 ADC ERROR");
    else
      printf("D0 %d mV (range %d..%d), inferred VM %d mV",
             sum / samples, lo, hi, 2 * sum / samples);
    for (const auto &line : lines)
      printf(" | %s %s", line.name, (high & (1u << line.pin)) ? "HIGH!" : "low");
    printf("\n%d flashes: %s\n", static_cast<int>(status),
           status == Reading::Low ? "D0 low - expected with switch OFF" :
           status == Reading::Plausible ? "D0 plausible for RUN - verify with meter" :
           "STOP - check power, divider and pin readings");
    fflush(stdout);
    blink(status);
  }
}
