# 未解决问题：电子快门音效与软关机崩溃

> **写给后来者**
>
> 这份文档记录一个**没修完的问题**。症状、尝试、根因、验证方法都记全了，
> 希望有缘人能把它补上。如果你解决了，请把结论补在第 8 节。
>
> **状态**：已定位根因，未找到「音效 + 跨重启存活」两全的方案
> **最后更新**：2026-12-02

---

## 1. 一句话结论

> 快门自定义音效需要把音频通道指针交给系统的 UC 对象（`set_adf`）。
> 一旦这个通道被销毁或进程状态变化，UC 里就留下**悬空指针**；
> 相机软关机/唤醒时访问它 → 崩溃 → 看门狗复位 → RAM 清空 → 模块丢失。
>
> 不注册 UC 就不崩，但**重启后音效失效**。

---

## 2. 现象

### 2.1 精确复现步骤

```
① 相机拔电池 10 秒（确保 RAM 干净）
② 注入带音效的模块（v9 / v10 / v11 / v13）
③ 确认功能正常：按 MENU 有第 7 大类，试听有声音
④ 拨动电源开关关机（★ 不拔电池）
⑤ 等 10 秒
⑥ 拨动开关开机
```

### 2.2 观察到的现象

```
开机过程进行到一半 → 画面卡住
→ 机身红灯闪烁
→ 相机自动重启
→ 开机后发现模块已丢失（第 7 大类消失）
```

### 2.3 对照实验

| 模块 | 含 sfx | 关机开机 |
|---|---|---|
| `b7_all_nodisptype.so` | ❌ | **完全正常**，模块还在 |
| `A7R3A_addon_v12.so` | ✅ 但不注册 UC | **完全正常**，模块还在（音效失效） |
| `v9 / v10 / v11 / v13` | ✅ 且注册 UC | **崩溃** |

**结论**：崩溃由 sfx 的 UC 注册引起，与其他模块无关。

### 2.4 关键背景：软关机不断电

A7R3A 的电源开关是**软关机**——RAM 不掉电，所以注入的模块能跨开关存活。

这也是为什么"崩溃"的后果特别严重：崩溃会触发看门狗**硬复位**，
RAM 才被真正清空，模块随之丢失。

---

## 3. 环境

```
相机      ILCE-7RM3A（A7R3A）
固件      v1.00   build 37161_01.2021032401
SoC       CXD90045  BIONZ X   4×Cortex-A5 ARMv7
系统      Linux 3.0.27   glibc 2.11.2
内存      110 MB

⚠️ Sony 未发布 A7R3A 的固件下载
   → 没有官方回滚手段
   → 所有实验必须限定在内存层，绝不能写 Flash
```

---

## 4. 涉及代码

### 4.1 文件

```
refs/A7R3A-customized-main/src/a7r3_shutter_sfx.c    1,683 行
```

### 4.2 关键数据结构

```c
static uint8_t g_adf_ch[0x40];    // 行 229：音频数据流通道对象（ADF Channel）
static int     g_adf_ready;       // 行 230：通道是否已创建
static void  (*g_adf_ctor)(void *, uint16_t);                    // 构造函数
static void  (*g_adf_dtor)(void *);                              // 析构函数
static int   (*g_adf_set_path)(void *, uint8_t);                 // 设置音频通路
static int   (*g_adf_request)(void *, int, int, int, int);       // 请求播放
```

### 4.3 三处关键位置

**① 通道创建**（`sfx_worker`，行 1397-1401）

```c
if (g_adf_ctor && g_adf_dtor) {
    mem_zero(g_adf_ch, sizeof(g_adf_ch));
    g_adf_ctor(g_adf_ch, (uint16_t)ADF_UNIT_ID);
    g_adf_ready = 1;
}
```

**② UC 注册**（`try_register_uc`，行 1359-1382）

```c
static void try_register_uc(void)
{
    static int tried;                       // 一次性标志
    ...
    if (tried || (!g_uc_real_candidate && !g_uc_candidate) || !g_adf_ready)
        return;
    ...
    tried = 1;
    set_adf = (void (*)(void *, void *))(uintptr_t)fn;   // 从 GOT 槽 0x0121CA9C 取
    set_adf(g_uc_real_candidate ? g_uc_real_candidate : g_uc_candidate, g_adf_ch);
    //      ↑ UC 对象                                              ↑ 我们的通道指针
}
```

