// Copyright (c) 2023 Oleg Kalachev <okalachev@gmail.com>
// Repository: https://github.com/okalachev/flix

// Implementation of command line interface

#include "pid.h"
#include "vector.h"
#include "util.h"
#include "filter.h"

extern const int RAW, ACRO, STAB, AUTO;
extern const int FILL, BLINK, RAINBOW;
extern float t, dt, loopRate, controlTime;
extern uint16_t channels[16];
extern int mode;
extern bool armed;
extern LowPassFilter<Vector> gyroBiasFilter;
extern float voltage;
extern bool mavlinkSerial;

const char* help =
" _______  __       __  ___   ___\n"
"|   ____||  |     |  | \\  \\ /  /\n"
"|  |__   |  |     |  |  \\  V  /\n"
"|   __|  |  |     |  |   >   <\n"
"|  |     |  `----.|  |  /  .  \\\n"
"|__|     |_______||__| /__/ \\__\\\n\n"
"(C) Oleg Kalachev\n"
"https://github.com/okalachev/flix\n\n"
"Commands:\n\n"
"help - show help\n"
"p - show all parameters\n"
"p <str> - show parameters starting with str\n"
"p <name> <value> - set parameter\n"
"preset - reset parameters\n"
"time - show time info\n"
"imu - show IMU data\n"
"ca - calibrate accel\n"
"st - show state estimation\n"
"arm - arm the drone\n"
"disarm - disarm the drone\n"
"raw/stab/acro/auto - set mode\n"
"rc - show RC data\n"
"cr - calibrate RC\n"
"pw - show power info\n"
"wifi - show Wi-Fi info\n"
"wifi ap/sta/espnow/off - set Wi-Fi mode\n"
"ap <ssid> <password> - configure Wi-Fi access point\n"
"sta <ssid> <password> - configure Wi-Fi client mode\n"
"espnow <channel> <mac> [<key>] - configure ESP-NOW\n"
"mot - show motor output\n"
"mfr/mfl/mrr/mrl [<thrust>] - test motor (remove props)\n"
"led off/fill/blink/rainbow/<number> [<r> <g> <b>] - set LED\n"
"cam - show camera info\n"
"log [header] - show log info or header\n"
"log reset - reset log\n"
"log expose <name> - expose log value to telemetry\n"
"l <str> - show logging values\n"
"sys - show system info\n"
"reset - reset drone's state\n"
"reboot - reboot the drone\n";

void setupConsole() {
	Serial.begin(921600);
#if SOC_USB_SERIAL_JTAG_SUPPORTED
	Serial.setTxTimeoutMs(1); // never block on usb write
#endif
}

void print(const char* format, ...) {
	char *buf = new char[3000];
	va_list args;
	va_start(args, format);
	vsnprintf(buf, 3000, format, args);
	va_end(args);
	Serial.print(buf);
	mavlinkPrint(buf);
	delete[] buf;
}

void pause(float duration) {
	float start = t;
	while (t - start < duration) {
		step();
		loopConsole();
		loopMavlink();
		delay(50);
	}
}

