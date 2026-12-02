#include "hb_sdk.h"
#include "hb_shared.h"
#include "hb_silver_app.h"
#include "lvgl/lvgl.h"
#include "passcode_ui_queue.h"
#include "passcode_store.h"
#include <string.h>

enum { HOME, NEW_CODE, CONFIRM_CODE, VERIFY_CODE, CHANGE_CODE, OFF_CODE, RESET_CODE };
enum { QUERY, SAVE, CHECK, OFF, RESET };
static int page, state, operation, digits, changing;
static bool dirty, queued;
static volatile int busy, running, finished, outcome, observed;
static char input[5], first[5], previous[5];
static char notice[96];
static lv_obj_t *dots;

static int supported(void) {
 const volatile uint16_t *names=(const volatile uint16_t*)0x083f510au;
 const volatile uint16_t *setter=(const volatile uint16_t*)0x0849830cu;
 const volatile uint16_t *clear=(const volatile uint16_t*)0x08498372u;
 return names[0]==0xb51c&&names[1]==0x4601&&setter[0]==0xb570&&setter[1]==0x4604&&clear[0]==0xb57f&&clear[1]==0x4604;
}
static void *native_backend(void) {
 void *m=((void*(*)(void))0x08400d09u)();
 uintptr_t a=(uintptr_t)m;
 if(a<0x08000000u||a>0x0bffffc0u||(a&3))return 0;
 void *b=*(void**)((unsigned char*)m+0x3c);a=(uintptr_t)b;
 return a>=0x08000000u&&a<=0x0bffffc0u&&!(a&3)?b:0;
}
/* The PIN backend uses CString (vtable + data), not the one-word Silver
 * action-name string. Construct/assign/destroy using its matching native ABI. */