**③ 通道销毁**（worker 退出路径，行 1464-1468）

```c
if (g_adf_ready && g_adf_dtor) {
    g_adf_dtor(g_adf_ch);
    g_adf_ready = 0;
}
release_custom_sound_dma();
```

### 4.4 触发链

```
用户按快门
  → RecCnt 钩子命中（SDK_SFX_RECCNT_CALL 计数 +1）
  → 读 Backup 0x01070b2c 判断是否静音快门
  → 静音则 g_trigger_seq++，唤醒 worker
  → worker 循环检测到 g_trigger_seq 变化
  → play_current_sound(0, seq)
      → g_adf_set_vol / g_adf_set_path / g_df_snd_async / g_adf_request
```

---

## 5. 五次尝试（全部记录）

### v9 —— 原始状态

```
UC 注册：✅
通道生命周期：创建后常驻，只在模块退出时销毁
```

| 结果 | |
|---|---|
| 关机开机 | ❌ 崩溃 |
| 音效 | ✅ 正常 |

**改动**：无（上游原样 + 我们补的 `refresh_state()` 调用）

---

### v10 —— 播完关音频通路

**假设**：DSP 停在"扬声器输出"状态导致唤醒冲突

```c
// 播放后追加
if (g_adf_ready && g_adf_set_path)
    g_adf_set_path(g_adf_ch, 0u);    // path=0 关闭
```

| 结果 | |
|---|---|
| 关机开机 | ❌ 崩溃 |
| 音效 | ✅ 正常 |

**结论**：通路状态不是原因。

---

### v11 —— 通道改为「用时建、用完拆」

**假设**：通道常驻本身就是问题

```c
static void sfx_ch_open(void)   // 播放前：新建 + 注册 UC
{
    if (g_adf_ready || !g_adf_ctor) return;
    mem_zero(g_adf_ch, sizeof(g_adf_ch));
    g_adf_ctor(g_adf_ch, (uint16_t)ADF_UNIT_ID);
    g_adf_ready = 1;
    g_uc_tried = 0;              // 重置一次性标志，允许重新注册
    try_register_uc();
}

static void sfx_ch_close(void)  // 播放后：销毁
{
    if (g_adf_ready && g_adf_dtor) {
        g_adf_dtor(g_adf_ch);
        g_adf_ready = 0;
    }
    g_uc_tried = 0;
}
```

同时把 `tried` 从函数内静态变量提升为文件作用域 `g_uc_tried`，以便重置。

| 结果 | |
|---|---|
| 关机开机 | ❌ 崩溃 |
| 音效 | ✅ 正常 |

**结论**：销毁时机不是原因——**销毁动作本身**才是。

---

### v12 —— 完全不注册 UC ✅

**假设**：`set_adf` 交出去的那个指针是根因

```c
static void try_register_uc(void)
{
    return;   /* v12: 禁用 UC 注册 */
    ...
}

// prewarm 也禁用（会用到已销毁的通道）
if (0 && g_prewarm_seq != last_prewarm) { ... }

// 通道仍然用时建、用完拆
```

| 结果 | |
|---|---|
| 关机开机 | ✅ **完全正常，模块还在** |
| 音效（本次开机内） | ✅ 正常 |
| 音效（重启后） | ❌ **失效** |

**结论**：**UC 注册 = 崩溃根因，已确认。**

---

### v13 —— 注册，但销毁前把指针置空

**假设**：注销掉悬空指针就能两全

```c
static void *g_uc_bound;
static void (*g_set_adf_fn)(void *, void *);

// try_register_uc 里记录
g_uc_bound = g_uc_real_candidate ? g_uc_real_candidate : g_uc_candidate;
g_set_adf_fn = set_adf;

// sfx_ch_close 里先注销
if (g_uc_bound && g_set_adf_fn) {
    g_set_adf_fn(g_uc_bound, (void *)0);    // 传 NULL 试图解绑
    g_uc_bound = (void *)0;
    g_set_adf_fn = (void (*)(void *, void *))0;
}
```

| 结果 | |
|---|---|
| 关机开机 | ❌ **崩溃** |
| 音效 | — |

**结论**：`set_adf(uc, NULL)` 不是合法的解绑方式，
或者 UC 的访问路径在解绑之后仍然会走。

---

### 汇总表

