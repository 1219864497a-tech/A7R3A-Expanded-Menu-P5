#include "a7r3_sys.h"
#include "a7r3_input.h"
#define GATE_ARM "/tmp_bt/addon_arm"
extern int pthread_create(unsigned long*, const void*, void*(*)(void*), void*) __attribute__((weak));
static void *worker(void *arg){unsigned c,w1,w2;(void)arg;
 a7r3_log_init("/tmp_bt/addon.log");a7r3_log_str("SDK_A7R3A_EV_ALIVE\n");a7r3_maps_reload();
 a7r3_log_hex("SDK_EV_INSTALL=",(unsigned long)(long)a7r3_input_install());
 a7r3_input_set_ev_dial_shield(1);a7r3_log_hex("SDK_EV_SHIELD=",(unsigned long)a7r3_input_get_ev_dial_shield());
 for(;;){a7r3_nanosleep_ms(50u);if(a7r3_input_take_ev_raw(&c,&w1,&w2)){a7r3_log_hex("SDK_EV_RAW_CODE=",c);a7r3_log_hex("SDK_EV_RAW_W1=",w1);a7r3_log_hex("SDK_EV_RAW_W2=",w2);}}
 return 0;}
__attribute__((constructor)) static void ctor(void){unsigned long tid=0;int(*volatile pc)(unsigned long*,const void*,void*(*)(void*),void*)=pthread_create;
 if(!a7r3_comm_is_im())return;if(!a7r3_file_exists(GATE_ARM)||a7r3_file_exists("/tmp_bt/addon_off"))return;if(pc)pc(&tid,0,worker,0);}
