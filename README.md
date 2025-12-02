# ESP32 Facial Recognition System

## Team

---

- Aiden Burke
- Ryland Edwards
- Ty Farrington
- Colin Treanor

---

A real-time facial recognition system running on ESP32-S3 that uses TensorFlow Lite Micro to perform on-device face classification. The system captures images from a camera module, processes them through a quantized neural network, and provides instant recognition results with visual feedback via an LED.

![Device](assets/device.jpg)

## Table of Contents

- [Overview](#overview)
- [Architecture](#architecture)
- [Hardware Requirements](#hardware-requirements)
- [Quick Start Guide](#quick-start-guide)
- [Project Structure](#project-structure)
- [How It Works](#how-it-works)
- [Model Details](#model-details)
- [Development Guide](#development-guide)
- [Troubleshooting](#troubleshooting)

## Overview

This project implements a complete facial recognition pipeline on the ESP32-S3 microcontroller using a two-stage deep learning architecture:

- **Autoencoder Feature Extraction**: Unsupervised learning compresses 96×96 images into compact 50-dimensional embeddings
- **DNN Embedding Network**: Supervised layers transform embeddings into discriminative 128-dimensional face representations
- **Classification Head**: Final layer outputs probability for face verification
- **Real-time Processing**: Captures and processes camera frames continuously
- **On-Device Inference**: Runs TensorFlow Lite Micro models directly on the ESP32-S3
- **INT8 Quantization**: Optimized model for efficient inference on embedded hardware
- **Visual Feedback**: Built-in LED indicates recognition status
- **Serial Debugging**: Base64-encoded images sent via serial for monitoring

The system uses a **transfer learning approach** where an autoencoder learns general face features from a large dataset (CelebA), then a DNN classifier fine-tunes these features for specific face recognition. The final deployed model combines both stages into a single efficient network that outputs a probability value (0-1) indicating whether the detected face matches the authorized person. This probability is compared against a threshold (0.57) to make the final decision.

## Architecture

![Pinout Diagram](assets/pinout-diagram.jpg)

### System Components

1. **Camera Module**: Captures 96x96 grayscale images
2. **Preprocessing**: Image normalization and quantization for model input
3. **Neural Network**: Multi-stage architecture combining autoencoder and classifier
   - **Autoencoder Encoder**: Compresses 9,216 pixels → 50-dimensional embedding
   - **DNN Embedding Layers**: Transforms embedding → 128-dimensional face representation
   - **Classification Head**: Outputs single probability value
4. **TensorFlow Lite Micro**: Interpreter with ESP-NN optimizations
5. **Classification**: Probability-based face verification
6. **Output**: LED status and serial debug output

### Model Architecture

The facial recognition system uses a **two-stage training approach**:

#### Stage 1: Autoencoder (Unsupervised Learning)

The autoencoder learns to compress and reconstruct face images, extracting meaningful features in the process:

- **Architecture**: Symmetric encoder-decoder network
  - **Encoder**: 9,216 → 200 → 160 → **50** (bottleneck/embedding)
  - **Decoder**: **50** → 160 → 200 → 9,216 (reconstruction)
- **Training**: Trained on CelebA dataset (~200K face images) using reconstruction loss
- **Purpose**: Learns general face features and dimensionality reduction
- **Output**: 50-dimensional compressed representation of input face

#### Stage 2: DNN Embedding + Classification (Supervised Learning)

A deep neural network is stacked on top of the frozen autoencoder encoder:

- **Architecture**:
  - **Input**: 50-dimensional embedding from autoencoder encoder
  - **DNN Layers**: 50 → 128 → 128 (with dropout for regularization)
  - **L2 Normalization**: Normalizes embeddings to unit sphere
  - **Classification Head**: 128 → 1 (sigmoid activation)
- **Training**: Contrastive learning on labeled face pairs (your face vs. others)
- **Purpose**: Learns discriminative features for face verification
- **Output**: Single probability value (0-1) indicating match likelihood

#### Combined Model (Deployment)

The final deployed model combines both stages into a single end-to-end network:

```
Input (96×96 grayscale) 
  → Autoencoder Encoder (9,216 → 200 → 160 → 50)
  → DNN Embedding (50 → 128 → 128)
  → Classification Head (128 → 1)
  → Output Probability
```

**Key Benefits**:
- **Efficient**: Autoencoder reduces input dimensionality by 99.5% (9,216 → 50), dramatically reducing computational requirements
- **Transfer Learning**: Leverages features learned from large unlabeled dataset (CelebA), enabling better generalization
- **Unsupervised Pre-training**: Autoencoder learns general face features without requiring labeled data
- **Discriminative**: DNN layers fine-tune embeddings for specific recognition task using labeled data
- **Compact**: INT8 quantization reduces model size by ~75% while maintaining accuracy
- **Robust**: Multi-stage architecture provides better feature extraction than single-stage networks

### Why Use an Autoencoder?

The autoencoder serves several critical functions in this facial recognition system:

1. **Dimensionality Reduction**: Compresses 9,216 input values to just 50 dimensions, reducing computational load by 99.5% while preserving essential face features

2. **Feature Learning**: Through unsupervised reconstruction, the encoder learns to extract meaningful facial features (eyes, nose, mouth, face shape) without requiring labeled training data

3. **Transfer Learning**: Pre-trained on CelebA dataset (200K+ faces), the encoder captures general face characteristics that transfer well to new faces

4. **Regularization**: The bottleneck (50 dimensions) forces the network to learn compact, essential features rather than memorizing training data

5. **Efficiency**: Smaller embedding space (50 vs 9,216) makes subsequent DNN layers much faster and more memory-efficient on embedded devices

6. **Robustness**: The compressed representation is more robust to variations in lighting, pose, and image quality

### Hardware Pin Configuration

The system is configured for the **Seeed XIAO ESP32S3** board:

| Pin | Function | GPIO |
|-----|----------|------|
| Camera Data Lines | Y2-Y9 | 15, 17, 18, 16, 14, 12, 11, 48 |
| Camera Control | XCLK, PCLK, VSYNC, HREF | 10, 13, 38, 47 |
| Camera I2C | SIOD, SIOC | 40, 39 |
| Status LED | Built-in LED | 21 |

### Memory Configuration

- **PSRAM**: Required for camera frame buffers (6MB tensor arena allocated in PSRAM)
- **Flash**: Custom partition scheme with 6.5MB app space
- **Model Size**: ~500KB (INT8 quantized TensorFlow Lite model)

## Hardware Requirements

- **Board**: Seeed XIAO ESP32S3 (with PSRAM)
- **Camera**: Compatible ESP32 camera module (OV2640 or similar)
- **USB Cable**: For programming and serial communication
- **Power**: USB power supply (5V, 500mA minimum)

### Software Requirements

- **PlatformIO**: Version 6.0 or later
- **Python 3.7+**: For serial image viewer tool (optional)
- **Serial Monitor**: For debugging output

## Quick Start Guide

### 1. Clone the Repository

```bash
git clone <repository-url>
cd ESP32-Facial-Recognition
```

### 2. Install PlatformIO

If you haven't installed PlatformIO:

```bash
# Using pip
pip install platformio

# Or install PlatformIO IDE extension in VS Code
```

### 3. Connect Hardware

1. Connect the camera module to the ESP32-S3 board according to the pinout diagram
2. Connect the board to your computer via USB
3. Ensure the board has PSRAM enabled (XIAO ESP32S3 has this by default)

### 4. Build and Upload

```bash
# Build the project
pio run

# Upload to device
pio run --target upload

# Monitor serial output
pio device monitor
```

### 5. Verify Operation

After uploading, you should see:

1. **Serial Output**: Camera initialization messages and inference timing
2. **LED Behavior**: 
   - **ON (LOW)**: Face recognized (authorized)
   - **OFF (HIGH)**: Face not recognized (unauthorized)
3. **Recognition Output**: Probability values and match status printed to serial

### 6. Optional: View Images via Serial

Use the included Python tool to view captured images:

```bash
# Install dependencies
pip install pyserial pillow

# Run the viewer (update serial port in script)
python serial_image_display.py
```

## Project Structure

```
ESP32-Facial-Recognition/
├── assets/                          # Documentation images
│   ├── device.jpg                   # Device photo
│   ├── pinout-diagram.jpg           # Hardware pinout
│   └── model-performance.jpg        # Model performance metrics
├── src/                             # Main source code
│   ├── main.cpp                     # Main application loop
│   ├── NeuralNetwork.h/.cpp         # TensorFlow Lite wrapper
│   ├── camera_pins.h                # Camera pin definitions
│   ├── face_recog_data.h            # Recognition threshold
│   ├── model.cc                     # Embedded TFLite model
│   └── img.h                        # Debug image data (optional)
├── lib/                             # External libraries
│   └── ESP_TF/                      # TensorFlow Lite Micro for ESP32
├── model/                           # Model files
│   ├── model-int8.tflite           # Quantized model (deployed)
│   └── model-float32.tflite         # Float32 model (reference)
├── autoencoder_best.keras           # Trained autoencoder model
├── dnn_embedding_model_best.keras   # Trained DNN embedding model
├── classification_model_int8.tflite  # Production classification model
├── embedding_model_int8.tflite      # Embedding model (reference)
├── *_quantization_params.json       # Quantization parameters
├── Dataset/                         # Training dataset
│   ├── Faces/                       # Positive samples
│   └── NoFaces/                     # Negative samples
├── autoencoder.ipynb                # Autoencoder training notebook
├── model.ipynb                      # DNN + classification training notebook
├── gen_model_cc.ipynb              # Model to C array conversion
├── platformio.ini                   # PlatformIO configuration
├── partitions_custom.csv            # Custom flash partition scheme
└── serial_image_display.py         # Python serial image viewer
```

## How It Works

### Processing Pipeline

1. **Image Capture**
   - Camera captures a frame at 96x96 resolution in grayscale
   - Frame buffer stored in PSRAM for efficient memory usage

2. **Preprocessing**
   - Extract center 96x96 region from camera frame
   - Normalize pixel values to [0, 1] range
   - Quantize to INT8 format: `int8_value = (normalized / scale) + zero_point`
   - Load into TensorFlow Lite input tensor

3. **Inference** (Multi-Stage Processing)
   - **Stage 1 - Autoencoder Encoder**: Compresses 96×96 image (9,216 values) through encoder layers (200 → 160 → 50 neurons) to extract compact face features
   - **Stage 2 - DNN Embedding**: Transforms 50-dim embedding through DNN layers (128 → 128 neurons) to create discriminative face representation
   - **Stage 3 - Classification**: Final layer outputs single probability value (0-1)
   - TensorFlow Lite Micro interpreter runs the quantized model end-to-end
   - ESP-NN optimized kernels accelerate fully-connected operations

4. **Classification**
   - Dequantize INT8 output: `probability = (output_int8 - zero_point) * scale`
   - Compare against threshold (0.57): `is_match = probability >= threshold`
   - Update LED status based on result

5. **Debug Output**
   - Convert frame to JPEG and encode as Base64
   - Send via serial with recognition results
   - Print timing information (preprocessing + inference)

### Model Architecture

The deployed model is an end-to-end network combining autoencoder encoder and DNN classifier:

**Network Structure**:
- **Input**: 96×96×1 grayscale image (9,216 values, INT8 quantized)
- **Autoencoder Encoder**: 9,216 → 200 → 160 → **50** (compressed embedding)
- **DNN Embedding**: **50** → 128 → 128 (discriminative features)
- **Classification Head**: 128 → **1** (probability output)
- **Output**: Single probability value (0-1, INT8 quantized)

**Quantization Parameters**: 
  - Input scale: 0.003922, zero_point: -128
  - Output scale: 0.003906, zero_point: -128
- **Threshold**: 0.57 (probability >= 0.57 = authorized face)

### Performance Metrics

![Model Performance](assets/model-performance.jpg)

**Inference Performance** (typical):
- Preprocessing: ~0-5 ms
- Inference: ~180-220 ms (on ESP32-S3)
- Total latency: ~200 ms per frame

**Model Characteristics**:
- Model size: ~500 KB (INT8 quantized)
- Memory usage: 6 MB tensor arena (PSRAM)
- Classification threshold: 0.57
- Frame rate: ~5 FPS (limited by inference time)

## Model Details

### Training Pipeline

The model training follows a **two-stage transfer learning approach**:

#### Stage 1: Autoencoder Training (Unsupervised)

1. **Dataset**: CelebA dataset (~200,000 face images) - no labels required
2. **Architecture**: Symmetric encoder-decoder
   - Encoder: 9,216 → 200 → 160 → 50 (bottleneck)
   - Decoder: 50 → 160 → 200 → 9,216 (reconstruction)
3. **Training**: 
   - Loss: Mean Squared Error (MSE) reconstruction loss
   - Optimizer: Adam with learning rate decay
   - Epochs: ~300-400 epochs with early stopping
   - Best validation loss: ~0.031
4. **Result**: Encoder learns to compress faces into 50-dimensional embeddings while preserving essential features

#### Stage 2: DNN Embedding + Classification (Supervised)

1. **Dataset**: Labeled face pairs (your face vs. other faces)
2. **Architecture**: Stacked on frozen autoencoder encoder
   - Input: 50-dim embedding from encoder (frozen)
   - DNN Layers: 50 → 128 → 128 (with dropout 0.3)
   - L2 Normalization: Normalizes embeddings to unit sphere
   - Classification Head: 128 → 1 (sigmoid)
3. **Training**:
   - Loss: Contrastive loss (minimize distance for same face, maximize for different faces)
   - Optimizer: Adam with learning rate 1e-6
   - Epochs: ~200 with early stopping
   - Validation accuracy: ~95.2% (at optimal threshold)
4. **Result**: DNN learns discriminative features for face verification

#### Stage 3: Model Export & Quantization

1. **Model Combination**: Freeze autoencoder encoder, combine with DNN layers
2. **Quantization**: Post-training INT8 quantization for ESP32 deployment
   - Reduces model size by ~75% (from ~2.3 MB to ~500 KB)
   - Maintains accuracy with minimal degradation
3. **Threshold Tuning**: Optimal threshold (0.57) determined via validation set
   - Validation metrics: 95.2% accuracy, 89.4% precision, 80.8% recall
4. **Model Conversion**: TensorFlow Lite conversion with quantization parameters
5. **Embedding**: Convert `.tflite` model to C array for deployment

### Model Files

**Training Artifacts**:
- **`autoencoder_best.keras`**: Trained autoencoder (full encoder-decoder)
- **`dnn_embedding_model_best.keras`**: Trained DNN embedding model (encoder + DNN layers)
- **`embedding_model_int8.tflite`**: Quantized embedding model (for reference)

**Deployment Models**:
- **`classification_model_int8.tflite`**: Production classification model (embedded in `src/model.cc`)
- **`classification_quantization_params.json`**: Quantization parameters for deployment
- **`model-int8.tflite`**: Alternative model file (can be swapped)

**Reference Data**:
- **`reference_embedding*.npy`**: Reference embeddings for similarity comparison (legacy)
- **`similarity_threshold.npy`**: Optimal threshold value

### Updating the Model

To update the model:

1. Train/export new `.tflite` model
2. Convert to C array:
   ```bash
   xxd -i model-int8.tflite > model_array.h
   ```
3. Update `src/model.cc` with new model data
4. Update quantization parameters in `src/face_recog_data.h` if changed
5. Rebuild and upload

## Development Guide

### Building from Source

```bash
# Install PlatformIO dependencies
pio lib install

# Build project
pio run

# Upload to device
pio run --target upload

# Monitor serial output
pio device monitor --baud 115200
```

### Configuration Options

**Camera Settings** (`src/main.cpp`):
- `INPUT_W`, `INPUT_H`: Model input dimensions (96x96)
- `FRAMESIZE_96X96`: Camera frame size
- `PIXFORMAT_GRAYSCALE`: Grayscale format for model input

**Model Settings** (`src/face_recog_data.h`):
- `similarity_threshold`: Classification threshold (default: 0.57)

**Memory Settings** (`src/NeuralNetwork.cpp`):
- `kTensorArenaSize`: Tensor arena size (6 MB, must fit in PSRAM)

### Debugging

**Serial Output**:
- Camera initialization status
- PSRAM availability and usage
- Inference timing breakdown
- Recognition probability and result
- Base64-encoded images (for visualization)

**LED Indicators**:
- LED ON: Face recognized (authorized)
- LED OFF: Face not recognized (unauthorized)

**Common Issues**:
- **Camera init failed**: Check pin connections and power supply
- **PSRAM not found**: Ensure board has PSRAM enabled
- **Out of memory**: Reduce `kTensorArenaSize` or use smaller model
- **Poor recognition**: Adjust threshold or retrain model with more data

### Serial Image Viewer

The `serial_image_display.py` tool provides a GUI for:
- Viewing captured images in real-time
- Displaying recognition probability and status
- Showing inference timing information
- Saving images for analysis

**Usage**:
1. Update `SERIAL_PORT` in the script to match your device
2. Run: `python serial_image_display.py`
3. Click "Connect" to start receiving images
4. Enable "Auto-save" to automatically save captures

## Troubleshooting

### Camera Not Initializing

- Verify all camera pins are connected correctly
- Check power supply (camera needs stable 3.3V)
- Ensure PSRAM is available (required for frame buffers)
- Try different camera module if issues persist

### Poor Recognition Accuracy

- Ensure good lighting conditions
- Face should be centered and clearly visible
- Adjust `similarity_threshold` in `face_recog_data.h`
- Retrain model with more diverse training data
- Check that camera focus is correct

### Memory Issues

- Verify PSRAM is detected (check serial output)
- Reduce `kTensorArenaSize` if PSRAM is limited
- Ensure custom partition scheme has enough app space
- Check for memory leaks in custom code

### Serial Communication Issues

- Verify baud rate is 115200
- Check USB cable and port connections
- Try different USB port or cable
- Close other applications using the serial port

## License

This project is licensed under the MIT License - see the LICENSE file for details.

## Acknowledgments

- TensorFlow Lite Micro for embedded ML inference
- ESP-NN optimized kernels for ESP32-S3
- Seeed Studio for XIAO ESP32S3 hardware platform

## Contributing

Contributions are welcome! Please feel free to submit a Pull Request.

---

**Note**: This system is designed for demonstration and educational purposes. For production security applications, additional measures such as liveness detection, anti-spoofing, and secure storage should be implemented.
