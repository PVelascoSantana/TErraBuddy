/** @brief Optional private WiFi credentials; no secrets belong in public source. */
#pragma once
#if __has_include("LocalSecrets.h")
#include "LocalSecrets.h"
#endif
#ifndef TERRABUDDY_WIFI_SSID
#define TERRABUDDY_WIFI_SSID ""
#endif
#ifndef TERRABUDDY_WIFI_PASSWORD
#define TERRABUDDY_WIFI_PASSWORD ""
#endif
