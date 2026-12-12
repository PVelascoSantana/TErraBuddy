/** @brief Read-only esp_http_server adapter. One server task owns its scratch buffers. */
#pragma once

#include "MonitoringJson.h"
#include <esp_http_server.h>

class ManagementApi;

class WebApi {
public:
    void configure(ManagementApi& api) {
        management = &api;
    }

    bool begin(MonitoringPublisher& publisher);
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
