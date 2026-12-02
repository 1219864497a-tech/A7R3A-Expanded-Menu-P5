# 开发文档

> ⚠️ **全部模块均为开发版本，未经完整测试，可能有未知 BUG 导致相机崩溃。**
> 不要把这里的任何结论当成“已验证稳定”。

本文记录 A7R3A 拓展菜单（P5）的技术实现细节，供后续维护与二次开发参考。

---

## 1. 目标机型与事实基线

```
机型      ILCE-7RM3A（A7R3A）
序列号    05078831
产品码    0032853125
固件      v1.00
build     37161_01.2021032401
SoC       CXD90045 "Astra" BIONZ X
CPU       4 × Cortex-A5（ARMv7 Thumb-2）
系统      Linux 3.0.27
内存      110 MB（MemTotal 112636 kB）
用户态    glibc 2.11.2
```

### 为什么这些数字重要

A7R3A 只有 **v1.00 这一个固件版本**，Sony **没有提供官方下载**。这意味着：

```
没有官方固件可重刷 = 没有回滚手段
```

所以整个项目从一开始就定了铁律：**只写内存，绝不碰 Flash**。

---

## 2. 注入原理

### 2.1 硬件链路

Sony 相机的 USB 有几个不同状态，通过 PID 区分：

| PID | 状态 | 用途 |
|---|---|---|
| `0x0D99` | 大容量存储 | 正常开机默认 |
| `0x0336` | 服务模式 | 注入必需 |
| `0x0994` | 充电 | — |
| `0x0BFF` | 未知（保留） | 上游白名单里有 |

PC 上用 Zadig 把服务模式的设备绑定到 `libusb-win32` 驱动，之后就能通过 SENSER 协议通信。

### 2.2 纯内存注入的完整链路

```
① 上传辅助 ELF 到 /tmp_bt
   sdk_mmap      —— 远程调用 libc::mmap
   sdk_dlopen    —— 远程调用 libdl::dlopen
   sdk_cflush    —— 远程调用 cacheflush
   sdk_mem_writer—— 往目标进程写内存
   sdk_stub.bin  —— 通用 stub

② 用 libc 里的 svc 指令做远程系统调用
   在目标进程里找到 libc 的基址
   → 基址 + LIBC_SVC_OFF = svc 指令地址（0x24F78，实测是 00 00 00 EF）
   → 构造 ARM 代码：设置 r7=系统调用号，r0~r5=参数，跳到 svc
   → 通过 ptrace-free 的方式让目标进程执行（利用已有的线程）

③ mmap 一段 2MB 对齐的可执行内存
   → 实测返回 0x04200000

④ 把 .so 写进去，cacheflush，然后 dlopen("/tmp_bt/addon_ram.so")

⑤ dlopen 成功 → 模块的 __attribute__((constructor)) 启动 worker 线程
```

### 2.3 关键约束

| 约束 | 原因 | 处理 |
|---|---|---|
| `/tmp_bt` 必须是 tmpfs | flash 上的目录写入会磨损且慢 | 注入前 `mount -t tmpfs -o size=16M none /tmp_bt` |
| 模块大小 4 KB ~ 4 MB | 上游加载器的硬性检查 | 不足 4 KB 时补 padding |
| 不能 `dlclose()` | 会导致 im.elf 崩溃 | 只加载不卸载，退出靠 gate 文件 |
| 每次注入前必须重启 | 同一套钩子装两遍会崩 | 断电重启 |

### 2.4 关机与模块存活（容易误解，实测结论）

A7R3A 的电源开关是**软关机**——拨到 OFF 并不会真正切断 SoC 电源，RAM 保持。

实测（v12 与保守版 b7）：

```
开关关机 → 开机     模块仍在，所有功能正常
                    v12 的「音效」会失效（不注册 UC 的代价），重新注入即恢复

拔电池 / 崩溃复位     RAM 被真正清空，模块丢失，必须重新注入
```

**关键推论**：

```
① 「关机再开机」≠「重新注入」
② 真正导致模块丢失的是硬复位：拔电池，或崩溃触发的看门狗复位
③ 所以避免崩溃 = 避免频繁重注
```

这也是为什么 §7 那个「音效导致崩溃」的问题必须解决——
不是因为它本身多严重，而是**一次崩溃的代价是整个模块没了**。

> 早期版本曾误以为「重启后模块必然消失」，实测推翻了。
> 如果后人看到旧的说法，以本节为准。

---

## 3. 模块架构

### 3.1 组成

