#include "ManagementApi.h"
#include <LittleFS.h>
#include <WiFi.h>
#include <Arduino.h>
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
LittleFSShim LittleFS;
WiFiShim WiFi;
SerialShim Serial;

int main(int argc,char** argv){
    assert(argc==2);LittleFS.setRoot(argv[1]);
    ContextCommand initial{};assert(Catalogue::candidate("boston_fern",initial));
    SessionContext session;assert(session.begin(0x1234,initial.candidate,initial.hash,initial.canonical));
    ContextMailbox mailbox;assert(mailbox.begin());OwnerAccess access;ManagementApi api;api.configure(mailbox,access,session);
    MonitoringSnapshot snapshot{};snapshot.bootId=0x1234;std::strcpy(snapshot.slug,"boston_fern");
    std::strcpy(snapshot.plantName,"Helecho de Boston");std::strcpy(snapshot.animationPack,"kawaii");
    snapshot.generation=1;snapshot.configRevision=0;
    char output[8192];
    auto call=[&](const char* path,int method,const std::string& body,const std::string& auth="",bool origin=true){
        httpd_req_t req;req.method=method;req.input=body;req.content_len=body.size();
        if(origin)req.headers["Origin"]="http://192.168.1.50";
        if(!auth.empty())req.headers["Authorization"]="Bearer "+auth;
        req.headers["Content-Type"]="application/json";
        api.handle(&req,path,snapshot,output,sizeof(output));return req;
    };
    auto items=call("/api/v1/profiles",HTTP_GET,"");assert(items.status=="200 OK");
    JsonDocument listing;assert(!deserializeJson(listing,items.output));assert(listing["items"].as<JsonArrayConst>().size()==10);
    auto details=call("/api/v1/profiles/aloe",HTTP_GET,"");assert(details.status=="200 OK");
    auto noSource=call("/api/v1/profiles/../logs/events.txt",HTTP_GET,"");assert(noSource.status=="404 Not Found");
    auto unauthorised=call("/api/v1/active-profile",HTTP_PUT,"{}", "",true);
    assert(unauthorised.status=="401 Unauthorized");
    char code[9];access.issue(1000,code);
    auto noOrigin=call("/api/v1/session",HTTP_POST,std::string("{\"code\":\"")+code+"\"}","",false);
    assert(noOrigin.status=="403 Forbidden");
    auto pairing=call("/api/v1/session",HTTP_POST,std::string("{\"code\":\"")+code+"\"}");
    assert(pairing.status=="200 OK");JsonDocument token;assert(!deserializeJson(token,pairing.output));
    std::string secret=token["token"].as<std::string>();assert(secret.size()==32);
    auto body=[](const char* id,const char* extra){return std::string("{\"request_id\":\"")+id+"\",\"expected_boot_id\":\"00001234\",\"expected_generation\":1,\"expected_revision\":0,"+extra+"}";};
    assert(call("/api/v1/active-profile",HTTP_PUT,body("bad-origin","\"slug\":\"aloe\",\"confirm_new_monitoring_context\":true"),secret,false).status=="403 Forbidden");
    assert(call("/api/v1/active-profile",HTTP_PUT,body("extra","\"slug\":\"aloe\",\"plant_name\":\"ignored\",\"confirm_new_monitoring_context\":true"),secret).status=="400 Bad Request");
    assert(call("/api/v1/active-profile",HTTP_PUT,body("invalid","\"slug\":\"../aloe\",\"confirm_new_monitoring_context\":true"),secret).status=="422 Unprocessable Entity");
    assert(call("/api/v1/active-profile",HTTP_PUT,body("confirm","\"slug\":\"aloe\",\"confirm_new_monitoring_context\":false"),secret).status=="422 Unprocessable Entity");
    const auto accepted=call("/api/v1/active-profile",HTTP_PUT,body("change-one","\"slug\":\"aloe\",\"confirm_new_monitoring_context\":true"),secret);
    assert(accepted.status=="202 Accepted");
    const auto queued=call("/api/v1/operations/change-one",HTTP_GET,"",secret);
    assert(queued.status=="200 OK" && queued.output.find("QUEUED")!=std::string::npos);
    assert(call("/api/v1/active-profile",HTTP_PUT,body("change-two","\"slug\":\"jade\",\"confirm_new_monitoring_context\":true"),secret).status=="409 Conflict");
    ContextCommand candidate;assert(mailbox.take(candidate));assert(!std::strcmp(candidate.candidate.slug,"aloe"));
    mailbox.finish(nullptr,2,1);
    const auto complete=call("/api/v1/operations/change-one",HTTP_GET,"",secret);
    assert(complete.output.find("SUCCEEDED")!=std::string::npos);
    auto malformed=call("/api/v1/custom-profiles",HTTP_POST,body("bad-custom","\"base_slug\":null,\"overrides\":{\"name\":\"Incomplete\"},\"confirm_new_monitoring_context\":true"),secret);
    assert(malformed.status=="422 Unprocessable Entity");
    auto preference=call("/api/v1/preferences",HTTP_PATCH,body("preference","\"plant_name\":\"Nuevo nombre\",\"animation_pack\":\"classic\""),secret);
    assert(preference.status=="202 Accepted");assert(mailbox.take(candidate) && candidate.kind==ContextCommand::Personalise);
    assert(candidate.hasName && candidate.hasPack && !std::strcmp(candidate.name,"Nuevo nombre"));
    assert(call("/api/v1/operations/change-one",HTTP_GET,"","wrong").status=="401 Unauthorized");
    std::cout << "GET catalogue/detail, POST pairing, permission, origin, strict inputs, conflicts, queued/completed, preference passed\n";
}
