#include "driver/rtc_io.h"
#include "esp_sleep.h"
#include "nvs_flash.h"
#include "pinout.h"
#include "train.h"

[[noreturn]] void sleepUntilRun() {
  gpio_set_level(pin::wake, 0);
  ESP_ERROR_CHECK(esp_sleep_enable_ext0_wakeup(pin::run, 1));
  esp_deep_sleep_start();
}

extern "C" void app_main() {
  gpio_set_direction(pin::wake, GPIO_MODE_OUTPUT);
  gpio_set_level(pin::wake, 0);
  ESP_ERROR_CHECK(rtc_gpio_deinit(pin::run));
  ESP_ERROR_CHECK(gpio_set_direction(pin::run, GPIO_MODE_INPUT));
  ESP_ERROR_CHECK(gpio_set_pull_mode(pin::run, GPIO_PULLDOWN_ONLY));
  vTaskDelay(pdMS_TO_TICKS(40));
  if (!gpio_get_level(pin::run))
    sleepUntilRun();
  ESP_ERROR_CHECK(nvs_flash_init());
  setupBattery();
  sounds = xQueueCreate(12, sizeof(Sound));
  if (!sounds ||
      xTaskCreatePinnedToCore(controlTask, "control", 4096, nullptr, 10,
                              nullptr, 1) != pdPASS ||
      xTaskCreatePinnedToCore(audioTask, "audio", 8192, nullptr, 12, nullptr,
                              0) != pdPASS)
    abort();
  startBle();
}
