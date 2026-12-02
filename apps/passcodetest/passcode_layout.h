#ifndef PASSCODE_LAYOUT_H
#define PASSCODE_LAYOUT_H
/* Publish a small heap-backed resource DB until reboot. No app-owned callback
 * or code address is retained by the native resource chain. UI task only. */
int passcode_layout_install(void);
#endif
