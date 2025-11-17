#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include <Arduino.h>

class CameraStream {
private:
    WebServer* server;
    bool apStarted;
    String apSSID;
    String apPassword;
    IPAddress apIP;
    
    // Face detection status
    bool lastFaceDetected;
    float lastFaceConfidence;
    float lastNoFaceConfidence;
    unsigned long detectionCount;
    unsigned long faceDetectedCount;
    
    void handleRoot();
    void handleStream();
    void handleStatus();
    void handleNotFound();
    
public:
    CameraStream();
    ~CameraStream();
    
    bool begin(const char* ssid = "ESP32-FaceDetection", const char* password = "");
    void update();
    void updateStatus(bool faceDetected, float faceConfidence, float noFaceConfidence);
    bool isActive() const { return apStarted; }
    String getIPAddress() const;
};

