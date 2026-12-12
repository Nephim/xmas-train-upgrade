#include "nvs_flash.h"
#include "pinout.h"
#include "train.h"

extern "C" void app_main() {
  gpio_set_direction(pin::wake, GPIO_MODE_OUTPUT);
  gpio_set_level(pin::wake, 0);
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
