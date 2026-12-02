#ifndef PASSCODE_RESET_H
#define PASSCODE_RESET_H
#include <stdint.h>
/* 1 cleared, 2 already clear. Refuse a different table or status method.
 * clear is the verified direct reset routine, not vtable+0x1c (which persists
 * this backend's state). No PIN bytes are read. */
int passcode_reset_backend(void *backend, uintptr_t expected_table,
                           uintptr_t expected_status, void (*clear)(void *));
#endif
