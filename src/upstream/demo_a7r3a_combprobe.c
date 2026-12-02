#include "a7r3_sys.h"
#include "a7r3_input.h"
#include "a7r3_pb_focus.h"
#include "a7r3_dual_hud.h"
#define GATE_ARM "/tmp_bt/addon_arm"
extern int pthread_create(unsigned long*, const void*, void*(*)(void*), void*) __attribute__((weak));
static void *worker(void *arg){unsigned pa=0,ga=0,ra=0;(void)arg;
 a7r3_log_init("/setting/comb_log.txt");a7r3_log_str("SDK_COMB_ALIVE\n");a7r3_maps_reload();
 a7r3_log_hex("SDK_COMB_INPUT=",(unsigned long)(long)a7r3_input_install());
 a7r3_log_hex("SDK_COMB_PB=",(unsigned long)(long)a7r3_pb_focus_install());
 a7r3_log_hex("SDK_COMB_DUAL=",(unsigned long)(long)a7r3_dual_hud_install());
 a7r3_pb_focus_set_enabled(1);a7r3_dual_hud_set_enabled(1);
 for(;;){a7r3_nanosleep_ms(50u);a7r3_pb_focus_tick(0);
  if(a7r3_dual_hud_take_stats(&pa,&ga,&ra)){a7r3_log_hex("SDK_COMB_PARSE=",pa);a7r3_log_hex("SDK_COMB_GATE1=",ga);a7r3_log_hex("SDK_COMB_ROUTE=",ra);}}
 return 0;}
__attribute__((constructor)) static void ctor(void){unsigned long tid=0;int(*volatile pc)(unsigned long*,const void*,void*(*)(void*),void*)=pthread_create;
 if(!a7r3_comm_is_im())return;if(!a7r3_file_exists(GATE_ARM)||a7r3_file_exists("/tmp_bt/addon_off"))return;if(pc)pc(&tid,0,worker,0);}
