# A7R3A 拓展菜单项目 · 归档

> 结论：**PC 一键注入是最终方案**。手机端一键注入因 Android 内核层限制放弃（根因见 §6）。

---

## 1. 最终工作流

```
① 相机开机 → MENU → 设置 → USB连接 → 大容量存储
② 插 USB 线到电脑
③ 双击 一键注入.bat
④ 等 15–20 秒，拔线
⑤ 按 MENU → 第 7 大类「拓展菜单」
```

**风险等级**：仅写相机内存（`/tmp_bt` tmpfs），断电即恢复，不碰 Flash。

**重注规则**：同一套钩子装两遍会崩 → **每次重注前先给相机断电重启**。

---

## 2. 产物清单

| 文件 | 大小 | sha256 前 16 位 | 用途 |
|---|---:|---|---|
| `一键注入.bat` | 2,162 B | `cc949be4e7e0fd10` | **主力工具**，双击即注 |
| `A7R3A_addon_v9.so` | 334,952 B | `adaa477b26dfa2fd` | 全功能模块（实机验证通过） |
| `A7R3-A7R3A-Universal.apk` | 414,367 B | `e1b0c97cd0b64cdf` | 手机端（双机型，见 §5） |
| `A7R3A-Pro.apk` | 354,593 B | `852a91b603de6535` | 手机端旧方案（仅 R3A） |
| `build/v9_all_sfx_fixed.so` | 334,952 B | `adaa477b26dfa2fd` | 同上，源文件 |
| `build/b7_all_nodisptype.so` | 269,084 B | `eb92c1dbf610ea10` | 除音效外全部（备用） |
| `build/minimal_tab7.so` | 70,608 B | `5d191de1aa7ac6d2` | 仅第 7 大类（最保守） |
| `tools/apk/release.jks` | 2,246 B | `ff5475c13147e916` | **APK 签名密钥，别删** |

**keystore 口令**：`a7r3a2024`　**别名**：`a7r3a`

---

## 3. 功能清单（v9 全功能版）

| 功能 | 状态 | 日志验证点 |
|---|---|---|
| 第 7 大类拓展菜单（2 页 10 项） | ✅ | `SDK_R_MLT/MGR/TXT` 递增 |
| 快门自定义音效（静音快门） | ✅ | `SDK_SFX_PLAY=0x...` |
| 音效选择 / 音量 / 试听 | ✅ | `SDK_SFX_BK_VOL` |
| EV 拨盘屏蔽 | ✅ | `SDK_VSM_EV_HIT` |
| 水平仪 + 直方图同显 | ✅ | `SDK_DUAL_MODE` |
| 回放对焦框 | ✅ | `SDK_PB_BOX_XY` |
| 菜单触摸 | ✅ | `SDK_MTOUCH_TAP` |

**未做**：FL/理光/富士滤镜（405 点 LUT 编解码 + bank 注入，P5 之后的工作）。

---

## 4. 关键技术参数（备查）

### 相机

```
机型    ILCE-7RM3A   序列 05078831
固件    v1.00   build 37161_01.2021032401
SoC     CXD90045 BIONZ X   ARMv7 4×Cortex-A5
系统    Linux 3.0.27   glibc 2.11.2
```

### 偏移（A7R3A 实测）

```
LIBC_SVC_OFF      = 0x24F78    ← 与 A7R3 相同
LIBDL_DLOPEN_OFF  = 0x0BB1     ← A7R3 是 0x0BC9（差 -0x18）
LIBDL_DLERROR_OFF = 0x0DED     ← A7R3 是 0x0E05（差 -0x18）
间距 0x23C 两种机型相同
```

### 参考值

```
libc-2.11.2.so   MD5 1c0af782eb3090ab29be8f94f6174756
libdl-2.11.2.so  MD5 440039355171680aa4cb85f5028bdba0
im.elf PID       155（A7R3 是 158，每次开机稳定）
```

### USB 状态

```
0x0D99  大容量存储（正常开机）
0x0336  服务模式（注入必需）
0x0994  充电
```

---

## 5. 手机端 APK 的真实能力

**能用**：

- 双机型自动识别（按 libc md5 选偏移）
- 识别 `0x0d99` / `0x0336` / `0x0bff` / `0x2a9`
- 强制解绑内核驱动（`claimInterface(force=true)`）—— 已实测绕过 BUSY
- 手动选择自定义模块 SO