```
demo_r3a_all.c          入口（我们自己的，见 §3.3）
a7r3_native_tab7.c      第 7 大类菜单主体（最大，约 34 KB 源码）
a7r3_sys.c              系统封装（日志、文件、maps、时间、futex）
a7r3_input.c            EV 拨盘 / 按键钩子
a7r3_fb.c               帧缓冲
a7r3_menu_touch.c       菜单触摸
a7r3_dual_hud.c         水平仪 + 直方图同显
a7r3_pb_focus.c         回放对焦框
a7r3_shutter_sfx.c      快门音效
stubs_tab7.c            弱符号桩（见 §3.4）
```

### 3.2 入口必须调用所有 install()

这是踩过的坑：`demo_a7r3a_tab7.c` 只调用 `a7r3_native_tab7_install()`，
其他模块虽然编译进来了，但**一个钩子都没装**，表现为"菜单能开、开关能拨、功能没反应"。

正确做法（`demo_r3a_all.c`）：

```c
a7r3_input_install();
a7r3_dual_hud_install();
a7r3_pb_focus_install();
a7r3_shutter_sfx_install();
a7r3_native_tab7_install();
a7r3_menu_touch_install();
// 然后 enable 各项
```

### 3.3 我们的入口补了什么

上游的 `demo_a7r3a_native_all.c` 漏了一个关键调用：

```c
a7r3_shutter_sfx_refresh_state();
```

不调用它，`g_silent_shutter_on` 永远是初始值 0，所有快门都被判成"机械快门"跳过，
表现为**试听能响、按快门不响**。

我们的入口在装载后调用一次，并在主循环里每 500 ms 再调一次：

```c
a7r3_shutter_sfx_install();
a7r3_shutter_sfx_refresh_state();   // 装载后立刻同步

for (;;) {
    a7r3_nanosleep_ms(20);
    if (++tick >= 25) {              // 每 500ms
        tick = 0;
        a7r3_shutter_sfx_refresh_state();
    }
    ...
}
```

### 3.4 弱符号桩

只编译部分模块时，`a7r3_native_tab7.c` 引用的兄弟模块函数会变成未定义符号，
`dlopen(RTLD_NOW)` 会因为解析失败返回 NULL。

解决办法是提供**弱符号桩**：

```c
#define WEAK __attribute__((weak))

WEAK int  a7r3_dual_hud_install(void) { return -1; }
WEAK void a7r3_dual_hud_set_enabled(int e) { (void)e; }
```

- 模块没编进来 → 用桩（功能显示为关闭）
- 模块编进来了 → 强符号自动覆盖桩

这样编译命令里加减源文件就能控制功能集，不用改桩文件。

---

## 4. 构建

### 4.1 工具链

```powershell
$zig = ".\.toolchain\ziglang\zig.exe"     # zig 0.17.1，自带 clang/lld
$src = "refs\A7R3A-customized-main\src"
$sys = "extracted\sysroot"                 # 从相机的 n7 分区提取的 glibc
```

### 4.2 完整编译命令

```powershell
$zargs = @(
  '-target','arm-linux-gnueabi','-mcpu=cortex_a9','-mfloat-abi=soft',
  '-shared','-fPIC','-O2','-nostdlib','-ffreestanding','-fno-builtin',
  '-fno-exceptions','-fno-unwind-tables','-fno-asynchronous-unwind-tables',
  '-fvisibility=hidden','-DA7R3A_PB_NO_DISPTYPE',
  "-I$src",'-Ibuild','-o','build\v12.so',
  "build\demo_r3a_all.c","$src\a7r3_native_tab7.c","$src\a7r3_sys.c",
  "$src\a7r3_input.c","$src\a7r3_fb.c","$src\a7r3_menu_touch.c",
  "$src\a7r3_dual_hud.c","$src\a7r3_pb_focus.c","build\a7r3_shutter_sfx_v12.c",
  "build\stubs_tab7.c",
  "$sys\libc-2.11.2.so","$sys\libdl-2.11.2.so","$sys\libpthread-2.11.2.so"
)
& $zig cc @zargs
```

### 4.3 编译后必做两步

**① 改写 DT_RELCOUNT**

```powershell
python tools\so_doctor.py fix build\v12.so
```

原因：`ld.lld` 默认开 `-z combreloc`，会生成 `DT_RELCOUNT`。
glibc 2.11.2 的 `dlopen(..., RTLD_NOW)` 处理这个标签时会直接段错误。
改写成 `DT_DEBUG` 即可（值无所谓，glibc 对 DSO 忽略它）。

Zig 的链接器 **不接受** `-Wl,-z,nocombreloc`（白名单限制），所以只能编译后改。

**② 检查未定义符号**

```powershell
python tools\undef_check.py build\v12.so
```

允许的未定义符号：

