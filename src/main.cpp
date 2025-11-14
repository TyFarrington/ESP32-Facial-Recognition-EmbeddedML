#include <Arduino.h>
#include "esp_camera.h"
#include "camera.h"


// Edge Impulse includes
#include "edge-impulse-sdk/classifier/ei_run_classifier.h"
#include "model-parameters/model_metadata.h"

// ==== USE EXTERNAL LEDs ====
// (built-in RGB LED pins conflict with CAMERA)
#define LED_RED   3
#define LED_GREEN 2

// ==== XIAO ESP32S3 Sense Camera Pins (GC2145) ====
#define CAM_PIN_PWDN    -1
#define CAM_PIN_RESET   -1
#define CAM_PIN_XCLK    10
#define CAM_PIN_SIOD    40
#define CAM_PIN_SIOC    39

#define CAM_PIN_D7      48
#define CAM_PIN_D6      11
#define CAM_PIN_D5      12
#define CAM_PIN_D4      14
#define CAM_PIN_D3      16
#define CAM_PIN_D2      18
#define CAM_PIN_D1      17
#define CAM_PIN_D0      15

#define CAM_PIN_VSYNC   38
#define CAM_PIN_HREF    47
#define CAM_PIN_PCLK    13

bool init_camera() {
    camera_config_t config;
    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer   = LEDC_TIMER_0;
    config.pin_d0       = CAM_PIN_D0;
    config.pin_d1       = CAM_PIN_D1;
    config.pin_d2       = CAM_PIN_D2;
    config.pin_d3       = CAM_PIN_D3;
    config.pin_d4       = CAM_PIN_D4;
    config.pin_d5       = CAM_PIN_D5;
    config.pin_d6       = CAM_PIN_D6;
    config.pin_d7       = CAM_PIN_D7;
    config.pin_xclk     = CAM_PIN_XCLK;
    config.pin_pclk     = CAM_PIN_PCLK;
    config.pin_vsync    = CAM_PIN_VSYNC;
    config.pin_href     = CAM_PIN_HREF;
    config.pin_sccb_sda = CAM_PIN_SIOD;
    config.pin_sccb_scl = CAM_PIN_SIOC;
    config.pin_pwdn     = CAM_PIN_PWDN;
    config.pin_reset    = CAM_PIN_RESET;
    config.xclk_freq_hz = 20000000;
    config.frame_size   = FRAMESIZE_96X96;
    config.pixel_format = PIXFORMAT_GRAYSCALE;
    config.fb_count     = 1;

    if (esp_camera_init(&config) != ESP_OK) {
        Serial.println("Camera init failed!");
        return false;
    }
    return true;
}

void setLED(bool faceDetected) {
    digitalWrite(LED_GREEN, faceDetected ? HIGH : LOW);
    digitalWrite(LED_RED, faceDetected ? LOW : HIGH);
}

void setup() {
    Serial.begin(115200);
    delay(2000);

    pinMode(LED_RED, OUTPUT);
    pinMode(LED_GREEN, OUTPUT);
    setLED(false);

    Serial.println("Init camera...");
    if (!init_camera()) {
        Serial.println("Camera FAILED");
        while (1) delay(1000);
    }
    Serial.println("Camera OK");
}

void loop() {
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
        Serial.println("Capture failed");
        return;
    }

    ei::signal_t signal;
    signal.total_length = EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT;

    signal.get_data = [&](size_t offset, size_t length, float *out_ptr) {
        for (size_t i = 0; i < length; i++) {
            out_ptr[i] = fb->buf[offset + i] / 255.0f;
        }
        return 0;
    };

    ei_impulse_result_t result;
    EI_IMPULSE_ERROR rc = run_classifier(&signal, &result, false);

    esp_camera_fb_return(fb);

    if (rc != EI_IMPULSE_OK) {
        Serial.printf("ERR: %d\n", rc);
        return;
    }

    bool faceDetected = (result.classification[0].value > 0.8f);
    setLED(faceDetected);

    Serial.printf("Face: %.2f | No Face: %.2f\n",
        result.classification[0].value,
        result.classification[1].value
    );

    delay(100);
}
