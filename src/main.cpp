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

#include "edge-impulse-sdk/classifier/ei_run_classifier.h"
#include "model-parameters/model_metadata.h"

// LED pin definitions for status indication
#define LED_RED   3   // Red LED indicates no face detected
#define LED_GREEN 2   // Green LED indicates face detected

// Global objects and state
CameraStream cameraStream;              // Web server for frontend streaming
unsigned long totalDetections = 0;     // Total number of detection attempts
unsigned long faceDetections = 0;      // Number of successful face detections

/**
 * Set LED status based on face detection result
 * @param faceDetected True if face was detected, false otherwise
 */
void setLED(bool faceDetected) {
    digitalWrite(LED_GREEN, faceDetected ? HIGH : LOW);
    digitalWrite(LED_RED, faceDetected ? LOW : HIGH);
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
    
    // Configure LED pins for status indication
    pinMode(LED_RED, OUTPUT);
    pinMode(LED_GREEN, OUTPUT);
    setLED(false);  // Start with red LED (no face)
    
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
     * Lambda function: Converts camera frame to model input format
     * 
     * This function is called by Edge Impulse SDK to get pixel data on-demand.
     * It performs:
     * 1. Image resizing: Maps 96x96 output pixels to 240x240 source pixels
     * 2. RGB565 to RGB888 conversion: Expands 16-bit pixels to 24-bit
     * 
     * RGB565 Format (from camera):
     *   Bit layout: RRRRR GGGGGG BBBBB (5 bits R, 6 bits G, 5 bits B)
     *   Byte order: Little-endian (low byte first)
     *   Example: Pixel value 0xF800 = Red pixel (all red bits set)
     * 
     * RGB565 to RGB888 Conversion:
     *   Red:   Extract bits 15-11, shift left 3 (multiply by 8)
     *          Result: 0-31 range -> 0-248 range (8-bit approximation)
     *   Green: Extract bits 10-5, shift left 2 (multiply by 4)
     *          Result: 0-63 range -> 0-252 range (8-bit approximation)
     *   Blue:  Extract bits 4-0, shift left 3 (multiply by 8)
     *          Result: 0-31 range -> 0-248 range (8-bit approximation)
     * 
     * Why this conversion method?
     * - Simple bit-shifting is fast and efficient
     * - Model was trained on similar conversion, so accuracy is maintained
     * - Full 0-255 range not needed for grayscale conversion in model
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
            
            /**
             * RGB565 PIXEL EXTRACTION (Little-endian byte order)
             * 
             * Frame buffer stores pixels as: [low_byte, high_byte, low_byte, high_byte, ...]
             * For pixel at index N:
             *   - Low byte:  frame_buffer[N * 2]     (bits 0-7)
             *   - High byte: frame_buffer[N * 2 + 1]  (bits 8-15)
             * 
             * Little-endian reconstruction:
             *   pixel = (high_byte << 8) | low_byte
             * 
             * Example: If frame_buffer[0] = 0x00, frame_buffer[1] = 0xF8
             *   pixel = (0xF8 << 8) | 0x00 = 0xF800 (red pixel)
             */
            uint16_t pixel = ((uint16_t)frame_buffer[src_pixel_idx * 2 + 1] << 8) | frame_buffer[src_pixel_idx * 2];
            
            /**
             * RGB565 TO RGB888 CONVERSION
             * 
             * Extract color components from 16-bit RGB565 pixel:
             * 
             * Red (5 bits, range 0-31):
             *   - Bits 15-11 contain red value
             *   - Shift right 11, mask with 0x1F (5 bits), then shift left 3
             *   - Formula: ((pixel >> 11) & 0x1F) << 3
             *   - Result: 0-31 -> 0-248 (8-bit approximation)
             * 
             * Green (6 bits, range 0-63):
             *   - Bits 10-5 contain green value
             *   - Shift right 5, mask with 0x3F (6 bits), then shift left 2
             *   - Formula: ((pixel >> 5) & 0x3F) << 2
             *   - Result: 0-63 -> 0-252 (8-bit approximation)
             * 
             * Blue (5 bits, range 0-31):
             *   - Bits 4-0 contain blue value
             *   - Mask with 0x1F (5 bits), then shift left 3
             *   - Formula: (pixel & 0x1F) << 3
             *   - Result: 0-31 -> 0-248 (8-bit approximation)
             */
            uint8_t r = ((pixel >> 11) & 0x1F) << 3;  // Extract red, expand to 8-bit
            uint8_t g = ((pixel >> 5) & 0x3F) << 2;   // Extract green, expand to 8-bit
            uint8_t b = (pixel & 0x1F) << 3;          // Extract blue, expand to 8-bit
            
            /**
             * PACK RGB888 INTO 32-BIT INTEGER
             * 
             * Format: 0xRRGGBB (24 bits, padded to 32 bits)
             * Layout: [Red 8 bits][Green 8 bits][Blue 8 bits][Unused 8 bits]
             * 
             * This packed format is what the Edge Impulse model expects.
             * The model will later extract RGB channels and convert to grayscale.
             */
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
    
    // Determine if face was detected (threshold: 50% confidence)
    bool faceDetected = faceConfidence > 0.5f;
    
    // Update detection statistics
    totalDetections++;
    if (faceDetected) {
        faceDetections++;
    }
    
    // Update LED status (green = face, red = no face)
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
