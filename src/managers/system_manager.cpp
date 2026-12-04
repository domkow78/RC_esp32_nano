#include "system_manager.h"

#include <cstdio>

#include "../config/constants.h"
#include "../config/pins.h"
#include "../utils/logger.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <Arduino.h>
#endif

namespace {

// Interval of the periodic status line in the serial log.
constexpr unsigned long kStatusLogPeriodMs = 5000;

unsigned long nowMs() {
#if defined(ARDUINO_ARCH_ESP32)
	return millis();
#else
	return 0;
#endif
}

unsigned long nowUs() {
#if defined(ARDUINO_ARCH_ESP32)
	return micros();
#else
	return 0;
#endif
}

void sleepMs(unsigned long durationMs) {
#if defined(ARDUINO_ARCH_ESP32)
	delay(durationMs);  // yields the CPU to other FreeRTOS tasks (Wi-Fi, web server)
#else
	(void)durationMs;
#endif
}

const char* onOff(bool value) {
	return value ? "ON" : "OFF";
}

}  // namespace

void SystemManager::begin() {
	if (started_) {
		return;
	}

	const unsigned long startMs = nowMs();

	LOGI("SYS", "startup phase: Core");
	startupPhase_ = StartupPhase::Core;
	initializeCore();

	LOGI("SYS", "startup phase: Services");
	startupPhase_ = StartupPhase::Services;
	initializeServices();

	LOGI("SYS", "startup phase: Application");
	startupPhase_ = StartupPhase::Application;
	initializeApplication();

	startupPhase_ = StartupPhase::Running;
	started_ = true;
	lastStatusLogMs_ = nowMs();
	nextTickMs_ = lastStatusLogMs_;
	LOGI("SYS", "startup complete in %lu ms, mode=%s, control loop period %lu ms",
		lastStatusLogMs_ - startMs, operatingModeName(vehicleState_.mode),
		config::kControlLoopPeriodMs);
}

void SystemManager::update() {
	if (!started_) {
		return;
	}

	// Fixed-rate control loop: one tick every kControlLoopPeriodMs.
	// Time-based logic (radio heartbeat timeout, telemetry rate) counts ticks
	// and relies on this period being real.
	const long waitMs = static_cast<long>(nextTickMs_ - nowMs());
	if (waitMs > 0) {
		sleepMs(static_cast<unsigned long>(waitMs));
	}

	nextTickMs_ += config::kControlLoopPeriodMs;
	if (static_cast<long>(nowMs() - nextTickMs_) >= 0) {
		// A whole period was missed: count it and re-synchronise instead of
		// running a burst of catch-up ticks.
		++tickOverrunCount_;
		nextTickMs_ = nowMs() + config::kControlLoopPeriodMs;
	}

	const unsigned long tickStartUs = nowUs();
	++updateCount_;

	runCoreTick();
	runServicesTick();
	runApplicationTick();
	logStateChanges();

	const unsigned long tickDurationUs = nowUs() - tickStartUs;
	if (tickDurationUs > maxTickDurationUs_) {
		maxTickDurationUs_ = tickDurationUs;
	}

	logPeriodicStatus();
}

bool SystemManager::isStarted() const {
	return started_;
}

SystemManager::StartupPhase SystemManager::startupPhase() const {
	return startupPhase_;
}

unsigned long SystemManager::updateCount() const {
	return updateCount_;
}

const VehicleState& SystemManager::vehicleState() const {
	return vehicleState_;
}

void SystemManager::initializeCore() {
	vehicleState_.mode = OperatingMode::Init;
	vehicleState_.systemErrorCode = 0;
	vehicleState_.logCount = 1;
	std::snprintf(vehicleState_.lastLog, sizeof(vehicleState_.lastLog), "INIT");
	lastLoggedMode_ = vehicleState_.mode;
	lastLoggedFailsafe_ = vehicleState_.failsafeActive;
	lastLoggedErrorCode_ = vehicleState_.systemErrorCode;
	LOGI("SYS", "mode: %s", operatingModeName(vehicleState_.mode));
}

void SystemManager::initializeServices() {
	radioService_.begin();
	lastLoggedLinkAlive_ = radioService_.linkAlive();
	lastLoggedHeartbeatTimeout_ = radioService_.heartbeatTimedOut();
	LOGW("RADIO", "nRF24 driver is a stub (loopback, no RF24 hardware access)");
	LOGI("RADIO", "radio service started, link=%s", onOff(lastLoggedLinkAlive_));

	wifiManager_.begin();
	lastLoggedStationCount_ = wifiManager_.stationCount();

	webSocketPublisher_.begin();
	apiService_.begin(&webSocketPublisher_);
}

