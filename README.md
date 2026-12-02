# A7R3A 拓展菜单 · P5 成果包

**项目**：Sony ILCE-7RM3A（A7R3A）内存注入式拓展菜单
**阶段**：P5 完成
**日期**：2026-12-02
**性质**：个人非商业用途

---

> # ⚠️ 重要警告：全部是开发版，不稳定
>
> **本仓库里所有模块（v12 / b7 / v9）都是开发过程中的产物，不是稳定发布版。**
>
> ```
> · 可能存在尚未发现、也未经充分测试的 BUG
> · 这些 BUG 有可能导致相机崩溃、重启、甚至行为异常
> · 已在真机上验证过的只有本 README 记录的那些场景
> · 其余使用路径、参数组合、操作顺序，全部未经验证
> ```
>
> **请把它当成实验性工具，不要用于重要拍摄、商业工作或不可重来的场合。**
>
> 使用前请确认：
>
> ```
> [ ] 我理解这是开发版，可能崩溃
> [ ] 我接受相机可能因为崩溃而需要重新注入
> [ ] 我的相机不在重要任务中
> [ ] 我没有在唯一的电池 / 唯一的存储卡上依赖它
> [ ] 我知道 A7R3A 没有官方固件可重刷
> ```

---

## 一、做了什么

在 A7R3A 的内存里注入一个自定义模块，给原厂菜单加上**第 7 个大类**，并附带 6 项原厂没有的功能。

**不修改任何 Flash**。模块只存在于 `im.elf` 进程的内存中。

> **稳定性**：`v12` 与 `b7` 两个版本经实测**关机再开机不崩溃、模块保留**。
> 只有 `v9`（完整音效版）关机前必须卸载。详见 §二「模块选择」。

| 功能 | 说明 | 状态 |
|---|---|---|
| 第 7 大类「拓展菜单」 | 2 页 10 项，原生样式，图标自动缩放 | ✅ |
| 快门自定义音效 | 静音快门时播放自定义音效，可换音、调音量、试听 | ✅ |
| EV 拨盘屏蔽 | 开启后转动曝光补偿拨盘画面不变 | ✅ |
| 水平仪 + 直方图同显 | 原厂二选一，改为同屏 | ✅ |
| 回放对焦框 | 回放照片时叠加红色对焦框 | ✅ |
| 菜单触摸 | 直接用手指点菜单项 | ✅ |

---

## 二、怎么用

### 前提

```
相机：ILCE-7RM3A，固件 v1.00（build 37161_01.2021032401）
电脑：Windows + Python 3.10+
工具：项目工作区（含 .toolchain 依赖）
```

### 注入流程

```
① 相机开机 → MENU → 设置 → USB连接 → 大容量存储
② USB 线连电脑
③ 双击 一键注入.bat
④ 等 15–20 秒
⑤ 拔线，按 MENU 查看第 7 大类
```

### 模块选择

| 文件 | 大小 | 电子快门音效 | 关机再开机 | 什么时候用 |
|---|---:|---|---|---|
| `modules/A7R3A_addon_v12.so` | 329 KB | 开机内可用，重启后失效 | ✅ **不崩，模块保留** | **默认推荐** |
| `modules/b7_all_nodisptype.so` | 269 KB | ❌ 无（已放弃） | ✅ **不崩，模块保留** | 完全稳定优先 |
| `modules/v9_all_sfx_fixed.so` | 335 KB | ✅ 完整 | ❌ **崩溃，模块丢失** | 仅在关机前卸载时用 |

**结论：v12 和 b7 都稳定，可以随便开关机。**

### 关机规则（重要）

```
✅ v12 / b7
   直接关机即可。模块跨开关存活，功能全部保留。
   （v12 的音效会在重启后失效，重新注入即恢复）

❌ v9
   关机前必须先跑 unload.bat（一键卸载），否则：
   下次开机会卡住 → 闪红灯 → 看门狗复位 → RAM 清空 → 模块丢失
```

### 如果需要永久保留音效

**没有这个选项。** 音效与「跨重启存活」不能兼得——详见
`docs/OPEN-ISSUE-shutter-sfx.md`。

现实的做法：

```
要音效    注入 v9，用完跑 unload.bat 再关机
要稳定    注入 v12（音效到关机为止）或 b7（不要音效）
```

---

## 三、原理

### 注入链

