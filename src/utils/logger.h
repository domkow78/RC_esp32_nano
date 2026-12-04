#pragma once

// Simple serial logger.
// Output format: [   12.345] I SYS  : message
// On non-Arduino builds every call is a no-op.

namespace logger {

enum class Level {
    Debug,
    Info,
    Warn,
    Error
};

// Starts the serial port and waits up to waitForHostMs for a host to open
// the USB CDC port, so that early boot messages are not lost.
void begin(unsigned long baudRate, unsigned long waitForHostMs);

void log(Level level, const char* tag, const char* format, ...)
    __attribute__((format(printf, 3, 4)));

}  // namespace logger

#define LOGD(tag, ...) ::logger::log(::logger::Level::Debug, tag, __VA_ARGS__)
#define LOGI(tag, ...) ::logger::log(::logger::Level::Info, tag, __VA_ARGS__)
#define LOGW(tag, ...) ::logger::log(::logger::Level::Warn, tag, __VA_ARGS__)
#define LOGE(tag, ...) ::logger::log(::logger::Level::Error, tag, __VA_ARGS__)
