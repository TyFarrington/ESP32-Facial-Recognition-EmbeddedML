/**
 * ESP32-S3 Face Detection System - Main Application
 * 
 * This file contains the main application logic for face detection using Edge Impulse ML model.
 * It handles camera capture, image preprocessing, model inference, and LED status indication.
 * 
 * ARCHITECTURE:
 * 1. Camera captures frames in RGB565 format (16-bit per pixel)
 * 2. Frames are resized from 240x240 to 96x96 for the model
 * 3. RGB565 pixels are converted to RGB888 format for the model
 * 4. Edge Impulse classifier processes the image
 * 5. Results are displayed via LEDs and web interface
 */

#include <Arduino.h>
#include "camera.h"
#include "camera_stream.h"
#include <esp_camera.h>
#include <Adafruit_NeoPixel.h>

#include "edge-impulse-sdk/classifier/ei_run_classifier.h"
#include "model-parameters/model_metadata.h"

// LED pin definition - RGB LED on GPIO21
#define LED_RGB_PIN 21
#define LED_COUNT 1

// NeoPixel strip object for RGB LED (GRB color order - standard for WS2812B)
Adafruit_NeoPixel strip(LED_COUNT, LED_RGB_PIN, NEO_GRB + NEO_KHZ800);

// Global objects and state
CameraStream cameraStream;              // Web server for frontend streaming
unsigned long totalDetections = 0;     // Total number of detection attempts
unsigned long faceDetections = 0;      // Number of successful face detections
unsigned long lastBlinkTime = 0;        // For flickering yellow LED
bool greenLEDState = false;             // Current state of yellow LED flicker

/**
 * Set LED status based on face detection result
 * Flickers yellow when face detected, OFF when no face
 */
void setLED(bool faceDetected) {
    if (faceDetected) {
        // Flicker yellow LED every 250ms
        unsigned long currentTime = millis();
        if (currentTime - lastBlinkTime >= 250) {
            lastBlinkTime = currentTime;
            greenLEDState = !greenLEDState;  // Toggle state for flickering
            
            if (greenLEDState) {
                // Yellow ON: R=255, G=255, B=0 (red + green = yellow)
                // With GRB order, Color(255, 255, 0) sends G=255, R=255, B=0 = YELLOW
                strip.setPixelColor(0, strip.Color(255, 255, 0));
            } else {
                // Yellow OFF: All channels OFF
                strip.setPixelColor(0, strip.Color(0, 0, 0));
            }
            strip.show();
        }
    } else {
        // Turn off LED when no face
        strip.setPixelColor(0, strip.Color(0, 0, 0));
        strip.show();
        greenLEDState = false;
        lastBlinkTime = 0;
    }
}

/**
 * Setup function - Initializes all system components
 * 
 * Initialization sequence:
 * 1. Serial communication for debugging
 * 2. Memory diagnostics (PSRAM check for ML model)
 * 3. LED pins configuration
 * 4. Camera initialization (RGB565 format, 240x240 resolution)
 * 5. WiFi Access Point setup for web interface
 */
void setup() {
    Serial.begin(115200);
    delay(2000);
    
    Serial.println("\n=================================");
    Serial.println("ESP32-S3 Face Detection System");
    Serial.println("=================================\n");
    
    // Check for PSRAM (Pseudo Static RAM) - important for ML model performance
    // PSRAM allows the model to use external RAM instead of limited internal RAM
    #ifdef BOARD_HAS_PSRAM
    if (psramFound()) {
        Serial.printf("PSRAM: Found, Size: %d bytes\n", ESP.getPsramSize());
        Serial.printf("Free PSRAM: %d bytes\n", ESP.getFreePsram());
    } else {
        Serial.println("PSRAM: NOT FOUND - tensor arena will use regular RAM");
    }
    #else
    Serial.println("PSRAM: Not available on this board");
    #endif
    
    // Print memory statistics for debugging
    Serial.printf("Free Heap: %d bytes\n", ESP.getFreeHeap());
    Serial.printf("Largest Free Block: %d bytes\n", ESP.getMaxAllocHeap());
    Serial.printf("Total Heap: %d bytes\n", ESP.getHeapSize());
    
    // Initialize camera with RGB565 format, 240x240 resolution
    Serial.println("Initializing camera...");
    if (!init_camera()) {
        Serial.println("ERROR: Camera initialization failed!");
        while (1) {
            delay(1000);
            Serial.println("Camera failed - check connections");
        }
    }
    Serial.println("Camera initialized successfully");
    
    // Start WiFi Access Point for web interface
    // This allows viewing the camera stream and detection status in a browser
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
    
    // Initialize RGB LED
    strip.begin();
    strip.setBrightness(100);
    strip.clear();  // Turn off LED initially
    strip.show();
    delay(10);
    
    Serial.println("\n=================================");
    Serial.println("System Ready!");
    Serial.println("=================================\n");
    Serial.println("Starting face detection loop...\n");
}

/**
 * Main loop - Continuous face detection processing
 * 
 * Processing pipeline:
 * 1. Handle web server requests (for frontend)
 * 2. Capture frame from camera (RGB565, 240x240)
 * 3. Resize image from 240x240 to 96x96 (model input size)
 * 4. Convert RGB565 to RGB888 format for model
 * 5. Run Edge Impulse classifier inference
 * 6. Process results and update LEDs/web interface
 * 
 * RGB565 to RGB888 Conversion (Backend):
 * - Camera provides RGB565: 5 bits Red, 6 bits Green, 5 bits Blue (16 bits total)
 * - Model expects RGB888: 8 bits per channel (24 bits total)
 * - Conversion uses bit-shifting to expand 5/6-bit values to 8-bit
 * - Byte order: Little-endian (low byte first, high byte second)
 */
