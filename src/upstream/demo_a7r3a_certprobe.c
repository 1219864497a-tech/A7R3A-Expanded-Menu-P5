#include "a7r3_sys.h"
#include "a7r3_entry_cert.h"
#define GATE_ARM "/tmp_bt/addon_arm"
extern int pthread_create(unsigned long*, const void*, void*(*)(void*), void*) __attribute__((weak));
static void *worker(void *arg){unsigned hits; (void)arg;
 a7r3_log_init("/tmp_bt/addon.log");a7r3_log_str("SDK_A7R3A_CERT_ALIVE\n");a7r3_maps_reload();
 a7r3_log_hex("SDK_CERT_INSTALL_RC=",(unsigned long)(long)a7r3_entry_cert_install());
 for(;;){a7r3_nanosleep_ms(100u);
  if(a7r3_entry_cert_take_triggered())a7r3_log_str("SDK_CERT_TRIGGERED\n");
  if(a7r3_entry_cert_take_label_hits(&hits))a7r3_log_hex("SDK_CERT_LABEL_HITS=",(unsigned long)hits);
 } return 0;}
__attribute__((constructor)) static void ctor(void){unsigned long tid=0;int(*volatile pc)(unsigned long*,const void*,void*(*)(void*),void*)=pthread_create;
 if(!a7r3_comm_is_im())return;if(!a7r3_file_exists(GATE_ARM)||a7r3_file_exists("/tmp_bt/addon_off"))return;if(pc)pc(&tid,0,worker,0);}
