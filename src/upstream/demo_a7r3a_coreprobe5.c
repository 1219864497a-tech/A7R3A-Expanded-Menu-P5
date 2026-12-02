#include "a7r3_sys.h"
#define GATE_ARM "/tmp_bt/addon_arm"
extern int pthread_create(unsigned long*, const void*, void*(*)(void*), void*) __attribute__((weak));
static unsigned long rd(unsigned long a){const volatile unsigned *p=(const volatile unsigned*)a;return a7r3_pm_readable((const void*)p,4)?*p:0xffffffffu;}
static void *worker(void *arg){unsigned long mb,slot,pp,core,vt;int i;(void)arg;
 a7r3_log_init("/tmp_bt/addon.log");a7r3_log_str("SDK_A7R3A_COREPROBE5\n");a7r3_maps_reload();
 mb=a7r3_mod_base("/libmpr.so");a7r3_log_hex("SDK_PB_MPR=",mb);
 slot=mb+0x8656b4UL;pp=rd(slot);a7r3_log_hex("SDK_PB_CORE_SLOT=",slot);a7r3_log_hex("SDK_PB_CORE_PP=",pp);
 core=rd(pp);a7r3_log_hex("SDK_PB_CORE_OBJ=",core);
 vt=rd(core);a7r3_log_hex("SDK_PB_CORE_VT=",vt);a7r3_log_hex("SDK_PB_CORE_VT_OFF=",(vt>=mb)?(vt-mb):0xffffffffUL);
 for(i=0;i<14;i++)a7r3_log_hex("SDK_PB_CORE_VT_ENTRY=",rd(vt-8UL+(unsigned long)i*4UL));
 return 0;}
__attribute__((constructor)) static void ctor(void){unsigned long tid=0;int(*volatile pc)(unsigned long*,const void*,void*(*)(void*),void*)=pthread_create;
 if(!a7r3_comm_is_im())return;if(!a7r3_file_exists(GATE_ARM)||a7r3_file_exists("/tmp_bt/addon_off"))return;if(pc)pc(&tid,0,worker,0);}
