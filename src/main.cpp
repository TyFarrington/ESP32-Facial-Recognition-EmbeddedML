// 
// VWW - Person Detection
// 
// (C) 2023 Heechul Yun <heechul.yun@ku.edu>
//   
// Licensed under MIT License
// 
// Description:
// This is a simple person detection program using ESP32-S3 camera.
// The program uses a pre-trained neural network model to detect a person in the image.
// The result is shown on the serial monitor and the built-in LED.
//

#include "esp_camera.h"
#include "esp_timer.h"
#include "img_converters.h"
#include "Arduino.h"
#include "fb_gfx.h"
#include "soc/soc.h" //disable brownout problems
#include "soc/rtc_cntl_reg.h"  //disable brownout problems
#include "base64.h"
#include "NeuralNetwork.h"
#include "face_recog_data.h"

#define CAMERA_MODEL_XIAO_ESP32S3 // Has PSRAM
#include "camera_pins.h"

#define INPUT_W 96
#define INPUT_H 96
#define LED_BUILT_IN 21

#define DEBUG_TFLITE 0

#if DEBUG_TFLITE==1
//#include "img.h"  // Use a static image for debugging
#endif

NeuralNetwork *g_nn;

// Save photo as JPEG and send via Serial
void photo_save(camera_fb_t *fb, const char * fileName) {
  if (!fb) {
    Serial.println("Failed to get camera frame buffer");
    return;
  }
  
  // Convert to JPEG if not already
  uint8_t *jpg_buf = fb->buf;
  size_t jpg_len = fb->len;
  bool need_free = false;
  
  if(fb->format != PIXFORMAT_JPEG) {
    bool converted = fmt2jpg(fb->buf, fb->len, fb->width, fb->height, fb->format, 80, &jpg_buf, &jpg_len);
    if(!converted) {
      Serial.println("JPEG conversion failed");
      return;
    }
    need_free = true;
  }
  
  // Send JPEG via Serial as Base64
  Serial.println("\n=== IMAGE START ===");
  // Serial.printf("Filename: %s\r\n", fileName);
  // Serial.printf("Size: %d bytes\r\n", jpg_len);
  
  // Encode and send
  String encoded_str = base64::encode(jpg_buf, jpg_len);
  Serial.println(encoded_str);
  Serial.println("=== IMAGE END ===");
  Serial.println("Photo sent via Serial");
  
  // Free JPEG buffer if we allocated it
  if(need_free) {
    free(jpg_buf);
  }
}


/**
 * Compute cosine similarity between two INT8 embeddings
 * Handles quantization: dequantized_value = (quantized_value - zero_point) * scale
 * With scale=0.0078125 (1/128) and zero_point=0, the scale factors cancel out in cosine similarity
 */
float cosine_similarity_int8(const int8_t* embedding1, const int8_t* embedding2, int dim) {
    // Since both embeddings use same scale (0.0078125) and zero_point (0):
    // dot(a_deq, b_deq) = dot(a_q * scale, b_q * scale) = scale² * dot(a_q, b_q)
    // ||a_deq||² = scale² * ||a_q||²
    // cosine_sim = (scale² * dot) / (scale * ||a|| * scale * ||b||) = dot / (||a|| * ||b||)
    // The scale factors cancel out, so we can work with quantized values directly
    
    int32_t dot_product = 0;
    int32_t norm1 = 0;
    int32_t norm2 = 0;
    
    for (int i = 0; i < dim; i++) {
        dot_product += (int32_t)embedding1[i] * (int32_t)embedding2[i];
        norm1 += (int32_t)embedding1[i] * (int32_t)embedding1[i];
        norm2 += (int32_t)embedding2[i] * (int32_t)embedding2[i];
    }
    
    // Compute cosine similarity
    float norm1_sqrt = sqrtf((float)norm1);
    float norm2_sqrt = sqrtf((float)norm2);
    
    if (norm1_sqrt == 0.0f || norm2_sqrt == 0.0f) {
        return 0.0f;
    }
    
    return (float)dot_product / (norm1_sqrt * norm2_sqrt);
}

/**
 * Verify if the captured face matches the reference face
 * Works directly with INT8 quantized embeddings
 */
bool verify_face_int8(const int8_t* captured_embedding_int8) {
    // Print first 10 values of captured embedding
    // Serial.print("Captured embedding (first 10): ");
    // for (int i = 0; i < 128; i++) {
    //     Serial.printf("%d ", captured_embedding_int8[i]);
    // }
    // Serial.println();
    
    // // Print first 10 values of reference embedding
    // Serial.print("Reference embedding (first 10): ");
    // for (int i = 0; i < 10; i++) {
    //     Serial.printf("%d ", reference_embedding[i]);
    // }
    // Serial.println();
    
    float similarity = cosine_similarity_int8(
        captured_embedding_int8, 
        reference_embedding, 
        EMBEDDING_DIM
    );
    
    Serial.printf("Similarity: %.4f (threshold: %.4f)\n", 
                  similarity, similarity_threshold);
    
    return similarity >= similarity_threshold;
}

