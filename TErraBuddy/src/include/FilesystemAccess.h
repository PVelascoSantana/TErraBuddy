/** @brief Serialises owner logging and short HTTP file reads, never socket writes. */
#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace FilesystemAccess {
    bool begin();
    bool ready();

    class Guard {
    public:
        explicit Guard(TickType_t wait = portMAX_DELAY);
        ~Guard();

        explicit operator bool() const {
            return acquired;
        }

        Guard(const Guard&) = delete;
        Guard& operator=(const Guard&) = delete;

    private:
        bool acquired = false, locked = false;
    };
}
