#include "a7r3_sys.h"
#include "a7r3_dual_hud.h"
#define GATE_ARM "/tmp_bt/addon_arm"
extern int pthread_create(unsigned long*, const void*, void*(*)(void*), void*) __attribute__((weak));
static void *worker(void *arg){(void)arg;
 a7r3_log_init("/tmp_bt/addon.log");a7r3_log_str("SDK_A7R3A_DUAL_ALIVE\n");a7r3_maps_reload();
 a7r3_log_hex("SDK_DUAL_HAS_PAYLOAD=",(unsigned long)a7r3_dual_hud_has_payload());
 a7r3_log_hex("SDK_DUAL_INSTALL_RC=",(unsigned long)(long)a7r3_dual_hud_install());
 a7r3_dual_hud_set_enabled(1);a7r3_log_hex("SDK_DUAL_EN=",1UL);
 {unsigned pa=0,ga=0,ra=0;
  for(;;){a7r3_nanosleep_ms(100u);
   if(a7r3_dual_hud_take_stats(&pa,&ga,&ra)){
    a7r3_log_hex("SDK_DUAL_PARSE=",(unsigned long)pa);
    a7r3_log_hex("SDK_DUAL_GATE1=",(unsigned long)ga);
    a7r3_log_hex("SDK_DUAL_ROUTE=",(unsigned long)ra);
   }
  }} return 0;}
__attribute__((constructor)) static void ctor(void){unsigned long tid=0;int(*volatile pc)(unsigned long*,const void*,void*(*)(void*),void*)=pthread_create;
 if(!a7r3_comm_is_im())return;if(!a7r3_file_exists(GATE_ARM)||a7r3_file_exists("/tmp_bt/addon_off"))return;if(pc)pc(&tid,0,worker,0);}
