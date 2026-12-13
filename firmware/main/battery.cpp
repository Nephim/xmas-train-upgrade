#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "train.h"
#include <algorithm>

static adc_oneshot_unit_handle_t unit;
static adc_cali_handle_t cal;

void setupBattery() {
  adc_oneshot_unit_init_cfg_t cfg{};
  cfg.unit_id = ADC_UNIT_1;
  ESP_ERROR_CHECK(adc_oneshot_new_unit(&cfg, &unit));
  adc_oneshot_chan_cfg_t channel{};
  channel.atten = ADC_ATTEN_DB_12;
  channel.bitwidth = ADC_BITWIDTH_DEFAULT;
  ESP_ERROR_CHECK(
      adc_oneshot_config_channel(unit, ADC_CHANNEL_0, &channel)); // GPIO1
  adc_cali_curve_fitting_config_t c{};
  c.unit_id = cfg.unit_id;
  c.chan = ADC_CHANNEL_0;
  c.atten = channel.atten;
  c.bitwidth = channel.bitwidth;
  ESP_ERROR_CHECK(adc_cali_create_scheme_curve_fitting(&c, &cal));
}

// Median-of-5 burst rejects single-sample PWM/switching noise on the 100k divider.
int batteryMv() {
  int v[5]{};
  for (int i = 0; i < 5; ++i) {
    int raw = 0, mv = 0;
    if (adc_oneshot_read(unit, ADC_CHANNEL_0, &raw) != ESP_OK ||
        adc_cali_raw_to_voltage(cal, raw, &mv) != ESP_OK)
      return 0;
    v[i] = mv * 2;
  }
  std::sort(v, v + 5);
  return v[2];
}

int percentage(int mv) {
  constexpr int volts[] = {3300, 3500, 3700, 3800, 3950, 4200};
  constexpr int pct[] = {0, 10, 30, 55, 80, 100};
  if (mv <= 3300)
    return 0;
  for (int i = 1; i < 6; ++i)
    if (mv < volts[i])
      return pct[i - 1] + (mv - volts[i - 1]) * (pct[i] - pct[i - 1]) /
                              (volts[i] - volts[i - 1]);
  return 100;
}
