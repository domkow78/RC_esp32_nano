#include <Arduino.h>
#include <esp_system.h>

#include "config/hw_config.h"
#include "config/version.h"
#include "managers/system_manager.h"
#include "utils/logger.h"

namespace {

SystemManager systemManager;

// How long setup() waits for a host to open the USB serial port.
constexpr unsigned long kSerialWaitForHostMs = 3000;

const char* resetReasonName(esp_reset_reason_t reason) {
    switch (reason) {
        case ESP_RST_POWERON:   return "power-on";
        case ESP_RST_EXT:       return "external pin";
        case ESP_RST_SW:        return "software";
        case ESP_RST_PANIC:     return "PANIC (crash)";
        case ESP_RST_INT_WDT:   return "interrupt watchdog";
        case ESP_RST_TASK_WDT:  return "task watchdog";
        case ESP_RST_WDT:       return "other watchdog";
        case ESP_RST_DEEPSLEEP: return "deep sleep wake";
        case ESP_RST_BROWNOUT:  return "BROWNOUT (power dip)";
        case ESP_RST_SDIO:      return "SDIO";
        default:                return "unknown";
    }
}

void logBootBanner() {
    LOGI("BOOT", "==============================================");
    LOGI("BOOT", "%s %s v%s", config::kProjectName, config::kFirmwareName, config::kFirmwareVersion);
    LOGI("BOOT", "target: %s, built %s %s", config::kFirmwareTarget, __DATE__, __TIME__);
    LOGI("BOOT", "==============================================");

    const esp_reset_reason_t reason = esp_reset_reason();
    if (reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT ||
        reason == ESP_RST_WDT || reason == ESP_RST_BROWNOUT) {
        LOGW("BOOT", "reset reason: %s", resetReasonName(reason));
    } else {
        LOGI("BOOT", "reset reason: %s (%d)", resetReasonName(reason), static_cast<int>(reason));
    }

    LOGI("BOOT", "chip: %s rev %d, %d cores, CPU %lu MHz",
         ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores(),
         static_cast<unsigned long>(ESP.getCpuFreqMHz()));
    LOGI("BOOT", "flash: %lu KB, heap free: %lu B, PSRAM: %lu KB",
         static_cast<unsigned long>(ESP.getFlashChipSize() / 1024UL),
         static_cast<unsigned long>(ESP.getFreeHeap()),
         static_cast<unsigned long>(ESP.getPsramSize() / 1024UL));
}

}  // namespace

void setup() {
    logger::begin(config::kSerialBaudRate, kSerialWaitForHostMs);
    logBootBanner();
    systemManager.begin();
}

void loop() {
    systemManager.update();
}
