// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/** @file BoundedJson.h
 *  @brief ArduinoJson allocator with a per-document heap ceiling.
 */

#pragma once

#include <ArduinoJson.h>
#include <stdlib.h>
#include <stddef.h>

/** @brief Limits total live JSON allocations for one document. */
class BoundedJsonAllocator : public ArduinoJson::Allocator {
public:
    explicit BoundedJsonAllocator(size_t limit = 16384) : limit(limit) {
    }

    void* allocate(size_t size) override {
        if (size > limit - used)
            return nullptr;

        auto* h = static_cast<Header*>(malloc(sizeof(Header) + size));
        if (!h)
            return nullptr;

        h->size = size;
        used += size;

        return h + 1;
    }

    void deallocate(void* pointer) override {
        if (!pointer)
            return;

        auto* h = static_cast<Header*>(pointer) - 1;
        used -= h->size;
        free(h);
    }

    void* reallocate(void* pointer, size_t size) override {
        if (!pointer)
            return allocate(size);

        auto* h = static_cast<Header*>(pointer) - 1;
        const size_t old = h->size;
        if (size > limit - (used - old))
            return nullptr;

        h = static_cast<Header*>(realloc(h, sizeof(Header) + size));
        if (!h)
            return nullptr;

        h->size = size;
        used = used - old + size;

        return h + 1;
    }

private:
    union Header {
        size_t size;
        max_align_t alignment;
    };

    size_t limit, used = 0;
};