void loop() {
    // Handle web server requests (allows frontend to fetch stream/status)
    cameraStream.update();
    
    // Capture a frame from the camera
    // Returns RGB565 format, 240x240 pixels, stored in frame buffer
    camera_fb_t *fb = capture_frame();
    if (!fb) {
        Serial.println("ERROR: Camera capture failed");
        delay(100);
        return;
    }
    
    // Define source and destination image dimensions
    const int src_width = 240;   // Camera capture width
    const int src_height = 240;  // Camera capture height
    const int dst_width = EI_CLASSIFIER_INPUT_WIDTH;   // Model input width (96)
    const int dst_height = EI_CLASSIFIER_INPUT_HEIGHT; // Model input height (96)
    
    // Validate model expects 96x96 input
    if (dst_width != 96 || dst_height != 96) {
        Serial.printf("ERROR: Dimension mismatch! Expected 96x96, got %dx%d\n", dst_width, dst_height);
        esp_camera_fb_return(fb);
        return;
    }
    
    // Get pointer to raw frame buffer data
    // Frame buffer contains RGB565 pixels: 2 bytes per pixel (16 bits)
    const uint8_t* frame_buffer = fb->buf;
    const size_t frame_length = fb->len;
    
    // Create Edge Impulse signal structure for model input
    ei::signal_t signal;
    signal.total_length = dst_width * dst_height;  // 96 * 96 = 9216 pixels
    
    // Validate signal length matches model expectations
    if (signal.total_length != EI_CLASSIFIER_RAW_SAMPLE_COUNT) {
        Serial.printf("ERROR: Signal length mismatch! Expected %d, got %d\n", 
                      EI_CLASSIFIER_RAW_SAMPLE_COUNT, signal.total_length);
        esp_camera_fb_return(fb);
        return;
    }
    
    /**
     * Convert camera frame (RGB565, 240x240) to model input (RGB888, 96x96)
     * Performs resizing and RGB565 to RGB888 conversion
     */
    signal.get_data = [=](size_t offset, size_t length, float *out_ptr) {
        for (size_t i = 0; i < length; i++) {
            size_t dst_pixel_idx = offset + i;
            if (dst_pixel_idx >= (dst_width * dst_height)) {
                break;
            }
            
            // Calculate destination pixel coordinates (96x96 grid)
            int dst_x = dst_pixel_idx % dst_width;
            int dst_y = dst_pixel_idx / dst_width;
            
            // Map destination pixel to source pixel (240x240 grid)
            // Simple nearest-neighbor resizing
            int src_x = (dst_x * src_width) / dst_width;
            int src_y = (dst_y * src_height) / dst_height;
            size_t src_pixel_idx = src_y * src_width + src_x;
            
            // Bounds check: ensure we don't read past frame buffer
            if (src_pixel_idx * 2 + 1 >= frame_length) {
                break;
            }
            
            // Extract RGB565 pixel (little-endian byte order)
            uint16_t pixel = ((uint16_t)frame_buffer[src_pixel_idx * 2 + 1] << 8) | frame_buffer[src_pixel_idx * 2];
            
            // Convert RGB565 to RGB888 (expand 5/6-bit channels to 8-bit)
            uint8_t r = ((pixel >> 11) & 0x1F) << 3;  // Red: 5 bits -> 8 bits
            uint8_t g = ((pixel >> 5) & 0x3F) << 2;   // Green: 6 bits -> 8 bits
            uint8_t b = (pixel & 0x1F) << 3;          // Blue: 5 bits -> 8 bits
            
            // Pack RGB888 into 32-bit integer for model input
            uint32_t rgb888 = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
            
            // Convert to float for model input
            out_ptr[i] = static_cast<float>(rgb888);
        }
        return 0;
    };
    
    // Run Edge Impulse classifier inference
    // This processes the 96x96 RGB888 image through the neural network
    ei_impulse_result_t result;
    EI_IMPULSE_ERROR rc = run_classifier(&signal, &result, false);
    
    // Return frame buffer to camera system (important for memory management)
    esp_camera_fb_return(fb);
    
    // Check if inference was successful
    if (rc != EI_IMPULSE_OK) {
        Serial.printf("ERROR: Inference failed with code %d\n", rc);
        delay(100);
        return;
    }
    
    // Extract classification results
    // Model outputs two classes: [0] = Face, [1] = No Face
    // Values are probabilities between 0.0 and 1.0
    float faceConfidence = result.classification[0].value;      // Probability of face
    float noFaceConfidence = result.classification[1].value;    // Probability of no face
    
    // Determine if face was detected (threshold: 0.5% confidence or above)
    // Low threshold compensates for device/camera quality and lighting limitations
    bool faceDetected = faceConfidence >= 0.005f;
    
    // Update detection statistics
    totalDetections++;
    if (faceDetected) {
        faceDetections++;
    }
    
    // Update LED status (flickers yellow when face detected)
    setLED(faceDetected);
    
    // Update web interface with latest detection results
    if (cameraStream.isActive()) {
        cameraStream.updateStatus(faceDetected, faceConfidence, noFaceConfidence);
    }
    
    // Print detection results to serial monitor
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
    
    // Small delay to prevent overwhelming the system
    delay(100);
}
