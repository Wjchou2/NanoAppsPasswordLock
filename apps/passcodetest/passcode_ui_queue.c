#include "passcode_ui_queue.h"
#include <string.h>
#define TABLE_WORDS (0x800u / 4u)
static uintptr_t table_copy[2 + TABLE_WORDS];
static uintptr_t *original;
static void *hooked_view;
static void (*pending)(void);
static const passcode_ui_timer_ops *timer_ops;
static unsigned char timer[128] __attribute__((aligned(8)));
static int timer_alive;
typedef int (*message_fn)(void *, void *);
typedef void (*destructor_fn)(void *);

int passcode_ui_cancel(void)
{
    pending = 0;
    if (timer_alive) {
        timer_alive = 0;
        timer_ops->stop(timer);
        timer_ops->destroy(timer);
    }
    if (hooked_view && *(uintptr_t **)hooked_view == table_copy + 2)
        *(uintptr_t **)hooked_view = original;
    hooked_view = 0;
    return 1;
}

static int message(void *self, void *msg)
{
    const uint32_t *words = msg;
    if (self == hooked_view && words && words[1] == 16 &&
        *(void **)((unsigned char *)msg + 8) == timer) {
        void (*callback)(void) = pending;
        passcode_ui_cancel();
        if (callback) callback();
        return 1;
    }
    return ((message_fn)original[0x40/4])(self, msg);
}

static void destroy(void *self)
{
    destructor_fn next = (destructor_fn)original[0];
    passcode_ui_cancel();
    next(self);
}
static void delete_view(void *self)
{
    destructor_fn next = (destructor_fn)original[1];
    passcode_ui_cancel();
    next(self);
}

static void visibility(void *self, int show)
{
    void (*next)(void *, int) = (void (*)(void *, int))original[0xec/4];
    if (!show) passcode_ui_cancel();
    if (next) next(self, show);
}
static void exit_view(void *self, int destination)
{
    void (*next)(void *, int) = (void (*)(void *, int))original[0x104/4];
    passcode_ui_cancel();
    if (next) next(self, destination);
}

int passcode_ui_queue(void *view, void (*callback)(void), const passcode_ui_timer_ops *ops)
{
    if (hooked_view || !view || !callback || !ops || !ops->construct ||
        !ops->set || !ops->start || !ops->stop || !ops->destroy) return 0;
    uintptr_t *source = *(uintptr_t **)view;
    if (!source || !source[0] || !source[1] || !source[0x40/4]) return 0;
    memcpy(table_copy, source - 2, sizeof(table_copy));
    original = source;
    hooked_view = view;
    pending = callback;
    timer_ops = ops;
    uintptr_t *copy = table_copy + 2;
    copy[0] = (uintptr_t)destroy;
    copy[1] = (uintptr_t)delete_view;
    copy[0x40/4] = (uintptr_t)message;
    copy[0xec/4] = (uintptr_t)visibility;
    copy[0x104/4] = (uintptr_t)exit_view;
    *(uintptr_t **)view = copy;
    memset(timer, 0, sizeof(timer));
    ops->construct(timer, view, 0, 0);
    timer_alive = 1;
    ops->set(timer, 30);
    ops->start(timer);
    return 1;
}
