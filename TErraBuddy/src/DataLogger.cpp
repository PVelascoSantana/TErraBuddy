/**
 * @file DataLogger.cpp
 * @brief Bounded experimental logging and serial export.
 *
 * Preserves stored data until explicit deletion.
 */

#include "include/DataLogger.h"
#include <string.h>

namespace {
    constexpr const char* CSV="/logs/monitoring.csv";
    constexpr const char* EVENTS="/logs/events.txt";
    constexpr size_t RESERVE=64UL*1024;

    // Exact CSV schema; row construction in the sketch must match this order.
    const char* HEADER="boot,uptime_ms,utc_s,temp_c,rh_pct,soil_pct,light_lux,valid_mask,temp_age_ms,rh_age_ms,soil_age_ms,light_age_ms,t_risk,t_adjusted,t_exposure_s,t_persistence,t_trend_h,t_due,s_risk,s_adjusted,s_exposure_s,s_persistence,s_trend_h,s_due,l_risk,l_adjusted,l_exposure_s,l_persistence,l_trend_h,l_due,interactions,dominant_type,dominant_source,dominant_deviation,state,pending_state,transition_pending,coverage,alert_bits,utc_day,partial_lux_h,covered_s,completed_day,completed_valid,completed_lux_h,low_days,high_days";
}

size_t DataLogger::sizeOf(const char* path){File f=LittleFS.open(path,"r");return f?f.size():0;}

bool DataLogger::begin(){
    ready=LittleFS.exists("/logs") || LittleFS.mkdir("/logs");

    if(!ready)return false;

    enabled=true;csvBlocked=eventBlocked=false;

    if(!sizeOf(CSV) && !append(CSV,HEADER,CSV_LIMIT,csvBlocked)){ready=false;return false;}

    return true;
}

bool DataLogger::append(const char* path,const char* line,size_t limit,bool& blocked){
    if(!ready || !enabled || blocked || !line)return false;

    size_t n=strlen(line);
    size_t total=LittleFS.totalBytes(), usedBytes=LittleFS.usedBytes();

    // Enforce per-file limits and retain free filesystem capacity.
    if(sizeOf(path)+n+1>limit || total<=usedBytes || total-usedBytes<RESERVE+n+1){
        blocked=true;Serial.printf("LOGGER LIMIT %s\n",path);return false;
    }

    File f=LittleFS.open(path,"a");

    if(!f){Serial.printf("LOGGER OPEN FAILED %s\n",path);blocked=true;return false;}

    size_t wrote=f.write(reinterpret_cast<const uint8_t*>(line),n);
    size_t newline=f.write(uint8_t('\n'));

    // Flush and close each append to reduce power-loss exposure.
    f.flush();f.close();

    if(wrote!=n || newline!=1){blocked=true;Serial.printf("LOGGER WRITE FAILED %s\n",path);return false;}

    return true;
}

bool DataLogger::record(const char* line){return append(CSV,line,CSV_LIMIT,csvBlocked);}

bool DataLogger::event(const char* line){return append(EVENTS,line,EVENT_LIMIT,eventBlocked);}

void DataLogger::info(){
    Serial.printf("LOG_INFO active=%u csv=%lu events=%lu used=%lu total=%lu csv_blocked=%u events_blocked=%u\n",unsigned(active()),(unsigned long)sizeOf(CSV),(unsigned long)sizeOf(EVENTS),(unsigned long)LittleFS.usedBytes(),(unsigned long)LittleFS.totalBytes(),unsigned(csvBlocked),unsigned(eventBlocked));
}

// Export raw bytes between explicit framing markers.
void DataLogger::dump(const char* path,const char* label){
    File f=LittleFS.open(path,"r");
    Serial.printf("BEGIN_%s\n",label);

    if(f){uint8_t buf[256];while(f.available()){size_t n=f.read(buf,sizeof(buf));if(!n)break;Serial.write(buf,n);delay(1);}f.close();}

    Serial.printf("\nEND_%s\n",label);Serial.flush();
}

// Dispatch complete newline-terminated serial commands.
void DataLogger::execute(){
    if(!strcmp(command,"LOG_INFO"))info();
    else if(!strcmp(command,"LOG_DUMP")){enabled=false;dump(CSV,"CSV");dump(EVENTS,"EVENTS");Serial.println("LOG_DUMP_DONE");}
    else if(!strcmp(command,"LOG_STOP")){enabled=false;Serial.println("LOG_STOPPED");}
    else if(!strcmp(command,"LOG_CLEAR")){
        enabled=false; // Explicit destructive command; never issued automatically.
        bool ok=(!LittleFS.exists(CSV)||LittleFS.remove(CSV));
        ok=(!LittleFS.exists(EVENTS)||LittleFS.remove(EVENTS))&&ok;
        if(ok && begin())Serial.println("LOG_CLEARED");else Serial.println("LOG_CLEAR_FAILED");
    } else if(!strcmp(command,"LOG_START")){if(begin())Serial.println("LOG_STARTED");else Serial.println("LOG_START_FAILED");}
    else if(command[0])Serial.println("UNKNOWN LOG COMMAND");
}

void DataLogger::poll(){
    // Limit per call so continuous serial input cannot starve acquisition.
    for(unsigned i=0;i<128 && Serial.available();++i){int c=Serial.read();if(c=='\r')continue;
        if(c=='\n'){if(!overflow){command[used]=0;execute();}used=0;overflow=false;}
        else if(used+1<sizeof(command)&&!overflow)command[used++]=char(c);else overflow=true;
    }
}
