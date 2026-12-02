# 构建脚本 · A7R3A 拓展菜单
#
# 前置：
#   1. zig（自带 clang/lld）          放到 ./.toolchain/ziglang/zig.exe
#   2. 相机固件的 sysroot（glibc 2.11.2）  从你自己的 dump 里提取到 ./sysroot/
#      需要：libc-2.11.2.so / libdl-2.11.2.so / libpthread-2.11.2.so
#
# 用法：
#   .\build.ps1                构建推荐版（v12，含音效，不崩）
#   .\build.ps1 -NoSfx         构建无音效版（等价 b7）
#   .\build.ps1 -SfxSource local\a7r3_shutter_sfx_v12.c

param(
    [switch]$NoSfx,
    [string]$SfxSource = "",
    [string]$Out = ""
)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
Set-Location $root

$zig = Join-Path $root ".toolchain\ziglang\zig.exe"
$src = Join-Path $root "src\upstream"
$loc = Join-Path $root "src\local"
$sys = Join-Path $root "sysroot"

if (-not (Test-Path $zig)) { throw "找不到 zig: $zig" }
foreach ($lib in "libc-2.11.2.so", "libdl-2.11.2.so", "libpthread-2.11.2.so") {
    if (-not (Test-Path (Join-Path $sys $lib))) {
        throw "缺少 $lib —— 需要从相机 dump 的 n7 分区提取 glibc 放到 $sys"
    }
}

# 音效源：默认用我们改过的 v12
if ($NoSfx) {
    $sfxFile = $null
} elseif ($SfxSource -ne "") {
    $sfxFile = $SfxSource
} else {
    $sfxFile = Join-Path $loc "a7r3_shutter_sfx_v12.c"
}

if (-not $Out) {
    $Out = if ($NoSfx) { "build\addon_nosfx.so" } else { "build\addon.so" }
}
New-Item -ItemType Directory -Force -Path (Split-Path $Out) | Out-Null

$sources = @(
    (Join-Path $loc "demo_r3a_all.c"),
    (Join-Path $src "a7r3_native_tab7.c"),
    (Join-Path $src "a7r3_sys.c"),
    (Join-Path $src "a7r3_input.c"),
    (Join-Path $src "a7r3_fb.c"),
    (Join-Path $src "a7r3_menu_touch.c"),
    (Join-Path $src "a7r3_dual_hud.c"),
    (Join-Path $src "a7r3_pb_focus.c"),
    (Join-Path $loc "stubs_tab7.c")
)
if ($sfxFile) { $sources = $sources[0..7] + $sfxFile + $sources[8] }

$zargs = @(
    '-target', 'arm-linux-gnueabi', '-mcpu=cortex_a9', '-mfloat-abi=soft',
    '-shared', '-fPIC', '-O2', '-nostdlib', '-ffreestanding', '-fno-builtin',
    '-fno-exceptions', '-fno-unwind-tables', '-fno-asynchronous-unwind-tables',
    '-fvisibility=hidden',
    # ★ 必须：否则 pb_focus 与 dual_hud 同钩 GetDispType，一进拍摄界面就重启
    '-DA7R3A_PB_NO_DISPTYPE',
    "-I$src", '-Ibuild', '-o', $Out
) + $sources + @(
    (Join-Path $sys "libc-2.11.2.so"),
    (Join-Path $sys "libdl-2.11.2.so"),
    (Join-Path $sys "libpthread-2.11.2.so")
)

Write-Host "[*] 编译 $Out ..." -ForegroundColor Cyan
& $zig cc @zargs
if ($LASTEXITCODE -ne 0) { throw "编译失败" }

# ★ 必须：ld.lld 默认生成 DT_RELCOUNT，glibc 2.11.2 的 dlopen 会直接段错误
Write-Host "[*] 改写 DT_RELCOUNT ..." -ForegroundColor Cyan
& python tools\so_doctor.py fix $Out

Write-Host "[*] 检查未定义符号 ..." -ForegroundColor Cyan
& python tools\undef_check.py $Out

Write-Host ""
Write-Host "[OK] 产物: $Out  ($((Get-Item $Out).Length) B)" -ForegroundColor Green
Write-Host "     注入: python tools\r3a_inject.py --so $Out"