void SystemManager::initializeApplication() {
	vehicleState_.mode = OperatingMode::Ready;
	lastLoggedMode_ = vehicleState_.mode;
	LOGI("SYS", "mode: Init -> Ready");

	missionController_.begin();
	driveController_.begin();
	lastLoggedEscArmed_ = driveController_.escArmed();
	LOGI("DRIVE", "ESC/servo PWM started (ESC on D%d, servo on D%d), ESC arming...",
		config::kPinEscPwm, config::kPinServoPwm);
}

void SystemManager::runCoreTick() {
}

void SystemManager::runServicesTick() {
	radioService_.update();
	wifiManager_.update();
}

void SystemManager::runApplicationTick() {
	syncVehicleStateFromRadio();
	updateOperatingMode();
	missionController_.update(vehicleState_);
	driveController_.update(vehicleState_);
	syncVehicleStateFromDrive();
	syncVehicleStateFromWifi();
	updateDiagnostics();
	radioService_.setTelemetryData(vehicleState_);
	apiService_.publishTelemetry(vehicleState_);
}

void SystemManager::syncVehicleStateFromRadio() {
	vehicleState_.radio = radioService_.latestPacket();
	vehicleState_.failsafeActive = radioService_.failsafeActive();
}

void SystemManager::syncVehicleStateFromDrive() {
	vehicleState_.escAppliedThrottle = driveController_.appliedThrottle();
	vehicleState_.servoAppliedSteering = driveController_.appliedSteering();
	vehicleState_.escBrakeActive = driveController_.brakeActive();
	vehicleState_.escArmed = driveController_.escArmed();
	vehicleState_.webSocketServerActive = webSocketPublisher_.serverActive();
}

void SystemManager::syncVehicleStateFromWifi() {
	vehicleState_.wifiApActive = wifiManager_.apActive();
	vehicleState_.wifiStationCount = wifiManager_.stationCount();
}

void SystemManager::updateOperatingMode() {
	if (vehicleState_.failsafeActive || vehicleState_.radio.emergencyStop) {
		vehicleState_.mode = OperatingMode::SafeStop;
		return;
	}

	if (vehicleState_.mode == OperatingMode::Boot ||
		vehicleState_.mode == OperatingMode::Init ||
		vehicleState_.mode == OperatingMode::Ready ||
		vehicleState_.mode == OperatingMode::SafeStop) {
		vehicleState_.mode = OperatingMode::Manual;
	}
}

