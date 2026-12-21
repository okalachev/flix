// Copyright (c) 2023 Oleg Kalachev <okalachev@gmail.com>
// Repository: https://github.com/okalachev/flix

// Camera support

#include "esp_camera.h"
#include "vector.h"
#include "util.h"

extern int wifiMode;
extern const int W_AP;

int cameraMode = -1; // 0 - stream, 1 - vision, -1 - disabled
int cameraResolution = FRAMESIZE_QVGA;
int cameraQuality = 12; // JPEG quality 0-63, 0 is maximum quality

int cameraStatus;

camera_config_t cameraConfig = {
	.xclk_freq_hz = 20000000,
	.ledc_timer = LEDC_TIMER_0,
	.ledc_channel = LEDC_CHANNEL_0,
	.jpeg_quality = cameraQuality,
	.fb_count = 2,
	.fb_location = CAMERA_FB_IN_PSRAM,
	.grab_mode = CAMERA_GRAB_LATEST,
};

float cameraRate = 0;

void setupCamera() {
	if (cameraMode < 0) return;

	print("Setup camera\n");
	psramInit();

	cameraConfig.frame_size = (framesize_t)cameraResolution;
	cameraConfig.pixel_format = cameraMode == 0 ? PIXFORMAT_JPEG : PIXFORMAT_GRAYSCALE; // grayscale for vision mode

	xTaskCreatePinnedToCore(cameraTask, "cameraTask", 8192, NULL, 2, NULL, 0);
}

void cameraTask(void *) {
	cameraStatus = esp_camera_init(&cameraConfig);
	if (cameraStatus != ESP_OK) {
		print("Failed to init camera with error 0x%x\n", cameraStatus);
		vTaskDelete(NULL);
	}

	sensor_t *sensor = esp_camera_sensor_get();

	if (sensor->id.PID == OV3660_PID) {
		sensor->set_vflip(sensor, 1); // flip it back
		sensor->set_brightness(sensor, 1); // up the brightness just a bit
		sensor->set_saturation(sensor, -2); // lower the saturation
	}

	if (cameraMode == 0) {
		// TODO:
	}
}

void printCameraInfo() {
	cameraStatus == ESP_OK ? print("Camera status: OK\n") : print("Camera status: ERROR %d\n", cameraStatus);
}
