#include "passcode_store.h"
#include <string.h>
void passcode_pin_wipe(char *pin) { volatile char *p=pin;for(unsigned i=0;i<5;++i)p[i]=0; }
int passcode_pin_valid(const char *pin) {
 if(!pin)return 0;
 for(unsigned i=0;i<4;++i)if(pin[i]<'0'||pin[i]>'9')return 0;
 return pin[4]==0;
}
int passcode_pin_match(const char *a,const char *b) {
 return passcode_pin_valid(a)&&passcode_pin_valid(b)&&memcmp(a,b,4)==0;
}
static void *backend(const passcode_store_api *a) {
 if(!a||!a->table||!a->status||!a->set||!a->verify||!a->validate||!a->backend||!a->string_init||!a->string_destroy||!a->clear)return 0;
 void *b=a->backend();if(!b)return 0;
 const uintptr_t *v=*(const uintptr_t **)b;
 if((uintptr_t)v!=a->table||!v||v[3]!=a->status||v[4]!=a->set||v[5]!=a->verify||v[15]!=a->validate)return 0;
 return b;
}
static int present(const passcode_store_api *a,void *b) {
 int r=((int(*)(void*))a->status)(b);return r==0||r==1?r:PC_STORAGE;
}
int passcode_store_status(const passcode_store_api *a) {
 void *b=backend(a);return b?present(a,b):PC_UNSUPPORTED;
}
static int verify(const passcode_store_api *a,void *b,const char *pin) {
 if(!passcode_pin_valid(pin))return PC_BAD_CODE;
 if(present(a,b)!=PC_PRESENT)return PC_BAD_CODE;
 unsigned char str[32] __attribute__((aligned(8)))={0};
 a->string_init(str,pin);
 if(!((int(*)(void*,void*))a->validate)(b,str)) {
  a->string_destroy(str);memset(str,0,sizeof(str));return PC_STORAGE;
 }
 int r=((int(*)(void*,void*))a->verify)(b,str);
 a->string_destroy(str);memset(str,0,sizeof(str));return r==1?PC_OK:PC_BAD_CODE;
}
int passcode_store_verify(const passcode_store_api *a,const char *pin) {
 void *b=backend(a);return b?verify(a,b,pin):PC_UNSUPPORTED;
}
int passcode_store_set(const passcode_store_api *a,const char *pin,const char *old) {
 if(!passcode_pin_valid(pin))return PC_BAD_CODE;
 void *b=backend(a);if(!b)return PC_UNSUPPORTED;
 int state=present(a,b);if(state<0)return state;
 if(state==PC_PRESENT) { if(!old||verify(a,b,old)!=PC_OK)return PC_BAD_CODE; }
 else if(old)return PC_BAD_CODE;
 /* Native setter asserts unless the backend is unlocked. Check first. */
 if(*((const unsigned char*)b+0x20)!=0)return PC_LOCKED;
 unsigned char str[32] __attribute__((aligned(8)))={0};
 a->string_init(str,pin);
 if(!((int(*)(void*,void*))a->validate)(b,str)) {
  a->string_destroy(str);memset(str,0,sizeof(str));return PC_STORAGE;
 }
 ((int(*)(void*,void*))a->set)(b,str);
 a->string_destroy(str);memset(str,0,sizeof(str));
 if(*((const unsigned char*)b+0x20)==0xff)return PC_STORAGE;
 return present(a,b)==PC_PRESENT&&verify(a,b,pin)==PC_OK?PC_OK:PC_STORAGE;
}
int passcode_store_clear(const passcode_store_api *a,const char *pin,int recovery) {
 void *b=backend(a);if(!b)return PC_UNSUPPORTED;
 int state=present(a,b);if(state<0)return state;if(state==0)return PC_OK;
 if(!recovery&&verify(a,b,pin)!=PC_OK)return PC_BAD_CODE;
 a->clear(b);return present(a,b)==0?PC_OK:PC_STORAGE;
}
