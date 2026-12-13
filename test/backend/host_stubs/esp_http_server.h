/** @file esp_http_server.h @brief Capture requests and responses for management HTTP tests. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <cstring>
#include <string>
#include <map>
using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0;
constexpr esp_err_t ESP_FAIL = -1;
constexpr int HTTP_GET = 0, HTTP_POST = 1, HTTP_PUT = 2, HTTP_PATCH = 3;
constexpr size_t HTTPD_RESP_USE_STRLEN = ~size_t(0);

struct httpd_req_t {
    int method = HTTP_GET;
    size_t content_len = 0, read_at = 0;
    std::string input, output, status = "200 OK";
    std::map<std::string, std::string> headers;
    void* handle = nullptr;
};

inline esp_err_t httpd_resp_set_status(httpd_req_t* request, const char* value) {
    request->status = value;

    return ESP_OK;
}

inline esp_err_t httpd_resp_set_type(httpd_req_t*, const char*) {
    return ESP_OK;
}

inline esp_err_t httpd_resp_set_hdr(httpd_req_t*, const char*, const char*) {
    return ESP_OK;
}

inline int httpd_req_to_sockfd(httpd_req_t*) {
    return 1;
}

inline esp_err_t httpd_sess_trigger_close(void*, int) {
    return ESP_OK;
}

inline esp_err_t httpd_resp_send(httpd_req_t* request, const char* text, size_t size) {
    request->output.assign(text, size == HTTPD_RESP_USE_STRLEN ? std::strlen(text) : size);

    return ESP_OK;
}

inline esp_err_t httpd_req_get_hdr_value_str(httpd_req_t* request, const char* key, char* dest,
                                             size_t capacity) {
    auto it = request->headers.find(key);

    if (it == request->headers.end() || it->second.size() >= capacity)
        return -1;
    std::memcpy(dest, it->second.c_str(), it->second.size() + 1);

    return ESP_OK;
}

inline int httpd_req_recv(httpd_req_t* request, char* dest, size_t capacity) {
    if (request->read_at >= request->input.size())
        return 0;
    const size_t n = capacity < request->input.size() - request->read_at
                         ? capacity
                         : request->input.size() - request->read_at;
    std::memcpy(dest, request->input.data() + request->read_at, n);
    request->read_at += n;

    return int(n);
}