void doCommand(String str, bool echo = false) {
	// parse command
	String arg[5];
	split(str, arg);
	String command = arg[0];
	if (command.isEmpty()) return;

	// echo command
	if (echo) {
		print("> %s\n", str.c_str());
	}

	command.toLowerCase();

	// execute command
	if (command == "help") {
		printHelp();
	} else if (command == "p" && arg[2] == "") {
		printParameters(arg[1].c_str());
	} else if (command == "p") {
		bool success = setParameter(arg[1].c_str(), arg[2].toFloat());
		if (success) {
			arg[1].toUpperCase();
			print("%s = %g\n", arg[1].c_str(), getParameter(arg[1].c_str()));
		} else {
			print("Cannot set parameter: %s\n", arg[1].c_str());
		}
	} else if (command == "preset") {
		resetParameters();
	} else if (command == "time") {
		print("Time: %f\n", t);
		print("Loop rate: %.0f\n", loopRate);
		print("dt: %f\n", dt);
	} else if (command == "imu") {
		printIMUInfo();
		printIMUCalibration();
		print("landed: %d\n", landed);
	} else if (command == "st") {
		print("rates: %g %g %g\n", rates.x, rates.y, rates.z);
		print("attitude: %g %g %g %g\n", attitude.w, attitude.x, attitude.y, attitude.z);
		print("roll: %g° pitch: %g° yaw: %g°\n", degrees(attitude.getRoll()), degrees(attitude.getPitch()), degrees(attitude.getYaw()));
		print("landed: %d\n", landed);
	} else if (command == "arm") {
		armed = true;
	} else if (command == "disarm") {
		armed = false;
	} else if (command == "raw") {
		mode = RAW;
	} else if (command == "stab") {
		mode = STAB;
	} else if (command == "acro") {
		mode = ACRO;
	} else if (command == "auto") {
		mode = AUTO;
	} else if (command == "rc") {
		print("channels: ");
		for (int i = 0; i < 16; i++) {
			print("%u ", channels[i]);
		}
		print("\nroll: %g pitch: %g yaw: %g throttle: %g mode: %g\n",
			controlRoll, controlPitch, controlYaw, controlThrottle, controlMode);
		print("time: %.1f\n", controlTime);
		print("mode: %s\n", getModeName());
		print("armed: %d\n", armed);
	} else if (command == "pw") {
		print("Voltage: %.1f V\n", voltage);
	} else if (command == "wifi" && arg[1] == "") {
		printWiFiInfo();
	} else if (command == "wifi") {
		setWiFiMode(arg[1]);
	} else if (command == "ap") {
		configWiFi(W_AP, arg[1].c_str(), arg[2].c_str());
	} else if (command == "sta") {
		configWiFi(W_STA, arg[1].c_str(), arg[2].c_str());
	} else if (command == "espnow") {
		espnowChannel = arg[1].toInt();
		configWiFi(W_ESPNOW, arg[2].c_str(), arg[3].c_str());
	} else if (command == "mot") {
		print("front-right %g front-left %g rear-right %g rear-left %g\n",
			motors[MOT_FR], motors[MOT_FL], motors[MOT_RR], motors[MOT_RL]);
	} else if (command == "log" && arg[1] == "") {
		printLogInfo();
	} else if (command == "log" && arg[1] == "header") {
		printLogHeader();
	} else if (command == "log" && arg[1] == "reset") {
		resetLog();
	} else if (command == "log" && arg[1] == "expose" && arg[2] != "") {
		exposeLogValue(arg[2].c_str());
	} else if (command == "l") {
		printLogValues(arg[1].c_str());
	} else if (command == "cr") {
		calibrateRC();
	} else if (command == "ca") {
		calibrateAccel();
	} else if (command == "mfr") {
		testMotor(MOT_FR, arg[1].isEmpty() ? 0.2 : arg[1].toFloat());
	} else if (command == "mfl") {
		testMotor(MOT_FL, arg[1].isEmpty() ? 0.2 : arg[1].toFloat());
	} else if (command == "mrr") {
		testMotor(MOT_RR, arg[1].isEmpty() ? 0.2 : arg[1].toFloat());
	} else if (command == "mrl") {
		testMotor(MOT_RL, arg[1].isEmpty() ? 0.2 : arg[1].toFloat());
	} else if (command == "led") {
		// parse effect
		int effect;
		if (arg[1] == "off" || arg[1] == "fill") effect = FILL;
		else if (arg[1] == "blink") effect = BLINK;
		else if (arg[1] == "rainbow") effect = RAINBOW;
		else effect = arg[1].toInt();
		// parse color
		int r = arg[2].length() > 0 ? arg[2].toInt() : 255; // use white by default
		int g = arg[3].length() > 0 ? arg[3].toInt() : 255;
		int b = arg[4].length() > 0 ? arg[4].toInt() : 255;
		if (arg[1] == "off") r = g = b = 0;
		startEffect(effect, r, g, b);
	} else if (command == "cam") {
		printCameraInfo();
	} else if (command == "sys") {
#ifdef ESP32
		print("Chip: %s\n", ESP.getChipModel());
		print("Temperature: %.1f °C\n", temperatureRead());
		print("Total RAM: %d KB\n", ESP.getHeapSize() / 1024);
		print("Free heap: %d KB\n", ESP.getFreeHeap() / 1024);
		print("PSRAM: %d KB\n", ESP.getPsramSize() / 1024);
		print("Free PSRAM: %d KB\n", ESP.getFreePsram() / 1024);
		print("Reset reason: %d\n", esp_reset_reason());
		print("Version: %s\n", STRINGIFY(VERSION));
		print("Core version: %s\n", ESP.getCoreVersion());
		print("Build date: " __DATE__ " " __TIME__ "\n");
		// Print tasks table
		print("Num  Task                MinSt  Prio  Core  CPU%%\n");
		int taskCount = uxTaskGetNumberOfTasks();
		TaskStatus_t *systemState = new TaskStatus_t[taskCount];
		uint32_t totalRunTime;
		uxTaskGetSystemState(systemState, taskCount, &totalRunTime);
		for (int i = 0; i < taskCount; i++) {
			String core = systemState[i].xCoreID == tskNO_AFFINITY ? "*" : String(systemState[i].xCoreID);
			int cpuPercentage = systemState[i].ulRunTimeCounter / (totalRunTime / 100);
			print("%-5d%-20s%-7d%-6d%-6s%d\n",systemState[i].xTaskNumber, systemState[i].pcTaskName,
				systemState[i].usStackHighWaterMark, systemState[i].uxCurrentPriority, core.c_str(), cpuPercentage);
		}
		delete[] systemState;
#endif
	} else if (command == "reset") {
		attitude = Quaternion();
		gyroBiasFilter.reset();
	} else if (command == "reboot") {
		ESP.restart();
	} else {
		print("Invalid command: %s\n", command.c_str());
	}
}

void loopConsole() {
	static String input;

	while (Serial.available()) {
		char c = Serial.read();
		if (c == '\n' || c == '\r') {
			doCommand(input);
			input.clear();
		} else {
			input += c;
		}
	}
}

void printHelp() {
	print("%s\n", help);
}