```
pthread_create            im.elf 提供
fopen/fgets/sscanf/fclose im.elf 提供（它链了 libc）
弱引用（WEAK）             可为 NULL
```

其余强未定义都会导致 `dlopen` 失败。

### 4.4 关键宏

```c
-DA7R3A_PB_NO_DISPTYPE
```

必须在编译时定义。不加的话 `a7r3_pb_focus.c` 和 `a7r3_dual_hud.c`
会**同时钩 `GetDispType`**，一进拍摄界面就撞车重启。

加了之后 pb_focus 让出这个钩子。

---

## 5. 调试

### 5.1 日志

模块自带日志系统，写到 `/tmp_bt/addon.log`。

```powershell
# 读日志
python tools\r3a_inject.py --status

# 只看快门音效相关
python tools\r3a_inject.py --status | Select-String 'SDK_SFX'
```

### 5.2 常用日志键

| 键 | 含义 | 正常值 |
|---|---|---|
| `SDK_R3A_ALL_ALIVE` | 模块启动 | 出现 |
| `SDK_R_TAB7=0x0` | 菜单 install 成功 | 0 |
| `SDK_R_SFX=0x0` | 音效 install 成功 | 0（-1 表示用了桩） |
| `SDK_R_MLT/MGR/TXT` | 菜单钩子命中计数 | 持续增长 |
| `SDK_DUAL_MODE` | 双显模式切换 | 出现 |
| `SDK_PB_BOX_XY` | 对焦框坐标 | 十六进制坐标 |
| `SDK_MTOUCH_TAP` | 触摸点 | 出现 |
| `SDK_VSM_EV_HIT` | EV 钩子命中 | 转拨盘时增加 |
| `SDK_SFX_RECCNT_SILENT` | 静音判定 | 1=静音 0=机械 |
| `SDK_SFX_MECH_SKIP` | 跳过次数（机械快门） | 不该增长 |
| `SDK_SFX_PLAY` | 实际播放次数 | 该增长 |

### 5.3 门禁校验

```powershell
# 只校验偏移，不碰相机
python tools\r3a_inject.py --check
```

会打印从固件解析出的偏移，并与上游硬编码值对比：

```
LIBC_SVC_OFF      = 0x00024f78   一致
LIBDL_DLOPEN_OFF  = 0x00000bb1   不一致（差 -0x18）
LIBDL_DLERROR_OFF = 0x00000ded   不一致（差 -0x18）
```

**A7R3A 必须用 0x0BB1 / 0x0DED**。用上游的值会让 im.elf 直接崩。

---

## 6. 踩坑记录

### 6.1 注入层

| 坑 | 现象 | 原因 | 解决 |
|---|---|---|---|
| Zadig 2.9 | `No Tweaks found` | 版本 bug | 换 2.8 |
| 驱动未绑定 | `Only libusb drivers are supported` | PID_0336 没有驱动 | Zadig 对 0336 单独绑一次 |
| 模块太小被拒 | `插件大小越界 (3536 bytes)` | 下限 4096 B | 加 `char g_pad[8192]` |
| dlopen 返回 NULL | 无任何错误信息 | 强未定义符号 | `undef_check.py` 查，或用弱符号桩 |
| 段错误 | dlopen 后立即崩 | `DT_RELCOUNT` | `so_doctor.py fix` |
| PID 检查失败 | `非预期 PID=155` | 上游硬编码 158 | 适配层改为按 comm 判断 |

### 6.2 模块层

| 坑 | 现象 | 原因 | 解决 |
|---|---|---|---|
| 菜单能开但功能全无 | 开关能拨，没反应 | 入口没调用 install() | 换 `demo_r3a_all.c` |
| 一进拍摄界面就重启 | 菜单正常，退出即崩 | pb_focus 和 dual_hud 同钩 `GetDispType` | 加 `-DA7R3A_PB_NO_DISPTYPE` |
| 试听有声音，快门没声音 | — | 入口没调 `refresh_state()` | 装载后 + 每 500ms 调用 |
| 关机再开机崩溃 | 卡片、闪红灯、自动复位 | sfx 把通道指针交给 UC，销毁后悬空 | 见 §7 |
| 图标溢出/截断 | 顶栏图标画错 | 图标 105×66 塞进 91×66 槽位 | 模块内自动缩放（已内置） |

### 6.3 环境层