```
PC ──USB──> 相机 (SENSER 协议)
              │
              ├─ 上传辅助 ELF 到 /tmp_bt (tmpfs，纯内存)
              │    sdk_mmap / sdk_dlopen / sdk_cflush / sdk_mem_writer
              │
              ├─ 用 libc 里的 svc 指令做远程系统调用
              │    mmap 一段可执行内存 → 写入 .so → cacheflush
              │
              └─ 远程 dlopen("/tmp_bt/addon_ram.so")
                   → 模块构造函数在 im.elf 进程内启动 worker 线程
                   → 挂钩 GOT 槽位 / 虚表指针
```

### 挂钩方式

```
不修改 .text（代码段只读）
只改两类位置：
  ① GOT（全局偏移表）—— 函数级钩子
  ② 对象虚表指针（vptr）—— 方法级钩子
每个钩子都保存原始地址，remove() 时原样还原。
```

### 关键参数（A7R3A 专属）

```
LIBC_SVC_OFF      = 0x24F78    与 A7R3 相同
LIBDL_DLOPEN_OFF  = 0x0BB1     A7R3 是 0x0BC9（差 -0x18）
LIBDL_DLERROR_OFF = 0x0DED     A7R3 是 0x0E05（差 -0x18）
im.elf PID        = 155        A7R3 是 158
```

---

## 四、仓库内容

```
A7R3A-Expanded-Menu-P5/
├── README.md                       本文
├── DEVELOPMENT.md                  开发文档（架构、构建、调试、踩坑）
├── LICENSE                         GPL-3.0 全文
├── LICENSE-NOTICE.md               许可说明与致谢
├── requirements.txt                注入工具的 Python 依赖
│
├── inject-drop.bat                 ★ 拖拽注入（推荐）
├── inject.bat                      直接注入默认模块
├── unload.bat                      ★ 一键卸载（关机前跑）
├── build.ps1                       模块构建脚本
│
├── modules/                        编译好的模块
│   ├── A7R3A_addon_v12.so          推荐版本
│   ├── v9_all_sfx_fixed.so         音效常驻版
│   └── b7_all_nodisptype.so        保守版
│
├── tools/                          完整注入工具链
│   ├── r3a_inject.py               入口（已适配 A7R3A 偏移）
│   ├── deploy_ram.py               部署编排
│   ├── ram_loader/                 终端 shell + ELF 构建
│   ├── vendor/pmca/                SENSER 协议栈（MIT）
│   ├── win_usb_driver.py           Windows 驱动辅助
│   ├── ext2_extract.py             从固件 dump 提取文件
│   ├── so_doctor.py                DT_RELCOUNT 改写 / ELF 体检
│   └── undef_check.py              未定义符号检查
│
├── src/                            完整源码（GPL-3.0 要求）
│   ├── upstream/                   上游 38 个 .c/.h
│   └── local/                      本项目改动的 3 个
│
└── docs/
    ├── ARCHIVE.md                  完整归档（11 章技术记录）
    └── OPEN-ISSUE-shutter-sfx.md   ★ 未解决问题专档，欢迎接手
```

---

## 五、快速开始

### 1. 装 Python 依赖

```powershell
pip install -r requirements.txt
```

### 2. 准备相机固件里的 glibc

模块编译和注入都需要相机自己的 `libc-2.11.2.so` / `libdl-2.11.2.so`。
这两个文件**不随仓库分发**（Sony 版权），需要你从自己的相机 dump 里提取：

```
从 n7 分区（rootfs，ext2）里取出：
  /lib/libc-2.11.2.so
  /lib/libdl-2.11.2.so
  /lib/libpthread-2.11.2.so

放到 repo 根目录的 sysroot/ 下：
  sysroot/libc-2.11.2.so
  sysroot/libdl-2.11.2.so
  sysroot/libpthread-2.11.2.so
```

> dump 方法见 `docs/ARCHIVE.md`（G0 章节），或参考上游项目的 `dump` 流程。

### 3. 绑定 USB 驱动（仅第一次）

```
用 Zadig 2.8 把相机的 PID_0336（服务模式）绑定到 libusb-win32
注意：必须用 2.8，2.9 有 bug
```

### 4. 注入

**方式 A：拖拽（推荐）**

```
把 modules\ 里的任意 .so 文件，拖到 inject-drop.bat 图标上，松手
```

