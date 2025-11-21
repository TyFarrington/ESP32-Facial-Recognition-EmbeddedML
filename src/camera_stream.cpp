/**
 * Camera Stream Module - Web Interface for Camera Streaming and Status Display
 * 
 * This module provides a web-based frontend for viewing the camera stream
 * and face detection status. It runs a WiFi Access Point and web server.
 * 
 * FRONTEND RGB565 TO RGB888 CONVERSION:
 * - Camera sends RGB565 data (16-bit pixels) via /stream endpoint
 * - JavaScript converts RGB565 to RGB888 for HTML5 Canvas display
 * - Uses BIG-ENDIAN byte order (opposite of backend) for correct color display
 * - Bit expansion fills lower bits to create smooth color gradients
 * 
 * WHY DIFFERENT BYTE ORDER THAN BACKEND?
 * - Backend uses little-endian (matches ESP32 memory layout)
 * - Frontend uses big-endian (corrects for network byte order/display)
 * - This ensures colors display correctly in the browser
 */

#include "camera_stream.h"
#include "camera.h"
#include <esp_camera.h>

/**
 * CameraStream Constructor
 * 
 * Initializes the web server and sets default values for:
 * - WiFi Access Point SSID and password
 * - Face detection status tracking
 * - Access Point IP address (192.168.4.1 - standard AP IP)
 */
CameraStream::CameraStream() : server(nullptr), apStarted(false),
    apSSID("ESP32-FaceDetection"), apPassword(""),
    lastFaceDetected(false), lastFaceConfidence(0.0f), 
    lastNoFaceConfidence(0.0f), detectionCount(0), faceDetectedCount(0) {
    apIP = IPAddress(192, 168, 4, 1);  // Standard WiFi AP IP address
    server = new WebServer(80);         // HTTP server on port 80
}

CameraStream::~CameraStream() {
    if (server) {
        delete server;
    }
}

/**
 * Start WiFi Access Point and Web Server
 * 
 * Creates a WiFi Access Point that devices can connect to.
 * Sets up HTTP endpoints:
 * - / : Main web page with camera stream and status
 * - /stream : Raw camera frame data (RGB565 binary)
 * - /status : Face detection status (JSON)
 * 
 * @param ssid WiFi network name (SSID)
 * @param password WiFi password (empty string for open network)
 * @return true if AP started successfully, false otherwise
 */
bool CameraStream::begin(const char* ssid, const char* password) {
    apSSID = String(ssid);
    apPassword = String(password);
    
    Serial.print("Starting Access Point: ");
    Serial.println(apSSID);
    
    WiFi.mode(WIFI_AP);
    if (apPassword.length() > 0) {
        WiFi.softAP(apSSID.c_str(), apPassword.c_str());
        Serial.print("Password: ");
        Serial.println(apPassword);
    } else {
        WiFi.softAP(apSSID.c_str());
        Serial.println("No password (open network)");
    }
    
    WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
    
    delay(100);
    
    if (WiFi.status() == WL_CONNECTED || WiFi.softAPgetStationNum() >= 0) {
        apStarted = true;
        Serial.println("Access Point started!");
        Serial.print("IP address: ");
        Serial.println(apIP);
        Serial.print("SSID: ");
        Serial.println(apSSID);
        Serial.println("\nConnect to this network and open:");
        Serial.print("http://");
        Serial.println(apIP);
        
        server->on("/", std::bind(&CameraStream::handleRoot, this));
        server->on("/stream", std::bind(&CameraStream::handleStream, this));
        server->on("/status", std::bind(&CameraStream::handleStatus, this));
        server->onNotFound(std::bind(&CameraStream::handleNotFound, this));
        
        server->begin();
        Serial.println("Web server started");
        return true;
    } else {
        Serial.println("Access Point failed to start!");
        apStarted = false;
        return false;
    }
}

/**
 * Handle Web Server Requests
 * 
 * Must be called regularly in main loop to process HTTP requests.
 * Handles requests for web page, camera stream, and status updates.
 */
void CameraStream::update() {
    if (apStarted && server) {
        server->handleClient();  // Process any pending HTTP requests
    }
}

/**
 * Update Face Detection Status
 * 
 * Called from main loop to update the web interface with latest detection results.
 * 
 * @param faceDetected True if face was detected
 * @param faceConfidence Confidence value (0.0 to 1.0)
 * @param noFaceConfidence No-face confidence value (0.0 to 1.0)
 */
