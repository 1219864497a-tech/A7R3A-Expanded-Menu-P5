/*
 * 自建入口：基于 demo_a7r3a_native_all.c，补上缺失的静音状态刷新。
 *
 * 原入口的问题：
 *   a7r3_shutter_sfx_refresh_state() 从未被调用
 *   -> g_silent_shutter_on 永远是初值 0
 *   -> 每次快门都被判成机械快门 -> MECH_SKIP -> 不发声
 *
 * 本版本：
 *   · 装载后立刻刷新一次
 *   · 工作循环里每 500ms 刷新一次（用户改静音设置后能跟上）
 */

#include "a7r3_sys.h"
#include "a7r3_input.h"
#include "a7r3_menu_touch.h"
#include "a7r3_native_tab7.h"
#include "a7r3_dual_hud.h"
#include "a7r3_pb_focus.h"
#include "a7r3_shutter_sfx.h"

#define GATE_ARM  "/tmp_bt/addon_arm"
#define GATE_QUIT "/tmp_bt/addon_quit"

extern int pthread_create(unsigned long *, const void *, void *(*)(void *), void *)
    __attribute__((weak));

static void *worker(void *arg)
{
    unsigned mh = 0, gh = 0, th = 0, taps = 0, acts = 0;
    unsigned tick = 0;
    (void)arg;

    a7r3_log_init("/tmp_bt/addon.log");
    a7r3_log_str("SDK_R3A_ALL_ALIVE\n");
    a7r3_maps_reload();

    a7r3_log_hex("SDK_R_INPUT=", (unsigned long)(long)a7r3_input_install());
    a7r3_log_hex("SDK_R_DUAL=", (unsigned long)(long)a7r3_dual_hud_install());
    a7r3_log_hex("SDK_R_PB=", (unsigned long)(long)a7r3_pb_focus_install());
    a7r3_log_hex("SDK_R_SFX=", (unsigned long)(long)a7r3_shutter_sfx_install());
    a7r3_log_hex("SDK_R_TAB7=", (unsigned long)(long)a7r3_native_tab7_install());
    a7r3_log_hex("SDK_R_MTOUCH=", (unsigned long)(long)a7r3_menu_touch_install());

    a7r3_input_set_swallow(0, 1);
    a7r3_menu_touch_set_enabled(1);
    a7r3_dual_hud_set_enabled(1);
    a7r3_pb_focus_set_enabled(1);

    /* ★ 关键补充：装载后立刻同步静音状态 */
    a7r3_shutter_sfx_refresh_state();
    a7r3_log_str("SDK_R_SFX_REFRESHED\n");

    for (;;) {
        a7r3_nanosleep_ms(20u);

        if (a7r3_file_exists(GATE_QUIT)) {
            a7r3_native_tab7_remove();
            a7r3_menu_touch_remove();
            a7r3_shutter_sfx_uninstall();
            a7r3_pb_focus_remove();
            a7r3_dual_hud_remove();
            a7r3_input_remove();
            a7r3_log_str("SDK_R3A_ALL_QUIT\n");
            return 0;
        }

        a7r3_menu_touch_tick();
        a7r3_pb_focus_tick(0);

        /* ★ 每 500ms 同步一次静音状态（相机菜单里改了也能跟上） */
        if (++tick >= 25u) {
            tick = 0;
            a7r3_shutter_sfx_refresh_state();
        }

        if (a7r3_menu_touch_take_stats(&taps, &acts)) {
            a7r3_log_hex("SDK_R_TAPS=", (unsigned long)taps);
            a7r3_log_hex("SDK_R_ACTS=", (unsigned long)acts);
        }
        if (a7r3_native_tab7_take_stats(&mh, &gh, &th)) {
            a7r3_log_hex("SDK_R_MLT=", (unsigned long)mh);
            a7r3_log_hex("SDK_R_MGR=", (unsigned long)gh);
            a7r3_log_hex("SDK_R_TXT=", (unsigned long)th);
        }
    }
    return 0;
}

__attribute__((constructor)) static void ctor(void)
{
    unsigned long tid = 0;
    int (*volatile pc)(unsigned long *, const void *, void *(*)(void *), void *) = pthread_create;
    if (!a7r3_comm_is_im())
        return;
    if (!a7r3_file_exists(GATE_ARM) || a7r3_file_exists("/tmp_bt/addon_off"))
        return;
    if (pc)
        pc(&tid, 0, worker, 0);
}
