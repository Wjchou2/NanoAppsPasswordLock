#ifndef PASSCODE_TRACE_H
#define PASSCODE_TRACE_H
#include <stdint.h>
typedef void (*passcode_trace_sink)(const char *, void *, uintptr_t);
/* Install on one retained controller. Preserve the RTTI header. Restore the
 * original table before hide/destruction so cached native objects retain no
 * references to this app. Calls are confined to the UI task. */
int passcode_trace_install(void *controller, passcode_trace_sink sink);
/* Trace only the first native root-view draw, forwarding all three arguments. */
int passcode_trace_watch_view(void *view);
#endif
