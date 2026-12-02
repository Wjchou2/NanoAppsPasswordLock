#include "passcode_trace.h"
#include <string.h>

#define SLOTS (0x800u / sizeof(uint32_t))
static uintptr_t table_copy[2 + SLOTS];
static uintptr_t *original;
static void *target;
static passcode_trace_sink output;
static int writing;
typedef uint64_t (*method_fn)(void *, uintptr_t);

static void record(const char *phase, void *self, uintptr_t argument)
{
    if (writing || !output) return;
    writing = 1;
    output(phase, self, argument);
    writing = 0;
}

/* One-shot root-view drawing trace. Restore the original table BEFORE calling
 * the native painter so cached views cannot retain app-owned hooks. */
static uintptr_t view_copy[2 + 0x800u / sizeof(uint32_t)];
static uintptr_t *view_original;
static void *view_target;
typedef void (*draw_fn)(void *, void *, const void *);

static void unwatch_view(void)
{
    if (view_target) {
        *(uintptr_t **)view_target = view_original;
        view_target = 0;
    }
}

static void native_draw(void *self, void *model, const void *rect)
{
    draw_fn painter = (draw_fn)view_original[0xbc/4];
    unwatch_view();
    record("native_draw.begin", self, (uintptr_t)model);
    painter(self, model, rect);
    record("native_draw.end", self, (uintptr_t)model);
}

static uint64_t view_destroy(void *self, uintptr_t arg)
{
    method_fn method = (method_fn)view_original[0];
    unwatch_view();
    return method(self, arg);
}

static uint64_t view_delete(void *self, uintptr_t arg)
{
    method_fn method = (method_fn)view_original[1];
    unwatch_view();
    return method(self, arg);
}

int passcode_trace_watch_view(void *view)
{
    if (!view || view_target) return 0;
    uintptr_t *source = *(uintptr_t **)view;
    if (!source || !source[0] || !source[1] || !source[0xbc/4]) return 0;
    memcpy(view_copy, source - 2, sizeof(view_copy));
    view_original = source;
    view_target = view;
    uintptr_t *copy = view_copy + 2;
    copy[0] = (uintptr_t)view_destroy;
    copy[1] = (uintptr_t)view_delete;
    copy[0xbc/4] = (uintptr_t)native_draw;
    *(uintptr_t **)view = copy;
    return 1;
}

static uint64_t invoke(unsigned slot, const char *before, const char *after,
                       void *self, uintptr_t argument, int detach)
{
    method_fn method = (method_fn)original[slot / 4];
    if (detach && self == target) {
        unwatch_view();
        *(uintptr_t **)self = original;
        target = 0;
    }
    record(before, self, argument);
    uint64_t result = method(self, argument);
    record(after, self, argument);
    return result;
}
#define HOOK(name, slot, detach) \
static uint64_t name(void *self, uintptr_t arg) \
{ return invoke(slot, #name ".begin", #name ".end", self, arg, detach); }
HOOK(native_event, 0x40, 0)
HOOK(native_appear, 0x10c, 0)
HOOK(native_disappear, 0x110, 1)
HOOK(native_destroy, 0, 1)
HOOK(native_delete, 4, 1)

/* Native named-action dispatcher takes (this, name, message). Keep all three
 * arguments and the full register return value intact. */
static uint64_t native_dispatch(void *self, uintptr_t name, uintptr_t message)
{
    typedef uint64_t (*dispatch_fn)(void *, uintptr_t, uintptr_t);
    dispatch_fn next = (dispatch_fn)original[0x190/4];
    record("native_dispatch.begin", self, name);
    uint64_t result = next(self, name, message);
    record("native_dispatch.end", self, name);
    return result;
}

int passcode_trace_install(void *controller, passcode_trace_sink sink)
{
    if (!controller || !sink || target) return 0;
    uintptr_t *source = *(uintptr_t **)controller;
    if (!source || !source[0] || !source[1] || !source[0x40/4] ||
        !source[0x10c/4] || !source[0x110/4] || !source[0x190/4]) return 0;
    memcpy(table_copy, source - 2, sizeof(table_copy));
    original = source;
    output = sink;
    target = controller;
    uintptr_t *copy = table_copy + 2;
    copy[0] = (uintptr_t)native_destroy;
    copy[1] = (uintptr_t)native_delete;
    copy[0x40/4] = (uintptr_t)native_event;
    copy[0x10c/4] = (uintptr_t)native_appear;
    copy[0x110/4] = (uintptr_t)native_disappear;
    copy[0x190/4] = (uintptr_t)native_dispatch;
    *(uintptr_t **)controller = copy;
    return 1;
}
