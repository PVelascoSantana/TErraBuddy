/** @file esp_netif.h @brief Provide a test network interface name for portal binding. */
#pragma once
#include <cstring>
using esp_netif_t = int;

inline esp_netif_t* esp_netif_get_handle_from_ifkey(const char*) {
    static int n;

    return &n;
}

inline int esp_netif_get_netif_impl_name(esp_netif_t*, char* name) {
    strcpy(name, "ap0");

    return 0;
}
