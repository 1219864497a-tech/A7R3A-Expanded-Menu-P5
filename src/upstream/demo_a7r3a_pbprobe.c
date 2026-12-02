#include "a7r3_sys.h"
#define GATE_ARM "/tmp_bt/addon_arm"
extern int pthread_create(unsigned long*, const void*, void*(*)(void*), void*) __attribute__((weak));
static unsigned long rd32(unsigned long base, unsigned long off){const volatile unsigned *p=(const volatile unsigned*)(base+off);return a7r3_pm_readable((const void*)p,4u)?*p:0xffffffffu;}
static int has_sub(const char *s,const char *sub){int i,j;for(i=0;s[i];i++){for(j=0;sub[j]&&s[i+j]==sub[j];j++);if(!sub[j])return 1;}return 0;}
static unsigned long hexval(const char *s,const char **end){unsigned long v=0;int n=0;while(((s[n]>='0'&&s[n]<='9')||(s[n]>='a'&&s[n]<='f')||(s[n]>='A'&&s[n]<='F'))&&n<16){char c=s[n];v<<=4;if(c>='0'&&c<='9')v|=(unsigned long)(c-'0');else if(c>='a'&&c<='f')v|=(unsigned long)(c-'a'+10);else v|=(unsigned long)(c-'A'+10);n++;}if(end)*end=s+n;return v;}
static volatile unsigned g_core_logged;
static void scan_mpr_data(void){static char mbuf[65536];int fd,n,i;unsigned found=0;if(g_core_logged)return;g_core_logged=1;
 fd=a7r3_open("/proc/self/maps",A7R3_O_RDONLY,0);if(fd<0){a7r3_log_str("SDK_PB_MAPS_OPEN_ERR\n");return;}
 n=(int)a7r3_read(fd,mbuf,(size_t)sizeof(mbuf)-1u);a7r3_close(fd);if(n<=0){a7r3_log_str("SDK_PB_MAPS_RD_ERR\n");return;}mbuf[n]=0;
 for(i=0;i<n&&found<8;){int j=i;while(j<n&&mbuf[j]!='\n')j++;mbuf[j]=0;
  if(has_sub(mbuf+i,"/libmpr.so")||has_sub(mbuf+i,"[heap]")||has_sub(mbuf+i,"[anon")){const char *p=mbuf+i;unsigned long lo=hexval(p,&p);if(*p=='-'){p++;unsigned long hi=hexval(p,&p);const char *perms=p;while(*perms==' ')perms++;if(perms[0]=='r'){
    for(unsigned long a=(lo+3)&~3UL;a+12<hi&&found<8;a+=4){const volatile unsigned *pp=(const volatile unsigned*)a;unsigned W=*pp;if(W<0x1000u||W>0x80000000u)continue;if(!a7r3_pm_readable((const void*)W,4))continue;unsigned P=*(const volatile unsigned*)W;if(P<0x1000u||P>0x80000000u)continue;if(!a7r3_pm_readable((const void*)P,52))continue;unsigned vt=*(const volatile unsigned*)P;if(vt<0x1000u||vt>0x10000000u)continue;int ok=1;for(int k=0;k<12;k++){unsigned v=*((const volatile unsigned*)vt+k);if(v<0x1000u||v>0x8000000u){ok=0;break;}}if(!ok)continue;
      a7r3_log_hex("SDK_PB_CORE_CAND=",a);a7r3_log_hex("SDK_PB_CORE_W=",W);a7r3_log_hex("SDK_PB_CORE_P=",P);a7r3_log_hex("SDK_PB_CORE_VT=",vt);found++;}}}}
  i=j+1;}
 a7r3_log_hex("SDK_PB_CORE_FOUND=",found);}
static void *worker(void *arg){unsigned long mb,ob,vb;(void)arg;
 a7r3_log_init("/tmp_bt/addon.log"); a7r3_log_str("SDK_A7R3A_PBPROBE\n"); a7r3_maps_reload();
 mb=a7r3_mod_base("/libmpr.so"); ob=a7r3_mod_base("/libObj.so"); vb=a7r3_mod_base("/viewUnified2.so");
 a7r3_log_hex("SDK_PB_MPR=",mb); a7r3_log_hex("SDK_PB_OBJ=",ob); a7r3_log_hex("SDK_PB_VU2=",vb);
 a7r3_log_hex("SDK_PB_PLAY_GOT=",rd32(ob,0x121b930));
 a7r3_log_hex("SDK_PB_PLAY_REAL_EXP=",mb+0x8723f1);
 a7r3_log_hex("SDK_PB_DTOR1=",rd32(vb,0x861ad8)); a7r3_log_hex("SDK_PB_DTOR2=",rd32(vb,0x861adc));
 a7r3_log_hex("SDK_PB_OPEN=",rd32(vb,0x861b88)); a7r3_log_hex("SDK_PB_CLOSE=",rd32(vb,0x861b8c)); a7r3_log_hex("SDK_PB_EXIT=",rd32(vb,0x861b9c));
 scan_mpr_data(); return 0;}
__attribute__((constructor)) static void ctor(void){unsigned long tid=0;int(*volatile pc)(unsigned long*,const void*,void*(*)(void*),void*)=pthread_create;
 if(!a7r3_comm_is_im())return; if(!a7r3_file_exists(GATE_ARM)||a7r3_file_exists("/tmp_bt/addon_off"))return; if(pc)pc(&tid,0,worker,0);}
