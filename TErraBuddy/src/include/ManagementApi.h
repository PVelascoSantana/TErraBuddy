/** @brief HTTP validation/queue adapter. Never touches GPSAM managers. */
#pragma once

#include "Catalogue.h"
#include "DeviceSettings.h"
#include <esp_http_server.h>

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
