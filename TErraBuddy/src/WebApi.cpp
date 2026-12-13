// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file WebApi.cpp
 *  @brief Serves allowlisted LittleFS assets and validated API routes.
 */

#include "include/WebApi.h"
#include "include/ManagementApi.h"
#include "include/FilesystemAccess.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <esp_arduino_version.h>
#include <string.h>

namespace {
    struct Asset {
        const char* uri;
        const char* file;
        const char* type;
    };

    const Asset ASSETS[] = {
        {"/", "/www/index.html", "text/html; charset=utf-8"},
        {"/index.html", "/www/index.html", "text/html; charset=utf-8"},
        {"/css/style.css", "/www/css/style.css", "text/css; charset=utf-8"},
        {"/css/manage.css", "/www/css/manage.css", "text/css; charset=utf-8"},
        {"/js/app.js", "/www/js/app.js", "text/javascript; charset=utf-8"},
        {"/js/api.js", "/www/js/api.js", "text/javascript; charset=utf-8"},
        {"/js/expressions.js", "/www/js/expressions.js", "text/javascript; charset=utf-8"},
        {"/js/manage.js", "/www/js/manage.js", "text/javascript; charset=utf-8"},
        {"/assets/icons.svg", "/www/assets/icons.svg", "image/svg+xml"},
        {"/assets/logoTEbuddy.svg", "/www/assets/logoTEbuddy.svg", "image/svg+xml"},
    };

    void headers(httpd_req_t* r) {
        httpd_resp_set_hdr(r, "Cache-Control", "no-store");
        httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff");
        httpd_resp_set_hdr(r, "Referrer-Policy", "no-referrer");
        httpd_resp_set_hdr(
            r, "Content-Security-Policy",
            "default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self'; connect-src 'self'; object-src 'none'; base-uri 'none'; frame-ancestors 'none'; form-action 'none'");
    }

    esp_err_t error(httpd_req_t* r, const char* status, const char* code, bool retryable = false) {
        char body[192];
        snprintf(body, sizeof(body),
                 "{\"error\":{\"code\":\"%s\",\"message\":\"%s\",\"field\":null,\"retryable\":%s}}", code,
                 code, retryable ? "true" : "false");
        httpd_resp_set_status(r, status);
        httpd_resp_set_type(r, "application/json; charset=utf-8");
        // Also close rejected requests with unread bodies; never dispatch mutations.
        httpd_resp_set_hdr(r, "Connection", "close");
        const esp_err_t result = httpd_resp_send(r, body, HTTPD_RESP_USE_STRLEN);
        httpd_sess_trigger_close(r->handle, httpd_req_to_sockfd(r));

        return result;
    }

