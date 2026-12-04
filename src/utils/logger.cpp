#include "logger.h"

#include <cstdarg>
#include <cstdio>

#if defined(ARDUINO_ARCH_ESP32)
#include <Arduino.h>
#endif

namespace logger {

namespace {

char levelLetter(Level level) {
    switch (level) {
        case Level::Debug: return 'D';
        case Level::Info:  return 'I';
        case Level::Warn:  return 'W';
        case Level::Error: return 'E';
    }
    return '?';
}

}  // namespace

void begin(unsigned long baudRate, unsigned long waitForHostMs) {
#if defined(ARDUINO_ARCH_ESP32)
    Serial.begin(baudRate);
    const unsigned long startMs = millis();
    while (!Serial && (millis() - startMs) < waitForHostMs) {
        delay(10);
    }
#else
    (void)baudRate;
    (void)waitForHostMs;
#endif
}

void log(Level level, const char* tag, const char* format, ...) {
#if defined(ARDUINO_ARCH_ESP32)
    char message[192];
    va_list args;
    va_start(args, format);
    std::vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    const unsigned long nowMs = millis();
    Serial.printf("[%6lu.%03lu] %c %-5s: %s\r\n",
                  nowMs / 1000UL,
                  nowMs % 1000UL,
                  levelLetter(level),
                  tag,
                  message);
#else
    (void)level;
    (void)tag;
    (void)format;
#endif
}

}  // namespace logger
