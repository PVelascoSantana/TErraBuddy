/** @file semphr.h @brief Model timed FreeRTOS locking for host-side concurrency checks. */
#pragma once
#include "FreeRTOS.h"
#include <mutex>
using SemaphoreHandle_t = std::recursive_timed_mutex*;
using TickType_t = unsigned;
constexpr int pdTRUE = 1;
constexpr unsigned portMAX_DELAY = ~0u;
#define pdMS_TO_TICKS(value) (value)

inline SemaphoreHandle_t xSemaphoreCreateMutex() {
    return new std::recursive_timed_mutex();
}

inline int xSemaphoreTake(SemaphoreHandle_t mutex, TickType_t ticks) {
    if (ticks == portMAX_DELAY) {
        mutex->lock();

        return pdTRUE;
    }

    return mutex->try_lock_for(std::chrono::milliseconds(ticks)) ? pdTRUE : 0;
}

inline void xSemaphoreGive(SemaphoreHandle_t mutex) {
    mutex->unlock();
}
