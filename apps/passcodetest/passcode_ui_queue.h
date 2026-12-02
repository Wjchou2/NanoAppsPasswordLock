#ifndef PASSCODE_UI_QUEUE_H
#define PASSCODE_UI_QUEUE_H
#include <stdint.h>
typedef struct {
    void (*construct)(void *, void *, void *, void *);
    void (*set)(void *, int64_t);
    void (*start)(void *);
    void (*stop)(void *);
    void (*destroy)(void *);
} passcode_ui_timer_ops;
/* Bind a one-shot timer to a live Silver view. The message handler restores
 * the view and destroys the timer before invoking callback on the UI task. */
int passcode_ui_queue(void *view, void (*callback)(void), const passcode_ui_timer_ops *ops);
int passcode_ui_cancel(void);
#endif
