/* A7R3A shutter-sfx port probe. */
#include "a7r3_sys.h"
#include "a7r3_shutter_sfx.h"
#define GATE_ARM  "/tmp_bt/addon_arm"
#define GATE_QUIT "/tmp_bt/addon_quit"
extern int pthread_create(unsigned long*, const void*, void*(*)(void*), void*) __attribute__((weak));
static void *worker(void *arg) {
    (void)arg;
    a7r3_log_init("/tmp_bt/addon.log");
    a7r3_log_str("SDK_A7R3A_SFX_ALIVE\n");
    a7r3_maps_reload();
    if (a7r3_shutter_sfx_install() != 0) a7r3_log_str("SDK_SFX_INSTALL_FAIL\n");
    for (;;) {
        a7r3_nanosleep_ms(200u);
        if (a7r3_file_exists(GATE_QUIT)) {
            a7r3_shutter_sfx_uninstall();
            a7r3_log_str("SDK_A7R3A_SFX_QUIT\n");
            return NULL;
        }
    }
}
__attribute__((constructor)) static void ctor(void) {
    unsigned long tid=0;
    int (*volatile pc)(unsigned long*, const void*, void*(*)(void*), void*) = pthread_create;
    if (!a7r3_comm_is_im()) return;
    if (!a7r3_file_exists(GATE_ARM) || a7r3_file_exists("/tmp_bt/addon_off")) return;
    if (pc) pc(&tid, NULL, worker, NULL);
}