    bool localHost(httpd_req_t* r) {
        char host[64], address[16], withPort[24];

        if (httpd_req_get_hdr_value_str(r, "Host", host, sizeof(host)) != ESP_OK)
            return false;
        const IPAddress ip = WiFi.localIP();
        snprintf(address, sizeof(address), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
        snprintf(withPort, sizeof(withPort), "%s:80", address);

        return !strcmp(host, address) || !strcmp(host, withPort);
    }
}

bool WebApi::begin(MonitoringPublisher& source) {
    if (server)
        return true;
    if (!FilesystemAccess::ready())
        return false;
    publisher = &source;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = STACK_BYTES;
    config.task_priority = 1;
    config.max_open_sockets = MAX_SOCKETS;
    config.max_uri_handlers = 1;
    config.recv_wait_timeout = 2;
    config.send_wait_timeout = 2;
    config.lru_purge_enable = true;
    config.uri_match_fn = httpd_uri_match_wildcard;

    if (httpd_start(&server, &config) != ESP_OK) {
        server = nullptr;

        return false;
    }

    httpd_uri_t route{};
    route.uri = "/*";
    route.method = static_cast<httpd_method_t>(HTTP_ANY);
    route.handler = handle;
    route.user_ctx = this;

    if (httpd_register_uri_handler(server, &route) != ESP_OK) {
        httpd_stop(server);
        server = nullptr;

        return false;
    }

    return true;
}

bool WebApi::end() {
    if (!server)
        return true;
    if (httpd_stop(server) != ESP_OK)
        return false;
    server = nullptr;

    return true;
}

esp_err_t WebApi::handle(httpd_req_t* r) {
    return static_cast<WebApi*>(r->user_ctx)->respond(r);
}

esp_err_t WebApi::respond(httpd_req_t* r) {
    headers(r);

    if (!localHost(r))
        return error(r, "403 Forbidden", "INVALID_HOST");
    char path[96];
    const size_t length = strcspn(r->uri, "?");

    if (length >= sizeof(path))
        return error(r, "414 URI Too Long", "INVALID_PATH");
    memcpy(path, r->uri, length);
    path[length] = 0;

    if (strchr(path, '%') || strchr(path, '\\') || strstr(path, ".."))
        return error(r, "403 Forbidden", "INVALID_PATH");
    const bool monitoring = !strcmp(path, "/api/v1/monitoring");
    const bool device = !strcmp(path, "/api/v1/device");
    const bool display = !strcmp(path, "/api/v1/display");

    if (!strncmp(path, "/api/v1/", 8) && !monitoring && !device && !display) {
        if (!publisher->read(snapshot) ||
            uint32_t(millis() - snapshot.nowMs) > MonitoringPublisher::MAX_PUBLICATION_AGE_MS)
            return error(r, "503 Service Unavailable", "SNAPSHOT_STALE", true);
        if (!management)
            return error(r, "503 Service Unavailable", "MANAGEMENT_UNAVAILABLE");
        return management->handle(r, path, snapshot, json, sizeof(json));
    }

    if (r->method != HTTP_GET)
        return error(r, "405 Method Not Allowed", "METHOD_NOT_ALLOWED");
    if (r->content_len)
        return error(r, "400 Bad Request", "UNEXPECTED_BODY");
    if (monitoring || device || display) {
        if (!publisher->read(snapshot))
            return error(r, "503 Service Unavailable", "SNAPSHOT_UNAVAILABLE", true);
        const uint32_t now = millis();

        if (uint32_t(now - snapshot.nowMs) > MonitoringPublisher::MAX_PUBLICATION_AGE_MS)
            return error(r, "503 Service Unavailable", "SNAPSHOT_STALE", true);
        size_t bytes = 0;

        if (monitoring)
            bytes = MonitoringJson::monitoring(snapshot, now, json, sizeof(json));
        else if (display)
            bytes = MonitoringJson::display(snapshot, json, sizeof(json));
        else {
            snapshot.device.freeHeap = ESP.getFreeHeap();
            snapshot.device.minimumHeap = ESP.getMinFreeHeap();
            snapshot.device.largestBlock = ESP.getMaxAllocHeap();
            bytes =
                MonitoringJson::device(snapshot, ESP_ARDUINO_VERSION_STR, ESP.getSdkVersion(), ARDUINO_BOARD,
                                       uxTaskGetStackHighWaterMark(nullptr), json, sizeof(json));
        }

        if (!bytes)
            return error(r, "500 Internal Server Error", "JSON_CAPACITY_EXCEEDED");
        httpd_resp_set_type(r, "application/json; charset=utf-8");

        return httpd_resp_send(r, json, bytes);
    }

    for (const auto& a : ASSETS)
        if (!strcmp(path, a.uri))
            return asset(r, a.file, a.type);
    return error(r, "404 Not Found", "NOT_FOUND");
}

esp_err_t WebApi::asset(httpd_req_t* r, const char* path, const char* type) {
    File file;
    bool locked = false;
    size_t remaining = 0;
    {
        FilesystemAccess::Guard guard(pdMS_TO_TICKS(20));
        locked = bool(guard);

        if (locked) {
            file = LittleFS.open(path, "r");

            if (file)
                remaining = file.size();
        }
    }

    if (!locked)
        return error(r, "503 Service Unavailable", "FILESYSTEM_BUSY", true);
    if (!file)
        return error(r, "404 Not Found", "ASSET_NOT_INSTALLED");
    httpd_resp_set_type(r, type);
    esp_err_t result = ESP_OK;
    const uint32_t started = millis();
    while (remaining) {
        size_t bytes = 0;
        {
            FilesystemAccess::Guard guard(pdMS_TO_TICKS(20));

            if (guard)
                bytes = file.read(reinterpret_cast<uint8_t*>(chunk),
                                  remaining < sizeof(chunk) ? remaining : sizeof(chunk));
        }

        if (!bytes || uint32_t(millis() - started) > 8000) {
            result = ESP_FAIL;
            break;
        }

        remaining -= bytes;
        // No filesystem or publication mutex is held here.
        result = httpd_resp_send_chunk(r, chunk, bytes);

        if (result != ESP_OK)
            break;
    }

    {
        FilesystemAccess::Guard guard;
        file.close();
    }

    if (result != ESP_OK)
        return result; // HTTPD closes the incomplete connection.
    return httpd_resp_send_chunk(r, nullptr, 0);
}
