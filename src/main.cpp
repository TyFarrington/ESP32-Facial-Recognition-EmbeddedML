#include <Arduino.h>
#include "camera.h"
#include "camera_stream.h"
#include <esp_camera.h>

// Edge Impulse includes
#include "edge-impulse-sdk/classifier/ei_run_classifier.h"
#include "model-parameters/model_metadata.h"

// LED pins
#define LED_RED   3
#define LED_GREEN 2

// Global objects
CameraStream cameraStream;

// Face detection statistics
unsigned long totalDetections = 0;
unsigned long faceDetections = 0;

void setLED(bool faceDetected) {
    digitalWrite(LED_GREEN, faceDetected ? HIGH : LOW);
    digitalWrite(LED_RED, faceDetected ? LOW : HIGH);
}

void setup() {
    Serial.begin(115200);
    delay(2000);
    
    Serial.println("\n=================================");
    Serial.println("ESP32-S3 Face Detection System");
    Serial.println("=================================\n");
    
    // Initialize LEDs
    pinMode(LED_RED, OUTPUT);
    pinMode(LED_GREEN, OUTPUT);
    setLED(false);
    
    // Initialize camera
    Serial.println("Initializing camera...");
    if (!init_camera()) {
        Serial.println("ERROR: Camera initialization failed!");
        while (1) {
            delay(1000);
            Serial.println("Camera failed - check connections");
        }
    }
    Serial.println("Camera initialized successfully");
    
    // Start WiFi Access Point and web server
    Serial.println("\nStarting WiFi Access Point...");
    if (cameraStream.begin("ESP32-FaceDetection", "network123")) {
        Serial.println("Access Point started");
        Serial.print("  Network: ESP32-FaceDetection\n");
        Serial.print("  Password: network123\n");
        Serial.print("  IP: ");
        Serial.println(cameraStream.getIPAddress());
        Serial.println("\nConnect to 'ESP32-FaceDetection' network");
        Serial.println("Password: network123");
        Serial.print("Then open: http://");
        Serial.println(cameraStream.getIPAddress());
    } else {
        Serial.println("WARNING: Access Point failed - continuing without streaming");
    }
    
    Serial.println("\n=================================");
    Serial.println("System Ready!");
    Serial.println("=================================\n");
    Serial.println("Starting face detection loop...\n");
}

void loop() {
    // handle web requests
    cameraStream.update();
    
    // grab a frame from the camera
    camera_fb_t *fb = capture_frame();
    if (!fb) {
        Serial.println("ERROR: Camera capture failed");
        delay(100);
        return;
    }
    
    // convert RGB565 camera data to RGB for Edge Impulse
    ei::signal_t signal;
    signal.total_length = EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT * 3;  // 3 channels for RGB
    
    signal.get_data = [&](size_t offset, size_t length, float *out_ptr) {
        // RGB565 format: 2 bytes per pixel (R5 G6 B5)
        // Edge Impulse expects RGB channels interleaved: R, G, B, R, G, B...
        size_t pixel_count = length / 3;  // 3 channels per pixel
        
        for (size_t i = 0; i < pixel_count; i++) {
            size_t pixel_idx = (offset / 3) + i;
            if (pixel_idx >= (EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT)) {
                break;
            }
            
            // read RGB565 pixel (2 bytes, little endian)
            uint16_t pixel = ((uint16_t)fb->buf[pixel_idx * 2 + 1] << 8) | fb->buf[pixel_idx * 2];
            
            // extract RGB from RGB565 (5 bits R, 6 bits G, 5 bits B)
            uint8_t r = ((pixel >> 11) & 0x1F) << 3;  // 5 bits -> 8 bits
            uint8_t g = ((pixel >> 5) & 0x3F) << 2;   // 6 bits -> 8 bits
            uint8_t b = (pixel & 0x1F) << 3;          // 5 bits -> 8 bits
            
            // normalize to 0.0-1.0 and set RGB channels
            out_ptr[i * 3] = r / 255.0f;     // R channel
            out_ptr[i * 3 + 1] = g / 255.0f; // G channel
            out_ptr[i * 3 + 2] = b / 255.0f; // B channel
        }
        return 0;
    };
    
    // run the model
    ei_impulse_result_t result;
    EI_IMPULSE_ERROR rc = run_classifier(&signal, &result, false);
    
    // give the frame buffer back
    esp_camera_fb_return(fb);
    
    if (rc != EI_IMPULSE_OK) {
        Serial.printf("ERROR: Inference failed with code %d\n", rc);
        delay(100);
        return;
    }
    
    // get the confidence scores
    float faceConfidence = result.classification[0].value;
    float noFaceConfidence = result.classification[1].value;
    
    // 70% threshold seems to work well
    bool faceDetected = faceConfidence > 0.7f;
    
    // keep track of stats
    totalDetections++;
    if (faceDetected) {
        faceDetections++;
    }
    
    // update the LEDs
    setLED(faceDetected);
    
    // send status to web interface if it's running
    if (cameraStream.isActive()) {
        cameraStream.updateStatus(faceDetected, faceConfidence, noFaceConfidence);
    }
    
    // print to serial
    Serial.printf("[Detection #%lu] ", totalDetections);
    if (faceDetected) {
        Serial.print("FACE DETECTED ");
    } else {
        Serial.print("No Face ");
    }
    Serial.printf("(Face: %.2f%%, No Face: %.2f%%)", 
                  faceConfidence * 100.0f, 
                  noFaceConfidence * 100.0f);
    Serial.printf(" | Success Rate: %.1f%%\n", 
                  (faceDetections * 100.0f) / totalDetections);
    
    // don't run too fast
    delay(200);
}