// Get image from camera frame buffer and convert it to the input tensor
int GetImage(camera_fb_t * fb, TfLiteTensor* input) 
{
  assert(fb->format == PIXFORMAT_GRAYSCALE);

  int post = 0;
  int startx = (fb->width - INPUT_W) / 2;
  int starty = (fb->height - INPUT_H);
  
  // Print input tensor info
  Serial.printf("Input tensor type: %d (0=float32, 9=int8)\n", input->type);
  Serial.printf("Input scale: %.6f, zero_point: %d\n", 
                input->params.scale, input->params.zero_point);
  
  if (input->type == kTfLiteFloat32) {
    float *image_data = input->data.f;
    for (int y = 0; y < INPUT_H; y++) {
      for (int x = 0; x < INPUT_W; x++) {
        int getPos = (starty + y) * fb->width + startx + x;
        image_data[post] = fb->buf[getPos] / 255.0f; // Normalize to 0-1
        post++;
      }
    }
    // Print first few input values
    // Serial.print("Input values (first 10): ");
    // for (int i = 0; i < 10; i++) {
    //   Serial.printf("%.3f ", image_data[i]);
    // }
    // Serial.println();
  } else if (input->type == kTfLiteInt8) {
    int8_t *image_data = input->data.int8;
    int zero_point = input->params.zero_point;
    for (int y = 0; y < INPUT_H; y++) {
      for (int x = 0; x < INPUT_W; x++) {
        int getPos = (starty + y) * fb->width + startx + x;
        // Convert uint8 grayscale to int8 with zero point
        // For zero_point=-128: int8_value = uint8_value - 128
        image_data[post] = (int8_t)(fb->buf[getPos] + zero_point);
        post++;
      }
    }
    // Print first few input values
    // Serial.print("Input values (first 10): ");
    // for (int i = 0; i < 10; i++) {
    //   Serial.printf("%d ", image_data[i]);
    // }
    // Serial.println();
  }
  
  return 0;
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); //disable brownout detector
 
  Serial.begin(115200);

  while(!Serial) {
    static int retries = 0;
    delay(1000); // Wait for serial monitor to open
    if (retries++ > 5) {
      break;
    }
  } // When the serial monitor is turned on, the program starts to execute
  
  Serial.setDebugOutput(false);
  
  // Check PSRAM
  Serial.println("\n=== PSRAM Status ===");
  if (psramFound()) {
    Serial.println("PSRAM: Found and enabled");
    Serial.printf("Total PSRAM: %d bytes (%.2f MB)\n", ESP.getPsramSize(), ESP.getPsramSize() / (1024.0 * 1024.0));
    Serial.printf("Free PSRAM: %d bytes (%.2f MB)\n", ESP.getFreePsram(), ESP.getFreePsram() / (1024.0 * 1024.0));
  } else {
    Serial.println("PSRAM: NOT FOUND - Camera may not work properly!");
  }
  Serial.println("====================\n");
  
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.frame_size = FRAMESIZE_96X96;
  config.pixel_format = PIXFORMAT_GRAYSCALE; // PIXFORMAT_JPEG; // for streaming
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.jpeg_quality = 12;
  config.fb_count = 1;
  
  // Pin for LED
  pinMode(LED_BUILT_IN, OUTPUT); // Set the pin as output

  // Camera init
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x", err);
    return;
  }

  Serial.printf("Camera init success!\n");
  Serial.printf("frame_size=%d\n", config.frame_size);
  Serial.printf("pixel_format=%d\n", config.pixel_format);

  // Initialize neural network
  Serial.println("Initializing neural network...");
  g_nn = new NeuralNetwork();

}

// Main loop
void loop() {

  camera_fb_t * fb = NULL;
  esp_err_t res = ESP_OK;

  fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed");
    res = ESP_FAIL;
  } else {
    if(fb){
      uint64_t start, dur_prep, dur_infer; // Timing variables
      
      // Use camera image - preprocess and load into input tensor
      start = esp_timer_get_time();
      GetImage(fb, g_nn->getInput());
      dur_prep = esp_timer_get_time() - start;
      
      // Run inference
      start = esp_timer_get_time();
      photo_save(fb, "capture.jpg");
      g_nn->predict();
      dur_infer = esp_timer_get_time() - start;
      Serial.printf("Preprocessing: %llu ms, Inference: %llu ms\n", dur_prep/1000, dur_infer/1000);

      // Get the embedding output (should be 128-dimensional)
      TfLiteTensor* output = g_nn->getOutput();
      
      // Print output tensor information
      // Serial.printf("Output tensor type: %d (0=float32, 1=int32, 9=int8)\n", output->type);
      // Serial.printf("Output tensor dims: %d\n", output->dims->size);
      // if (output->dims->size > 0) {
      //   Serial.printf("Output tensor shape: [");
      //   for (int i = 0; i < output->dims->size; i++) {
      //     Serial.printf("%d", output->dims->data[i]);
      //     if (i < output->dims->size - 1) Serial.printf(", ");
      //   }
      //   Serial.printf("]\n");
      // }
      // Serial.printf("Output scale: %.6f, zero_point: %d\n", 
      //               output->params.scale, output->params.zero_point);
      
      // Check output type and compare with reference embedding
      bool is_match = false;
      if (output->type == kTfLiteInt8) {
        // Direct INT8 comparison
        int8_t* embedding = output->data.int8;
        is_match = verify_face_int8(embedding);
      } else if (output->type == kTfLiteFloat32) {
        // Float output - print first few values
        Serial.println("Float output detected");
        float* embedding_float = output->data.f;
        Serial.print("Output values (first 10): ");
        for (int i = 0; i < 10; i++) {
          Serial.printf("%.3f ", embedding_float[i]);
        }
        Serial.println();
        // You might need to quantize this or update the comparison function
      }
      
      if (is_match) {
        Serial.println("Face MATCH - Authorized");
        digitalWrite(LED_BUILT_IN, LOW); //Turn on
      } else {
        Serial.println("Face NOT MATCH - Unauthorized");
        digitalWrite(LED_BUILT_IN, HIGH); //Turn off
      }
      esp_camera_fb_return(fb);
      fb = NULL;
    }
  }
}