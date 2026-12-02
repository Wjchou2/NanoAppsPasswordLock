#ifndef PASSCODE_STORE_H
#define PASSCODE_STORE_H
#include <stdint.h>
enum { PC_OK=0, PC_PRESENT=1, PC_BAD_CODE=-2, PC_UNSUPPORTED=-3, PC_LOCKED=-4, PC_STORAGE=-5 };
typedef struct {
 void *(*backend)(void);
 uintptr_t table, status, set, verify, validate;
 void (*string_init)(void *, const char *);
 void (*string_destroy)(void *);
 void (*clear)(void *);
} passcode_store_api;
int passcode_pin_valid(const char *pin);
int passcode_pin_match(const char *a,const char *b);
void passcode_pin_wipe(char *pin);
int passcode_store_status(const passcode_store_api *api);
int passcode_store_verify(const passcode_store_api *api,const char *pin);
int passcode_store_set(const passcode_store_api *api,const char *pin,const char *old);
int passcode_store_clear(const passcode_store_api *api,const char *pin,int recovery);
#endif
