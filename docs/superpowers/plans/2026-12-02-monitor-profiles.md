# Monitor Profiles Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** 让一个 Catime 计时窗口在内屏与 HDMI 外屏之间自动切换，并分别保存每屏的位置与大小。
**Architecture:** 在现有 INI 中增加按物理显示器 ID 索引的配置记录，保留 `[Display]` 兼容快照。启动与拓扑变化选择目标显示器；编辑结束保存当前屏记录。渲染路径按当前目标屏计算居中和最终窗口位置。
**Tech Stack:** C11、Win32 显示器 API、现有原子 INI API、CMake/MinGW。
**Spec:** `docs/superpowers/specs/2026-12-02-monitor-profiles-design.md`

## Global Constraints
- 始终只有一个计时器窗口；切屏时保持计时状态。
- 首次出现外屏时在外屏中央；编辑后的每屏位置与大小独立保留。
- 断屏临时回退不能覆盖断开屏幕的配置。
- 当前程序目录为 `C:\Users\Lenovo\Desktop\small_tools\Catime-main`，使用 `E:\CMake\bin\cmake.exe` 与 `E:\mingw64\bin`。

## Review Focus
- 启动前已接外屏且未存记录：优先外屏中央。
- 外屏在主屏左侧的负坐标：保存与恢复后仍可见。
- 用户在编辑模式跨屏拖动或仅缩放：保存正确显示器身份和完整记录。
- 外屏断开后回退到内屏：不得污染外屏记录。
- 重连、分辨率和 DPI 改变：窗口尺寸受可用区域约束，位置恢复。

---

### Task 1: Profile data and selection

**Files:** `include/window/window_monitor_profiles.h`, `src/window/window_monitor_profiles.c`, `tests/monitor_profile_policy_tests.c`, `CMakeLists.txt` or existing test CMake module.
**Interface:** `WindowMonitorProfiles_Initialize`, `WindowMonitorProfiles_SelectForTopology`, `WindowMonitorProfiles_SaveCurrent`, `WindowMonitorProfiles_GetActiveMonitorInfo`.

- [x] 定义最多 8 个显示器记录的 INI 格式，包含 ID、偏移、缩放、手动位置和任务栏锚点；加入现有 `[Display]` 的兼容迁移。
- [x] 实现显示器枚举、设备 ID 匹配、首次外屏选择、断开回退和重连恢复。
- [x] 加入能覆盖上述选择与迁移决策的针对性测试。

### Task 2: Runtime position and scale

**Files:** `src/window/window_core.c`, `src/window/window_core_placement.c`, `src/window/window_core_restore.c`, `src/drawing/drawing_render_window.c`（仅在现有尺寸测量路径需要调整时）。
**Interface:** 启动前选择配置；显示器变化后应用对应配置与缩放；自动居中以目标屏为准。

- [x] 在创建窗口前选择目标显示器和缩放，同步 `[Display]` 兼容键。
- [x] 在延后的 `WM_DISPLAYCHANGE` 恢复中检测新增/断开显示器并切换配置。
- [x] 首次外屏在实际窗口尺寸确定后居中；保存过的手动位置按目标屏约束到可见范围。
- [ ] HDMI 实机切换时验证计时状态继续。

### Task 3: Save edits and integrate

**Files:** `src/window/window_core_persistence.c`, `src/drag_scale_edit.c`, `src/config/config_applier.c`（只在配置重载需要协调时）。
**Interface:** 编辑结束后原子保存当前屏完整配置与 `[Display]` 快照。

- [x] 编辑退出时即使只改大小也捕获当前显示器 ID、位置和缩放。
- [x] 断屏临时迁移和系统窗口位置修正期间不写错屏幕记录。
- [x] 编译、运行相关测试并检查用户现有配置迁移。
- [x] 备份当前 `build\catime.exe`，部署新版本并确认启动；实机 HDMI 插拔待用户接屏后验证。
## 验证记录（2026-12-02）

- Catime 主程序与新增 monitor_profile_policy_tests 编译成功。
- monitor_profile_policy 与 system_monitor_snapshot 测试通过。
- window_placement_tests 被本机 Windows 应用控制策略阻止启动；并非断言失败。
- 原 build/catime.exe 与 config.ini 已备份到 build/backup_monitor_profiles_20261202_204721。
- 单屏启动和二次重启成功，旧 [Display] 的内屏坐标与缩放迁移到 [MonitorProfile0]，活动显示器 ID 保持一致。
- HDMI 实机插拔和切屏中计时继续，待外屏接入后验证。