| 版本 | UC 注册 | 通道生命周期 | 关机开机 | 本次开机音效 | 重启后音效 |
|---|---|---|---|---|---|
| v9 | ✅ | 常驻 | ❌ 崩 | ✅ | — |
| v10 | ✅ | 常驻 + 关通路 | ❌ 崩 | ✅ | — |
| v11 | ✅ | 建/拆 | ❌ 崩 | ✅ | — |
| **v12** | ❌ | 建/拆 | ✅ **正常** | ✅ | ❌ 失效 |
| v13 | ✅ + 置空 | 建/拆 | ❌ 崩 | — | — |

---

## 6. 根因分析

### 6.1 已确认的事实

```
① set_adf(uc, g_adf_ch) 把我们的静态缓冲区指针交给了系统 UC 对象
② UC 对象在相机运行期间会持续访问这个指针（至少在某些时机）
③ 一旦 g_adf_ch 被 g_adf_dtor 销毁、或进程状态在休眠/唤醒间变化
   → UC 拿到的就是野指针
④ 访问野指针 → 崩溃 → 看门狗硬复位 → RAM 清空
⑤ 不注册 UC → 不会崩（但音效在唤醒后失效）
```

### 6.2 为什么 v12 重启后没声音

这是 v12 的代价，推测原因（**未验证**）：

```
UC 注册的作用可能不只是"绑定通道"，还承担：
  · 在 DSP 重新初始化之后把通道重新挂到音频图上
  · 提供音量/通路参数的应用入口

不注册 → DSP 在 suspend 时卸载了我们的通道
        → resume 后虽然我们重建了通道对象，但没人把它重新挂回去
        → 播放请求石沉大海
```

**验证方法**：在 v12 下检查 `SDK_SFX_PLAY` 是否还在增长。

- 若 `PLAY` 增长但没声音 → 通道对象建了，但没挂到音频图（支持上述推测）
- 若 `PLAY` 不增长 → 触发链本身断了（另一个问题）

---

## 7. 给后来者的建议

### 7.1 优先验证的假设

按投入产出排序：

**H1：唤醒后需要显式重新初始化**

```
思路：找到相机 suspend/resume 的入口函数（可能在 im.elf 或某个 .so 里），
      挂钩 resume，在回调里重新走一遍 try_register_uc() + adf 创建。
成本：需要先做静态分析定位 resume 路径。
风险：低（只读分析）。
```

**H2：用 `sndAsyncDataflowMsg` 而不是 `set_adf`**

Kevin 的笔记（§4.6）提到过另一条发声路径：

```
电子快门可用 kind8 链路（曝光 flag → UI worker → ObjMsg kindId=8 → CP 发声）
kind ∈ {1,2,3,7} 携带模式参数被 DSP 压制
```

如果这条链路不需要 UC 注册，就能绕开整个问题。
**这是最值得先试的方向**——它可能压根不碰 UC。

**H3：找 UC 的"正确解绑"接口**

`set_adf(uc, NULL)` 无效，说明还有别的接口。可以：

```
在 0x0121CA9C 附近的 GOT 槽里找同一族的函数
（可能有 unregister / detach / release 之类）
用 backup 思路：先看 UC 对象的虚表里有哪些方法
```

**H4：注册后不做销毁，但监听休眠主动 release**

```
如果相机有"即将休眠"的事件（例如某个 GOT 槽在关机流程里会被调用），
挂钩它，在里面做 g_adf_dtor + 解绑。
成本：需要定位休眠事件。
```

### 7.2 不要重复的弯路

已经证明无效，别再试：

```
❌ 播完关音频通路（v10）
❌ 只改销毁时机（v11）
❌ set_adf(uc, NULL) 解绑（v13）
❌ 认为"通道常驻导致休眠冲突"（v9 已排除，v11 进一步排除）
```

### 7.3 每次实验的成本

```
改代码 + 编译         约 5 分钟
注入                   约 1 分钟
关机 → 开机 → 观察    约 1 分钟
总共                   约 10 分钟/轮
```

**不算贵。** 关键是每轮要有一个明确的、可证伪的假设。

---

## 8. 解决方案记录（留给解决者填写）

```
如果你解决了，请在这里写清楚：

日期：
版本号：
改动内容：
验证结果：
副作用：
```

---

## 9. 附：怎么快速迭代

