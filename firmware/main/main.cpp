#include "esp_sleep.h"
#include "nvs_flash.h"
#include "pinout.h"
#include "train.h"

// Reboot into the pre-BLE wait loop so no old command survives OFF.
[[noreturn]] void returnToStandby() {
  gpio_set_level(pin::wake, 0);
  ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(250000));
  esp_deep_sleep_start();
}

extern "C" void app_main() {
  gpio_set_direction(pin::wake, GPIO_MODE_OUTPUT);
  gpio_set_level(pin::wake, 0);
  setupBattery();
  // D0 reads the switched supply through the same 1:1 divider as telemetry.
  // No radio or PWM while waiting. Refresh the entire ADC window on each poll.
  for (;;) {
    int mv = 0;
    for (int i = 0; i < 8; ++i) {
      vTaskDelay(pdMS_TO_TICKS(3));
      mv = batteryMv();
    }
    if (supplyPresent(mv))
      break;
    ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(500000));
    if (esp_light_sleep_start() != ESP_OK)
      vTaskDelay(pdMS_TO_TICKS(500));
    ESP_ERROR_CHECK(esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER));
  }
  ESP_ERROR_CHECK(nvs_flash_init());
  sounds = xQueueCreate(12, sizeof(Sound));
  if (!sounds ||
      xTaskCreatePinnedToCore(controlTask, "control", 4096, nullptr, 10,
                              nullptr, 1) != pdPASS ||
      xTaskCreatePinnedToCore(audioTask, "audio", 8192, nullptr, 12, nullptr,
                              0) != pdPASS)
    abort();
  startBle();
}
