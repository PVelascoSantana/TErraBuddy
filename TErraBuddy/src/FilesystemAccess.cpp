#include "include/FilesystemAccess.h"

namespace {
    SemaphoreHandle_t filesystemMutex = nullptr;
}

bool FilesystemAccess::begin() {
    if (!filesystemMutex)
        filesystemMutex = xSemaphoreCreateMutex();
    return filesystemMutex != nullptr;
}

bool FilesystemAccess::ready() {
    return filesystemMutex != nullptr;
}

FilesystemAccess::Guard::Guard(TickType_t wait) {
    // On allocation failure the web server is disabled; the sole owner can log.
    if (!filesystemMutex) {
        acquired = true;
        return;
    }

    locked = acquired = xSemaphoreTake(filesystemMutex, wait) == pdTRUE;
}

FilesystemAccess::Guard::~Guard() {
    if (locked)
        xSemaphoreGive(filesystemMutex);
}
