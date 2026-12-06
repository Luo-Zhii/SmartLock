#pragma once
#include "Arduino.h"
typedef int esp_err_t;
#define ESP_OK 0
enum { LEDC_CHANNEL_0 = 0 }; enum { LEDC_TIMER_0 = 0 };
enum pixformat_t { PIXFORMAT_JPEG };
enum framesize_t { FRAMESIZE_QVGA, FRAMESIZE_VGA };
enum { CAMERA_FB_IN_PSRAM, CAMERA_FB_IN_DRAM }; enum { CAMERA_GRAB_LATEST };
struct camera_config_t { int ledc_channel, ledc_timer, pin_d0, pin_d1, pin_d2, pin_d3, pin_d4, pin_d5, pin_d6, pin_d7, pin_xclk, pin_pclk, pin_vsync, pin_href, pin_sccb_sda, pin_sccb_scl, pin_pwdn, pin_reset, xclk_freq_hz; pixformat_t pixel_format; framesize_t frame_size; int jpeg_quality, fb_count, fb_location, grab_mode; };
struct camera_fb_t { uint8_t* buf; size_t len; };
extern camera_config_t g_cam_cfg; extern int g_cam_init_err; extern int g_fb_out;
inline esp_err_t esp_camera_init(const camera_config_t* c) { g_cam_cfg = *c; return g_cam_init_err; }
inline camera_fb_t* esp_camera_fb_get() { static uint8_t jpg[] = {0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0xFF, 0xD9}; static camera_fb_t fb{jpg, sizeof jpg}; g_fb_out++; return &fb; }
inline void esp_camera_fb_return(camera_fb_t*) { g_fb_out--; }
inline bool psramFound() { return true; }
inline void* ps_malloc(size_t n) { return malloc(n); }
