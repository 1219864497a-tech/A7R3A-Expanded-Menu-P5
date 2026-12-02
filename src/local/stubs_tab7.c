/*
 * 兄弟模块的弱桩实现。
 *
 * 全部标 __attribute__((weak))：
 *   · 没编进来的模块 -> 用这些桩（返回"关闭"）
 *   · 编进来的模块   -> 强符号自动覆盖桩，无需改本文件
 *
 * 这样就能靠"往编译命令里加源文件"来逐个启用功能。
 */

#include "a7r3_dual_hud.h"
#include "a7r3_input.h"
#include "a7r3_menu_touch.h"
#include "a7r3_pb_focus.h"
#include "a7r3_shutter_sfx.h"

#define WEAK __attribute__((weak))

/* ---------------- dual_hud ---------------- */
WEAK int a7r3_dual_hud_has_payload(void) { return 0; }
WEAK void a7r3_dual_hud_set_enabled(int enable) { (void)enable; }
WEAK int a7r3_dual_hud_get_enabled(void) { return 0; }

/* ---------------- menu_touch ---------------- */
WEAK void a7r3_menu_touch_set_enabled(int enable) { (void)enable; }
WEAK int a7r3_menu_touch_get_enabled(void) { return 0; }
WEAK void a7r3_menu_touch_notify_mlt(void *mlt, int cur_cat, int cur_page, int cur_row_cnt)
{
    (void)mlt;
    (void)cur_cat;
    (void)cur_page;
    (void)cur_row_cnt;
}

/* ---------------- pb_focus ---------------- */
WEAK void a7r3_pb_focus_set_enabled(int enable) { (void)enable; }
WEAK int a7r3_pb_focus_get_enabled(void) { return 0; }

/* ---------------- input (EV dial) ---------------- */
WEAK void a7r3_input_set_ev_dial_shield(int enable) { (void)enable; }
WEAK int a7r3_input_get_ev_dial_shield(void) { return 0; }

/* ---------------- shutter_sfx ---------------- */
WEAK int a7r3_shutter_sfx_install(void) { return -1; }
WEAK void a7r3_shutter_sfx_uninstall(void) { }
WEAK void a7r3_shutter_sfx_set_enabled(int on) { (void)on; }
WEAK int a7r3_shutter_sfx_get_enabled(void) { return 0; }
WEAK int a7r3_shutter_sfx_count(void) { return 0; }
WEAK int a7r3_shutter_sfx_get_selected(void) { return 0; }
WEAK int a7r3_shutter_sfx_select(int idx)
{
    (void)idx;
    return 0;
}
WEAK const char *a7r3_shutter_sfx_name(int idx)
{
    (void)idx;
    return "N/A";
}
WEAK void a7r3_shutter_sfx_set_volume(int level) { (void)level; }
WEAK int a7r3_shutter_sfx_get_volume(void) { return 0; }
WEAK void a7r3_shutter_sfx_preview(void) { }
WEAK int a7r3_shutter_sfx_rescan_sd(void) { return 0; }
WEAK void a7r3_shutter_sfx_reset(void) { }

/* ---------------- pb_focus �� disp_mode �ص����� dual_hud ���������ã� ---------------- */
WEAK void a7r3_pb_focus_on_disp_mode(int mode) { (void)mode; }

/* ---- install / remove / tick ����׮���������Ӽ������ã� ---- */
WEAK int  a7r3_input_install(void) { return -1; }
WEAK void a7r3_input_remove(void) { }
WEAK void a7r3_input_set_swallow(int a, int b) { (void)a; (void)b; }

WEAK int  a7r3_menu_touch_install(void) { return -1; }
WEAK void a7r3_menu_touch_remove(void) { }
WEAK void a7r3_menu_touch_tick(void) { }
WEAK int  a7r3_menu_touch_take_stats(unsigned *a, unsigned *b) { (void)a; (void)b; return 0; }

WEAK int  a7r3_dual_hud_install(void) { return -1; }
WEAK void a7r3_dual_hud_remove(void) { }
WEAK int  a7r3_dual_hud_take_stats(unsigned *a, unsigned *b, unsigned *c) { (void)a; (void)b; (void)c; return 0; }

WEAK int  a7r3_pb_focus_install(void) { return -1; }
WEAK void a7r3_pb_focus_remove(void) { }
WEAK void a7r3_pb_focus_tick(int md3_open) { (void)md3_open; }
WEAK int  a7r3_pb_focus_allow_stamp(void) { return 0; }
