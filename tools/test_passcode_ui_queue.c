#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "passcode_ui_queue.h"
static uintptr_t table[2+0x800/4], *view;
static void *timer_ptr;
static int starts, stops, destroyed, callbacks, forwarded, deleted, hidden, ui_message;
static void construct(void *t,void *v,void *a,void *b) { assert(v==&view&&!a&&!b);timer_ptr=t; }
static void set(void *t,int64_t ms) { assert(t==timer_ptr&&ms==30); }
static void start(void *t) { assert(t==timer_ptr);++starts; }
static void stop(void *t) { assert(t==timer_ptr);++stops; }
static void destroy(void *t) { assert(t==timer_ptr);++destroyed; }
static void dtor(void *self) { assert(self==&view&&view==table+2);++deleted; }
static int message(void *self,void *msg) { assert(self==&view&&msg);++forwarded;return 57; }
static void visibility(void *self,int show) { assert(self==&view&&!show&&view==table+2);++hidden; }
static void callback(void) { assert(ui_message&&view==table+2&&stops==destroyed);++callbacks; }
int main(void) {
 for(unsigned i=0;i<sizeof(table)/sizeof(*table);++i)table[i]=0;
 table[0]=0xfffffff0;table[1]=0x123456;
 table[2]=(uintptr_t)dtor;table[3]=(uintptr_t)dtor;
 table[2+0x40/4]=(uintptr_t)message;
 table[2+0xec/4]=(uintptr_t)visibility;
 view=table+2;
 const passcode_ui_timer_ops ops={construct,set,start,stop,destroy};
 assert(!passcode_ui_queue(0,callback,&ops));
 assert(passcode_ui_queue(&view,callback,&ops));
 assert(!passcode_ui_queue(&view,callback,&ops));
 assert(view[-2]==table[0]&&view[-1]==table[1]&&callbacks==0&&starts==1);
 struct { uint32_t vtable,type;void *timer; } msg={0,16,(void*)1};
 typedef int(*msg_fn)(void*,void*);
 assert(((msg_fn)view[0x40/4])(&view,&msg)==57);
 assert(forwarded==1&&callbacks==0);
 msg.timer=timer_ptr;ui_message=1;
 assert(((msg_fn)view[0x40/4])(&view,&msg)==1);
 ui_message=0;
 assert(callbacks==1&&stops==1&&destroyed==1&&view==table+2);
 assert(passcode_ui_queue(&view,callback,&ops));
 ((void(*)(void*,int))view[0xec/4])(&view,0);
 assert(hidden==1&&callbacks==1&&view==table+2&&destroyed==2);
 assert(passcode_ui_queue(&view,callback,&ops));
 ((void(*)(void*))view[1])(&view);
 assert(deleted==1&&callbacks==1&&view==table+2&&destroyed==3);
 assert(passcode_ui_queue(&view,callback,&ops));
 assert(passcode_ui_cancel());assert(passcode_ui_cancel());
 assert(callbacks==1&&view==table+2&&destroyed==4);
 puts("UI queue: deferred delivery, timer filtering, ABI header, forwarding, hide/destruction/unload cleanup passed");
}
