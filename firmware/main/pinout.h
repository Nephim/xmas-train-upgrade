#pragma once
#include "driver/gpio.h"
namespace pin {
constexpr auto forward = GPIO_NUM_2, reverse = GPIO_NUM_7, wake = GPIO_NUM_4;
constexpr auto audioPlus = GPIO_NUM_5, audioMinus = GPIO_NUM_6,
               lamp = GPIO_NUM_8;
constexpr auto battery = GPIO_NUM_1, led = GPIO_NUM_21; // user LED, active low
} // namespace pin
