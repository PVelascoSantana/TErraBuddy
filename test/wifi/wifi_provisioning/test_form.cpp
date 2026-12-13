/** @file test_form.cpp
 *  @brief Validates the bounded WiFi provisioning form parser on the host.
 *  @details Malformed and randomized inputs exercise decoding without exposing real credentials.
 */

#include "include/WifiForm.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
static unsigned count = 0;
#define CHECK(x) do{++count;if(!(x)){std::cerr<<"Failure: "<<#x<<" at "<<__LINE__<<"\n";return 1;}}while(0)

int main() {
    using namespace WifiForm;
    const char* token = "0123456789abcdef0123456789abcdef";
    Credentials c{};
    auto parseForm = [&](const std::string& s) { return parse(s.data(), s.size(), token, c); };
    auto form = [&](const std::string& ssid, const std::string& pass) {
        return "ssid=" + ssid + "&password=" + pass + "&token=" + token;
    };
    CHECK(parseForm(form("My+Home", "abc%26%3D%2B%25def")));
    CHECK(!strcmp(c.ssid, "My Home") && !strcmp(c.password, "abc&=+%def"));
    CHECK(parseForm(form("Caf%C3%A9", "12345678")) && !strcmp(c.ssid, "Caf\xc3\xa9"));
    CHECK(parseForm(form(std::string(32, 's'), std::string(63, 'p'))));
    CHECK(strlen(c.ssid) == 32 && strlen(c.password) == 63);
    CHECK(!parseForm(form(std::string(33, 's'), "12345678")));
    CHECK(!parseForm(form("net", std::string(64, 'p'))));
    CHECK(!parseForm(form("net", "1234567")));
    CHECK(!parseForm(form("", "12345678")));
    CHECK(!parseForm(form("net", "")));
    CHECK(!parseForm(form("bad%00ssid", "12345678")));
    CHECK(!parseForm(form("bad%0Assid", "12345678")));
    CHECK(!parseForm(form("bad%ZZssid", "12345678")));
    CHECK(!parseForm(form("bad%", "12345678")));
    CHECK(!parseForm(form("net", "abcd%7Fefgh")));
    CHECK(!parseForm(form("net", "abcd%C3%A9efgh")));
    CHECK(!parseForm(form("net", "12345678") + "&ssid=other"));
    CHECK(!parseForm(form("net", "12345678") + "&token=other"));
    CHECK(!parseForm(form("net", "12345678") + "&"));
    CHECK(!parseForm(form("net", "12345678") + "&unexpected=1"));
    CHECK(!parseForm("ssid=net&password=12345678"));
    CHECK(!parseForm("ssid=net&password=12345678&token=bad"));
    CHECK(!parseForm(std::string(513, 'a')));
    CHECK(!parseForm(""));
    CHECK(parseForm("token=" + std::string(token) + "&password=12345678&ssid=net"));
    c.version = 2;
    CHECK(!valid(c));
    c.version = 1;
    memset(c.ssid, 's', sizeof(c.ssid));
    CHECK(!valid(c));
    CHECK(!parseForm("malformed") && c.version == 0 && c.password[0] == 0);
    std::mt19937 rng(12345);
    unsigned fuzz = 0;

    for (unsigned i = 0; i < 20000; ++i) {
        std::string b(rng() % 550, ' ');

        for (char& x : b)
            x = static_cast<char>(rng() % 256);
        if (parseForm(b))
            assert(valid(c));
        ++fuzz;
    }

    std::cout << count << " form checks passed; " << fuzz << " random bodies tested\n";
}
