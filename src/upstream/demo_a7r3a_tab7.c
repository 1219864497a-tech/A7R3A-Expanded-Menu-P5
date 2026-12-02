/* Minimal A7R3A native-tab7 demo: only native tab7 install, no fb/input/touch. */
#include "a7r3_sys.h"
#include "a7r3_native_tab7.h"

#define GATE_ARM  "/tmp_bt/addon_arm"
#define GATE_QUIT "/tmp_bt/addon_quit"

extern int pthread_create(unsigned long *tid, const void *attr,
                          void *(*fn)(void *), void *arg)
    __attribute__((weak));

static void *tab7_worker(void *arg)
{
    unsigned mh = 0, gh = 0, th = 0;
    (void)arg;
    a7r3_log_init("/tmp_bt/addon.log");
    a7r3_log_str("SDK_A7R3A_TAB7_ALIVE\n");
    a7r3_maps_reload();
    if (a7r3_native_tab7_install() != 0)
        a7r3_log_str("SDK_A7R3A_TAB7_INSTALL_ERR\n");
    for (;;) {
        a7r3_nanosleep_ms(100u);
        if (a7r3_file_exists(GATE_QUIT)) {
            a7r3_native_tab7_remove();
            a7r3_log_str("SDK_A7R3A_TAB7_QUIT\n");
            return NULL;
        }
        if (a7r3_native_tab7_take_stats(&mh, &gh, &th)) {
            a7r3_log_hex("SDK_TAB7_MLT_HITS=", (unsigned long)mh);
            a7r3_log_hex("SDK_TAB7_MGR_HITS=", (unsigned long)gh);
            a7r3_log_hex("SDK_TAB7_TXT_HITS=", (unsigned long)th);
        }
    }
}

__attribute__((constructor)) static void tab7_ctor(void)
{
    unsigned long tid = 0;
    int (*volatile pcreate)(unsigned long *, const void *, void *(*)(void *), void *) = pthread_create;
    if (!a7r3_comm_is_im()) return;
    if (!a7r3_file_exists(GATE_ARM) || a7r3_file_exists("/tmp_bt/addon_off")) return;
    if (pcreate) pcreate(&tid, NULL, tab7_worker, NULL);
}
