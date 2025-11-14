#pragma once
#include <esp_camera.h>

bool init_camera();
camera_fb_t* capture_frame();
