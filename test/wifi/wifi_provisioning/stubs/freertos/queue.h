/** @file queue.h @brief Simulate queue saturation and delivery of provisioning commands. */
#pragma once
#include <stddef.h>
#include <vector>
#include <cstring>

struct FakeQueue {
    std::vector<unsigned char> data;
    bool full = false;
};

using QueueHandle_t = FakeQueue*;

inline QueueHandle_t xQueueCreate(unsigned, size_t n) {
    auto* q = new FakeQueue;
    q->data.resize(n);

    return q;
}

inline int xQueueSend(QueueHandle_t q, const void* p, unsigned) {
    if (q->full)
        return 0;
    memcpy(q->data.data(), p, q->data.size());
    q->full = true;

    return 1;
}

inline int xQueueReceive(QueueHandle_t q, void* p, unsigned) {
    if (!q->full)
        return 0;
    memcpy(p, q->data.data(), q->data.size());
    q->full = false;

    return 1;
}
