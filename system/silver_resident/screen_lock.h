/* Experimental screen lock for 39A10023; resident lifetime, UI task only. */
#ifndef SCREEN_LOCK_H
#define SCREEN_LOCK_H
#include <stdint.h>
int hb_screen_lock_install(void);
int hb_screen_locked(void);
/* Arm before app registration, then queue presentation after Home dispatch.
 * resume also restores the locked keypad after a USB/Home refresh. */
void hb_screen_lock_boot_arm(void);
void hb_screen_lock_resume(void);
const void *hb_screen_lock_resource(uint32_t type, uint32_t id, uint32_t *size);
#endif
