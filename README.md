# ESP32-S3 Face Detection System

A real-time face detection system using machine learning on the ESP32-S3 microcontroller. Detects human faces in camera view and provides visual feedback via LEDs and a web interface.

## What It Does

- **Detects faces** in real-time using a MobileNet-based ML model
- **Shows results** via LED indicators (Green = Face, Red = No Face)
- **Web interface** for live camera stream and detection status
- **Serial output** with detailed detection statistics

## Features

- Real-time face detection using Edge Impulse ML model
- Camera support (96x96 RGB images)
- WiFi Access Point with web interface
- Live camera stream viewing
- LED visual feedback
- Serial Monitor statistics

## Hardware Requirements

- **ESP32-S3 Board**: Seeed Studio XIAO ESP32S3 Sense (or compatible)
- **Camera**: GC2145 (included on XIAO ESP32S3 Sense)
- **External LEDs** (optional):
  - Green LED
  - Red LED 
- **USB Cable**: For programming and power

## Software Requirements

- **PlatformIO**: Install the PlatformIO IDE extension in VS Code, or download from [platformio.org](https://platformio.org/)

## Quick Start

### 1. Install PlatformIO

**VS Code:**
1. Open VS Code
2. Go to Extensions (Ctrl+Shift+X)
3. Search for "PlatformIO IDE"
4. Click Install

**Or download standalone from:** [platformio.org](https://platformio.org/)

### 2. Connect Hardware

1. Connect ESP32-S3 to computer via USB
2. (Optional) Connect LEDs to pins 2 and 3 with 220Ω resistors

### 3. Build and Upload

**In VS Code:**
1. Open this project folder
2. Click PlatformIO icon in left sidebar
3. Click "Build" (checkmark icon)
4. Click "Upload" (→ icon)
5. Click "Serial Monitor" (plug icon)

**Or using command line:**
```bash
pio run --target upload
pio device monitor
```

### 4. Use It

1. **Serial Monitor** (115200 baud) will show:
   ```
   =================================
   ESP32-S3 Face Detection System
   =================================
   
   Initializing camera...
   Camera initialized successfully
   
   Starting WiFi Access Point...
   Access Point started
     Network: ESP32-FaceDetection
     Password: network123
     IP: 192.168.4.1
   ```

2. **Connect to WiFi:**
   - Network: `ESP32-FaceDetection`
   - Password: `network123`
   - Open browser: `http://192.168.4.1`

3. **Point camera at a face:**
   - Green LED lights up when face detected
   - Red LED lights up when no face
   - Web interface shows live stream and status
   - Serial Monitor shows detailed results

## How It Works

1. Camera captures 96x96 RGB images
2. Machine learning model (MobileNet) analyzes each frame
3. System determines if a face is present (70% confidence threshold)
4. Results displayed via:
   - LEDs (Green/Red)
   - Web interface (live stream + status)
   - Serial Monitor (detailed statistics)

## Web Interface

When connected to the WiFi network, open `http://192.168.4.1` to see:
- **Live camera stream** (96x96 RGB color)
- **Detection status** (Face detected / No face)
- **Confidence scores** (Face % / No Face %)
- **Statistics** (Total detections, success rate)

## Serial Monitor Output

```
=================================
ESP32-S3 Face Detection System
=================================

Initializing camera...
Camera initialized successfully

Starting WiFi Access Point...
Access Point started
  Network: ESP32-FaceDetection
  Password: network123
  IP: 192.168.4.1

=================================
System Ready!
=================================

Starting face detection loop...

[Detection #1] FACE DETECTED (Face: 85.23%, No Face: 14.77%) | Success Rate: 100.0%
[Detection #2] No Face (Face: 12.45%, No Face: 87.55%) | Success Rate: 50.0%
```

## Customization

### Change Detection Threshold

Edit `src/main.cpp`, find this line:
```cpp
bool faceDetected = faceConfidence > 0.7f;  // Change 0.7 to your value (0.0-1.0)
```

### Change LED Pins

Edit `src/main.cpp`:
```cpp
#define LED_RED   3   // Change to your pin
#define LED_GREEN 2   // Change to your pin
```

### Change WiFi Credentials

Edit `src/main.cpp`, find this line:
```cpp
cameraStream.begin("ESP32-FaceDetection", "network123");
```

## Troubleshooting

### Camera Not Working
- Check camera connections
- Verify board has camera module
- Try unplugging/replugging USB cable
- Check Serial Monitor for error messages

### WiFi Not Showing Up
- Wait 10-15 seconds after upload for AP to start
- Check Serial Monitor for WiFi status
- Try resetting the board
- Verify WiFi is enabled in code

### Build Errors
```bash
pio run --target clean
pio run
```

### Upload Errors
- Press and hold BOOT button while uploading
- Use a data USB cable (not just power)
- Try a different USB port
- Reduce upload speed in `platformio.ini` if needed

### Model Not Working
- Verify model files are in `src/tflite-model/` and `src/model-parameters/`
- Check Serial Monitor for inference errors
- Ensure camera resolution matches model input (96x96)

## Project Structure

```
ESP32-Facial-Recognition/
├── src/
│   ├── main.cpp              # Main application
│   ├── camera.h/.cpp         # Camera functions
│   ├── camera_pins.h         # Camera pin definitions
│   ├── camera_stream.h/.cpp # WiFi and web server
│   ├── edge-impulse-sdk/     # ML inference SDK
│   ├── model-parameters/     # Model metadata
│   └── tflite-model/         # Compiled ML model
├── platformio.ini            # Build configuration
└── README.md                 # This file
```

## Technical Details

- **Model**: TensorFlow Lite (INT8 quantized MobileNet)
- **Input**: 96x96 RGB images
- **Output**: Face/No Face classification
- **Detection Speed**: ~100-200ms per frame
- **Frame Rate**: ~5-10 FPS
- **Memory**: ~300KB (model + runtime)
- **Power**: ~200-300mA

## Model Information

The ML model is trained using Edge Impulse with MobileNetV1 architecture:
- **Input Size**: 96x96 pixels (RGB color)
- **Output**: 2 classes (Face, No Face)
- **Confidence Threshold**: 70%
- **Quantization**: INT8 (reduces model size)

To retrain or update the model:
1. Train in Edge Impulse Studio
2. Deploy as C++ library
3. Replace files in `src/tflite-model/` and `src/model-parameters/`

## Support & Resources

- **Edge Impulse**: [docs.edgeimpulse.com](https://docs.edgeimpulse.com/)
- **ESP32-S3**: [docs.espressif.com](https://docs.espressif.com/)
- **PlatformIO**: [docs.platformio.org](https://docs.platformio.org/)

---

**Ready to use!** Just build, upload, connect to WiFi, and point the camera at a face.