void CameraStream::updateStatus(bool faceDetected, float faceConfidence, float noFaceConfidence) {
    lastFaceDetected = faceDetected;
    lastFaceConfidence = faceConfidence;
    lastNoFaceConfidence = noFaceConfidence;
    detectionCount++;
    if (faceDetected) {
        faceDetectedCount++;
    }
}

/**
 * Handle Root Request - Serve Main Web Page
 * 
 * Returns the HTML page with:
 * - Live camera stream (240x240 canvas)
 * - Face detection status panel
 * - JavaScript for updating stream and status
 */
void CameraStream::handleRoot() {
    String html = R"(
<!DOCTYPE html>
<html>
<head>
    <title>ESP32 Face Detection - Live Stream</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        * {
            margin: 0;
            padding: 0;
            box-sizing: border-box;
        }
        body {
            font-family: Arial, sans-serif;
            background: #1a1a1a;
            color: white;
            padding: 20px;
        }
        .container {
            max-width: 1200px;
            margin: 0 auto;
        }
        h1 {
            text-align: center;
            margin-bottom: 20px;
            color: #4CAF50;
        }
        .stream-container {
            background: #2a2a2a;
            border-radius: 10px;
            padding: 20px;
            margin-bottom: 20px;
            text-align: center;
        }
        img {
            max-width: 100%;
            height: auto;
            border: 2px solid #4CAF50;
            border-radius: 5px;
            background: #000;
        }
        .status-panel {
            background: #2a2a2a;
            border-radius: 10px;
            padding: 20px;
            margin-bottom: 20px;
        }
        .status-face {
            background: rgba(76, 175, 80, 0.2);
            border-left: 4px solid #4CAF50;
        }
        .status-no-face {
            background: rgba(244, 67, 54, 0.2);
            border-left: 4px solid #f44336;
        }
        .stat {
            display: flex;
            justify-content: space-between;
            padding: 10px 0;
            border-bottom: 1px solid #333;
        }
        .stat:last-child {
            border-bottom: none;
        }
        .stat-label {
            font-weight: bold;
            color: #aaa;
        }
        .stat-value {
            font-size: 1.1em;
            color: white;
        }
        .face-detected {
            color: #4CAF50;
            font-weight: bold;
            font-size: 1.2em;
        }
        .no-face {
            color: #f44336;
            font-weight: bold;
            font-size: 1.2em;
        }
    </style>
</head>
<body>
    <div class="container">
        <h1>ESP32-S3 Face Detection</h1>
        
        <div class="stream-container">
            <h2>Live Camera Stream (240x240 RGB)</h2>
            <canvas id="streamCanvas" width="240" height="240" style="border: 2px solid #4CAF50; border-radius: 5px; background: #000; width: 100%; max-width: 480px; height: auto;"></canvas>
        </div>
        
        <div class="status-panel" id="statusPanel">
            <h2>Detection Status</h2>
            <div id="statusContent"></div>
        </div>
    </div>
    
    <script>
        function updateStatus() {
            fetch('/status')
                .then(response => response.json())
                .then(data => {
                    const panel = document.getElementById('statusPanel');
                    const content = document.getElementById('statusContent');
                    
                    panel.className = 'status-panel ' + (data.face_detected ? 'status-face' : 'status-no-face');
                    
                    const detectionRate = data.detection_count > 0 
                        ? ((data.face_detected_count / data.detection_count) * 100).toFixed(1) 
                        : 0;
                    
                    content.innerHTML = `
                        <div class="stat">
                            <span class="stat-label">Status:</span>
                            <span class="stat-value ${data.face_detected ? 'face-detected' : 'no-face'}">
                                ${data.face_detected ? 'FACE DETECTED' : 'NO FACE'}
                            </span>
                        </div>
                        <div class="stat">
                            <span class="stat-label">Face Confidence:</span>
                            <span class="stat-value">${(data.face_confidence * 100).toFixed(1)}%</span>
                        </div>
                        <div class="stat">
                            <span class="stat-label">No Face Confidence:</span>
                            <span class="stat-value">${(data.no_face_confidence * 100).toFixed(1)}%</span>
                        </div>
                        <div class="stat">
                            <span class="stat-label">Total Detections:</span>
                            <span class="stat-value">${data.detection_count}</span>
                        </div>
                        <div class="stat">
                            <span class="stat-label">Faces Detected:</span>
                            <span class="stat-value">${data.face_detected_count}</span>
                        </div>
                        <div class="stat">
                            <span class="stat-label">Detection Rate:</span>
                            <span class="stat-value">${detectionRate}%</span>
                        </div>
                    `;
                })
                .catch(error => {
                    console.error('Status update error:', error);
                });
        }
        
        setInterval(updateStatus, 200);
        updateStatus();
        
        // Get HTML5 Canvas context for drawing camera stream
        const canvas = document.getElementById('streamCanvas');
        const ctx = canvas.getContext('2d');
        const imageData = ctx.createImageData(240, 240);  // RGBA format: 4 bytes per pixel
        
        /**
         * Update Camera Stream - Fetches and displays camera frames
         * 
         * This function:
         * 1. Fetches raw RGB565 data from /stream endpoint
         * 2. Converts RGB565 to RGB888 for display
         * 3. Draws the image to HTML5 Canvas
         * 
         * RGB565 TO RGB888 CONVERSION (Frontend):
         * - Uses BIG-ENDIAN byte order (byte0 = high byte, byte1 = low byte)
         * - This is OPPOSITE of backend to correct for display
         * - Bit expansion fills lower bits for smooth color gradients
         */
        function updateStream() {
            // Fetch raw camera frame data (RGB565 format, 240x240 pixels)
            fetch('/stream')
                .then(response => response.arrayBuffer())
                .then(buffer => {
                    // Convert buffer to byte array
                    // Buffer contains RGB565 pixels: 240 * 240 * 2 = 115,200 bytes
                    const data = new Uint8Array(buffer);
                    
                    /**
                     * PROCESS EACH PIXEL: Convert RGB565 to RGB888
                     * 
                     * Loop through all 240x240 = 57,600 pixels
                     * Each pixel is 2 bytes in RGB565 format
                     */
                    for (let i = 0; i < 240 * 240 && i * 2 + 1 < data.length; i++) {
                        // Extract two bytes for this pixel
                        const byte0 = data[i * 2];      // First byte (low byte in memory)
                        const byte1 = data[i * 2 + 1];  // Second byte (high byte in memory)
                        
                        /**
                         * RECONSTRUCT 16-BIT RGB565 PIXEL (BIG-ENDIAN)
                         * 
                         * IMPORTANT: Frontend uses BIG-ENDIAN (opposite of backend)
                         * - Backend: (byte1 << 8) | byte0  (little-endian)
                         * - Frontend: (byte0 << 8) | byte1 (big-endian)
                         * 
                         * Why different byte order?
                         * - Network transmission and browser display may swap bytes
                         * - Big-endian ensures correct color display in browser
                         * - This is a common issue with RGB565 data transmission
                         * 
                         * Example: If data[i*2] = 0xF8, data[i*2+1] = 0x00
                         *   pixel = (0xF8 << 8) | 0x00 = 0xF800 (red pixel)
                         */
                        const pixel = (byte0 << 8) | byte1;
                        
                        /**
                         * EXTRACT RGB565 COMPONENTS
                         * 
                         * RGB565 bit layout: RRRRR GGGGGG BBBBB
                         * - Bits 15-11: Red (5 bits, range 0-31)
                         * - Bits 10-5:  Green (6 bits, range 0-63)
                         * - Bits 4-0:   Blue (5 bits, range 0-31)
                         */
                        const r5 = (pixel >> 11) & 0x1F;  // Extract red (5 bits)
                        const g6 = (pixel >> 5) & 0x3F;   // Extract green (6 bits)
                        const b5 = pixel & 0x1F;           // Extract blue (5 bits)
                        
                        /**
                         * EXPAND TO RGB888 (8-BIT PER CHANNEL)
                         * 
                         * Bit expansion technique: Fill lower bits by duplicating upper bits
                         * This creates smooth color gradients instead of banding.
                         * 
                         * Red (5 bits -> 8 bits):
                         *   - Shift left 3: r5 << 3 (multiply by 8)
                         *   - Fill lower 3 bits: r5 >> 2 (duplicate top 2 bits)
                         *   - OR together: (r5 << 3) | (r5 >> 2)
                         *   - Result: 0-31 -> 0-255 (full range)
                         * 
                         * Green (6 bits -> 8 bits):
                         *   - Shift left 2: g6 << 2 (multiply by 4)
                         *   - Fill lower 2 bits: g6 >> 4 (duplicate top 2 bits)
                         *   - OR together: (g6 << 2) | (g6 >> 4)
                         *   - Result: 0-63 -> 0-255 (full range)
                         * 
                         * Blue (5 bits -> 8 bits):
                         *   - Same as red: (b5 << 3) | (b5 >> 2)
                         *   - Result: 0-31 -> 0-255 (full range)
                         * 
                         * Why this method?
                         * - Creates smooth color transitions (no banding)
                         * - Better visual quality than simple bit-shifting
                         * - Matches how displays expect RGB888 data
                         */
                        const r = (r5 << 3) | (r5 >> 2);  // Expand red: 5 bits -> 8 bits
                        const g = (g6 << 2) | (g6 >> 4);   // Expand green: 6 bits -> 8 bits
                        const b = (b5 << 3) | (b5 >> 2);   // Expand blue: 5 bits -> 8 bits
                        
                        /**
                         * WRITE TO CANVAS IMAGE DATA (RGBA FORMAT)
                         * 
                         * Canvas ImageData uses RGBA format: 4 bytes per pixel
                         * Layout: [Red][Green][Blue][Alpha]
                         * - Alpha = 255 (fully opaque)
                         */
                        const idx = i * 4;              // Index in RGBA array (4 bytes per pixel)
                        imageData.data[idx] = r;        // Red channel
                        imageData.data[idx + 1] = g;    // Green channel
                        imageData.data[idx + 2] = b;    // Blue channel
                        imageData.data[idx + 3] = 255;  // Alpha channel (opaque)
                    }
                    
                    // Draw the converted image to canvas
                    ctx.putImageData(imageData, 0, 0);
                })
                .catch(error => {
                    console.error('Stream error:', error);
                });
        }
        
        // Update stream every 200ms (5 frames per second)
        setInterval(updateStream, 200);
        updateStream();  // Initial update
    </script>
</body>
</html>
)";
    server->send(200, "text/html", html);
}