static void native_string_init(void *object,const char *pin) {
 ((void(*)(void*))0x084255b5u)(object);
 ((void(*)(void*,const char*))0x084195bdu)(object,pin);
}
static const passcode_store_api api={
 native_backend,0x087f29c4u,0x08498201u,0x0849830du,0x0849834du,0x08497ffbu,
 native_string_init,
 (void(*)(void*))0x0842d96du,(void(*)(void*))0x08498373u
};
static void wipe(void) {
 passcode_pin_wipe(input);passcode_pin_wipe(first);passcode_pin_wipe(previous);digits=0;
}
static int cleanup(void) {
 if(running)return 0;
 passcode_ui_cancel();wipe();busy=0;return 1;
}
static void log_result(int op,int result,int current) {
 char text[160];
 lv_snprintf(text,sizeof(text),"Passcode clean UI v17\noperation=%d result=%d code_present=%d\nNo entered digits recorded.\n",op,result,current);
 hb_fs_write("/Data/Passcode-Test.txt",text,strlen(text));
}
static void perform(void) {
 running=1;
 int result=PC_UNSUPPORTED;
 if(supported()) {
  if(operation==QUERY)result=PC_OK;
  else if(operation==SAVE)result=passcode_store_set(&api,first,changing?previous:NULL);
  else if(operation==CHECK)result=passcode_store_verify(&api,input);
  else if(operation==OFF)result=passcode_store_clear(&api,input,0);
  else if(operation==RESET)result=passcode_store_clear(&api,NULL,1);
 }
 observed=supported()?passcode_store_status(&api):PC_UNSUPPORTED;
 outcome=result;log_result(operation,result,observed);
 finished=1;running=0;
}
static void request(int op) { operation=op;busy=1;queued=false;finished=0;dirty=true; }
static void message(const char *text) { lv_snprintf(notice,sizeof(notice),"%s",text); }
static void go_home(const char *text) { wipe();page=HOME;changing=0;message(text);dirty=true; }
static void back(lv_event_t *e) { (void)e;if(!busy)go_home(""); }
static void action(lv_event_t *e) {
 if(busy)return;
 int next=(int)(uintptr_t)lv_event_get_user_data(e);
 wipe();changing=0;notice[0]=0;page=next;dirty=true;
 if(next==HOME)request(QUERY);
}
static void submit(void) {
 if(page==NEW_CODE) {
  memcpy(first,input,5);passcode_pin_wipe(input);digits=0;page=CONFIRM_CODE;message("");dirty=true;
 } else if(page==CONFIRM_CODE) {
  if(!passcode_pin_match(first,input)) {
   passcode_pin_wipe(first);passcode_pin_wipe(input);digits=0;page=NEW_CODE;
   message("Codes did not match. Start again.");dirty=true;
  } else { passcode_pin_wipe(input);digits=0;request(SAVE); }
 } else if(page==OFF_CODE)request(OFF);
 else request(CHECK);
}
static void key(lv_event_t *e) {
 if(busy)return;
 unsigned k=(unsigned)(uintptr_t)lv_event_get_user_data(e);
 if(k==10) { if(digits)input[--digits]=0; }
 else if(digits<4) { input[digits++]=(char)('0'+k);input[digits]=0; }
 if(dots) {
  char masked[16];lv_snprintf(masked,sizeof(masked),"%c  %c  %c  %c",digits>0?'*':'_',digits>1?'*':'_',digits>2?'*':'_',digits>3?'*':'_');
  lv_label_set_text(dots,masked);
 }
 if(digits==4)submit();
}
static void reset(lv_event_t *e) { (void)e;if(!busy)request(RESET); }
static lv_obj_t *label(int y,const char *text) {
 lv_obj_t *l=lv_label_create(lv_screen_active());lv_obj_set_width(l,220);
 lv_label_set_long_mode(l,LV_LABEL_LONG_WRAP);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);
 lv_label_set_text(l,text);lv_obj_align(l,LV_ALIGN_TOP_MID,0,y);return l;
}
static void button(int x,int y,int w,int h,const char *text,lv_event_cb_t cb,unsigned value) {
 lv_obj_t *b=lv_button_create(lv_screen_active());lv_obj_set_size(b,w,h);lv_obj_set_pos(b,x,y);
 lv_obj_add_event_cb(b,cb,LV_EVENT_CLICKED,(void*)(uintptr_t)value);
 lv_obj_t *l=lv_label_create(b);lv_label_set_text(l,text);lv_obj_center(l);
}
static void render(void) {
 dirty=false;dots=0;lv_obj_clean(lv_screen_active());
 label(28,"Passcode Test");
 if(busy) { label(100,"Working...");return; }
 if(page==HOME) {
  label(70,state==1?"A code is set.":state==0?"No code is set.":"Passcode storage unavailable.");
  label(110,notice);
  int y=164;
  if(state==0) { button(16,y,208,42,"Set code",action,NEW_CODE);y+=50; }
  if(state==1) {
   button(16,y,208,42,"Verify code",action,VERIFY_CODE);y+=50;
   button(16,y,208,42,"Change code",action,CHANGE_CODE);y+=50;
   button(16,y,208,42,"Turn code off",action,OFF_CODE);y+=50;
  }
  if(state==1) { button(16,y,208,42,"Forgot code / Reset",action,RESET_CODE);y+=50; }
  button(16,y,208,38,"Refresh status",action,HOME);
  label(410,"Power off locks the screen");return;
 }
 if(page==RESET_CODE) {
  label(90,"Clear the experimental stored code?");label(150,"Music and videos stay on the Nano.");label(180,notice);
  button(16,230,208,48,"Clear code",reset,0);button(16,292,208,48,"Back",back,0);return;
 }
 label(70,page==NEW_CODE?"Enter a new 4-digit code":page==CONFIRM_CODE?"Enter that code again":"Enter the current code");
 dots=label(112,"_  _  _  _");
 for(unsigned i=0;i<9;++i) {
  char text[2]={(char)('1'+i),0};button(16+(i%3)*72,154+(i/3)*50,64,44,text,key,i+1);
 }
 button(16,304,64,44,"Back",back,0);button(88,304,64,44,"0",key,0);button(160,304,64,44,"Delete",key,10);
 label(364,notice);
}
static const char *error_message(int r) {
 return r==PC_BAD_CODE?"The code was not accepted.":r==PC_LOCKED?"Storage is locked. Reset is available.":
        r==PC_UNSUPPORTED?"Unsupported passcode storage.":"Could not save the code. Reconnect USB.";
}
static void poll(lv_timer_t *timer) {
 (void)timer;
 if(finished) {
  finished=0;busy=0;queued=false;state=observed;int result=outcome;
  if(operation==QUERY)message(state<0?error_message(state):"");
  else if(result!=PC_OK) {
   passcode_pin_wipe(input);digits=0;message(error_message(result));
   if(operation==SAVE)go_home(error_message(result));
  } else if(operation==CHECK&&page==CHANGE_CODE) {
   memcpy(previous,input,5);passcode_pin_wipe(input);digits=0;changing=1;page=NEW_CODE;message("");
  } else if(operation==CHECK)go_home("Code verified.");
  else if(operation==SAVE)go_home("Code saved and verified.");
  else go_home(state==0?"Code is cleared.":"Code is still set.");
  dirty=true;
 }
 if(dirty)render();
 if(busy&&!queued) {
  static const passcode_ui_timer_ops ops={
   (void(*)(void*,void*,void*,void*))0x0841bdd1u,(void(*)(void*,int64_t))0x0841cd7bu,
   (void(*)(void*))0x0842484du,(void(*)(void*))0x0841c42du,(void(*)(void*))0x0841cd69u
  };
  void *view=hb_silver_probe_live_views();
  if(!passcode_ui_queue(view,perform,&ops)) { busy=0;message("Could not queue operation. Try Refresh.");dirty=true; }
  else queued=true;
 }
}
HB_APP_ENTRY(payload_entry) {
 wipe();page=HOME;state=-1;notice[0]=0;changing=0;busy=running=finished=0;dirty=true;queued=false;
 if(hb_shared)hb_shared->prepare_unload=cleanup;
 request(QUERY);render();lv_timer_create(poll,50,NULL);
}
