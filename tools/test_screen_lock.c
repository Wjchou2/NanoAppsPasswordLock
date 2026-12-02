#include <assert.h>
#include <stdio.h>
#include "../system/silver_resident/screen_lock.c"
hb_shared_t *hb_shared;
static unsigned pops,deletes,backs,drag_checks,drag_starts;
void hb_trace_log(const char *t,uint32_t a,uint32_t b){(void)t;(void)a;(void)b;}
void *hb_silver_history_top(void){return 0;}
void *hb_silver_patch_function_abs_stock(uint32_t a,void*b,void*c,const void*d,int e){(void)a;(void)b;(void)d;(void)e;return c;}
void hb_silver_repoint_function_abs(uint32_t a,void*b){(void)a;(void)b;}
uint32_t hb_silver_uitask_hook(uint32_t a,uint32_t b,void*c){(void)a;(void)b;(void)c;return 0;}
static int stock_drag(void *p){assert(p);++drag_checks;return 1;}
static uint32_t stock_start(void *p,void *m,uint32_t a,uint32_t b) {
 assert(p&&m&&a==3&&b==4);++drag_starts;return 9;
}
static int pop(void *p,int why){(void)p;assert(why==16);++pops;return 7;}
static int backspace(void *p){(void)p;++backs;return 1;}
static void dispose(void *p){(void)p;++deletes;}
int main(void){
 /* Startup arms only with a saved code and only once per boot. A later
  * Home dispatch must never re-arm a lock already verified in this boot. */
 locked=0;boot_checked=0;arm_boot(0);assert(!locked&&boot_checked);
 boot_checked=0;arm_boot(1);assert(locked&&boot_checked);
 locked=0;arm_boot(1);assert(!locked);
 unsigned char object[0x300]={0};keypad=object;locked=1;
 native_drag_allowed=stock_drag;
 assert(!drag_allowed(object)&&drag_checks==0);
 locked=0;assert(drag_allowed(object)==1&&drag_checks==1);
 locked=1;assert(!drag_allowed(object)&&drag_checks==1);
 native_drag_start=stock_start;
 assert(!drag_start(object,object,3,4)&&drag_starts==0);
 locked=0;assert(drag_start(object,object,3,4)==9&&drag_starts==1);
 locked=1;assert(!drag_start(object,object,3,4)&&drag_starts==1);
 saved[0xc4/4]=(uintptr_t)pop;saved[0x1c8/4]=(uintptr_t)backspace;saved[0]=(uintptr_t)dispose;
 assert(cannot_leave(object,16)==1&&pops==0&&locked);
 assert(cancel(object)==1&&backs==0&&locked);
 object[0xd6]=2;assert(cancel(object)==1&&backs==1&&locked);
 assert(verified(object)==1&&locked&&pops==0);
 object[0xd5]=1;assert(verified(object+4)==1&&locked&&pops==0);
 for(unsigned i=0;i<5;i++)object[0xd0+i]='x';
 assert(verified(object)==7&&!locked&&pops==1);
 for(unsigned i=0xd0;i<=0xd6;i++)assert(object[i]==0);
 /* Losing the view during a USB transition must not unlock the gate. */
 locked=1;keypad=object;destroy(object);assert(locked&&!keypad&&deletes==1);
 installed=1;uint32_t size=0;const uint32_t*r=hb_screen_lock_resource(0x53557365,0xdad0844,&size);
 assert(r&&r[0]==3&&size==232);assert(!hb_screen_lock_resource(0x53557365,0xdad0954,&size));
 assert(!hb_screen_lock_resource(0x5343524e,0xdad0844,&size));
 const unsigned char *v=hb_screen_lock_resource(0x56696577,0xdadf001,&size);
 assert(v&&size==2572);uint32_t source;memcpy(&source,v+424,4);assert(source==0xdadf002);
 uint32_t count;memcpy(&count,v,4);assert(count==12);
 uint32_t background;memcpy(&background,v+8,4);assert(background==0xdadf004);
 const uint32_t *t=hb_screen_lock_resource(0x544d4c54,0xdadf001,&size);
 assert(t&&size==96&&t[5]==27&&t[9]==210&&t[21]==0);
 for(unsigned id=0xdadf005;id<=0xdadf007;id++) {
  const unsigned char *map=hb_screen_lock_resource(0x544d6170,id,&size);
  assert(map);uint32_t entries;memcpy(&entries,map,4);unsigned exits=0;
  for(unsigned i=0;i<entries;i++) {
   unsigned off=4+i*16;uint32_t animation;memcpy(&animation,map+off+8,4);
   if(map[off+12]==1){assert(animation==0xdadf008);++exits;}
  }
  assert(exits);
 }
 const unsigned char *up=hb_screen_lock_resource(0x5431304e,0xdadf008,&size);
 assert(up&&size==27);uint32_t animation;memcpy(&animation,up+4,4);assert(animation==8);
 const char *title=hb_screen_lock_resource(0x53747220,0xdadf003,&size);
 assert(title&&!strcmp(title,"Enter passcode")&&size==15);
 /* The original volume-limit template and localized strings stay native. */
 assert(!hb_screen_lock_resource(0x56696577,0xdad16af,&size));
 assert(!hb_screen_lock_resource(0x534f5243,0x1bf,&size));
 puts("Lock: Home/modal dismissal blocked, Cancel deletes only, verification required, secret cleanup and view-loss retention passed");
}
