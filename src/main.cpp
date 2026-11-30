#include <Arduino.h>

#include "managers/system_manager.h"

namespace {
SystemManager systemManager;
}  // namespace

void setup() {
    systemManager.begin();
}

void loop() {
    systemManager.update();
}