**不能用**：

- ❌ 从大容量存储直接切到服务模式

**所以它的实用场景是**：

```
电脑切一次服务模式 → 相机不断电 → 拔线插手机 → APP 直接注入
```

---

## 6. 手机端为什么失败（根因）

相机要从 `0x0d99` 切到 `0x0336`，必须收到一个 vendor 控制传输
（`bmRequestType=0x43, bRequest=1, wValue=0x37FF, wIndex=0xD7AA`）。

PC 上能发，是因为 **Zadig 把系统驱动换成了 libusb-win32**。

Android 上不行，因为是内核 `usb-storage` 模块占着接口：

| 尝试 | 结果 |
|---|---|
| `libusb_detach_kernel_driver` | `NOT_FOUND`（应用进程无权限） |
| `UsbDeviceConnection.claimInterface(iface, true)` | ✅ 接口抢到了 |
| 抢到后发控制传输 | ❌ 相机不切换，重枚举后仍是 `0x0d99` |
| 在 MSC 上直接发 SENSER 协议 | ❌ `bulk out: PIPE`（端点不认） |
| 拔 SD 卡 / 改 USB 连接模式 | ❌ 无效 |
| Shizuku | ❌ 给的是 shell 权限，解绑 sysfs 需 root |

**结论**：OPPO 内核在驱动绑定期间拦截了 vendor 请求。这不是 APP 能绕的层。

---

## 7. 踩过的坑

| 坑 | 现象 | 处理 |
|---|---|---|
| Zadig 版本 | 2.9 报 `No Tweaks found` | 用 **2.8** |
| 服务模式驱动 | `Only libusb drivers are supported` | 对 `PID_0336` 再绑一次 libusb-win32 |
| `/tmp_bt` 不是 tmpfs | 写入落 Flash | 注入器自动挂 16 MB tmpfs |
| libdl 偏移 | 用 A7R3 的值会崩 im.elf | 适配层从固件动态解析 |
| 重复注入 | 钩子装两遍 → UI 卡死 | 每次重注前断电 |
| `DT_RELCOUNT` | glibc 2.11.2 `dlopen` 直接段错误 | `so_doctor.py fix` 改写为 `DT_DEBUG` |
| 缺 `PB_NO_DISPTYPE` 宏 | 一进拍摄界面就重启 | 编译加 `-DA7R3A_PB_NO_DISPTYPE` |
| 入口漏刷新 | 快门音效不响（试听正常） | 周期调 `a7r3_shutter_sfx_refresh_state()` |
| 手机 APK 无 v1 签名 | OPPO 报"未签名" | minSdk 降到 21 让 apksigner 生成 v1 |
| 调试证书 | OPPO 增强防护拦截 | 换正式证书 `CN=A7R3A Photo Tools` |

---

## 8. 源码与工具位置

```
refs/                    Kevin 与 solomontsao 的原始仓库
refs/A7R3A-customized-main/src/   我们编译用的源码
apk_dual_src/            双机型 APK 的 smali 源码（已改）

tools/
  r3a_inject.py          注入适配器（动态解析偏移）
  patch_apk_dual.py      双机型 APK 补丁脚本
  apk_sign_v1.py         v1 签名（自制）
  apk_sign_v2.py         v2 签名（自制）
  so_doctor.py           DT_RELCOUNT 改写 / ELF 体检
  undef_check.py         未定义符号检查
  ext2_extract.py        ext2 读取

build/
  demo_r3a_all.c         我们自己的入口（含静音刷新）
  stubs_tab7.c           弱符号桩
  v9_all_sfx_fixed.so    最终模块
```

---

## 9. 重建模块（如果以后要改）

