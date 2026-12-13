/** @file test_network.cpp
 *  @brief Simulates provisioning, reconnection and reset without an ESP32 radio.
 *  @details Fake HTTP, WiFi and NVS implementations make failure paths reproducible.
 */

#include "include/WifiProvisioner.h"
#include "include/WebApi.h"
#include "WiFi.h"
#include <cassert>
#include <iostream>
uint32_t fakeNow = 0;
FakeSerial Serial;
unsigned sntpStarts = 0, writes = 0;
std::map<std::string, std::vector<unsigned char>> fakeNvs;
bool nvsOK = true, writeOK = true, fakePortal = false;
int fakeSocketMode = 4;
std::vector<httpd_uri_t> routes;
FakeWiFi WiFi;

bool WebApi::end() {
    server = nullptr;

    return true;
}

static unsigned count = 0;
#define CHECK(x) do{++count; if(!(x)){std::cerr<<"Failed: "<<#x<<" at "<<__LINE__<<"\n";return 1;}}while(0)

httpd_req_t request(httpd_method_t method, std::string body = "", std::string host = "192.168.4.1",
                    std::string origin = "http://192.168.4.1") {
    httpd_req_t r;
    r.method = method;
    r.headers["Host"] = host;
    r.headers["Origin"] = origin;
    r.headers["Content-Type"] = "application/x-www-form-urlencoded";
    r.body = body;
    r.content_len = body.size();

    for (auto route : routes)
        if (route.method == method) {
            r.user_ctx = route.user_ctx;
            r.handle = (void*)1;
            route.handler(&r);
            break;
        }
    return r;
}

std::string formToken(const std::string& page) {
    const std::string key = "name=\"token\" value=\"";
    auto i = page.find(key);
    assert(i != std::string::npos);

    return page.substr(i + key.size(), 32);
}

void connected() {
    WiFi.connected = true;
    WiFi.ip = IPAddress(192, 168, 1, 77);
}

int main() {
    WebApi web;
    WifiProvisioner network;
    network.begin();
    network.update(web);
    CHECK(fakePortal && WiFi.ap && WiFi.current == WIFI_AP && WiFi.ramOnly);
    CHECK(!network.online());
    CHECK(WiFi.apPassword.size() == 12);
    CHECK(writes == 0);
    auto get = request(HTTP_GET);
    CHECK(get.status == "200 OK" && get.response.find("Contrase") != std::string::npos);
    auto token = formToken(get.response);
    fakeSocketMode = 6;
    CHECK(request(HTTP_GET).status == "200 OK");
    fakeSocketMode = 9;
    CHECK(request(HTTP_GET).status == "403 Forbidden");
    fakeSocketMode = 4;
    CHECK(request(HTTP_GET, "", "evil.com").status == "403 Forbidden");
    std::string body = "ssid=My+Home&password=a%26b%3Dcdefgh&token=" + token;
    CHECK(request(HTTP_POST, body, "192.168.4.1", "http://evil.com").status == "403 Forbidden");
    CHECK(request(HTTP_POST, "ssid=Home&password=12345678&token=bad").status == "400 Bad Request");
    CHECK(request(HTTP_POST, body).status == "303 See Other");
    CHECK(writes == 0);
    CHECK(request(HTTP_POST, body).status == "409 Conflict");
    network.update(web);
    CHECK(WiFi.current == WIFI_AP_STA && WiFi.ssid == "My Home" && WiFi.password == "a&b=cdefgh");
    CHECK(writes == 0);
    fakeNow += 25001;
    network.update(web);
    CHECK(fakePortal && WiFi.current == WIFI_AP && writes == 0);
    CHECK(request(HTTP_GET).response.find("No se pudo conectar") != std::string::npos);
    CHECK(request(HTTP_POST, body).status == "303 See Other");
    network.update(web);
    connected();
    writeOK = false;
    network.update(web);
    CHECK(writes == 0 && WiFi.current == WIFI_AP && fakePortal);
    CHECK(request(HTTP_GET).response.find("No se pudieron guardar") != std::string::npos);
    writeOK = true;
    CHECK(request(HTTP_POST, body).status == "303 See Other");
    network.update(web);
    connected();
    network.update(web);
    CHECK(writes == 1 && fakePortal && !network.online());
    CHECK(request(HTTP_GET).response.find("192.168.1.77") != std::string::npos);
    CHECK(request(HTTP_GET).response.find("a&b=cdefgh") == std::string::npos);
    char a[22], b[22], c[22];
    CHECK(network.screen(a, b, c) && std::string(b) == "192.168.1.77");
    fakeNow += 15001;
    network.update(web);
    CHECK(!fakePortal && network.online() && WiFi.current == WIFI_STA && !WiFi.ap && sntpStarts == 1);
    fakeNow += 15001;
    CHECK(!network.screen(a, b, c));
    // Reboot with saved credentials; no portal, no new NVS writes.
    WiFi = FakeWiFi{};
    WifiProvisioner restarted;
    restarted.begin();
    CHECK(!fakePortal && WiFi.ssid == "My Home" && WiFi.current == WIFI_STA);
    connected();
    restarted.update(web);
    CHECK(restarted.online() && writes == 1);
    // Recovery from short outage, then fallback after longer outage.
    WiFi.connected = false;
    restarted.update(web);
    CHECK(!restarted.online() && !fakePortal);
    connected();
    restarted.update(web);
    CHECK(restarted.online());
    WiFi.connected = false;
    restarted.update(web);
    fakeNow += 25001;
    restarted.update(web);
    restarted.update(web);
    CHECK(fakePortal && WiFi.current == WIFI_AP && writes == 1);
    // Reset removes only the provisioning key.
    fakeNvs["terrabuddy/checkpoint"] = {7, 8, 9};
    restarted.requestReset();
    restarted.update(web);
    CHECK(fakeNvs.count("tb_wifi/credentials") == 0 && fakeNvs.count("terrabuddy/checkpoint") == 1 &&
          fakePortal);
    std::cout << count << " simulated network checks passed\n";
}