脚本会显示模块名、大小、路径，确认后按任意键开始。

直接双击 `inject-drop.bat`（不带文件）会列出可用模块和用法。

**方式 B：直接双击**

```
inject-drop.bat  → 提示用法
inject.bat       → 直接注入默认模块（A7R3A_addon_v12.so）
```

**方式 C：命令行**

```powershell
inject-drop.bat modules\b7_all_nodisptype.so
```

注入流程：

```
① 相机开机 → MENU → 设置 → USB连接 → 大容量存储
② USB 线连电脑
③ 拖 SO 到 inject-drop.bat
④ 等 15–20 秒
⑤ 拔线，按 MENU 查看第 7 大类
```

### 5. 关机前

```
双击 unload.bat → 看到 [OK] → 拔 USB → 关机
```

**只在注入 v9 时必需**（v12 和 b7 可以直接关机）。

### 命令行用法

```powershell
python tools\r3a_inject.py --check                    # 只校验偏移，不碰相机
python tools\r3a_inject.py --so modules\xxx.so        # 注入
python tools\r3a_inject.py --status                   # 读相机上的运行日志
python tools\r3a_inject.py --status | Select-String 'SDK_SFX'   # 只看音效
python tools\r3a_inject.py --quit                     # 干净卸载
```

### 找不到 Python 怎么办

脚本按这个顺序找 Python：

```
① .tools-py\python.exe         （放在脚本旁边的便携版）
② python-path.txt              （一行，写完整路径）
③ py.exe                       （python.org 安装器自带的启动器）
④ python.exe in PATH           （会跳过 Microsoft Store 的占位程序）
⑤ %LOCALAPPDATA%\Programs\Python\Python3*
⑥ C:\Python3*
```

**最省事的办法**：新建一个 `python-path.txt`，里面只写一行：

```
C:\你的路径\python.exe
```

这个文件已在 `.gitignore` 里，不会污染仓库。

### 依赖装在哪

脚本的 `PYTHONPATH` 依次包含：

```
.toolchain\           ← 如果有（pip install --target .toolchain -r requirements.txt）
tools\
tools\vendor\
```

所以两种装法都行：

```powershell
# 装到当前 Python 环境
pip install -r requirements.txt

# 或者装到本地 .toolchain（不污染全局）
pip install --target .toolchain -r requirements.txt
```

---

## 六、已知限制

### 关于「关机再开机」

A7R3A 的电源开关是**软关机**——RAM 不掉电，所以注入的模块能跨开关存活。

实测结论（v12 与保守版 b7）：

```
开关关机 → 开机   模块仍在，功能正常
                  （v12 的音效失效，其余功能都在；重新注入即恢复音效）

拔电池 / 崩溃复位   RAM 被清空，模块丢失，需要重新注入
```

**所以不是「每次开机都要重注」**，只有真正断电（拔电池、看门狗硬复位）才需要。

| 限制 | 原因 | 影响 |
|---|---|---|
| **v9 关机前必须卸载** | 音频通道占用 DSP，UC 悬空指针 | 忘记卸载会导致下次开机崩溃 |
| v12 / b7 重启后音效失效 | v12 不注册 UC 以规避崩溃 | 重新注入即恢复音效 |
| **硬复位后模块丢失** | 拔电池或崩溃复位会清空 RAM | 需要重新注入 |
| 无官方固件可下载 | Sony 未发布 A7R3A 固件 | 没有官方回滚手段，全靠 dump |
| 手机端一键注入不可用 | Android 内核 usb-storage 占用接口 | 需先用电脑切一次服务模式 |

---

## 七、致谢

本项目完全建立在前人的工作之上：

- **Kevin**（[a7r3-ram-extension-menu](https://github.com/...））——
  内存注入框架、拓展菜单主体、SENSER 协议实现、大量踩坑记录
- **solomontsao**（[A7R3A-customized](https://github.com/solomontsao/A7R3A-customized)）——
  A7R3A 的偏移适配与模块移植
- **3D6P / PMCADev** 社区 —— SENSER 协议文档与工具链

没有他们的工作，这个项目不可能完成。

---

## 八、许可

本项目为 **GPL-3.0**（继承自 Kevin 的原始项目），详见 `LICENSE`。

作者**个人不将其用于任何商业目的**，相关说明见 `LICENSE-NOTICE.md`。
