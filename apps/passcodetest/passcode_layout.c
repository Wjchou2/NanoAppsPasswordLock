#include "passcode_layout.h"
#include "passcode_layout_data.h"
#include "hb_heap.h"
#include "hb_silver_res.h"
#include <string.h>
#define LAYOUT_TAG 0x50434c33u /* PCL3, one installation per boot */

struct layout_storage {
    unsigned char object[HB_SILVER_RESDB_OBJ_SIZE] __attribute__((aligned(8)));
    uintptr_t node[4];
    unsigned char blob[sizeof(layout_blob)] __attribute__((aligned(4)));
};

int passcode_layout_install(void)
{
    if (hb_silver_resdb_has_tag(LAYOUT_TAG)) return 1;
    struct layout_storage *storage = hb_os_alloc(sizeof(*storage));
    if (!storage) return 0;
    memset(storage, 0, sizeof(*storage));
    memcpy(storage->blob, layout_blob, sizeof(layout_blob));
    void *database = hb_silver_resdb_open(storage->object, storage->blob, sizeof(storage->blob));
    /* Validate every layout before making this DB reachable by the OS. */
    for (unsigned id = 0x0dad0957u; id <= 0x0dad095eu; ++id) {
        unsigned size = 0;
        const void *entry = hb_silver_resdb_get(database, 0x53557365u, id, &size);
        int delta = id == 0x0dad0958u || id == 0x0dad095du || id == 0x0dad095eu;
        if (!entry || size != (delta ? 80u : 308u) ||
            *(const uint32_t *)entry != (delta ? 1u : 4u)) {
            hb_os_free(storage);
            return 0;
        }
    }
    if (!hb_silver_resdb_publish(database, LAYOUT_TAG, storage->node)) {
        hb_os_free(storage);
        return 0;
    }
    /* A repair of existing IDs must precede ROM resources. Move the SDK's
     * newly tail-inserted node to the front of the same circular list. */
    uintptr_t *node = storage->node;
    uintptr_t *sentinel = (uintptr_t *)(uintptr_t)node[0];
    uintptr_t *previous = (uintptr_t *)(uintptr_t)node[1];
    previous[0] = node[0];
    sentinel[1] = node[1];
    uintptr_t *first = (uintptr_t *)(uintptr_t)sentinel[0];
    node[0] = (uintptr_t)first;
    node[1] = (uintptr_t)sentinel;
    first[1] = (uintptr_t)node;
    sentinel[0] = (uintptr_t)node;
    /* The native resource chain retains this ~2 KiB block. It intentionally
     * does NOT use HB_APP_AUX_BLOCK or app BSS: resource caches may outlive the
     * test app. Reboot rebuilds the chain from firmware without this repair. */
    return 1;
}
