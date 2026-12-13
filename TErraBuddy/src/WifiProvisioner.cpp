// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file WifiProvisioner.cpp
 *  @brief Runs temporary setup AP and station connection transitions.
 */

#include "include/WifiProvisioner.h"
#include "include/WebApi.h"
#include <WiFi.h>
#include <esp_random.h>
#include <lwip/sockets.h>
#include <string.h>
#include <stdio.h>

namespace {
    constexpr char AP_NAME[] = "TErraBuddy-Setup";
    constexpr char AP_ADDRESS[] = "192.168.4.1";
    constexpr char NVS_KEY[] = "credentials";
    const IPAddress AP_IP(192, 168, 4, 1), AP_MASK(255, 255, 255, 0);

    void address(char* out, size_t size, IPAddress ip) {
        snprintf(out, size, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
    }

    bool hasIP() {
        return WiFi.status() == WL_CONNECTED && uint32_t(WiFi.localIP()) != 0;
    }

    void randomHex(char* out, size_t count) {
        const char hex[] = "0123456789abcdef";

        for (size_t i = 0; i < count; ++i)
            out[i] = hex[esp_random() & 15];
        out[count] = 0;
    }

    // Check the local socket address as well as Host: the portal must not accept
    // requests arriving at the station IP during the temporary AP+STA trial.
    bool portalHost(httpd_req_t* r) {
        char host[40];

        if (httpd_req_get_hdr_value_str(r, "Host", host, sizeof(host)) != ESP_OK ||
            (strcmp(host, AP_ADDRESS) && strcmp(host, "192.168.4.1:80")))
            return false;
        sockaddr_storage local{};
        socklen_t len = sizeof(local);

        if (getsockname(httpd_req_to_sockfd(r), reinterpret_cast<sockaddr*>(&local), &len) != 0)
            return false;
        if (local.ss_family == AF_INET) {
            auto* a = reinterpret_cast<sockaddr_in*>(&local);

            return ntohl(a->sin_addr.s_addr) == 0xc0a80401UL;
        }
#if CONFIG_LWIP_IPV6
        // ESP-IDF HTTPD may use a dual-stack listener for IPv4 requests.
        if (local.ss_family == AF_INET6) {
            auto* a = reinterpret_cast<sockaddr_in6*>(&local);
            const uint8_t expected[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 192, 168, 4, 1};

            return !memcmp(&a->sin6_addr, expected, sizeof(expected));
        }
#endif
        return false;
    }

    void headers(httpd_req_t* r) {
        httpd_resp_set_hdr(r, "Cache-Control", "no-store");
        httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff");
        httpd_resp_set_hdr(r, "Referrer-Policy", "same-origin");
        httpd_resp_set_hdr(
            r, "Content-Security-Policy",
            "default-src 'none'; style-src 'unsafe-inline'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'");
        httpd_resp_set_hdr(r, "Connection", "close");
        httpd_resp_set_type(r, "text/html; charset=utf-8");
    }

    esp_err_t send(httpd_req_t* r, const char* status, const char* body) {
        httpd_resp_set_status(r, status);
        esp_err_t result = httpd_resp_send(r, body, HTTPD_RESP_USE_STRLEN);
        httpd_sess_trigger_close(r->handle, httpd_req_to_sockfd(r));

        return result;
    }

    constexpr char PAGE_START[] =
        R"HTML(<!doctype html><html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>TErraBuddy · WiFi</title><style>body{font:18px system-ui,sans-serif;background:#f8f5e9;color:#345443;margin:0;padding:24px}main{max-width:440px;margin:6vh auto;background:white;padding:28px;border-radius:20px}label,input,button{display:block;width:100%;box-sizing:border-box}input,button{font:inherit;padding:12px;margin:8px 0 20px;border:1px solid #63845b;border-radius:8px}button{background:#345443;color:white;cursor:pointer}a{color:#345443}small{display:block;color:#465b4c}</style></head><body><main><h1>Configura tu TErraBuddy</h1>)HTML";
    constexpr char PAGE_END[] = "</main></body></html>";
}

void WifiProvisioner::begin() {
    // Do not allow the WiFi driver to persist unverified candidate credentials.
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
    prefsReady = prefs.begin("tb_wifi", false);
    requests = xQueueCreate(1, sizeof(WifiForm::Credentials));
    WifiForm::Credentials stored{};

    if (prefsReady && prefs.getBytesLength(NVS_KEY) == sizeof(stored) &&
        prefs.getBytes(NVS_KEY, &stored, sizeof(stored)) == sizeof(stored) && WifiForm::valid(stored)) {
        connect(stored, false);
    }
    else
        enterPortal();
    WifiForm::wipe(&stored, sizeof(stored));
}

void WifiProvisioner::connect(const WifiForm::Credentials& value, bool viaPortal) {
    phase.store(viaPortal ? Phase::Testing : Phase::Connecting);
    since = millis();
    WiFi.mode(viaPortal ? WIFI_AP_STA : WIFI_STA);
    WiFi.setAutoReconnect(false);
    WiFi.begin(value.ssid, value.password);
    Serial.println("WIFI_CONNECTING");
}

void WifiProvisioner::enterPortal() {
    phase.store(Phase::PortalPending);
    failure.store(Failure::None);
    retryAt = millis();
    WifiForm::wipe(&candidate, sizeof(candidate));
}

bool WifiProvisioner::stopPortal() {
    if (!portal)
        return true;
    if (httpd_stop(portal) != ESP_OK)
        return false;
    portal = nullptr;

    return true;
}

bool WifiProvisioner::startPortal() {
    if (!requests)
        requests = xQueueCreate(1, sizeof(WifiForm::Credentials));
    if (!requests)
        return false;
    // Any prior HTTP handler has finished before resetting the queue/token.
    WifiForm::Credentials abandoned{};
    while (xQueueReceive(requests, &abandoned, 0) == pdTRUE)
        WifiForm::wipe(&abandoned, sizeof(abandoned));
    WifiForm::wipe(&abandoned, sizeof(abandoned));
    xQueueSend(requests, &abandoned, 0);
    xQueueReceive(requests, &abandoned, 0);
    WiFi.setAutoReconnect(false);
    // Reinitialise the radio in AP-only mode; do not retain the old STA session.
    WiFi.mode(WIFI_OFF);
    apStarted = false;

    if (!WiFi.mode(WIFI_AP))
        return false;
    randomHex(apPassword, 12);
    randomHex(token, 32);

    if (!WiFi.softAPConfig(AP_IP, AP_IP, AP_MASK) || !WiFi.softAP(AP_NAME, apPassword, 1, 0, 2))
        return false;
    apStarted = true;
    // The target's HTTPD SO_BINDTODEVICE fails with ENODEV on the AP.
    // Use the ordinary listener; every portal request still passes portalHost(),
    // which checks the local destination IP and Host. POST also checks the nonce
    // and Origin. The portal is stopped before normal monitoring HTTP starts.
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.if_name = nullptr;
    config.stack_size = 8192;
    config.task_priority = 1;
    config.max_open_sockets = 3;
    config.max_uri_handlers = 2;
    config.recv_wait_timeout = 2;
    config.send_wait_timeout = 2;
    config.lru_purge_enable = true;
    esp_err_t started = httpd_start(&portal, &config);

    if (started != ESP_OK) {
        portal = nullptr;
        Serial.printf("WIFI_SETUP_HTTP_FAILED %d\n", int(started));

        return false;
    }

    httpd_uri_t route{};
    route.uri = "/";
    route.handler = handle;
    route.user_ctx = this;
    route.method = HTTP_GET;

    if (httpd_register_uri_handler(portal, &route) != ESP_OK) {
        stopPortal();

        return false;
    }

    route.method = HTTP_POST;

    if (httpd_register_uri_handler(portal, &route) != ESP_OK) {
        stopPortal();

        return false;
    }

    phase.store(Phase::Setup);
    Serial.printf("WIFI_SETUP SSID=%s password=%s http://%s/\n", AP_NAME, apPassword, AP_ADDRESS);

    return true;
}

bool WifiProvisioner::saveCandidate() {
    if (!prefsReady)
        prefsReady = prefs.begin("tb_wifi", false);
    if (!prefsReady || prefs.putBytes(NVS_KEY, &candidate, sizeof(candidate)) != sizeof(candidate))
        return false;
    WifiForm::Credentials check{};
    bool ok = prefs.getBytes(NVS_KEY, &check, sizeof(check)) == sizeof(check) && WifiForm::valid(check) &&
              !strcmp(check.ssid, candidate.ssid) && !strcmp(check.password, candidate.password);
    WifiForm::wipe(&check, sizeof(check));

    return ok;
}

void WifiProvisioner::trialFailed(Failure reason) {
    WiFi.disconnect(false, false);
    WiFi.mode(WIFI_AP);
    WifiForm::wipe(&candidate, sizeof(candidate));
    failure.store(reason);
    phase.store(Phase::Setup);
    Serial.println(reason == Failure::Storage ? "WIFI_SAVE_FAILED" : "WIFI_CONNECTION_FAILED");
}

void WifiProvisioner::stationReady() {
    phase.store(Phase::Online);
    since = millis();
    WiFi.setAutoReconnect(true);
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    char ip[16];
    address(ip, sizeof(ip), WiFi.localIP());
    Serial.printf("WIFI_CONNECTED http://%s/\n", ip);
}

bool WifiProvisioner::online() const {
    return phase.load() == Phase::Online && hasIP();
}

bool WifiProvisioner::clearCredentials() {
    if (!prefsReady)
        prefsReady = prefs.begin("tb_wifi", false);
    return prefsReady && (!prefs.isKey(NVS_KEY) || prefs.remove(NVS_KEY)) && !prefs.isKey(NVS_KEY);
}

void WifiProvisioner::update(WebApi& web) {
    if (reconfigureRequested) {
        reconfigureRequested = false;
        // Keep verified credentials until a new connection has been verified.
        enterPortal();
    }

    if (resetRequested) {
        resetRequested = false;

        if (!prefsReady)
            prefsReady = prefs.begin("tb_wifi", false);
        if (prefsReady && (!prefs.isKey(NVS_KEY) || prefs.remove(NVS_KEY))) {
            Serial.println("WIFI_RESET_OK");
            enterPortal();
        }
        else
            Serial.println("WIFI_RESET_FAILED");
    }

    Phase p = phase.load();

    if (p == Phase::PortalPending) {
        if (!web.end() || !stopPortal())
            return;
        if (int32_t(millis() - retryAt) >= 0) {
            if (!startPortal()) {
                retryAt = millis() + 5000;
                Serial.println("WIFI_SETUP_START_FAILED; retrying");
            }
        }

        return;
    }

    if (p == Phase::Connecting) {
        if (hasIP())
            stationReady();
        else if (uint32_t(millis() - since) >= CONNECT_MS)
            enterPortal();
    }
    else if (p == Phase::Queued) {
        if (xQueueReceive(requests, &candidate, 0) == pdTRUE) {
            // Overwrite the queue's backing slot with zeros after consuming the secret.
            WifiForm::Credentials empty{};
            WifiForm::wipe(&empty, sizeof(empty));
            xQueueSend(requests, &empty, 0);
            xQueueReceive(requests, &empty, 0);
            failure.store(Failure::None);
            connect(candidate, true);
        }
    }
    else if (p == Phase::Testing) {
        if (hasIP() && WiFi.SSID() == candidate.ssid) {
            if (!saveCandidate()) {
                trialFailed(Failure::Storage);
                return;
            }

            WifiForm::wipe(&candidate, sizeof(candidate));
            address(successIp, sizeof(successIp), WiFi.localIP());
            phase.store(Phase::Success);
            since = millis();
            Serial.printf("WIFI_SAVED http://%s/\n", successIp);
        }
        else if (uint32_t(millis() - since) >= CONNECT_MS)
            trialFailed(Failure::Connection);
    }
    else if (p == Phase::Success) {
        // Give the user a short window to read the new IP in the portal.
        if (uint32_t(millis() - since) >= SHOW_IP_MS) {
            if (!stopPortal())
                return;
            if (!WiFi.mode(WIFI_STA)) {
                Serial.println("WIFI_AP_STOP_FAILED");
                return;
            }

            apStarted = false;
            WifiForm::wipe(apPassword, sizeof(apPassword));
            WifiForm::wipe(token, sizeof(token));

            if (hasIP())
                stationReady();
            else {
                phase.store(Phase::Connecting);
                since = millis();
                WiFi.setAutoReconnect(true);
                WiFi.reconnect();
            }
        }
    }
    else if (p == Phase::Online && !hasIP()) {
        if (!web.end())
            return;
        phase.store(Phase::Connecting);
        since = millis();
        WiFi.reconnect();
        Serial.println("WIFI_RECONNECTING");
    }
}

bool WifiProvisioner::screen(char (&a)[22], char (&b)[22], char (&c)[22]) const {
    a[0] = b[0] = c[0] = 0;
    Phase p = phase.load();

    if (p == Phase::Online && uint32_t(millis() - since) >= SHOW_IP_MS)
        return false;
    if (p == Phase::Online || p == Phase::Success) {
        snprintf(a, sizeof(a), "WiFi conectado");

        if (p == Phase::Success)
            snprintf(b, sizeof(b), "%s", successIp);
        else
            address(b, sizeof(b), WiFi.localIP());
        snprintf(c, sizeof(c), "Abre esta IP");
    }
    else if (p == Phase::Setup || p == Phase::Queued || p == Phase::Testing) {
        snprintf(a, sizeof(a), "%s", AP_NAME);
        snprintf(b, sizeof(b), "Clave: %s", apPassword);
        snprintf(c, sizeof(c), "%s",
                 p == Phase::Testing || p == Phase::Queued ? "Conectando..." : AP_ADDRESS);
    }
    else if (p == Phase::PortalPending && apStarted) {
        snprintf(a, sizeof(a), "Iniciando portal");
        snprintf(b, sizeof(b), "Reintentando...");
    }
    else
        snprintf(a, sizeof(a), "Conectando WiFi...");
    return true;
}

esp_err_t WifiProvisioner::handle(httpd_req_t* r) {
    return static_cast<WifiProvisioner*>(r->user_ctx)->respond(r);
}

esp_err_t WifiProvisioner::respond(httpd_req_t* r) {
    headers(r);

    if (!portalHost(r))
        return send(r, "403 Forbidden", "Acceso no permitido.");
    if (r->method == HTTP_GET) {
        if (r->content_len)
            return send(r, "400 Bad Request", "Solicitud incorrecta.");
        char page[1900];
        Phase p = phase.load();
        int n;

        if (p == Phase::Success) {
            n = snprintf(
                page, sizeof(page),
                "%s<p>WiFi configurada correctamente.</p><p>Vuelve a tu red habitual y abre <strong>http://%s/</strong>.</p><p>La red temporal se cerrara en breve.</p>%s",
                PAGE_START, successIp, PAGE_END);
        }
        else if (p == Phase::Testing || p == Phase::Queued) {
            httpd_resp_set_hdr(r, "Refresh", "2; url=/");
            n = snprintf(
                page, sizeof(page),
                "%s<p>Comprobando la conexion. Espera unos segundos y <a href=\"/\">actualiza esta pagina</a>.</p><p>Si la red temporal desaparece, consulta la IP en la pantalla.</p>%s",
                PAGE_START, PAGE_END);
        }
        else if (p == Phase::Setup) {
            const char* msg = failure.load() == Failure::Connection
                                  ? "<p>No se pudo conectar. Revisa los datos.</p>"
                              : failure.load() == Failure::Storage
                                  ? "<p>No se pudieron guardar las credenciales. Intentalo de nuevo.</p>"
                                  : "";
            n = snprintf(
                page, sizeof(page),
                "%s%s<p>Introduce los datos de tu red WiFi de 2,4 GHz.</p><form method=\"post\" action=\"/\" autocomplete=\"off\"><input type=\"hidden\" name=\"token\" value=\"%s\"><label for=\"ssid\">Nombre de la WiFi</label><input id=\"ssid\" name=\"ssid\" required maxlength=\"32\"><label for=\"password\">Contrase&ntilde;a</label><input id=\"password\" name=\"password\" type=\"password\" required minlength=\"8\" maxlength=\"63\"><button>Conectar</button></form><small>Red personal con contrase&ntilde;a. No se admiten redes de empresa ni portales de acceso.</small>%s",
                PAGE_START, msg, token, PAGE_END);
        }
        else
            return send(r, "503 Service Unavailable", "Portal iniciando. Recarga la pagina.");
        if (n < 0 || size_t(n) >= sizeof(page))
            return send(r, "500 Internal Server Error", "Error de capacidad.");
        return send(r, "200 OK", page);
    }

    if (r->method != HTTP_POST)
        return send(r, "405 Method Not Allowed", "Metodo no permitido.");
    if (phase.load() != Phase::Setup)
        return send(r, "409 Conflict", "Ya hay una conexion en curso. <a href=\"/\">Ver estado</a>.");
    char origin[48];

    if (httpd_req_get_hdr_value_len(r, "Origin") &&
        (httpd_req_get_hdr_value_str(r, "Origin", origin, sizeof(origin)) != ESP_OK ||
         (strcmp(origin, "http://192.168.4.1") && strcmp(origin, "http://192.168.4.1:80"))))
        return send(r, "403 Forbidden", "Origen no permitido.");
    char type[64];

    if (httpd_req_get_hdr_value_str(r, "Content-Type", type, sizeof(type)) != ESP_OK ||
        strcmp(type, "application/x-www-form-urlencoded"))
        return send(r, "415 Unsupported Media Type", "Formato no permitido.");
    if (!r->content_len || r->content_len > 512)
        return send(r, "413 Payload Too Large", "Longitud incorrecta.");
    char body[512];
    size_t got = 0;
    uint32_t started = millis();
    while (got < r->content_len) {
        int n = httpd_req_recv(r, body + got, r->content_len - got);

        if (n <= 0 || uint32_t(millis() - started) > 3000) {
            WifiForm::wipe(body, sizeof(body));

            return ESP_FAIL;
        }

        got += size_t(n);
    }

    WifiForm::Credentials value{};
    bool ok = WifiForm::parse(body, got, token, value);
    WifiForm::wipe(body, sizeof(body));

    if (!ok) {
        WifiForm::wipe(&value, sizeof(value));

        return send(r, "400 Bad Request", "Datos incorrectos. <a href=\"/\">Volver</a>.");
    }

    Phase expected = Phase::Setup;

    if (!phase.compare_exchange_strong(expected, Phase::Queued)) {
        WifiForm::wipe(&value, sizeof(value));

        return send(r, "409 Conflict", "Portal ocupado.");
    }

    bool queued = xQueueSend(requests, &value, 0) == pdTRUE;
    WifiForm::wipe(&value, sizeof(value));

    if (!queued) {
        expected = Phase::Queued;
        phase.compare_exchange_strong(expected, Phase::Setup);

        return send(r, "503 Service Unavailable", "Portal ocupado.");
    }
    // No WiFi/NVS operations in the HTTP task; the owner consumes the queue.
    httpd_resp_set_hdr(r, "Location", "/");

    return send(r, "303 See Other", "<a href=\"/\">Ver estado de conexion</a>");
}
