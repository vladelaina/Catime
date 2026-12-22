# Catime Dual-Screen Mirror Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 在扩展模式双屏同步显示同一时间，并分别记住位置与大小；单屏切换恢复相应配置。
**Architecture:** 一个主窗口继续负责计时和托盘；扩展模式下一个轻量镜像窗口复制主窗口的已渲染画面。两个窗口按物理显示器 ID 保存各自的摆放记录。
**Tech Stack:** C11, Win32 GDI, CMake/MinGW, 现有 INI API。
**Spec:** `docs/superpowers/specs/2026-12-02-dual-screen-mirror-design.md`

## Global Constraints
- 主计时器、托盘、通知、铃声和全局热键各运行一份。
- 项目首方 C 文件不超过 300 行。
- 程序目录在 `C:\Users\Lenovo\Desktop\small_tools\Catime-main`；构建工具在 E 盘。
- 部署前备份 `build\catime.exe` 与用户 `config.ini`。

## Review Focus
- `DISPLAY1` 下内屏设备未启用、外屏设备启用：返回外屏 ID。
- 外屏处于负坐标或屏幕尺寸变化：镜像仍在目标屏幕可见区域。
- 连接与断开 HDMI 时：已有显示器设置不被临时坐标覆盖。
- 两屏同时显示倒计时：数值同步，通知和铃声仅触发一次。
- 编辑期间切换显示模式：退出编辑后两个显示器记录各自正确。

---

### Task 1: 修复活动显示器身份
**Files:** `src/window/window_core_monitors.c`, `tests/monitor_profile_policy_tests.c`。
- [ ] 增加活动子设备在第二项的回归测试，并确认旧实现失败。
- [ ] 修改 `WindowCore_GetPersistentMonitorIdW` 遍历设备，优先 `DISPLAY_DEVICE_ACTIVE`，未找到时回退。
- [ ] 构建运行目标测试；在“仅第二屏幕”模式核对外屏 ID。

### Task 2: 镜像窗口生命周期和放置
**Files:** `include/window/window_mirror.h`, `src/window/window_mirror.c`, `src/window/window_mirror_placement.c`, `src/window/window_monitor_profiles.c`, `src/window/window_core_restore.c`, `src/window/window_core.c`。
- [ ] 测试单屏、扩展、拔线的主/镜像分配决策及负坐标居中。
- [ ] 实现独立窗口类、镜像窗口创建/销毁、拓扑同步和主窗口退出清理。
- [ ] 主窗口在扩展模式保留原屏，另一屏显示镜像；单屏按活动物理 ID 恢复。
- [ ] 构建并检查一个托盘图标、一个主计时器。

### Task 3: 帧复制与同步绘制
**Files:** `src/window/window_mirror_render.c`, `src/drawing/drawing_render_present.c`。
- [ ] 测试独立 DIB 的尺寸、比例和失败后的上一帧保留策略。
- [ ] 主窗口成功绘制后复制 DIB 到镜像专用表面，按镜像尺寸等比例缩放并更新 layered window。
- [ ] 验证当前时间与倒计时两屏同步；插件画面与透明度保持一致。

### Task 4: 每屏编辑与持久化
**Files:** `src/window/window_mirror_edit.c`, `src/drag_scale_edit.c`, `src/window/window_monitor_profiles.c`, `src/tray/tray_click.c`。
- [ ] 测试镜像与主窗口独立尺寸/位置记录，编辑退出保存后重启恢复。
- [ ] 实现镜像拖动、滚轮缩放、穿透切换和屏幕内约束；托盘退出编辑时一同保存。
- [ ] 测试插拔过程中不覆盖断开屏配置。

### Task 5: 部署和实机验证
**Files:** `build\catime.exe`, `%LOCALAPPDATA%\Catime\config.ini`。
- [ ] 运行相关测试并构建主程序。
- [ ] 备份当前 exe 与配置，部署并启动新程序。
- [ ] 实测仅外屏、扩展、仅内屏和重连；检查同步、编辑、位置、通知和铃声。
