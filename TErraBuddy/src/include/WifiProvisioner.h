// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file WifiProvisioner.h
 *  @brief Temporary AP provisioning and persistent station connection.
 */

#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <esp_http_server.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <atomic>
#include "WifiForm.h"

class WebApi;

/** @brief Runs WiFi transitions and credentials storage in the owner loop. */
class WifiProvisioner {
public:
    /** @brief Loads saved credentials or starts the temporary setup portal. */
    void begin();
    /** @brief Advances network state without owning sensor acquisition. */
    void update(WebApi& web);

    void requestReset() {
        resetRequested = true;
    } // owner loop only

    void requestReconfigure() {
        reconfigureRequested = true;
    } // owner loop only

    /** @brief Removes only the saved WiFi credentials. */
    bool clearCredentials(); // owner loop only
    bool online() const;

    // Owner-loop-only OLED presentation; true while a network screen is useful.
    bool screen(char (&line1)[22], char (&line2)[22], char (&line3)[22]) const;

private:
    enum class Phase : uint32_t {
        Idle,
        Connecting,
        PortalPending,
        Setup,
        Queued,
        Testing,
        Success,
        Online
    };

    enum class Failure : uint32_t {
        None,
        Connection,
        Storage
    };

    std::atomic<Phase> phase{Phase::Idle};
    std::atomic<Failure> failure{Failure::None};

    Preferences prefs;
    bool prefsReady = false, resetRequested = false, reconfigureRequested = false, apStarted = false;

    QueueHandle_t requests = nullptr;
    httpd_handle_t portal = nullptr;

    WifiForm::Credentials candidate{};

    char apPassword[13]{}, token[33]{}, successIp[16]{};

    uint32_t since = 0, retryAt = 0;

    static constexpr uint32_t CONNECT_MS = 25000, SHOW_IP_MS = 15000;

    void connect(const WifiForm::Credentials& value, bool viaPortal);
    void enterPortal();
    bool startPortal();
    bool stopPortal();

    bool saveCandidate();
    void stationReady();
    void trialFailed(Failure reason);

    static esp_err_t handle(httpd_req_t* request);
    esp_err_t respond(httpd_req_t* request);
};
