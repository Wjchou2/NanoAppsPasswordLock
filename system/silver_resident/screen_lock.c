/* Native unlock verifier, shown before the Power key turns off the screen.
 * This is an experimental UI lock, not encryption or protection against USB.
 * Never inspect or trace credential bytes or keypad action names. */
#include "screen_lock.h"
#include "hb_sdk.h"
#include "hb_silver_app.h"
#include "hb_silver_uitask.h"
#include "hb_shared.h"
#include <string.h>
extern void hb_trace_log(const char *, uint32_t, uint32_t);
#define POWER_UP 0x0824037cu
#define GLOBAL_ACTION 0x0823e520u
#define DRAG_BACK_TABLE 0x087ad85cu
#define DRAG_BACK_ALLOWED_SLOT 0x19cu
#define DRAG_COORDINATOR_TABLE 0x087b9474u
#define DRAG_START_SLOT 0x94u
#define VERIFIER_TABLE 0x087b46d8u
#define TABLE_BYTES 0x300u
static unsigned installed, locked, building, boot_checked, boot_queued;
static void *keypad;
static uintptr_t saved[TABLE_BYTES/4];
static uintptr_t copied[3+TABLE_BYTES/4]; /* RTTI includes vtable[-3] */
static unsigned char action_tramp[32] __attribute__((aligned(4)));
static const unsigned char action_stock[8]={0x2d,0xe9,0xf0,0x41,0x05,0x46,0x0e,0x46};
/* All 26 bytes, including the tail call, checked before replacing PowerUp. */
static const unsigned char power_stock[]={
 0x10,0xb5,0xab,0xf1,0x9c,0xfd,0x00,0x28,0x06,0xd1,0xea,0xf1,0x7b,0xfd,0xbd,0xe8,0x10,0x40,0x00,0x21,0xda,0xf7,0x5c,0xbe,0x10,0xbd
};
static int readable(uintptr_t p,unsigned n) {
 return !(p&3)&&p>=0x08000000u&&p<=0x0c000000u-n;
}
static int code_present(void) {
 void *m=((void*(*)(void))0x08400d09u)();
 if(!readable((uintptr_t)m,0x40))return 0;
 void *b=*(void**)((unsigned char*)m+0x3c);
 if(!readable((uintptr_t)b,0x24)||*(uintptr_t*)b!=0x087f29c4u)return 0;
 return ((int(*)(void*))0x08498201u)(b)==1;
}
int hb_screen_locked(void) { return locked!=0; }
static void forget_input(void *self) {
 volatile unsigned char *p=(volatile unsigned char*)self;
 for(unsigned i=0;i<5;i++)p[0xd0+i]=0;
 p[0xd5]=0;p[0xd6]=0;
}
static int cannot_leave(void *self,int why) {
 if(locked&&self==keypad)return 1;
 return ((int(*)(void*,int))saved[0xc4/4])(self,why);
}
static int cancel(void *self) {
 /* Native Cancel is also Delete; at zero digits it would pop the lock. */
 if(locked&&self==keypad&&*((unsigned char*)self+0xd6)==0)return 1;
 return ((int(*)(void*))saved[0x1c8/4])(self);
}
static int verified(void *self) {
 /* This callback is reached after native VerifyCode. Check its result too,
  * so a queued action alone cannot unlock the resident. */
 if(self!=keypad||!locked||*((unsigned char*)self+0xd5)!=1)return 1;
 forget_input(self);locked=0;
 hb_trace_log("LOCKOPEN",0,0);
 return ((int(*)(void*,int))saved[0xc4/4])(self,0x10);
}
static void destroy(void *self) {
 void (*next)(void*)=(void(*)(void*))saved[0];
 if(self==keypad){forget_input(self);keypad=0;}
 next(self);
}
static void deleting(void *self) {
 void (*next)(void*)=(void(*)(void*))saved[1];
 if(self==keypad){forget_input(self);keypad=0;}
 next(self);
}
static int present(void) {
 if(keypad)return 1;
 if(building||!code_present())return 0;
 void *parent=hb_silver_history_top();if(!parent)return 0;
 building=1;
 void *factory=((void*(*)(void))0x0841bc99u)();
 void *view=((void*(*)(void*,uint32_t,uint32_t,int,void*,void*))0x0841bc31u)
  (factory,0x0dad09a3u,0x0dad0844u,0,0,0);
 if(!view){building=0;hb_trace_log("LOCKFAIL",1,0);return 0;}
 uintptr_t *v=*(uintptr_t**)view;
 /* Factory may return the transition-addon subclass. Verify the two exact
  * native verifier slots before copying its firmware-owned method table. */
 if((uintptr_t)v<0x0868000cu||(uintptr_t)v>0x08900000u-TABLE_BYTES||
    v[0x1cc/4]!=0x081dfc85u||v[0x1d0/4]!=0x0828ded1u) {
  hb_trace_log("LOCKFAIL",2,(uint32_t)(uintptr_t)v);
  ((void(*)(void*))v[1])(view);building=0;return 0;
 }
 memcpy(saved,v,sizeof(saved));memcpy(copied,v-3,sizeof(copied));
 uintptr_t *c=copied+3;
 c[0]=(uintptr_t)destroy|1;c[1]=(uintptr_t)deleting|1;
 c[0xc4/4]=(uintptr_t)cannot_leave|1;
 c[0x1c8/4]=(uintptr_t)cancel|1;c[0x1d0/4]=(uintptr_t)verified|1;
 keypad=view;locked=1;*(uintptr_t**)view=c;
 if(hb_shared) {
  hb_shared->touch[3]=0;
  for(unsigned i=0;i<8;i++)hb_shared->touch_snap.finger[i][1]=HB_TOUCH_SNAP_EMPTY;
 }
 hb_trace_log("LOCKPUSH",(uint32_t)(uintptr_t)view,0);
 ((void(*)(void*,void*))0x081c4997u)(parent,view);
 building=0;return 1;
}
static void arm_boot(int has_code) {
 /* Once per resident boot, not on every return to Home after unlocking. */
 if(boot_checked)return;
 boot_checked=1;
 if(has_code==1)locked=1;
 hb_trace_log("LOCKBOOT",locked,0);
}
void hb_screen_lock_boot_arm(void) {
 if(installed&&!boot_checked)arm_boot(code_present());
}
static void boot_present(void) {
 boot_queued=0;
 if(locked&&!present())hb_trace_log("LOCKFAIL",4,0);
}
void hb_screen_lock_resume(void) {
 if(!installed||!boot_checked||!locked||keypad||building||boot_queued)return;
 boot_queued=1;
 /* Native UI callback queue, also used by the resident dock fix. Waiting
  * until the current Home dispatch returns avoids pushing during startup or
  * while the USB-return notification is tearing down native views. */
 typedef uint32_t (*get_fn)(void);
 typedef uint32_t (*post_fn)(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
 ((post_fn)0x0802fbd9u)(((get_fn)0x0842a995u)(),
  (uint32_t)(uintptr_t)boot_present|1u,0,0,0);
}
static void power_up(void) {
 /* Reproduce the stock handler; its PC-relative BLs cannot be relocated. */
 if(((int(*)(void))0x083ebebbu)())return;
 void *power=((void*(*)(void))0x0842ae81u)();
 if(!power)return;
 if(!*((unsigned char*)power+0x1f9)||locked) {
  if(!present()&&locked)hb_trace_log("LOCKFAIL",3,0);
 }
 ((void(*)(void*,int))0x0821b04du)(power,0);
}
static int global_action(void *self,const char *name,int value) {
 if(locked&&name) {
  /* Power and volume continue to work. Home shortcuts and Now Playing may
   * otherwise navigate around the modal rather than through its controller. */
  if(!strncmp(name,"HandleHomeButton",16)||!strcmp(name,"HandleSwapToNowPlaying")) {
   if(!keypad)present();
   hb_trace_log("LOCKHOME",0,0);return 1;
  }
 }
 return ((int(*)(void*,const char*,int))((uintptr_t)action_tramp|1))(self,name,value);
}
/* TSilverDragBackCntlr queries this before starting an interactive swipe
 * (0825a8d8), and again before creating the pop transition (0825aa74).
 * Refusing here prevents movement, instead of repairing the stack afterward.
 * This recognizer is separate from keypad button taps. */
static int (*native_drag_allowed)(void *)=(int(*)(void*))0x0825a7f5u;
static int drag_allowed(void *self) {
 if(locked){hb_trace_log("LOCKDRAG",0,0);return 0;}
 return native_drag_allowed(self);
}
/* Every screen transition also has an embedded drag coordinator, separate
 * from the global TSilverDragBackCntlr. Gate its DOWN/start callback before
 * it sets the active byte (+0x2c) or invokes the transition's +0x2c method.
 * Movement is inert while that active byte is zero (0829e2e8). */
typedef uint32_t (*drag_start_fn)(void*,void*,uint32_t,uint32_t);
static drag_start_fn native_drag_start=(drag_start_fn)0x0829e265u;
static uint32_t drag_start(void *self,void *message,uint32_t arg3,uint32_t arg4) {
 if(locked) {
  hb_trace_log("LOCKSWIP",0,0);
  return 0;
 }
 return native_drag_start(self,message,arg3,arg4);
}
static int entry_matches(uint32_t address,const unsigned char *stock,unsigned n) {
 /* Firmware RAM can retain the previous resident's jump after a warm reboot.
  * Its untouched tail must still match; rebuild all forwarding trampolines
  * from known stock bytes, never from the former resident's allocation. */
 const unsigned char *p=(const unsigned char*)(uintptr_t)address;
 return !memcmp(p,stock,n)||(*(const uint32_t*)p==0xf000f8dfu&&
        n>8&&!memcmp(p+8,stock+8,n-8));
}
int hb_screen_lock_install(void) {
 if(installed)return 1;
 static const unsigned char global_signature[]={0x2d,0xe9,0xf0,0x41,0x05,0x46,0x0e,0x46,0x14,0x46,0x89,0xa1,0x30,0x46,0xec,0xf1};
 const uint32_t *drag=(const uint32_t*)DRAG_BACK_TABLE;
 const uint32_t *coordinator=(const uint32_t*)DRAG_COORDINATOR_TABLE;
 if(coordinator[0x40/4]!=0x0829e6a7u||coordinator[0x98/4]!=0x0829e2e9u)return 0;
 if(drag[0x40/4]!=0x0825ac61u||drag[0x1a8/4]!=0x0825a7e5u)return 0;
 /* Two native subclasses inherit their own copy of the permission slot. The
  * original base-only hook missed these, including the modal transition. */
 const uint32_t *derived1=(const uint32_t*)0x087a8f24u;
 const uint32_t *derived2=(const uint32_t*)0x087be8c8u;
 if(derived1[0x40/4]!=0x08241d73u||derived1[0x1a8/4]!=0x0825a7e5u||
    derived2[0x40/4]!=0x085949cfu||derived2[0x1a8/4]!=0x0825a7e5u)return 0;
 if(!entry_matches(POWER_UP,power_stock,sizeof(power_stock))||
    !entry_matches(GLOBAL_ACTION,global_signature,sizeof(global_signature)))return 0;
 hb_silver_patch_function_abs_stock(GLOBAL_ACTION,(void*)global_action,
  action_tramp,action_stock,sizeof(action_stock));
 hb_silver_repoint_function_abs(POWER_UP,(void*)power_up);
 /* Use the known original function, not a slot left by a prior warm boot. */
 hb_silver_uitask_hook(DRAG_BACK_TABLE,DRAG_BACK_ALLOWED_SLOT,(void*)drag_allowed);
 hb_silver_uitask_hook(0x087a8f24u,DRAG_BACK_ALLOWED_SLOT,(void*)drag_allowed);
 hb_silver_uitask_hook(0x087be8c8u,DRAG_BACK_ALLOWED_SLOT,(void*)drag_allowed);
 hb_silver_uitask_hook(DRAG_COORDINATOR_TABLE,DRAG_START_SLOT,(void*)drag_start);
 installed=1;return 1;
}
#include "screen_lock_layout.h"
const void *hb_screen_lock_resource(uint32_t type,uint32_t id,uint32_t *size) {
 const void *data=0;unsigned length=0;
 if(!installed)return 0;
 if(type==0x53557365u&&id==0x0dad0844u) {
  data=unlock_layout;length=sizeof(unlock_layout);
 } else if(type==0x56696577u&&id==0x0dadf001u) {
  data=unlock_dots_view;length=sizeof(unlock_dots_view);
 } else if(type==0x544d4c54u&&id==0x0dadf001u) {
  data=unlock_dots_template;length=sizeof(unlock_dots_template);
 } else if(type==0x534f5243u&&id==0x0dadf002u) {
  data=unlock_prompt_source;length=sizeof(unlock_prompt_source);
 } else if(type==0x544d6170u&&id==0x0dadf005u) {
  data=unlock_status_transitions;length=sizeof(unlock_status_transitions);
 } else if(type==0x544d6170u&&id==0x0dadf006u) {
  data=unlock_keys_transitions;length=sizeof(unlock_keys_transitions);
 } else if(type==0x544d6170u&&id==0x0dadf007u) {
  data=unlock_dots_transitions;length=sizeof(unlock_dots_transitions);
 } else if(type==0x5431304eu&&id==0x0dadf008u) {
  data=unlock_slide_up;length=sizeof(unlock_slide_up);
 } else if(type==0x53747220u&&id==0x0dadf003u) {
  static const char prompt[]="Enter passcode";
  data=prompt;length=sizeof(prompt);
 }
 if(data&&size)*size=length;
 return data;
}
