/** @file esp_http_server.h @brief Capture portal routes and HTTP replies without a device. */
#pragma once
#include <stddef.h>
#include <string>
#include <map>
#include <vector>
#include <cstring>
#include <algorithm>
#include <net/if.h>
using esp_err_t = int;
constexpr int ESP_OK = 0, ESP_FAIL = -1, HTTPD_RESP_USE_STRLEN = -1;

enum httpd_method_t { HTTP_GET, HTTP_POST };

using httpd_handle_t = void*;

struct httpd_req_t {
    void* user_ctx = nullptr;
    httpd_handle_t handle = nullptr;
    httpd_method_t method = HTTP_GET;
    size_t content_len = 0, offset = 0;
    std::string body, response, status;
    std::map<std::string, std::string> headers, responseHeaders;
};

struct httpd_uri_t {
    const char* uri = nullptr;
    httpd_method_t method = HTTP_GET;
    esp_err_t (*handler)(httpd_req_t*) = nullptr;
    void* user_ctx = nullptr;
};

struct httpd_config_t {
    unsigned stack_size = 0, task_priority = 0, max_open_sockets = 0, max_uri_handlers = 0,
             recv_wait_timeout = 0, send_wait_timeout = 0;
    bool lru_purge_enable = false;
    struct ifreq* if_name = nullptr;
};

#define HTTPD_DEFAULT_CONFIG() httpd_config_t{}
extern bool fakePortal;
extern std::vector<httpd_uri_t> routes;

inline esp_err_t httpd_start(httpd_handle_t* p, const httpd_config_t*) {
    if (fakePortal)
        return ESP_FAIL;
    fakePortal = true;
    *p = (void*)1;
    routes.clear();

    return ESP_OK;
}

inline esp_err_t httpd_stop(httpd_handle_t) {
    fakePortal = false;
    routes.clear();

    return ESP_OK;
}

inline esp_err_t httpd_register_uri_handler(httpd_handle_t, const httpd_uri_t* r) {
    routes.push_back(*r);

    return ESP_OK;
}

inline int httpd_req_to_sockfd(httpd_req_t*) {
    return 1;
}

inline esp_err_t httpd_req_get_hdr_value_str(httpd_req_t* r, const char* key, char* out, size_t n) {
    auto i = r->headers.find(key);

    if (i == r->headers.end() || i->second.size() + 1 > n)
        return ESP_FAIL;
    strcpy(out, i->second.c_str());

    return ESP_OK;
}

inline size_t httpd_req_get_hdr_value_len(httpd_req_t* r, const char* key) {
    auto i = r->headers.find(key);

    return i == r->headers.end() ? 0 : i->second.size();
}

inline esp_err_t httpd_resp_set_hdr(httpd_req_t* r, const char* k, const char* v) {
    r->responseHeaders[k] = v;

    return ESP_OK;
}

inline esp_err_t httpd_resp_set_type(httpd_req_t*, const char*) {
    return ESP_OK;
}

inline esp_err_t httpd_resp_set_status(httpd_req_t* r, const char* s) {
    r->status = s;

    return ESP_OK;
}

inline esp_err_t httpd_resp_send(httpd_req_t* r, const char* b, int) {
    r->response = b;

    return ESP_OK;
}

inline esp_err_t httpd_sess_trigger_close(httpd_handle_t, int) {
    return ESP_OK;
}

inline int httpd_req_recv(httpd_req_t* r, char* b, size_t n) {
    size_t got = std::min(n, std::min(size_t(17), r->body.size() - r->offset));
    memcpy(b, r->body.data() + r->offset, got);
    r->offset += got;

    return int(got);
}