### 9.1 代码位置

```
源码    refs/A7R3A-customized-main/src/a7r3_shutter_sfx.c    （上游原件，勿改）
试验版  build/a7r3_shutter_sfx_v12.c                        （v12 的源码，可作起点）
```

建议每轮新建一个 `build/a7r3_shutter_sfx_vXX.c`，保留历史。

### 9.2 编译

```powershell
$zig = ".\.toolchain\ziglang\zig.exe"
$src = "refs\A7R3A-customized-main\src"
$sys = "extracted\sysroot"
$zargs = @(
  '-target','arm-linux-gnueabi','-mcpu=cortex_a9','-mfloat-abi=soft',
  '-shared','-fPIC','-O2','-nostdlib','-ffreestanding','-fno-builtin',
  '-fno-exceptions','-fno-unwind-tables','-fno-asynchronous-unwind-tables',
  '-fvisibility=hidden','-DA7R3A_PB_NO_DISPTYPE',
  "-I$src",'-Ibuild','-o','build\vXX.so',
  "build\demo_r3a_all.c","$src\a7r3_native_tab7.c","$src\a7r3_sys.c",
  "$src\a7r3_input.c","$src\a7r3_fb.c","$src\a7r3_menu_touch.c",
  "$src\a7r3_dual_hud.c","$src\a7r3_pb_focus.c","build\a7r3_shutter_sfx_vXX.c",
  "build\stubs_tab7.c",
  "$sys\libc-2.11.2.so","$sys\libdl-2.11.2.so","$sys\libpthread-2.11.2.so")
& $zig cc @zargs

# 必做：改写 DT_RELCOUNT，否则 dlopen 直接段错误
python tools\so_doctor.py fix build\vXX.so
python tools\undef_check.py build\vXX.so
```

### 9.3 注入与日志

```powershell
cd C:\Users\12198\Documents\deepseek-harness\default-workspace
$env:PYTHONPATH="$pwd\.toolchain"
$py = "C:\Users\12198\.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\python\python.exe"

# 注入
& $py tools\r3a_inject.py --so build\vXX.so

# 看日志
& $py tools\r3a_inject.py --status

# 只看音效相关
& $py tools\r3a_inject.py --status | Select-String 'SDK_SFX'

# 干净卸载（关机前必做）
& $py tools\r3a_inject.py --quit
```

### 9.4 关键日志键

| 键 | 含义 | 关注点 |
|---|---|---|
| `SDK_SFX_RECCNT_CALL` | 快门钩子命中次数 | 该增长 |
| `SDK_SFX_RECCNT_SILENT` | 静音判定 | 1 = 静音 |
| `SDK_SFX_MECH_SKIP` | 被当成机械快门跳过 | **不该增长** |
| `SDK_SFX_PLAY` | 实际播放 | 该增长 |
| `SDK_SFX_UC_REG_OK` | UC 注册成功 | 1 |
| `SDK_SFX_UCV3_*` | UC 对象扫描过程 | 排查用 |
| `SDK_SFX_ADF_*` | ADF 通道相关 | 排查用 |

### 9.5 一个已知的坑

```
不要用 --force 注入。
不要在同一套钩子已经装上的情况下再注入一次。
每次实验前：拔电池 10 秒。
```

---

## 10. 参考

### 上游文档

```
refs/a7r3-ram-extension-menu-main/docs/LESSONS_LEARNED.md
  §4.1  静音快门参数（2 = ON，1 = OFF）
  §4.2  音频通路 path=3 才是扬声器
  §4.3  SD 卡音效的 8.3 短文件名限制
  §4.6  电子快门发声延迟与 kind8 链路
```

### 相关记忆

```
Backup ID 0x01070b2c     静音拍摄状态（2=开 1=关）
GET 槽 0x0121CA9C        set_adf 函数指针所在位置
ADF_UNIT_ID              音频单元 ID（代码里有定义）
```

---

## 11. 最后

这个问题的边界已经很清楚了：

```
注册 UC → 崩溃
不注册 → 重启后没声音
```

**突破口大概率在 H2（kind8 链路）**——如果那条路不需要 UC 注册，
问题就直接绕过去了，根本不用跟 UC 打交道。

祝你好运。如果解决了，记得回来填第 8 节。

---

*本文档由 A7R3A 拓展菜单项目（P5）产出，GPL-3.0。*
