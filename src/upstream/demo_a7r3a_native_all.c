#include "a7r3_sys.h"
#include "a7r3_input.h"
#include "a7r3_menu_touch.h"
#include "a7r3_native_tab7.h"
#include "a7r3_dual_hud.h"
#include "a7r3_pb_focus.h"
#include "a7r3_shutter_sfx.h"
#define GATE_ARM "/tmp_bt/addon_arm"
#define GATE_QUIT "/tmp_bt/addon_quit"
extern int pthread_create(unsigned long*, const void*, void*(*)(void*), void*) __attribute__((weak));
static void *worker(void *arg){unsigned mh=0,gh=0,th=0,taps=0,acts=0;(void)arg;
 a7r3_log_init("/tmp_bt/addon.log");a7r3_log_str("SDK_NATIVE_ALL_ALIVE\n");a7r3_maps_reload();
 a7r3_log_hex("SDK_N_INPUT=",(unsigned long)(long)a7r3_input_install());
 a7r3_log_hex("SDK_N_DUAL=",(unsigned long)(long)a7r3_dual_hud_install());
 a7r3_log_hex("SDK_N_PB=",(unsigned long)(long)a7r3_pb_focus_install());
 a7r3_log_hex("SDK_N_SFX=",(unsigned long)(long)a7r3_shutter_sfx_install());
 a7r3_log_hex("SDK_N_TAB7=",(unsigned long)(long)a7r3_native_tab7_install());
 a7r3_log_hex("SDK_N_MTOUCH=",(unsigned long)(long)a7r3_menu_touch_install());
 a7r3_input_set_swallow(0,1);
 a7r3_menu_touch_set_enabled(1);
 a7r3_dual_hud_set_enabled(1);
 a7r3_pb_focus_set_enabled(1);
 for(;;){a7r3_nanosleep_ms(20u);
  if(a7r3_file_exists(GATE_QUIT)){a7r3_native_tab7_remove();a7r3_menu_touch_remove();a7r3_shutter_sfx_uninstall();a7r3_pb_focus_remove();a7r3_dual_hud_remove();a7r3_input_remove();a7r3_log_str("SDK_NATIVE_ALL_QUIT\n");return 0;}
  a7r3_menu_touch_tick();a7r3_pb_focus_tick(0);
  if(a7r3_menu_touch_take_stats(&taps,&acts)){a7r3_log_hex("SDK_N_TAPS=",(unsigned long)taps);a7r3_log_hex("SDK_N_ACTS=",(unsigned long)acts);}
  if(a7r3_native_tab7_take_stats(&mh,&gh,&th)){a7r3_log_hex("SDK_N_MLT=",(unsigned long)mh);a7r3_log_hex("SDK_N_MGR=",(unsigned long)gh);a7r3_log_hex("SDK_N_TXT=",(unsigned long)th);}
 }
 return 0;}
__attribute__((constructor)) static void ctor(void){unsigned long tid=0;int(*volatile pc)(unsigned long*,const void*,void*(*)(void*),void*)=pthread_create;
 if(!a7r3_comm_is_im())return;if(!a7r3_file_exists(GATE_ARM)||a7r3_file_exists("/tmp_bt/addon_off"))return;if(pc)pc(&tid,0,worker,0);}
