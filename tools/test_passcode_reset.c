#include <assert.h>
#include <stdio.h>
#include "passcode_reset.h"
static uintptr_t table[8], *backend;
static int present,clears,fail;
static int status(void *p) { assert(p==&backend);return present; }
static void clear(void *p) { assert(p==&backend);++clears;if(!fail)present=0; }
int main(void) {
 backend=table;table[3]=(uintptr_t)status;
 assert(passcode_reset_backend(0,(uintptr_t)table,(uintptr_t)status,clear)==-1);
 assert(passcode_reset_backend(&backend,1,(uintptr_t)status,clear)==-2&&clears==0);
 assert(passcode_reset_backend(&backend,(uintptr_t)table,2,clear)==-2&&clears==0);
 present=-1;assert(passcode_reset_backend(&backend,(uintptr_t)table,(uintptr_t)status,clear)==-3&&clears==0);
 present=0;assert(passcode_reset_backend(&backend,(uintptr_t)table,(uintptr_t)status,clear)==2&&clears==0);
 present=1;assert(passcode_reset_backend(&backend,(uintptr_t)table,(uintptr_t)status,clear)==1&&clears==1&&present==0);
 present=1;fail=1;assert(passcode_reset_backend(&backend,(uintptr_t)table,(uintptr_t)status,clear)==-4&&clears==2);
 puts("Recovery: exact backend/status checks, native clear and empty-state verification passed");
}
