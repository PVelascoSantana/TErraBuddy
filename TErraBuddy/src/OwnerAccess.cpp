#include "include/OwnerAccess.h"
#include <esp_random.h>
#include <string.h>
namespace {
void randomHex(char* value,unsigned n){const char hex[]="0123456789abcdef";for(unsigned i=0;i<n;++i)value[i]=hex[esp_random()&15];value[n]=0;}
bool equal(const char* a,const char* b,unsigned n){unsigned diff=0;for(unsigned i=0;i<n;++i)diff|=uint8_t(a[i])^uint8_t(b[i]);return !diff;}
}
void OwnerAccess::issue(uint32_t now,char (&out)[9]){
    char fresh[9];randomHex(fresh,8);
    portENTER_CRITICAL(&mutex);strcpy(code,fresh);strcpy(out,code);codeSince=now;token[0]=0;attempts=0;attemptSince=now;portEXIT_CRITICAL(&mutex);
}
bool OwnerAccess::exchange(const char* value,uint32_t now,char (&out)[33]){
    char fresh[33];randomHex(fresh,32);
    portENTER_CRITICAL(&mutex);
    if(uint32_t(now-attemptSince)>=60000){attempts=0;attemptSince=now;}
    bool ok=attempts<5 && code[0] && uint32_t(now-codeSince)<300000 && value && strlen(value)==8;
    if(ok)ok=equal(code,value,8);
    if(attempts<5)++attempts;
    if(ok){strcpy(token,fresh);strcpy(out,token);tokenSince=now;code[0]=0;}
    portEXIT_CRITICAL(&mutex);return ok;
}
bool OwnerAccess::authorised(const char* value,uint32_t now) const{
    if(!value || strlen(value)!=32)return false;
    portENTER_CRITICAL(&mutex);bool ok=token[0] && uint32_t(now-tokenSince)<1800000 && equal(token,value,32);portEXIT_CRITICAL(&mutex);return ok;
}
void OwnerAccess::revoke(){portENTER_CRITICAL(&mutex);token[0]=0;code[0]=0;portEXIT_CRITICAL(&mutex);}
