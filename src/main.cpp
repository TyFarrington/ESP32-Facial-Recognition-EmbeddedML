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
    
    pinMode(LED_RED, OUTPUT);
    pinMode(LED_GREEN, OUTPUT);
    setLED(false);
    
    Serial.println("Initializing camera...");
    if (!init_camera()) {
        Serial.println("ERROR: Camera initialization failed!");
        while (1) {
            delay(1000);
            Serial.println("Camera failed - check connections");
        }
    }
    Serial.println("Camera initialized successfully");
    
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
    cameraStream.update();
    
    camera_fb_t *fb = capture_frame();
    if (!fb) {
        Serial.println("ERROR: Camera capture failed");
        delay(100);
        return;
    }
    
    // Convert camera frame to model input format
    // Camera captures at 240x240, we downsample to 96x96 for the model
    const int src_width = 240;
    const int src_height = 240;
    const int dst_width = EI_CLASSIFIER_INPUT_WIDTH;
    const int dst_height = EI_CLASSIFIER_INPUT_HEIGHT;
    
    ei::signal_t signal;
    signal.total_length = dst_width * dst_height * 3;
    
    signal.get_data = [&](size_t offset, size_t length, float *out_ptr) {
        size_t pixel_count = length / 3;
        
        for (size_t i = 0; i < pixel_count; i++) {
            size_t dst_pixel_idx = (offset / 3) + i;
            if (dst_pixel_idx >= (dst_width * dst_height)) {
                break;
            }
            
            // Find position in 96x96 output
            int dst_x = dst_pixel_idx % dst_width;
            int dst_y = dst_pixel_idx / dst_width;
            
            // Map to corresponding pixel in 240x240 source
            int src_x = (dst_x * src_width) / dst_width;
            int src_y = (dst_y * src_height) / dst_height;
            size_t src_pixel_idx = src_y * src_width + src_x;
            
            // Read RGB565 pixel - try little endian (ESP32 camera typically uses little endian)
            uint16_t pixel = ((uint16_t)fb->buf[src_pixel_idx * 2 + 1] << 8) | fb->buf[src_pixel_idx * 2];
            
            // Extract RGB values from RGB565 format
            uint8_t r = ((pixel >> 11) & 0x1F) << 3;
            uint8_t g = ((pixel >> 5) & 0x3F) << 2;
            uint8_t b = (pixel & 0x1F) << 3;
            
            // Try RGB order (Edge Impulse typically uses RGB)
            out_ptr[i * 3] = r / 255.0f;
            out_ptr[i * 3 + 1] = g / 255.0f;
            out_ptr[i * 3 + 2] = b / 255.0f;
        }
        return 0;
    };
    
    // Debug output every 50 detections
    if (totalDetections % 50 == 0) {
        size_t center_idx = (120 * 240 + 120) * 2;
        // Try both byte orders
        uint16_t pixel_be = ((uint16_t)fb->buf[center_idx] << 8) | fb->buf[center_idx + 1];
        uint16_t pixel_le = ((uint16_t)fb->buf[center_idx + 1] << 8) | fb->buf[center_idx];
        uint8_t r_be = ((pixel_be >> 11) & 0x1F) << 3;
        uint8_t g_be = ((pixel_be >> 5) & 0x3F) << 2;
        uint8_t b_be = (pixel_be & 0x1F) << 3;
        uint8_t r_le = ((pixel_le >> 11) & 0x1F) << 3;
        uint8_t g_le = ((pixel_le >> 5) & 0x3F) << 2;
        uint8_t b_le = (pixel_le & 0x1F) << 3;
        Serial.printf("DEBUG [Det #%lu]: BE=0x%04X (R=%d,G=%d,B=%d) LE=0x%04X (R=%d,G=%d,B=%d)\n", 
                      totalDetections, pixel_be, r_be, g_be, b_be, pixel_le, r_le, g_le, b_le);
    }
    
    // Run the model
    ei_impulse_result_t result;
    EI_IMPULSE_ERROR rc = run_classifier(&signal, &result, false);
    
    esp_camera_fb_return(fb);
    
    if (rc != EI_IMPULSE_OK) {
        Serial.printf("ERROR: Inference failed with code %d\n", rc);
        delay(100);
        return;
    }
    
    // Get confidence scores
    float faceConfidence = result.classification[0].value;
    float noFaceConfidence = result.classification[1].value;
    
    if (totalDetections % 50 == 0) {
        Serial.printf("DEBUG [Det #%lu]: Face=%.4f, NoFace=%.4f\n", 
                      totalDetections, faceConfidence, noFaceConfidence);
    }
    
    // Check if face is detected (50% threshold)
    bool faceDetected = faceConfidence > 0.5f;
    
    totalDetections++;
    if (faceDetected) {
        faceDetections++;
    }
    
    setLED(faceDetected);
    
    if (cameraStream.isActive()) {
        cameraStream.updateStatus(faceDetected, faceConfidence, noFaceConfidence);
    }
    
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
    
    delay(200);
}
