/** @file management_http.cpp
 *  @brief Exercises catalogue GET and queued configuration HTTP handlers on the host.
 *  @details Simulates filesystem contention and checks origin, bounds and operation results.
 */

#include "ManagementApi.h"
#include "FilesystemAccess.h"
#include <LittleFS.h>
#include <WiFi.h>
#include <Arduino.h>
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>
#include <atomic>
#include <chrono>
LittleFSShim LittleFS;
WiFiShim WiFi;
SerialShim Serial;

int main(int argc, char** argv) {
    assert(argc == 2);
    LittleFS.setRoot(argv[1]);
    assert(FilesystemAccess::begin());
    ContextCommand initial{};
    assert(Catalogue::candidate("boston_fern", initial));
    SessionContext session;
    assert(session.begin(0x1234, initial.candidate, initial.hash, initial.canonical));
    ContextMailbox mailbox;
    assert(mailbox.begin());
    ManagementApi api;
    api.configure(mailbox, session);
    MonitoringSnapshot snapshot{};
    snapshot.bootId = 0x1234;
    std::strcpy(snapshot.slug, "boston_fern");
    std::strcpy(snapshot.plantName, "Helecho de Boston");
    snapshot.generation = 1;
    snapshot.configRevision = 0;
    char output[8192];
    auto call = [&](const char* path, int method, const std::string& body, bool origin = true) {
        httpd_req_t req;
        req.method = method;
        req.input = body;
        req.content_len = body.size();

        if (origin)
            req.headers["Origin"] = "http://192.168.1.50";
        req.headers["Content-Type"] = "application/json";
        api.handle(&req, path, snapshot, output, sizeof(output));

        return req;
    };
    auto items = call("/api/v1/profiles", HTTP_GET, "");
    assert(items.status == "200 OK");
    JsonDocument listing;
    assert(!deserializeJson(listing, items.output));
    assert(listing["items"].as<JsonArrayConst>().size() == 10);
    auto details = call("/api/v1/profiles/aloe", HTTP_GET, "");
    assert(details.status == "200 OK");
    std::atomic<bool> locked(false);
    std::thread logger([&] {
        FilesystemAccess::Guard guard;
        locked = true;
        std::this_thread::sleep_for(std::chrono::milliseconds(170));
    });
    while (!locked)
        std::this_thread::yield();
    auto busy = call("/api/v1/profiles/aloe", HTTP_GET, "");
    assert(busy.status == "503 Service Unavailable" &&
           busy.output.find("FILESYSTEM_BUSY") != std::string::npos);
    logger.join();
    assert(call("/api/v1/profiles/aloe", HTTP_GET, "").status == "200 OK");
    auto noSource = call("/api/v1/profiles/../logs/events.txt", HTTP_GET, "");
    assert(noSource.status == "404 Not Found");
    assert(call("/api/v1/session", HTTP_POST, "{}").status == "404 Not Found");
    auto body = [](const char* id, const char* extra) {
        return std::string("{\"request_id\":\"") + id +
               "\",\"expected_boot_id\":\"00001234\",\"expected_generation\":1,\"expected_revision\":0," +
               extra + "}";
    };
    assert(call("/api/v1/active-profile", HTTP_PUT,
                body("bad-origin", "\"slug\":\"aloe\",\"confirm_new_monitoring_context\":true"), false)
               .status == "403 Forbidden");
    assert(call("/api/v1/active-profile", HTTP_PUT,
                body("extra",
                     "\"slug\":\"aloe\",\"plant_name\":\"ignored\",\"confirm_new_monitoring_context\":true"))
               .status == "400 Bad Request");
    assert(call("/api/v1/active-profile", HTTP_PUT,
                body("invalid", "\"slug\":\"../aloe\",\"confirm_new_monitoring_context\":true"))
               .status == "422 Unprocessable Entity");
    assert(call("/api/v1/active-profile", HTTP_PUT,
                body("confirm", "\"slug\":\"aloe\",\"confirm_new_monitoring_context\":false"))
               .status == "422 Unprocessable Entity");
    const auto accepted =
        call("/api/v1/active-profile", HTTP_PUT,
             body("change-one", "\"slug\":\"aloe\",\"confirm_new_monitoring_context\":true"));
    assert(accepted.status == "202 Accepted");
    const auto queued = call("/api/v1/operations/change-one", HTTP_GET, "");
    assert(queued.status == "200 OK" && queued.output.find("QUEUED") != std::string::npos);
    assert(call("/api/v1/active-profile", HTTP_PUT,
                body("change-two", "\"slug\":\"jade\",\"confirm_new_monitoring_context\":true"))
               .status == "409 Conflict");
    ContextCommand candidate;
    assert(mailbox.take(candidate));
    assert(!std::strcmp(candidate.candidate.slug, "aloe"));
    mailbox.finish(nullptr, 2, 1);
    const auto complete = call("/api/v1/operations/change-one", HTTP_GET, "");
    assert(complete.output.find("SUCCEEDED") != std::string::npos);
    auto malformed = call(
        "/api/v1/custom-profiles", HTTP_POST,
        body(
            "bad-custom",
            "\"base_slug\":null,\"overrides\":{\"name\":\"Incomplete\"},\"confirm_new_monitoring_context\":true"));
    assert(malformed.status == "422 Unprocessable Entity");
    auto obsolete = call("/api/v1/preferences", HTTP_PATCH,
                         body("obsolete-pack", "\"plant_name\":\"Nuevo nombre\",\"animation_pack\":\"classic\""));
    assert(obsolete.status == "400 Bad Request");
    assert(call("/api/v1/preferences", HTTP_PATCH, body("missing-name", "\"plant_name\":null")).status ==
           "422 Unprocessable Entity");
    auto preferences = call("/api/v1/preferences", HTTP_GET, "");
    assert(preferences.status == "200 OK");
    assert(preferences.output.find("animation_pack") == std::string::npos);
    auto preference =
        call("/api/v1/preferences", HTTP_PATCH,
             body("preference", "\"plant_name\":\"Nuevo nombre\""));
    assert(preference.status == "202 Accepted");
    assert(mailbox.take(candidate) && candidate.kind == ContextCommand::Personalise);
    assert(candidate.hasName && !std::strcmp(candidate.name, "Nuevo nombre"));
    assert(call("/api/v1/operations/preference", HTTP_GET, "").status == "200 OK");
    std::cout
        << "GET catalogue/detail, no pairing, same-origin, strict inputs, conflicts, queued/completed, preference passed\n";
}