| 坑 | 现象 | 解决 |
|---|---|---|
| busybox 没有 `df`/`head`/`tail` | 命令不存在 | 用 `cat /proc/partitions`、`busybox tail` |
| SD 卡设备名 | `/dev/mmcblk*` 不存在 | 实际是 `/dev/mmcb` / `/dev/mmcb1` |
| SD 卡写入失败 | `I/O error, dev mmcb30` | 服务模式下 SD 不可用，改用 `pull /dev/nflashaN` |
| 粘贴多行命令 | `Error: Unknown command` | 相机 shell 一次一行，`>` 是提示符 |
| PowerShell 解析 `-Wl,...` | 参数被吃掉 | 用参数数组 `@zargs` |

---

## 7. 快门音效与关机崩溃（最难的一个）

### 7.1 现象

注入带音效的模块后，用开关关机再开机（**不拔电池**）：

```
开机 → 卡住 → 闪红灯 → 自动重启 → 模块丢失
```

不含音效的版本（b7）完全正常。所以问题在 sfx。

### 7.2 五轮实验

| 版本 | UC 注册 | 通道生命周期 | 关机开机 | 音效 |
|---|---|---|---|---|
| v9 | 注册 | 常驻 | **崩溃** | 正常 |
| v10 | 注册 | 常驻 + 播完关通路 | **崩溃** | 正常 |
| v11 | 注册 | 用时建、用完拆 | **崩溃** | 正常 |
| **v12** | **不注册** | 用时建、用完拆 | **正常** | 注入后正常，重启后失效 |
| v13 | 注册 + 销毁前 `set_adf(uc, NULL)` | 用完拆 | **崩溃** | — |

### 7.3 根因

```c
set_adf(uc_object, g_adf_ch);   // 把我们的通道指针交给系统 UC 对象
```

通道一销毁，UC 里就是**悬空指针**。相机软关机/唤醒时访问它 →
崩溃 → 看门狗复位 → RAM 清空 → 模块丢失。

v13 证明 `set_adf(uc, NULL)` 注销也救不了——UC 的访问路径在注销之后仍然会走。

### 7.4 结论

**音效与「跨重启存活」不能兼得。**

### 7.5 v12 的改动

```c
// 1) 不把通道交给 UC
static void try_register_uc(void)
{
    return;  /* v12: 禁用 UC 注册 */
    ...
}

// 2) 禁用 prewarm（会用到已销毁的通道）
if (0 && g_prewarm_seq != last_prewarm) { ... }

// 3) 通道改成用时建、用完拆
static void sfx_ch_open(void);
static void sfx_ch_close(void);
```

源码：`build/a7r3_shutter_sfx_v12.c`

---

## 8. 手机端为什么不可用

实现了双机型识别、设备白名单、强制解绑内核驱动的 APK，但**无法完成注入**。

### 8.1 根本矛盾

相机从 `0x0D99` 切到 `0x0336` 需要一个 vendor 控制传输：

```
bmRequestType=0x43  bRequest=1  wValue=0x37FF  wIndex=0xD7AA
```

PC 上能发，是因为 Zadig 把系统驱动换成了 `libusb-win32`。

Android 上不行，因为内核 `usb-storage` 模块占着接口。

### 8.2 试过的路

| 尝试 | 结果 |
|---|---|
| `libusb_detach_kernel_driver` | `NOT_FOUND`（应用进程无权限） |
| `UsbDeviceConnection.claimInterface(iface, true)` | ✅ 接口抢到了 |
| 抢到后发控制传输 | ❌ 相机不切，重枚举后仍是 `0x0D99` |
| 在 MSC 上直接发 SENSER 协议 | ❌ `bulk out: PIPE`（端点不认） |
| 拔 SD 卡 / 改 USB 连接模式 | ❌ 无效 |
| Shizuku | ❌ shell 权限，解绑 sysfs 需要 root |

**结论**：OPPO 内核在驱动绑定期间拦截了 vendor 请求，应用层无解。

### 8.3 唯一可行的手机用法

```
电脑切一次服务模式 → 相机不断电 → 拔线插手机 → APP 直接注入
```

---

## 9. 后续（P6 起）

| 阶段 | 内容 | 状态 |
|---|---|---|
| P6 | LUT codec 往返（G3）—— 纯离线 | 待开始 |
| P7 | 第一个 look（FL1）上线（G4） | 待做 |
| P8 | 7 个 look 全量（FL1/FL2/FL3 + 理光 + 富士） | 待做 |
| ~~P9~~ | ~~手机注入~~ | 已放弃 |
| P10 | AF 增强 | 可选 |

### P6 的第一步

在 dump 出来的固件里定位 LUT blob：

```
判据：8 banks × 405 点 × 3 通道的尺寸特征
候选：viewUnified2.so / CautionConfig.so / n15 数据段
工具：a7r3x/codec.py 里的 probe_blob() / factorizations()
门禁：encode(decode(原生 bank0)) == 原生 bank0
```

这一步纯离线，不碰相机。
