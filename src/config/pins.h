#pragma once

#include <Arduino.h>

namespace config {

inline constexpr int kPinNrf24Irq = 2;
inline constexpr int kPinMpu6050Int = 3;
inline constexpr int kPinEscPwm = 5;
inline constexpr int kPinServoPwm = 6;
inline constexpr int kPinTfLunaRx = 7;
inline constexpr int kPinTfLunaTx = 8;
inline constexpr int kPinNrf24Ce = 9;
inline constexpr int kPinNrf24Csn = 10;
inline constexpr int kPinSpiMosi = 11;
inline constexpr int kPinSpiMiso = 12;
inline constexpr int kPinSpiSck = 13;
inline constexpr int kPinBatteryAdc = A0;
inline constexpr int kPinWs2812Channel1 = A1;
inline constexpr int kPinWs2812Channel2 = A2;
inline constexpr int kPinWs2812Channel3 = A3;

}  // namespace config
