# ESP32-S3 Face Detection System

## Team:
- **Aiden Burke**
- **Ryland Edwards**
- **Ty Farrington**
- **Colin Treanor**

A real-time face detection system using machine learning on the ESP32-S3 microcontroller. Detects human faces in camera view and provides visual feedback via LEDs and a web interface.

![XIAO ESP32S3 Sense Device](images/device.jpg)

## What It Does

- **Detects faces** in real-time using a MobileNet-based ML model
- **Shows results** via RGB LED (flickers yellow when face detected)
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
- **Built-in RGB LED**: WS2812B NeoPixel on GPIO21
- **USB Cable**: For programming and power

## Device Architecture

![XIAO ESP32S3 Sense Pinout](images/pinout-diagram.jpg)

The XIAO ESP32S3 Sense is a compact development board featuring:

### Core Components

- **ESP32-S3 Microcontroller**: Dual-core 240MHz processor with 320KB RAM and 8MB Flash
- **GC2145 Camera Module**: Connected via FFC/FPC connector, captures 240x240 RGB565 images
- **Built-in RGB LED**: WS2812B NeoPixel on GPIO21 for status indication
- **USB-C Port**: For power, programming, and data communication

### Pin Configuration

**Camera Interface Pins:**
- **Data Bus**: D0-D7 (GPIO15-18, GPIO11-12, GPIO14, GPIO16) - 8-bit parallel data
- **Control Pins**: VSYNC (GPIO38), HREF (GPIO47), PCLK (GPIO13)
- **SCCB Interface**: SIOD (GPIO40), SIOC (GPIO39) - Camera configuration
- **Clock**: XCLK (GPIO10) - 20MHz camera clock

**Communication Interfaces:**
- **I2C**: SDA (GPIO5), SCL (GPIO6) - For sensor communication
- **SPI**: MOSI (GPIO9), MISO (GPIO8), SCK (GPIO7) - Available for expansion
- **UART**: TX (GPIO43), RX (GPIO44) - Serial communication

**Power & Ground:**
- **5V**: Power input/output
- **3V3**: 3.3V power rail
- **GND**: Ground connections

The board's castellated edges allow for easy integration into custom projects, while the built-in camera and RGB LED provide everything needed for this face detection application without external components.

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
2. No external components needed - uses built-in camera and RGB LED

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
   - RGB LED flickers yellow when face detected
   - RGB LED is off when no face detected
   - Web interface shows live stream and status
   - Serial Monitor shows detailed results

## How It Works

1. Camera captures 240x240 RGB565 images
2. Images are resized to 96x96 and converted to RGB888 for the model
3. Machine learning model (MobileNet) analyzes each frame
4. System determines if a face is present (0.5% confidence threshold)
5. Results displayed via:
   - RGB LED (flickers yellow when face detected)
   - Web interface (live stream + status)
   - Serial Monitor (detailed statistics)

## Web Interface

When connected to the WiFi network, open `http://192.168.4.1` to see:
- **Live camera stream** (240x240 RGB color)
- **Detection status** (Face detected / No face)
- **Statistics** (Total detections, faces detected, detection rate)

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
bool faceDetected = faceConfidence >= 0.005f;  // Change 0.005 to your value (0.0-1.0)
```

### Change LED Blink Rate

Edit `src/main.cpp`, find this line in `setLED()`:
```cpp
if (currentTime - lastBlinkTime >= 250) {  // Change 250 to adjust blink rate (milliseconds)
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
│   ├── camera.h/.cpp          # Camera functions
│   ├── camera_pins.h          # Camera pin definitions
│   ├── camera_stream.h/.cpp   # WiFi and web server
│   ├── edge-impulse-sdk/      # ML inference SDK
│   ├── model-parameters/      # Model metadata
│   └── tflite-model/          # Compiled ML model
├── images/                    # Documentation images
│   ├── device.jpg             # Device photo
│   ├── model-performance.jpg  # Model performance dashboard
│   └── pinout-diagram.jpg     # Pinout diagram
├── platformio.ini             # Build configuration
└── README.md                  # This file
```

## Technical Details

- **Model**: TensorFlow Lite (INT8 quantized MobileNetV1)
- **Input**: 96x96 RGB images (resized from 240x240 camera frames)
- **Output**: Face/No Face classification
- **Detection Threshold**: 0.5% confidence
- **Processing Speed**: ~100ms per frame
- **Frame Rate**: ~10 FPS
- **Memory**: ~300KB (model + runtime)
- **Power**: ~200-300mA

## Model Information

![Edge Impulse Model Performance](images/model-performance.jpg)

The ML model is trained using Edge Impulse with MobileNetV1 architecture and transfer learning, achieving exceptional performance:

### Model Performance Metrics

- **Overall Accuracy**: **99.95%** - Near-perfect classification performance
- **Area under ROC Curve**: **1.00** - Perfect separation between classes
- **Precision**: **1.00** - 100% of positive predictions are correct
- **Recall**: **1.00** - 100% of actual faces are detected
- **F1 Score**: **1.00** - Perfect balance of precision and recall

### Confusion Matrix Results

- **Faces Classified Correctly**: 100.0% (all faces detected)
- **No Faces Classified Correctly**: 99.9% (near-perfect negative detection)
- **False Positives**: 0.0% (no false face detections)
- **False Negatives**: 0.0% (no missed faces)

### Model Specifications

- **Input Size**: 96x96 pixels (RGB color)
- **Output**: 2 classes (Face, No Face)
- **Confidence Threshold**: 0.5% (very sensitive for reliable detection)
- **Quantization**: INT8 (reduces model size while maintaining accuracy)
- **Architecture**: MobileNetV1 with transfer learning
- **Training Method**: Edge Impulse Studio with transfer learning

The feature explorer visualization shows clear separation between "Faces" and "No Faces" classes, with only a single misclassified instance out of thousands of samples, demonstrating the model's robustness and reliability.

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
