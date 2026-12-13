// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file StorageManager.cpp
 * @brief NVS checkpoint implementation.
 *
 * Validates storage layout, profile identity and CRC32 integrity.
 */

#include "include/StorageManager.h"
#include <string.h>
#include <math.h>

namespace {
    constexpr uint32_t MAGIC = 0x54425231, VERSION = 1;
    bool slugOK(const char* s) {
        if (!s || !*s || strlen(s) >= 48) return false;
        for (; *s; ++s) if (!((*s>='a'&&*s<='z')||(*s>='0'&&*s<='9')||*s=='_')) return false;
        
        return true;
    }
}

// Enforce the expected binary storage layout at compile time.
static_assert(sizeof(HourlyRecord)==24 && sizeof(DailyCheckpoint)==20 && sizeof(PersistentData)==624, "Unexpected storage layout");

// Reflected CRC32 over all bytes preceding the checksum field.
uint32_t StorageManager::checksum(const PersistentData& d) {
    const auto* p = reinterpret_cast<const uint8_t*>(&d);
    uint32_t crc=0xffffffffu;
    for (size_t i=0;i<offsetof(PersistentData,crc);++i) {
        crc ^= p[i];
        for (int j=0;j<8;++j) crc=(crc>>1) ^ (0xedb88320u & (0u-(crc&1u)));
    }

    return ~crc;
}

void StorageManager::initialize(PersistentData& d, uint32_t hash) {
    d = PersistentData{}; d.magic=MAGIC; d.version=VERSION; d.profileHash=hash;
    d.crc=checksum(d);
}

// Reject incompatible or corrupted checkpoints before restoring state.
bool StorageManager::valid(const PersistentData& d, uint32_t hash) {
    if (d.magic!=MAGIC || d.version!=VERSION || d.profileHash!=hash || d.next>=24 || d.count>24 || d.crc!=checksum(d)) return false;
    if (d.alertBits>>28) return false;

    for (unsigned i=0;i<7;++i) if (((d.alertBits>>(4*i))&15)>6) return false;

    if (d.daily.valid>1 || !isfinite(d.daily.luxHours) || d.daily.luxHours<0 || (d.daily.belowDays && d.daily.aboveDays)) return false;
    if ((!d.daily.valid || !d.daily.day) && (d.daily.belowDays || d.daily.aboveDays)) return false;

    return true;
}

bool StorageManager::begin(const char* name) { ready=prefs.begin(name,false); return ready; }

bool StorageManager::load(PersistentData& out,uint32_t hash) {
    PersistentData d{};
    
    if (!ready || prefs.getBytesLength("checkpoint")!=sizeof(d) || prefs.getBytes("checkpoint",&d,sizeof(d))!=sizeof(d) || !valid(d,hash)) return false;
    
    out=d; 
    
    return true;
}

bool StorageManager::save(PersistentData& d) {
    d.crc=checksum(d);
    
    return ready && valid(d,d.profileHash) && prefs.putBytes("checkpoint",&d,sizeof(d))==sizeof(d);
}

bool StorageManager::invalidateCheckpoint() {
    if (!ready) return false;
    if (prefs.isKey("checkpoint") && !prefs.remove("checkpoint")) return false;
    return !prefs.isKey("checkpoint");
}

void StorageManager::append(PersistentData& d,const HourlyRecord& r) {
    d.hourly[d.next]=r; d.next=(d.next+1)%24; if(d.count<24) ++d.count;
}

bool StorageManager::loadProfile(char (&slug)[48]) {
    char tmp[48]{};
    
    if(!ready || !prefs.getString("profile",tmp,sizeof(tmp)) || !slugOK(tmp)) return false;

    memcpy(slug,tmp,sizeof(tmp)); return true;
}

// Avoid rewriting an unchanged profile selection.
bool StorageManager::saveProfile(const char* slug) {
    if(!ready || !slugOK(slug)) return false;

    char current[48]{};

    if(loadProfile(current) && !strcmp(current,slug)) return true;

    return prefs.putString("profile",slug)==strlen(slug);
}
