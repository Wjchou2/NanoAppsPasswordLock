#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "passcode_store.h"
static uintptr_t table[16];
static struct { uintptr_t *table;unsigned char pad[32-sizeof(uintptr_t*)];unsigned char flags; } model;
static char saved[5];
static int writes,clears,constructs,destroys,invalid_string;
static void *backend(void) { return &model; }
static int status(void *b) { assert(b==&model);return saved[0]?1:0; }
static int set(void *b,void *s) { assert(b==&model&&model.flags==0);memcpy(saved,s,5);++writes;return 1; }
static int verify(void *b,void *s) { assert(b==&model);return saved[0]&&!memcmp(saved,s,5); }
static void construct(void *s,const char *p) {memcpy(s,p,5);++constructs; }
static int validate(void *b,void *s) { assert(b==&model);return !invalid_string&&passcode_pin_valid(s); }
static void destroy(void *s) { memset(s,0,32);++destroys; }
static void clear(void *b) { assert(b==&model);memset(saved,0,5);model.flags=0;++clears; }
int main(void) {
 model.table=table;table[3]=(uintptr_t)status;table[4]=(uintptr_t)set;table[5]=(uintptr_t)verify;table[15]=(uintptr_t)validate;
 passcode_store_api a={backend,(uintptr_t)table,(uintptr_t)status,(uintptr_t)set,(uintptr_t)verify,(uintptr_t)validate,construct,destroy,clear};
 assert(!passcode_pin_valid(0)&&!passcode_pin_valid("123")&&!passcode_pin_valid("12a4")&&!passcode_pin_valid("12345"));
 assert(passcode_pin_match("2468","2468")&&!passcode_pin_match("2468","2469"));
 assert(passcode_store_status(&a)==0);
 invalid_string=1;assert(passcode_store_set(&a,"2468",0)==PC_STORAGE&&writes==0);invalid_string=0;
 assert(passcode_store_set(&a,"2468",0)==PC_OK&&writes==1);
 assert(passcode_store_status(&a)==1&&passcode_store_verify(&a,"2468")==PC_OK);
 assert(passcode_store_verify(&a,"2469")==PC_BAD_CODE);
 assert(passcode_store_set(&a,"1357",0)==PC_BAD_CODE&&writes==1);
 assert(passcode_store_set(&a,"1357","9999")==PC_BAD_CODE&&writes==1);
 assert(passcode_store_set(&a,"1357","2468")==PC_OK&&writes==2);
 assert(passcode_store_verify(&a,"1357")==PC_OK);
 assert(passcode_store_clear(&a,"9999",0)==PC_BAD_CODE&&clears==0);
 assert(passcode_store_clear(&a,"1357",0)==PC_OK&&clears==1&&passcode_store_status(&a)==0);
 assert(passcode_store_set(&a,"2468",0)==PC_OK);
 model.flags=1;assert(passcode_store_set(&a,"1357","2468")==PC_LOCKED&&writes==3);
 assert(passcode_store_clear(&a,0,1)==PC_OK&&clears==2);
 passcode_store_api missing=a;missing.status=0;assert(passcode_store_status(&missing)==PC_UNSUPPORTED);
 a.table=1;assert(passcode_store_status(&a)==PC_UNSUPPORTED&&passcode_store_clear(&a,0,1)==PC_UNSUPPORTED);
 assert(constructs==destroys);
 char pin[5]="2468";passcode_pin_wipe(pin);for(unsigned i=0;i<5;++i)assert(pin[i]==0);
 puts("Clean passcode flow: create/verify/change/off/reset, rejection paths, exact confirmation and secret cleanup passed");
}
