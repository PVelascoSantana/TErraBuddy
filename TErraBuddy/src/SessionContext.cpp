#include "include/SessionContext.h"
#include <string.h>
#include <math.h>

const char* ContextMailbox::submit(const ContextCommand& command) {
    portENTER_CRITICAL(&mutex);
    const char* error=nullptr;
    if (!strcmp(command.id,operation.id)) error="REQUEST_ID_REUSED";
    else if (operation.status==ContextOperation::Queued || operation.status==ContextOperation::Running) error="COMMAND_BUSY";
    else { pending=command;operation=ContextOperation{};strcpy(operation.id,command.id);operation.status=ContextOperation::Queued; }
    portEXIT_CRITICAL(&mutex);return error;
}
bool ContextMailbox::take(ContextCommand& command) {
    portENTER_CRITICAL(&mutex);
    const bool ready=operation.status==ContextOperation::Queued;
    if(ready){command=pending;operation.status=ContextOperation::Running;}
    portEXIT_CRITICAL(&mutex);return ready;
}
void ContextMailbox::finish(const char* error,uint32_t generation,uint32_t revision,bool noop) {
    portENTER_CRITICAL(&mutex);
    operation.error=error;operation.status=error?ContextOperation::Failed:ContextOperation::Succeeded;
    operation.generation=generation;operation.revision=revision;operation.noop=noop;
    portEXIT_CRITICAL(&mutex);
}
ContextOperation ContextMailbox::result() const {
    portENTER_CRITICAL(&mutex);ContextOperation copy=operation;portEXIT_CRITICAL(&mutex);return copy;
}
void SessionContext::begin(uint32_t id,const BotanicalProfile& profile,uint32_t fingerprint,const char* definition) {
    boot=id;generation=1;revision=0;hash=fingerprint;activatedMs=0;
    checkpointAllowed=true;userDefined=false;awaitingSamples=0;named=false;
    strcpy(name,profile.plant.name);strcpy(pack,"kawaii");
    snprintf(canonical,sizeof(canonical),"%s",definition);
}
bool SessionContext::matches(const ContextCommand& command) const {
    return command.boot==boot && command.generation==generation && command.revision==revision;
}
bool SessionContext::same(const ContextCommand& command) const {
    return userDefined==(command.kind==ContextCommand::Custom) && hash==command.hash && !strcmp(canonical,command.canonical);
}
void SessionContext::activate(const ContextCommand& command,uint32_t now) {
    portENTER_CRITICAL(&definitionMutex);
    ++generation;++revision;hash=command.hash;userDefined=command.kind==ContextCommand::Custom;
    activatedMs=now;awaitingSamples=15;checkpointAllowed=false;
    strcpy(canonical,command.canonical);
    if(!named)strcpy(name,command.candidate.plant.name);
    portEXIT_CRITICAL(&definitionMutex);
}
bool SessionContext::definition(char* output,size_t capacity,uint32_t& currentGeneration) const {
    portENTER_CRITICAL(&definitionMutex);
    const size_t n=strlen(canonical);bool ok=n && n<capacity;
    if(ok){memcpy(output,canonical,n+1);currentGeneration=generation;}
    portEXIT_CRITICAL(&definitionMutex);return ok;
}
bool SessionContext::personalise(const ContextCommand& command) {
    bool changed=false;
    if(command.hasName && (!named || strcmp(name,command.name))){strcpy(name,command.name);named=true;changed=true;}
    if(command.hasPack && strcmp(pack,command.pack)){strcpy(pack,command.pack);changed=true;}
    if(changed)++revision;
    return changed;
}
void SessionContext::filter(SensorSnapshot& readings) {
    SensorReading* values[]={&readings.temperature,&readings.airHumidity,&readings.soilMoisture,&readings.light};
    for(unsigned i=0;i<4;++i)if(awaitingSamples&(1u<<i)){
        auto& r=*values[i];
        if(r.valid && int32_t(r.timestamp-activatedMs)>0)awaitingSamples&=~(1u<<i);
        else {r.valid=false;r.value=NAN;}
    }
}
void SessionContext::describe(MonitoringSnapshot& snapshot) const {
    snapshot.generation=generation;snapshot.configRevision=revision;snapshot.userDefined=userDefined;
    snapshot.checkpointAllowed=checkpointAllowed;snapshot.profileHash=hash;
    snapshot.awaitingSamples=0;
    const SensorReading* values[]={&snapshot.raw.temperature,&snapshot.raw.airHumidity,&snapshot.raw.soilMoisture,&snapshot.raw.light};
    for(unsigned i=0;i<4;++i)if((awaitingSamples&(1u<<i)) && values[i]->valid)snapshot.awaitingSamples|=1u<<i;
    strcpy(snapshot.plantName,name);strcpy(snapshot.animationPack,pack);
}