void SystemManager::updateDiagnostics() {
	unsigned char errorCode = 0;

	if (vehicleState_.failsafeActive) {
		errorCode = 2;
	} else if (vehicleState_.radio.heartbeatErrorCode != 0U) {
		errorCode = vehicleState_.radio.heartbeatErrorCode;
	} else if (vehicleState_.radio.statusCode ==
			   static_cast<unsigned char>(protocol::StatusCode::Failsafe)) {
		// STATUS carries a state, not an error code: only Failsafe is an error.
		errorCode = 2;
	}

	vehicleState_.systemErrorCode = errorCode;

	const bool modeChanged = vehicleState_.mode != lastLoggedMode_;
	const bool failsafeChanged = vehicleState_.failsafeActive != lastLoggedFailsafe_;
	const bool errorChanged = vehicleState_.systemErrorCode != lastLoggedErrorCode_;

	if (!modeChanged && !failsafeChanged && !errorChanged) {
		return;
	}

	if (modeChanged) {
		if (vehicleState_.mode == OperatingMode::SafeStop) {
			LOGW("SYS", "mode: %s -> %s",
				operatingModeName(lastLoggedMode_), operatingModeName(vehicleState_.mode));
		} else {
			LOGI("SYS", "mode: %s -> %s",
				operatingModeName(lastLoggedMode_), operatingModeName(vehicleState_.mode));
		}
	}
	if (failsafeChanged) {
		if (vehicleState_.failsafeActive) {
			LOGW("SYS", "FAILSAFE ACTIVATED");
		} else {
			LOGI("SYS", "failsafe cleared");
		}
	}
	if (errorChanged) {
		if (vehicleState_.systemErrorCode != 0U) {
			LOGE("SYS", "error code: %u -> %u",
				static_cast<unsigned int>(lastLoggedErrorCode_),
				static_cast<unsigned int>(vehicleState_.systemErrorCode));
		} else {
			LOGI("SYS", "error code cleared (was %u)",
				static_cast<unsigned int>(lastLoggedErrorCode_));
		}
	}

	vehicleState_.logCount += 1;
	std::snprintf(
		vehicleState_.lastLog,
		sizeof(vehicleState_.lastLog),
		"mode=%d failsafe=%d err=%u",
		static_cast<int>(vehicleState_.mode),
		vehicleState_.failsafeActive ? 1 : 0,
		static_cast<unsigned int>(vehicleState_.systemErrorCode));

	lastLoggedMode_ = vehicleState_.mode;
	lastLoggedFailsafe_ = vehicleState_.failsafeActive;
	lastLoggedErrorCode_ = vehicleState_.systemErrorCode;
}
void SystemManager::logStateChanges() {
	const bool linkAlive = radioService_.linkAlive();
	if (linkAlive != lastLoggedLinkAlive_) {
		if (linkAlive) {
			LOGI("RADIO", "link UP");
		} else {
			LOGW("RADIO", "link DOWN");
		}
		lastLoggedLinkAlive_ = linkAlive;
	}

	const bool heartbeatTimeout = radioService_.heartbeatTimedOut();
	if (heartbeatTimeout != lastLoggedHeartbeatTimeout_) {
		if (heartbeatTimeout) {
			LOGW("RADIO", "heartbeat TIMEOUT");
		} else {
			LOGI("RADIO", "heartbeat restored");
		}
		lastLoggedHeartbeatTimeout_ = heartbeatTimeout;
	}

	if (vehicleState_.escArmed != lastLoggedEscArmed_) {
		if (vehicleState_.escArmed) {
			LOGI("DRIVE", "ESC armed");
		} else {
			LOGW("DRIVE", "ESC disarmed");
		}
		lastLoggedEscArmed_ = vehicleState_.escArmed;
	}

	if (vehicleState_.wifiStationCount != lastLoggedStationCount_) {
		if (vehicleState_.wifiStationCount > lastLoggedStationCount_) {
			LOGI("WIFI", "client connected, clients=%d", vehicleState_.wifiStationCount);
		} else {
			LOGI("WIFI", "client disconnected, clients=%d", vehicleState_.wifiStationCount);
		}
		lastLoggedStationCount_ = vehicleState_.wifiStationCount;
	}
}

void SystemManager::logPeriodicStatus() {
	const unsigned long now = nowMs();
	const unsigned long elapsedMs = now - lastStatusLogMs_;
	if (elapsedMs < kStatusLogPeriodMs) {
		return;
	}

	const unsigned long loops = updateCount_ - updateCountAtLastStatus_;
	const unsigned long loopsPerSecond = (loops * 1000UL) / elapsedMs;

#if defined(ARDUINO_ARCH_ESP32)
	const unsigned long freeHeap = ESP.getFreeHeap();
	const unsigned long minFreeHeap = ESP.getMinFreeHeap();
#else
	const unsigned long freeHeap = 0;
	const unsigned long minFreeHeap = 0;
#endif

	LOGI("STAT",
		"mode=%s failsafe=%s err=%u | radio link=%s | ESC armed=%s thr=%d brake=%s steer=%d | "
		"wifi=%s clients=%d | loop=%lu/s max=%luus overruns=%lu | heap=%lu (min %lu)",
		operatingModeName(vehicleState_.mode),
		onOff(vehicleState_.failsafeActive),
		static_cast<unsigned int>(vehicleState_.systemErrorCode),
		onOff(radioService_.linkAlive()),
		onOff(vehicleState_.escArmed),
		vehicleState_.escAppliedThrottle,
		onOff(vehicleState_.escBrakeActive),
		vehicleState_.servoAppliedSteering,
		onOff(vehicleState_.wifiApActive),
		vehicleState_.wifiStationCount,
		loopsPerSecond,
		maxTickDurationUs_,
		tickOverrunCount_,
		freeHeap,
		minFreeHeap);

	maxTickDurationUs_ = 0;
	lastStatusLogMs_ = now;
	updateCountAtLastStatus_ = updateCount_;
}
