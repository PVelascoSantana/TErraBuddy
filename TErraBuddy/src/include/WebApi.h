// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file WebApi.h
 *  @brief Serves monitoring assets and validated configuration routes.
 */

#pragma once

#include "MonitoringJson.h"
#include <esp_http_server.h>

class ManagementApi;

/** @brief Hosts LittleFS assets and API requests in a separate HTTP task. */
class WebApi {
public:
    /** @brief Attaches handlers for validated configuration requests. */
    void configure(ManagementApi& api) {
        management = &api;
    }

    /** @brief Starts the HTTP service without blocking sensor acquisition. */
    bool begin(MonitoringPublisher& publisher);
    /** @brief Stops the HTTP service before WiFi provisioning. */
    bool end();

    bool active() const {
        return server != nullptr;
    }

    static constexpr unsigned STACK_BYTES = 6144;
    static constexpr unsigned MAX_SOCKETS = 4;

private:
    ManagementApi* management = nullptr;
    httpd_handle_t server = nullptr;
    MonitoringPublisher* publisher = nullptr;
    MonitoringSnapshot snapshot{};

    // Single HTTP task: shared request scratch storage, not allocated per connection.
    char json[MonitoringJson::CAPACITY]{};
    char chunk[1024]{};

    static esp_err_t handle(httpd_req_t* request);
    esp_err_t respond(httpd_req_t* request);
    esp_err_t asset(httpd_req_t* request, const char* path, const char* type);
};
