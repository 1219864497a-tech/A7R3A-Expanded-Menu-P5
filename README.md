# A7R3A 拓展菜单 · P5 成果包

**项目**：Sony ILCE-7RM3A（A7R3A）内存注入式拓展菜单
**阶段**：P5 完成
**日期**：2026-12-02
**性质**：个人非商业用途

---

## 一、做了什么

在 A7R3A 的内存里注入一个自定义模块，给原厂菜单加上**第 7 个大类**，并附带 6 项原厂没有的功能。

**不修改任何 Flash**。模块只存在于 `im.elf` 进程的内存中，断电即消失。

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

| 文件 | 大小 | 什么时候用 |
|---|---:|---|
| `modules/A7R3A_addon_v12.so` | 329 KB | **默认推荐**。不崩，全功能；音效在同一次开机内可用 |
| `modules/v9_all_sfx_fixed.so` | 335 KB | 需要音效且要关机时用，**关机前必须跑 `一键卸载.bat`** |
| `modules/b7_all_nodisptype.so` | 269 KB | 最保守。无音效，其余全有，随便关机 |

### 关机规则（重要）

```
模块的音频通道会占用 DSP 资源。
用 v9 时若不卸载就关机，下次开会崩溃 → 看门狗复位 → 模块丢失。

v12 已规避（不注册 UC），代价是重启后音效失效，重新注入即可恢复。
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

## 四、包内容

```
A7R3A-Expanded-Menu-P5/
├── README.md                       本文（成果总结与使用说明）
├── DEVELOPMENT.md                  开发文档（架构、构建、调试、踩坑）
├── LICENSE                         GPL-3.0 全文
├── LICENSE-NOTICE.md               许可说明与致谢
├── modules/
│   ├── A7R3A_addon_v12.so          推荐版本
│   ├── v9_all_sfx_fixed.so         音效常驻版
│   └── b7_all_nodisptype.so        保守版
└── docs/
    ├── ARCHIVE.md                  完整归档（含 11 章技术记录）
    └── OPEN-ISSUE-shutter-sfx.md   ★ 未解决问题专档，欢迎接手
```

**工具链**（`一键注入.bat` / `一键卸载.bat` / `r3a_inject.py`）位于项目工作区，
不在本包内——它们依赖 `.toolchain` 里的 Python 依赖和固件解析数据。

---

## 五、已知限制

| 限制 | 原因 | 影响 |
|---|---|---|
| 重启后模块消失 | 内存注入的天性 | 每次开机需重新注入 |
| v9 关机前必须卸载 | 音频通道占用 DSP | 忘记卸载会导致下次开机崩溃 |
| v12 重启后音效失效 | 规避 UC 悬空指针的代价 | 重新注入即恢复 |
| 无官方固件可下载 | Sony 未发布 A7R3A 固件 | 没有官方回滚手段，全靠 dump |
| 手机端一键注入不可用 | Android 内核 usb-storage 占用接口 | 需先用电脑切一次服务模式 |

---

## 六、致谢

本项目完全建立在前人的工作之上：

- **Kevin**（[a7r3-ram-extension-menu](https://github.com/...））——
  内存注入框架、拓展菜单主体、SENSER 协议实现、大量踩坑记录
- **solomontsao**（[A7R3A-customized](https://github.com/solomontsao/A7R3A-customized)）——
  A7R3A 的偏移适配与模块移植
- **3D6P / PMCADev** 社区 —— SENSER 协议文档与工具链

没有他们的工作，这个项目不可能完成。

---

## 七、许可

本项目为 **GPL-3.0**（继承自 Kevin 的原始项目），详见 `LICENSE`。

作者**个人不将其用于任何商业目的**，相关说明见 `LICENSE-NOTICE.md`。
