/** @brief HTTP validation/queue adapter. Never touches GPSAM managers. */
#pragma once
#include "Catalogue.h"
#include "OwnerAccess.h"
#include <esp_http_server.h>
class ManagementApi {
public:
    void configure(ContextMailbox& commands,OwnerAccess& access,SessionContext& context){mailbox=&commands;owner=&access;session=&context;}
    bool configured() const { return mailbox && owner && session; }
    void revoke(){if(owner)owner->revoke();}
    esp_err_t handle(httpd_req_t* request,const char* path,const MonitoringSnapshot& snapshot,char* output,size_t capacity);
private:
    ContextMailbox* mailbox=nullptr;
    OwnerAccess* owner=nullptr;
    SessionContext* session=nullptr;
    ContextCommand candidateBuffer{};
};
