#include "a7r3_sys.h"
#include "a7r3_input.h"
#include "a7r3_pb_focus.h"
#include "a7r3_dual_hud.h"
#define GATE_ARM "/tmp_bt/addon_arm"
#define VU2_LAYOUT_GOT 0x008cd24cUL
extern int pthread_create(unsigned long*, const void*, void*(*)(void*), void*) __attribute__((weak));
typedef int (*layout_fn)(void*, int);
static volatile unsigned long *g_slot;
static unsigned long g_orig;
static layout_fn g_real;
static volatile int g_req_mode=-1;
static volatile int g_state; /* 1=pb 2=dual */
static volatile int g_sync_guard;
static void do_switch(int m){int s=g_state;if(g_sync_guard)return;g_sync_guard=1;
 if(m==4&&s==1){a7r3_pb_focus_remove();a7r3_log_hex("SDK_SWITCH_D=",(unsigned long)(long)a7r3_dual_hud_install());a7r3_dual_hud_set_enabled(1);g_state=2;}
 else if(m!=4&&s==2){a7r3_dual_hud_remove();a7r3_log_hex("SDK_SWITCH_P=",(unsigned long)(long)a7r3_pb_focus_install());a7r3_pb_focus_set_enabled(1);g_state=1;}
 g_sync_guard=0;}
static int watcher(void *self,int dev){int m=g_real(self,dev);g_req_mode=m;do_switch(m);return m;}
void a7r3_switch_mode_notify(int mode){g_req_mode=mode;}
void a7r3_switch_mode_sync(int mode){do_switch(mode);}
static void *worker(void *arg){unsigned long vb;int state=0,last=-999;unsigned pa=0,ga=0,ra=0;(void)arg;
 a7r3_log_init("/tmp_bt/addon.log");a7r3_log_str("SDK_SWITCH_ALIVE\n");a7r3_maps_reload();
 a7r3_log_hex("SDK_SWITCH_INPUT=",(unsigned long)(long)a7r3_input_install());
 a7r3_log_hex("SDK_SWITCH_PB=",(unsigned long)(long)a7r3_pb_focus_install());state=1;g_state=1;
 a7r3_pb_focus_set_enabled(1);
 vb=a7r3_mod_base("/viewUnified2.so");g_slot=(volatile unsigned long*)(vb+VU2_LAYOUT_GOT);
 if(a7r3_pm_writable((const void*)g_slot,4)){g_orig=*g_slot;g_real=(layout_fn)(uintptr_t)g_orig;*g_slot=(unsigned long)(uintptr_t)&watcher;a7r3_log_hex("SDK_SWITCH_WATCH=",1UL);}else a7r3_log_hex("SDK_SWITCH_WATCH=",0UL);
 for(;;){int m;a7r3_nanosleep_ms(30u);
  m=g_req_mode;
  if(m>=0&&m!=last){last=m;a7r3_log_hex("SDK_SWITCH_MODE=",(unsigned long)(unsigned)m);
   if(m==4&&state==1){a7r3_pb_focus_remove();a7r3_log_hex("SDK_SWITCH_DUAL=",(unsigned long)(long)a7r3_dual_hud_install());a7r3_dual_hud_set_enabled(1);state=2;}
   else if(m!=4&&state==2){a7r3_dual_hud_remove();a7r3_log_hex("SDK_SWITCH_PB2=",(unsigned long)(long)a7r3_pb_focus_install());a7r3_pb_focus_set_enabled(1);state=1;}
  }
  if(state==1)a7r3_pb_focus_tick(0);
  else if(state==2&&a7r3_dual_hud_take_stats(&pa,&ga,&ra)){a7r3_log_hex("SDK_SWITCH_ROUTE=",ra);}
 } return 0;}
__attribute__((constructor)) static void ctor(void){unsigned long tid=0;int(*volatile pc)(unsigned long*,const void*,void*(*)(void*),void*)=pthread_create;
 if(!a7r3_comm_is_im())return;if(!a7r3_file_exists(GATE_ARM)||a7r3_file_exists("/tmp_bt/addon_off"))return;if(pc)pc(&tid,0,worker,0);}
