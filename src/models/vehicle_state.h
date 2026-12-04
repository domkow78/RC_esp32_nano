#pragma once

#include "battery_state.h"
#include "configuration.h"
#include "imu_data.h"
#include "lidar_data.h"
#include "radio_packet.h"

enum class OperatingMode {
	Boot,
	Init,
	Ready,
	Manual,
	SemiAuto,
	Auto,
	Error,
	SafeStop
};

inline const char* operatingModeName(OperatingMode mode) {
	switch (mode) {
		case OperatingMode::Boot:     return "Boot";
		case OperatingMode::Init:     return "Init";
		case OperatingMode::Ready:    return "Ready";
		case OperatingMode::Manual:   return "Manual";
		case OperatingMode::SemiAuto: return "SemiAuto";
		case OperatingMode::Auto:     return "Auto";
		case OperatingMode::Error:    return "Error";
		case OperatingMode::SafeStop: return "SafeStop";
	}
	return "?";
}

struct VehicleState {
	BatteryState battery;
	Configuration configuration;
	ImuData imu;
	LidarData lidar;
	RadioPacket radio;
	int driveThrottleCommand = 0;
	int driveSteeringCommand = 0;
	bool driveBrakeCommand = false;
	int escAppliedThrottle = 0;
	int servoAppliedSteering = 0;
	bool escBrakeActive = false;
	bool escArmed = false;
	bool wifiApActive = false;
	int wifiStationCount = 0;
	bool webSocketServerActive = false;
	unsigned char systemErrorCode = 0;
	unsigned long logCount = 0;
	char lastLog[96] = "BOOT";
	OperatingMode mode = OperatingMode::Boot;
	bool failsafeActive = false;
};
