#pragma once

#include <stdarg.h>
#include "esp_log_level.h"

typedef void (*web_ws_callback)(const char* msg);

typedef void (*web_log_callback)(esp_log_level_t level, const char* tag, const char* fmt, ...);

void web_start(web_ws_callback rx_cb, web_log_callback log_cb);

void web_broadcast(const char* msg);

int web_broadcastf(const char* fmt, va_list args);
