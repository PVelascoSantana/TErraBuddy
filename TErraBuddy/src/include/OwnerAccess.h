/** @brief Local serial pairing and one volatile bearer session. */
#pragma once
#include <stdint.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>
class OwnerAccess {
public:
    void issue(uint32_t now,char (&out)[9]);
    bool exchange(const char* code,uint32_t now,char (&out)[33]);
    bool authorised(const char* value,uint32_t now) const;
    void revoke();
private:
    mutable portMUX_TYPE mutex=portMUX_INITIALIZER_UNLOCKED;
    char code[9]{},token[33]{};
    uint32_t codeSince=0,tokenSince=0,attemptSince=0;
    unsigned attempts=0;
};
