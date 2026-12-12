#include "include/ManagementApi.h"
#include <WiFi.h>
#include <string.h>

namespace {
    esp_err_t fail(httpd_req_t* r, const char* status, const char* code) {
        char body[160];
        snprintf(body, sizeof(body), "{\"error\":{\"code\":\"%s\",\"message\":\"%s\",\"field\":null}}", code,
                 code);
        httpd_resp_set_status(r, status);
        httpd_resp_set_type(r, "application/json; charset=utf-8");
        httpd_resp_set_hdr(r, "Connection", "close");
        esp_err_t result = httpd_resp_send(r, body, HTTPD_RESP_USE_STRLEN);
        httpd_sess_trigger_close(r->handle, httpd_req_to_sockfd(r));

        return result;
    }

    esp_err_t send(httpd_req_t* r, JsonDocument& document, char* out, size_t capacity,
                   const char* status = "200 OK") {
        if (document.overflowed() || measureJson(document) >= capacity)
            return fail(r, "500 Internal Server Error", "JSON_CAPACITY_EXCEEDED");
        size_t n = serializeJson(document, out, capacity);
        httpd_resp_set_status(r, status);
        httpd_resp_set_type(r, "application/json; charset=utf-8");

        return httpd_resp_send(r, out, n);
    }

    void identity(JsonObject object, const MonitoringSnapshot& s) {
        char boot[9];
        snprintf(boot, sizeof(boot), "%08lx", (unsigned long)s.bootId);
        object["boot_id"] = boot;
        object["generation"] = s.generation;
        object["revision"] = s.configRevision;
        object["slug"] = s.slug;
        object["user_defined"] = s.userDefined;
        object["persisted"] = false;
    }

    bool origin(httpd_req_t* r) {
        char value[64], expected[48], withPort[52];
        const IPAddress ip = WiFi.localIP();
        snprintf(expected, sizeof(expected), "http://%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
        snprintf(withPort, sizeof(withPort), "%s:80", expected);

        return httpd_req_get_hdr_value_str(r, "Origin", value, sizeof(value)) == ESP_OK &&
               (!strcmp(value, expected) || !strcmp(value, withPort));
    }

    bool id(JsonVariantConst input, char* output, size_t capacity) {
        if (!ProfileCodec::text(input, output, capacity))
            return false;
        for (const char* p = output; *p; ++p)
            if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') ||
                  *p == '-' || *p == '_'))
                return false;
        return true;
    }

    bool expected(JsonVariantConst doc, const MonitoringSnapshot& s, ContextCommand& c) {
        char boot[9], supplied[9];
        snprintf(boot, sizeof(boot), "%08lx", (unsigned long)s.bootId);

        if (!ProfileCodec::text(doc["expected_boot_id"], supplied, sizeof(supplied)) ||
            strcmp(boot, supplied) || !doc["expected_generation"].is<uint32_t>() ||
            !doc["expected_revision"].is<uint32_t>() ||
            doc["expected_generation"].as<uint32_t>() != s.generation ||
            doc["expected_revision"].as<uint32_t>() != s.configRevision)
            return false;
        c.boot = s.bootId;
        c.generation = s.generation;
        c.revision = s.configRevision;

        return true;
    }
}