/**
 * Handle Stream Request - Send Camera Frame Data
 * 
 * This endpoint sends raw RGB565 camera frame data to the frontend.
 * 
 * Data Format:
 * - Content-Type: application/octet-stream (binary data)
 * - Format: RGB565 (16-bit per pixel, 2 bytes per pixel)
 * - Size: 240 * 240 * 2 = 115,200 bytes
 * - Byte order: As stored in camera buffer (little-endian)
 * 
 * Frontend converts this to RGB888 for display.
 */
void CameraStream::handleStream() {
    // Capture latest frame from camera
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
        Serial.println("Camera capture failed");
        server->send(500, "text/plain", "Camera capture failed");
        return;
    }
    
    // Send raw RGB565 frame data to client
    // send_P uses PROGMEM (program memory) for efficiency
    server->send_P(200, "application/octet-stream", (const char*)fb->buf, fb->len);
    
    // Return frame buffer to camera system (important for memory management)
    esp_camera_fb_return(fb);
}

/**
 * Handle Status Request - Return Face Detection Status as JSON
 * 
 * Returns current detection status in JSON format:
 * {
 *   "face_detected": true/false,
 *   "face_confidence": 0.0-1.0,
 *   "no_face_confidence": 0.0-1.0,
 *   "detection_count": number,
 *   "face_detected_count": number
 * }
 */
void CameraStream::handleStatus() {
    String json = "{";
    json += "\"face_detected\":" + String(lastFaceDetected ? "true" : "false") + ",";
    json += "\"face_confidence\":" + String(lastFaceConfidence, 3) + ",";
    json += "\"no_face_confidence\":" + String(lastNoFaceConfidence, 3) + ",";
    json += "\"detection_count\":" + String(detectionCount) + ",";
    json += "\"face_detected_count\":" + String(faceDetectedCount);
    json += "}";
    
    server->send(200, "application/json", json);
}

/**
 * Handle 404 Errors - Page Not Found
 * 
 * Called when a requested URL doesn't match any endpoint.
 */
void CameraStream::handleNotFound() {
    server->send(404, "text/plain", "Not Found");
}

String CameraStream::getIPAddress() const {
    if (apStarted) {
        return apIP.toString();
    }
    return "Not Started";
}

