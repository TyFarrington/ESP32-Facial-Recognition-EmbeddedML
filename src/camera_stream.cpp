#include "camera_stream.h"
#include "camera.h"
#include <esp_camera.h>

CameraStream::CameraStream() : server(nullptr), apStarted(false),
    apSSID("ESP32-FaceDetection"), apPassword(""),
    lastFaceDetected(false), lastFaceConfidence(0.0f), 
    lastNoFaceConfidence(0.0f), detectionCount(0), faceDetectedCount(0) {
    apIP = IPAddress(192, 168, 4, 1);
    server = new WebServer(80);
}

CameraStream::~CameraStream() {
    if (server) {
        delete server;
    }
}

bool CameraStream::begin(const char* ssid, const char* password) {
    apSSID = String(ssid);
    apPassword = String(password);
    
    Serial.print("Starting Access Point: ");
    Serial.println(apSSID);
    
    // Configure Access Point
    WiFi.mode(WIFI_AP);
    if (apPassword.length() > 0) {
        WiFi.softAP(apSSID.c_str(), apPassword.c_str());
        Serial.print("Password: ");
        Serial.println(apPassword);
    } else {
        WiFi.softAP(apSSID.c_str());
        Serial.println("No password (open network)");
    }
    
    // Set AP IP address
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
        
        // Setup web server routes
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

void CameraStream::update() {
    if (apStarted && server) {
        server->handleClient();
    }
}

void CameraStream::updateStatus(bool faceDetected, float faceConfidence, float noFaceConfidence) {
    lastFaceDetected = faceDetected;
    lastFaceConfidence = faceConfidence;
    lastNoFaceConfidence = noFaceConfidence;
    detectionCount++;
    if (faceDetected) {
        faceDetectedCount++;
    }
}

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
            <h2>Live Camera Stream (96x96 RGB)</h2>
            <canvas id="streamCanvas" width="96" height="96" style="border: 2px solid #4CAF50; border-radius: 5px; background: #000; image-rendering: pixelated; image-rendering: crisp-edges; width: 100%; max-width: 480px; height: auto;"></canvas>
        </div>
        
        <div class="status-panel" id="statusPanel">
            <h2>Detection Status</h2>
            <div id="statusContent"></div>
        </div>
    </div>
    
    <script>
        // Update status every second
        function updateStatus() {
            fetch('/status')
                .then(response => response.json())
                .then(data => {
                    const panel = document.getElementById('statusPanel');
                    const content = document.getElementById('statusContent');
                    
                    // Update panel class based on detection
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
        
        // Update status every second
        setInterval(updateStatus, 1000);
        updateStatus();
        
        // Handle RGB stream with canvas
        const canvas = document.getElementById('streamCanvas');
        const ctx = canvas.getContext('2d');
        const imageData = ctx.createImageData(96, 96);
        
        function updateStream() {
            fetch('/stream')
                .then(response => response.arrayBuffer())
                .then(buffer => {
                    const data = new Uint8Array(buffer);
                    
                    // Convert RGB565 to RGBA for canvas
                    // RGB565: 2 bytes per pixel (R5 G6 B5, little endian)
                    for (let i = 0; i < 96 * 96 && i * 2 + 1 < data.length; i++) {
                        // read RGB565 pixel (little endian)
                        const pixel = (data[i * 2 + 1] << 8) | data[i * 2];
                        
                        // extract RGB from RGB565
                        const r = ((pixel >> 11) & 0x1F) << 3;  // 5 bits -> 8 bits
                        const g = ((pixel >> 5) & 0x3F) << 2;   // 6 bits -> 8 bits
                        const b = (pixel & 0x1F) << 3;          // 5 bits -> 8 bits
                        
                        // set RGBA
                        const idx = i * 4;
                        imageData.data[idx] = r;     // R
                        imageData.data[idx + 1] = g; // G
                        imageData.data[idx + 2] = b; // B
                        imageData.data[idx + 3] = 255; // A
                    }
                    ctx.putImageData(imageData, 0, 0);
                })
                .catch(error => {
                    console.error('Stream error:', error);
                });
        }
        
        // Update stream every 200ms
        setInterval(updateStream, 200);
        updateStream();
    </script>
</body>
</html>
)";
    server->send(200, "text/html", html);
}

void CameraStream::handleStream() {
    WiFiClient client = server->client();
    String response = "HTTP/1.1 200 OK\r\n";
    response += "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n\r\n";
    server->sendContent(response);
    
    while (client.connected()) {
        camera_fb_t *fb = esp_camera_fb_get();
        if (!fb) {
            Serial.println("Camera capture failed");
            break;
        }
        
        response = "--frame\r\n";
        
        // Handle different pixel formats
        if (fb->format == PIXFORMAT_RGB565) {
            // Send raw RGB565 data
            response += "Content-Type: application/octet-stream\r\n";
            response += "Content-Length: " + String(fb->len) + "\r\n\r\n";
        } else if (fb->format == PIXFORMAT_GRAYSCALE) {
            // Send raw grayscale data
            response += "Content-Type: application/octet-stream\r\n";
            response += "Content-Length: " + String(fb->len) + "\r\n\r\n";
        } else {
            // JPEG format
            response += "Content-Type: image/jpeg\r\n";
            response += "Content-Length: " + String(fb->len) + "\r\n\r\n";
        }
        server->sendContent(response);
        
        // Send image data
        client.write((char*)fb->buf, fb->len);
        server->sendContent("\r\n");
        
        esp_camera_fb_return(fb);
        
        delay(100); // ~10 FPS
    }
}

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

void CameraStream::handleNotFound() {
    server->send(404, "text/plain", "Not Found");
}

String CameraStream::getIPAddress() const {
    if (apStarted) {
        return apIP.toString();
    }
    return "Not Started";
}