```powershell
$zig = ".\.toolchain\ziglang\zig.exe"
$src = "refs\A7R3A-customized-main\src"
$sys = "extracted\sysroot"
$zargs = @('-target','arm-linux-gnueabi','-mcpu=cortex_a9','-mfloat-abi=soft',
  '-shared','-fPIC','-O2','-nostdlib','-ffreestanding','-fno-builtin',
  '-fno-exceptions','-fno-unwind-tables','-fno-asynchronous-unwind-tables',
  '-fvisibility=hidden','-DA7R3A_PB_NO_DISPTYPE','-I'+"$src",'-Ibuild',
  '-o','build\v9_all_sfx_fixed.so',
  "build\demo_r3a_all.c","$src\a7r3_native_tab7.c","$src\a7r3_sys.c",
  "$src\a7r3_input.c","$src\a7r3_fb.c","$src\a7r3_menu_touch.c",
  "$src\a7r3_dual_hud.c","$src\a7r3_pb_focus.c","$src\a7r3_shutter_sfx.c",
  "build\stubs_tab7.c",
  "$sys\libc-2.11.2.so","$sys\libdl-2.11.2.so","$sys\libpthread-2.11.2.so")
& $zig cc @zargs
```

然后必须改写 `DT_RELCOUNT`：

```powershell
python tools\so_doctor.py fix build\v9_all_sfx_fixed.so
python tools\undef_check.py build\v9_all_sfx_fixed.so
```

---

## 10. 下一步（如果要继续做滤镜）

1. **G3 门禁**：405 点 × 8 bank LUT 编解码往返验证（`a7r3x/codec.py`）
2. 从原厂固件提取 FIL/FL 滤镜的 bank 编号与写入路径
3. 先做一个 bank（FL1），ΔE2000 验收
4. 再扩到 7 个（FL1/FL2/FL3 + 理光 Positive/Negative + 富士 CC/CN）

这部分代码框架在 `a7r3x/` 里已就绪（39 项测试全绿），但还没接真机。

---

## 11. 快门音效与关机崩溃 · 最终结论

### 五轮实验

| 版本 | UC 注册 | 通道生命周期 | 关机开机 | 音效 |
|---|---|---|---|---|
| v9 | 注册 | 常驻 | **崩溃** | 正常 |
| v10 | 注册 | 常驻（播完关通路） | **崩溃** | 正常 |
| v11 | 注册 | 用时建、用完拆 | **崩溃** | 正常 |
| **v12** | **不注册** | 用时建、用完拆 | **正常** | 注入后正常，重启后失效 |
| v13 | 注册 + 销毁前置空 | 用完拆 | **崩溃** | — |

### 根因

`a7r3_shutter_sfx.c` 会调用 `set_adf(uc_object, g_adf_ch)`，把我们的音频通道
指针交给系统的 UC 对象。一旦通道被销毁或进程状态变化，UC 里就留下**悬空指针**；
相机软关机/唤醒时访问它 → 崩溃 → 看门狗复位 → RAM 清空 → 模块丢失。

v13 验证了 `set_adf(uc, NULL)` 注销**也救不了**，说明 UC 的访问路径在注销之后仍然会走。

### 结论

**音效与「跨重启存活」不能兼得。**

### 当前推荐组合

| 模块 | 音效 | 关机再开机 | 定位 |
|---|---|---|---|
| `A7R3A_addon_v12.so` | 开机内可用，重启后失效 | ✅ **不崩，模块保留** | **日常主力** |
| `b7_all_nodisptype.so` | 无 | ✅ **不崩，模块保留** | 完全稳定优先 |
| `v9_all_sfx_fixed.so` | 完整 | ❌ 崩，模块丢失 | 仅在关机前卸载时用 |

```
v12 和 b7 都可以直接关机，模块跨开关存活。

v9 只有一种安全用法：关机前跑 unload.bat 卸载。
```

### 产物

| 文件 | 大小 | sha256 前 16 位 |
|---|---:|---|
| `A7R3A_addon_v12.so` | 329,420 B | `44be275b27051ce2` |
| `build/v9_all_sfx_fixed.so` | 334,952 B | `adaa477b26dfa2fd` |
| `build/b7_all_nodisptype.so` | 269,084 B | `eb92c1dbf610ea10` |
| `build/a7r3_shutter_sfx_v12.c` | 56,416 B | v12 的 sfx 源码（可复现） |

### v12 相对上游的三处改动

```c
// 1) 不把通道交给 UC
static void try_register_uc(void)
{
    return;  /* v12: 禁用 UC 注册，消除悬空指针 */
    ...
}

// 2) 禁用 prewarm（会用到已销毁的通道）
if (0 && g_prewarm_seq != last_prewarm) { ... }

// 3) 通道改成用时建、用完拆
static void sfx_ch_open(void);    /* 播放前 */
static void sfx_ch_close(void);   /* 播放后 */
```
