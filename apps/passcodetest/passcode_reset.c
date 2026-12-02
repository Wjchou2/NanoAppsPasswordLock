#include "passcode_reset.h"
int passcode_reset_backend(void *backend, uintptr_t expected_table,
                           uintptr_t expected_status, void (*clear)(void *))
{
    if (!backend || !clear) return -1;
    const uintptr_t *table = *(const uintptr_t **)backend;
    if (!table || (uintptr_t)table != expected_table ||
        !expected_status || table[0xc/4] != expected_status) return -2;
    int (*status)(void *) = (int (*)(void *))expected_status;
    int before = status(backend);
    if (!before) return 2;
    if (before != 1) return -3;
    clear(backend);
    return status(backend) == 0 ? 1 : -4;
}
