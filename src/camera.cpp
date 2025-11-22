/**
 * Camera Module - Camera Initialization and Frame Capture
 * 
 * This module handles ESP32 camera initialization and frame capture.
 * The camera is configured for RGB565 format at 240x240 resolution.
 * 
 * CAMERA SETTINGS EXPLANATION:
 * - RGB565 Format: 16-bit color (5 bits red, 6 bits green, 5 bits blue)
 * - Frame Size: 240x240 pixels (square format for face detection)
 * - Frame Buffers: 5 buffers for smooth streaming
 * - Auto Exposure: Enabled for adaptive lighting
 * - Auto Gain Control: Enabled for better low-light performance
 */

#include "camera.h"
#include "camera_pins.h"
#include <Arduino.h>

/**
 * Initialize the ESP32 camera module
 * 
 * Configuration:
 * - Pixel Format: RGB565 (16-bit per pixel, 2 bytes)
 * - Resolution: 240x240 pixels
 * - Frame Buffers: 5 (allows smooth streaming without frame drops)
 * - Clock Frequency: 20MHz (XCLK)
 * 
 * @return true if initialization successful, false otherwise
 */
bool init_camera() {
    // Camera configuration structure
    camera_config_t config;
    
    // LEDC (LED Controller) settings for camera clock generation
    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer   = LEDC_TIMER_0;
    
    // Camera data pins (8-bit parallel data bus)
    // D0-D7 carry pixel data from camera sensor
    config.pin_d0       = CAM_PIN_D0;
    config.pin_d1       = CAM_PIN_D1;
    config.pin_d2       = CAM_PIN_D2;
    config.pin_d3       = CAM_PIN_D3;
    config.pin_d4       = CAM_PIN_D4;
    config.pin_d5       = CAM_PIN_D5;
    config.pin_d6       = CAM_PIN_D6;
    config.pin_d7       = CAM_PIN_D7;
    
    // Camera control pins
    config.pin_xclk     = CAM_PIN_XCLK;   // External clock output to camera
    config.pin_pclk     = CAM_PIN_PCLK;   // Pixel clock (synchronizes data)
    config.pin_vsync    = CAM_PIN_VSYNC;  // Vertical sync (frame start)
    config.pin_href     = CAM_PIN_HREF;   // Horizontal reference (line start)
    
    // SCCB (Serial Camera Control Bus) pins for sensor configuration
    config.pin_sccb_sda = CAM_PIN_SIOD;   // SCCB data line
    config.pin_sccb_scl = CAM_PIN_SIOC;   // SCCB clock line
    
    // Camera power and reset pins
    config.pin_pwdn     = CAM_PIN_PWDN;   // Power down control
    config.pin_reset    = CAM_PIN_RESET;  // Reset control
    
    // Camera clock frequency: 20MHz (standard for ESP32 camera modules)
    config.xclk_freq_hz = 20000000;
    
    // Image format settings
    config.frame_size   = FRAMESIZE_240X240;  // 240x240 pixel resolution
    config.pixel_format = PIXFORMAT_RGB565;   // 16-bit RGB format (2 bytes per pixel)
    config.fb_count = 5;                      // Number of frame buffers (5 for smooth streaming)

    // Initialize camera hardware
    if (esp_camera_init(&config) != ESP_OK) {
        Serial.println("Camera init FAILED");
        return false;
    }

    // Configure camera sensor for optimal ML feature detection
    sensor_t *s = esp_camera_sensor_get();
    if (s != nullptr) {
        s->set_gain_ctrl(s, 1);        // Auto gain control
        s->set_exposure_ctrl(s, 1);    // Auto exposure control
        s->set_aec_value(s, 0);        // Full auto exposure
        s->set_agc_gain(s, 1);         // Moderate gain for cleaner images
        s->set_brightness(s, 0);       // Neutral brightness (prevents saturation)
        s->set_contrast(s, 1);         // Increased contrast (sharpens features)
        s->set_saturation(s, 0);       // Neutral saturation
        s->set_awb_gain(s, 1);         // Auto white balance
        s->set_dcw(s, 1);              // Downsize enable
        s->set_lenc(s, 1);             // Lens correction
    }

    Serial.println("Camera init OK!");
    return true;
}

/**
 * Capture a frame from the camera
 * 
 * This function retrieves the latest frame from the camera buffer.
 * The frame is in RGB565 format, 240x240 pixels.
 * 
 * IMPORTANT: Call esp_camera_fb_return() after processing the frame
 * to return the buffer to the camera system for reuse.
 * 
 * @return Pointer to camera frame buffer, or nullptr if capture failed
 */
camera_fb_t* capture_frame() {
    // Get frame from camera buffer
    // Frame contains RGB565 data: 240 * 240 * 2 = 115,200 bytes
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
        Serial.println("Camera capture failed");
        return nullptr;
    }
    return fb;
}
