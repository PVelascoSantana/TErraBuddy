// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file ManagementApi.h
 *  @brief Validates HTTP management requests and queues owner-loop actions.
 */

#pragma once

#include "Catalogue.h"
#include "DeviceSettings.h"
#include <esp_http_server.h>

/** @brief Routes configuration requests without accessing mutable GPSAM managers. */
class ManagementApi {
public:
    void configure(ContextMailbox& commands, SessionContext& context) {
        mailbox = &commands;
        session = &context;
    }

    void configureSettings(DeviceSettings& value) {
        settings = &value;
    }

    bool configured() const {
        return mailbox && session;
    }

    esp_err_t handle(httpd_req_t* request, const char* path, const MonitoringSnapshot& snapshot, char* output, size_t capacity);

private:
    DeviceSettings* settings = nullptr;
    ContextMailbox* mailbox = nullptr;
    SessionContext* session = nullptr;
    ContextCommand candidateBuffer{};
};
