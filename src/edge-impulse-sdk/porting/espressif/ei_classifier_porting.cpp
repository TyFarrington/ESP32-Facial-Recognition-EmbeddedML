/* The Clear BSD License
 *
 * Copyright (c) 2025 EdgeImpulse Inc.
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted (subject to the limitations in the disclaimer
 * below) provided that the following conditions are met:
 *
 *   * Redistributions of source code must retain the above copyright notice,
 *   this list of conditions and the following disclaimer.
 *
 *   * Redistributions in binary form must reproduce the above copyright
 *   notice, this list of conditions and the following disclaimer in the
 *   documentation and/or other materials provided with the distribution.
 *
 *   * Neither the name of the copyright holder nor the names of its
 *   contributors may be used to endorse or promote products derived from this
 *   software without specific prior written permission.
 *
 * NO EXPRESS OR IMPLIED LICENSES TO ANY PARTY'S PATENT RIGHTS ARE GRANTED BY
 * THIS LICENSE. THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
 * CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
 * PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER
 * IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

#include "../ei_classifier_porting.h"
#if EI_PORTING_ESPRESSIF == 1

#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include <cstring>
// Include FreeRTOS for delay
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// for millis and micros
#include "esp_timer.h"
#include "esp_idf_version.h"

// memory handling
#include "esp_heap_caps.h"

// For direct Serial output in debug
#if defined(ARDUINO)
#include <Arduino.h>
#endif

#define EI_WEAK_FN __attribute__((weak))

EI_WEAK_FN EI_IMPULSE_ERROR ei_run_impulse_check_canceled() {
    return EI_IMPULSE_OK;
}

EI_WEAK_FN EI_IMPULSE_ERROR ei_sleep(int32_t time_ms) {
    vTaskDelay(time_ms / portTICK_RATE_MS);
    return EI_IMPULSE_OK;
}

uint64_t ei_read_timer_ms() {
    return esp_timer_get_time()/1000;
}

uint64_t ei_read_timer_us() {
    return esp_timer_get_time();
}

void ei_putchar(char c)
{
    /* Send char to serial output */
    putchar(c);
}

/**
 *  Printf function uses vsnprintf and output using USB Serial
 */
__attribute__((weak)) void ei_printf(const char *format, ...) {
    static char print_buf[1024] = { 0 };

    va_list args;
    va_start(args, format);
    int r = vsnprintf(print_buf, sizeof(print_buf), format, args);
    va_end(args);

    if (r > 0) {
       printf(print_buf);
    }
}

__attribute__((weak)) void ei_printf_float(float f) {
    ei_printf("%f", f);
}

// we use alligned alloc instead of regular malloc
// due to https://github.com/espressif/esp-nn/issues/7
__attribute__((weak)) void *ei_malloc(size_t size) {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 2, 1)
    // For large allocations (like tensor arena ~334KB), prefer PSRAM
    if (size > 50000) {  // 50KB threshold - tensor arena is ~334KB
        #if defined(ARDUINO)
        Serial.print("DEBUG: ei_malloc attempting PSRAM allocation of ");
        Serial.print(size);
        Serial.println(" bytes");
        Serial.flush();
        #else
        ei_printf("DEBUG: ei_malloc attempting PSRAM allocation of %zu bytes\n", size);
        #endif
        void* ptr = heap_caps_aligned_alloc(16, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (ptr) {
            #if defined(ARDUINO)
            Serial.print("DEBUG: ei_malloc PSRAM allocation successful at 0x");
            Serial.println((uint32_t)ptr, HEX);
            Serial.flush();
            #else
            ei_printf("DEBUG: ei_malloc PSRAM allocation successful at %p\n", ptr);
            #endif
            return ptr;
        }
        #if defined(ARDUINO)
        Serial.println("DEBUG: ei_malloc PSRAM allocation failed, falling back to regular RAM");
        Serial.flush();
        #else
        ei_printf("DEBUG: ei_malloc PSRAM allocation failed, falling back to regular RAM\n");
        #endif
        // Fallback to default if PSRAM fails
    }
    return heap_caps_aligned_alloc(16, size, MALLOC_CAP_DEFAULT);
#else
    return aligned_alloc(16, size);
#endif
#endif
    return malloc(size);
}

__attribute__((weak)) void *ei_calloc(size_t nitems, size_t size) {
#if defined(CONFIG_IDF_TARGET_ESP32S3)
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 2, 1)
    size_t total_size = nitems * size;
    // For large allocations (tensor arena) and overflow buffers, prefer PSRAM
    // Lower threshold to catch ALL overflow buffers (576 bytes) and tensor arena (334KB)
    if (total_size > 100) {  // 100 byte threshold - catches ALL overflow buffers and tensor arena
        #if defined(ARDUINO)
        Serial.print("DEBUG: ei_calloc attempting PSRAM allocation of ");
        Serial.print(total_size);
        Serial.print(" bytes (nitems=");
        Serial.print(nitems);
        Serial.print(", size=");
        Serial.print(size);
        Serial.println(")");
        Serial.flush();
        #else
        ei_printf("DEBUG: ei_calloc attempting PSRAM allocation of %zu bytes (nitems=%zu, size=%zu)\n", total_size, nitems, size);
        #endif
        
        void* ptr = heap_caps_aligned_alloc(16, total_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (ptr) {
            memset(ptr, 0, total_size);
            #if defined(ARDUINO)
            Serial.print("DEBUG: ei_calloc PSRAM allocation successful at 0x");
            Serial.println((uint32_t)ptr, HEX);
            Serial.flush();
            #else
            ei_printf("DEBUG: ei_calloc PSRAM allocation successful at %p\n", ptr);
            #endif
            return ptr;
        }
        #if defined(ARDUINO)
        Serial.println("DEBUG: ei_calloc PSRAM allocation failed, falling back to regular RAM");
        Serial.flush();
        #else
        ei_printf("DEBUG: ei_calloc PSRAM allocation failed, falling back to regular RAM\n");
        #endif
        // Fallback to default if PSRAM fails
    }
    return heap_caps_calloc(nitems, size, MALLOC_CAP_DEFAULT);
#else
    void *p;
    p = aligned_alloc(16, nitems * size);
    if (p == nullptr)
        return p;

    memset(p, '\0', nitems * size);
    return p;
#endif
#endif
    return calloc(nitems, size);
}

__attribute__((weak)) void ei_free(void *ptr) {
    free(ptr);
}

#if defined(__cplusplus) && EI_C_LINKAGE == 1
extern "C"
#endif
__attribute__((weak)) void DebugLog(const char* s) {
    ei_printf("%s", s);
}

#endif // EI_PORTING_ESPRESSIF == 1
