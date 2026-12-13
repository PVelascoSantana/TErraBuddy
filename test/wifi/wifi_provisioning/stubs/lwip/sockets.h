/** @file sockets.h @brief Simulate IPv4 and IPv6 socket addresses for portal routing checks. */
#pragma once
#include <sys/socket.h>
#include <netinet/in.h>
#include <cstring>
#define CONFIG_LWIP_IPV6 1
extern int fakeSocketMode;

inline int mockGetsockname(int, sockaddr* out, socklen_t* len) {
    if (fakeSocketMode == 6) {
        sockaddr_in6 a{};
        a.sin6_family = AF_INET6;
        unsigned char b[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 192, 168, 4, 1};
        memcpy(&a.sin6_addr, b, 16);
        memcpy(out, &a, sizeof(a));
        *len = sizeof(a);
    }
    else {
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(fakeSocketMode == 4 ? 0xc0a80401 : 0xc0a80164);
        memcpy(out, &a, sizeof(a));
        *len = sizeof(a);
    }

    return 0;
}

#define getsockname mockGetsockname