esp_err_t ManagementApi::handle(httpd_req_t* r, const char* path, const MonitoringSnapshot& s, char* out,
                                size_t capacity) {
    if (!configured())
        return fail(r, "503 Service Unavailable", "MANAGEMENT_UNAVAILABLE");
    if (!strcmp(path, "/api/v1/settings")) {
        if (!settings)
            return fail(r, "503 Service Unavailable", "SETTINGS_UNAVAILABLE");
        BoundedJsonAllocator allocator;
        JsonDocument doc(&allocator);
        char boot[9];
        snprintf(boot, sizeof(boot), "%08lx", (unsigned long)s.bootId);

        if (r->method == HTTP_GET) {
            if (r->content_len)
                return fail(r, "400 Bad Request", "UNEXPECTED_BODY");
            doc["boot_id"] = boot;
            doc["timezone"] = settings->timezone();
            doc["utc_ms"] = s.utcMs;
            doc["ssid"] = WiFi.SSID();
            doc["status"] = settings->result();

            return send(r, doc, out, capacity);
        }

        if (r->method != HTTP_POST)
            return fail(r, "405 Method Not Allowed", "METHOD_NOT_ALLOWED");
        if (!origin(r))
            return fail(r, "403 Forbidden", "INVALID_ORIGIN");
        char type[40];

        if (httpd_req_get_hdr_value_str(r, "Content-Type", type, sizeof(type)) != ESP_OK ||
            strcmp(type, "application/json"))
            return fail(r, "415 Unsupported Media Type", "JSON_REQUIRED");
        if (!r->content_len || r->content_len > 256 || r->content_len >= capacity)
            return fail(r, "413 Payload Too Large", "BODY_TOO_LARGE");
        size_t got = 0;
        const uint32_t started = millis();
        while (got < r->content_len) {
            int n = httpd_req_recv(r, out + got, r->content_len - got);

            if (n <= 0 || uint32_t(millis() - started) > 3000)
                return ESP_FAIL;
            got += size_t(n);
        }

        if (deserializeJson(doc, static_cast<const char*>(out), got,
                            DeserializationOption::NestingLimit(3)) ||
            doc.overflowed())
            return fail(r, "400 Bad Request", "INVALID_JSON");
        const char* const keys[] = {"expected_boot_id", "action", "timezone", "confirm"};

        if (!Catalogue::only(doc.as<JsonVariantConst>(), keys, 4))
            return fail(r, "400 Bad Request", "INVALID_REQUEST");
        char supplied[9];

        if (!ProfileCodec::text(doc["expected_boot_id"], supplied, sizeof(supplied)) ||
            strcmp(boot, supplied))
            return fail(r, "409 Conflict", "CONTEXT_CONFLICT");
        const char* action = doc["action"].as<const char*>();

        if (!action)
            return fail(r, "422 Unprocessable Entity", "INVALID_REQUEST");
        DeviceSettings::Action value;

        if (!strcmp(action, "timezone")) {
            const char* zone = doc["timezone"].as<const char*>();

            if (!DeviceSettings::parseTimezone(zone, value))
                return fail(r, "422 Unprocessable Entity", "INVALID_TIMEZONE");
        }
        else if (!strcmp(action, "wifi") || !strcmp(action, "reset")) {
            if (!doc["confirm"].is<bool>() || !doc["confirm"].as<bool>())
                return fail(r, "422 Unprocessable Entity", "CONFIRMATION_REQUIRED");
            value = !strcmp(action, "wifi") ? DeviceSettings::Action::ChangeWifi
                                            : DeviceSettings::Action::FactoryReset;
        }
        else
            return fail(r, "422 Unprocessable Entity", "INVALID_REQUEST");
        if (!settings->reserve(value))
            return fail(r, "409 Conflict", "COMMAND_BUSY");
        doc.clear();
        doc["status"] = "QUEUED";
        // Publish only after writing the response, before the owner can stop HTTP.
        const esp_err_t result = send(r, doc, out, capacity, "202 Accepted");
        settings->publish(result == ESP_OK);

        return result;
    }

    const bool catalogue = !strcmp(path, "/api/v1/profiles");
    const bool detail = !strncmp(path, "/api/v1/profiles/", 17);
    const bool preferences = !strcmp(path, "/api/v1/preferences");
    const bool operation = !strncmp(path, "/api/v1/operations/", 19);
    const bool select = !strcmp(path, "/api/v1/active-profile");
    const bool custom = !strcmp(path, "/api/v1/custom-profiles");

    if (!catalogue && !detail && !preferences && !operation && !select && !custom)
        return fail(r, "404 Not Found", "NOT_FOUND");
    if (r->method == HTTP_GET) {
        if (r->content_len)
            return fail(r, "400 Bad Request", "UNEXPECTED_BODY");
        if (!catalogue && !detail && !preferences && !operation)
            return fail(r, "405 Method Not Allowed", "METHOD_NOT_ALLOWED");
        BoundedJsonAllocator allocator;
        JsonDocument doc(&allocator);

        if (catalogue) {
            JsonArray items = doc["items"].to<JsonArray>();
            BoundedJsonAllocator profileAllocator;
            JsonDocument profile(&profileAllocator);

            for (const char* slug : Catalogue::SLUGS) {
                profile.clear();
                uint32_t hash;
                Catalogue::ReadFailure failure;

                if (!Catalogue::read(slug, profile, hash, &failure))
                    return fail(r, "503 Service Unavailable",
                                failure == Catalogue::ReadFailure::Busy ? "FILESYSTEM_BUSY"
                                                                        : "PROFILE_UNAVAILABLE");
                auto item = items.add<JsonObject>();

                for (const char* key : {"slug", "name", "scientific_name", "provisional"})
                    item[key].set(profile[key]);
            }

            identity(doc["active"].to<JsonObject>(), s);
        }
        else if (detail) {
            const char* slug = path + 17;

            if (!strcmp(slug, "custom")) {
                uint32_t generation;

                if (!s.userDefined)
                    return fail(r, "404 Not Found", "PROFILE_NOT_ACTIVE");
                if (!session->definition(out, capacity, generation) || generation != s.generation)
                    return fail(r, "503 Service Unavailable", "CONTEXT_CHANGING");
                httpd_resp_set_type(r, "application/json; charset=utf-8");

                return httpd_resp_send(r, out, HTTPD_RESP_USE_STRLEN);
            }

            uint32_t hash;

            if (!Catalogue::builtin(slug))
                return fail(r, "404 Not Found", "PROFILE_NOT_FOUND");
            Catalogue::ReadFailure failure;

            if (!Catalogue::read(slug, doc, hash, &failure))
                return fail(r, "503 Service Unavailable",
                            failure == Catalogue::ReadFailure::Busy ? "FILESYSTEM_BUSY"
                                                                    : "PROFILE_UNAVAILABLE");
        }
        else if (preferences) {
            identity(doc["context"].to<JsonObject>(), s);
            doc["plant_name"] = s.plantName;
            doc["animation_pack"] = s.animationPack;
            doc["persisted"] = false;
        }
        else {
            auto result = mailbox->result();

            if (result.status == ContextOperation::None || strcmp(path + 19, result.id))
                return fail(r, "404 Not Found", "OPERATION_NOT_FOUND");
            const char* statuses[] = {"NONE", "QUEUED", "RUNNING", "SUCCEEDED", "FAILED"};
            doc["operation_id"] = result.id;
            doc["status"] = statuses[result.status];
            doc["generation"] = result.generation;
            doc["revision"] = result.revision;
            doc["noop"] = result.noop;

            if (result.error)
                doc["error"]["code"] = result.error;
        }

        return send(r, doc, out, capacity);
    }

    if (!((select && r->method == HTTP_PUT) || (custom && r->method == HTTP_POST) ||
          (preferences && r->method == HTTP_PATCH)))
        return fail(r, "405 Method Not Allowed", "METHOD_NOT_ALLOWED");
    if (!origin(r))
        return fail(r, "403 Forbidden", "INVALID_ORIGIN");
    char type[40];

    if (httpd_req_get_hdr_value_str(r, "Content-Type", type, sizeof(type)) != ESP_OK ||
        strcmp(type, "application/json"))
        return fail(r, "415 Unsupported Media Type", "JSON_REQUIRED");
    const size_t limit = custom ? 4096 : 512;

    if (!r->content_len || r->content_len > limit || r->content_len >= capacity)
        return fail(r, "413 Payload Too Large", "BODY_TOO_LARGE");
    size_t got = 0;
    uint32_t started = millis();
    while (got < r->content_len) {
        int n = httpd_req_recv(r, out + got, r->content_len - got);

        if (n <= 0 || uint32_t(millis() - started) > 3000)
            return ESP_FAIL;
        got += n;
    }

    out[got] = 0;
    BoundedJsonAllocator allocator;
    JsonDocument doc(&allocator);

    if (deserializeJson(doc, static_cast<const char*>(out), got, DeserializationOption::NestingLimit(6)) ||
        doc.overflowed())
        return fail(r, "400 Bad Request", "INVALID_JSON");
    // Reuse static scratch storage; do not put a 4 KiB command temporary on HTTP's stack.
    ContextCommand& c = candidateBuffer;
    c.boot = c.generation = c.revision = c.hash = 0;
    c.kind = ContextCommand::Select;
    c.id[0] = c.name[0] = c.pack[0] = c.canonical[0] = 0;
    c.newContext = c.hasName = c.hasPack = false;
    const char* const selectionKeys[] = {
        "request_id", "expected_boot_id", "expected_generation",           "expected_revision",
        "slug",       "new_context",      "confirm_new_monitoring_context"};
    const char* const customKeys[] = {
        "request_id", "expected_boot_id", "expected_generation", "expected_revision",
        "base_slug",  "overrides",        "new_context",         "confirm_new_monitoring_context"};
    const char* const preferenceKeys[] = {"request_id",        "expected_boot_id", "expected_generation",
                                          "expected_revision", "plant_name",       "animation_pack"};
    const char* const* keys = select ? selectionKeys : custom ? customKeys : preferenceKeys;
    const size_t count = select ? 7 : custom ? 8 : 6;

    if (!Catalogue::only(doc.as<JsonVariantConst>(), keys, count) ||
        !id(doc["request_id"], c.id, sizeof(c.id)))
        return fail(r, "400 Bad Request", "INVALID_REQUEST");
    if (!expected(doc.as<JsonVariantConst>(), s, c))
        return fail(r, "409 Conflict", "CONTEXT_CONFLICT");
    if (select || custom) {
        if (!doc["confirm_new_monitoring_context"].is<bool>() ||
            !doc["confirm_new_monitoring_context"].as<bool>())
            return fail(r, "422 Unprocessable Entity", "CONFIRMATION_REQUIRED");
        if (!doc["new_context"].isNull() && !doc["new_context"].is<bool>())
            return fail(r, "422 Unprocessable Entity", "INVALID_REQUEST");
        c.newContext = doc["new_context"] | false;

        if (select) {
            char slug[48];

            if (!id(doc["slug"], slug, sizeof(slug)) || !Catalogue::builtin(slug))
                return fail(r, "422 Unprocessable Entity", "INVALID_PROFILE");
            Catalogue::ReadFailure failure;

            if (!Catalogue::candidate(slug, c, &failure))
                return fail(r, "503 Service Unavailable",
                            failure == Catalogue::ReadFailure::Busy      ? "FILESYSTEM_BUSY"
                            : failure == Catalogue::ReadFailure::Missing ? "PROFILE_UNAVAILABLE"
                                                                         : "PROFILE_INVALID");
        }
        else if (!Catalogue::custom(doc.as<JsonVariantConst>(), c))
            return fail(r, "422 Unprocessable Entity", "INVALID_PROFILE");
    }
    else {
        c.kind = ContextCommand::Personalise;
        c.hasName = doc.as<JsonObjectConst>().containsKey("plant_name");
        c.hasPack = doc.as<JsonObjectConst>().containsKey("animation_pack");

        if ((!c.hasName && !c.hasPack) ||
            (c.hasName && !ProfileCodec::text(doc["plant_name"], c.name, sizeof(c.name))) ||
            (c.hasPack && (!ProfileCodec::text(doc["animation_pack"], c.pack, sizeof(c.pack)) ||
                           (strcmp(c.pack, "classic") && strcmp(c.pack, "kawaii")))))
            return fail(r, "422 Unprocessable Entity", "INVALID_PREFERENCES");
    }

    const char* rejection = mailbox->submit(c);

    if (rejection)
        return fail(r, "409 Conflict", rejection);
    doc.clear();
    doc["operation_id"] = c.id;
    doc["status"] = "QUEUED";

    return send(r, doc, out, capacity, "202 Accepted");
}
