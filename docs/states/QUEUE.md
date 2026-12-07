# Ordered Candidates

这是 T 级任务队列：每一行是可独立准入、交付和关闭的 T 候选，各自再分 S。
全部属于 M0。以下候选待准入，未分配数值 T；顺序号不属于 MTSP 标识。
CURRENT 是唯一活动工作权威；本文件拥有顺序，各 proposal 拥有本 T 的 S 分解。
[导入总览](../proposals/native-style-import.md)保留共同来源边界和跨任务验收矩阵。
已完成的[来源冻结与独立化设计](../proposals/source-baseline.md)不在候选表中，证据见其完成记录。
已完成的[双位宽样式核心](../proposals/style-core.md)不在候选表中，证据见其完成审计。

| 顺序 | T 候选 | 前置完成条件 | 核心交付/任务级退出条件 |
| --- | --- | --- | --- |
| — | 当前无已排序候选 | — | — |

[Win32 范围整理](../proposals/win32-only.md)已按用户要求准入，活动范围见 [CURRENT](CURRENT.md)。

[脚本精简与迁移](../proposals/script-consolidation.md)已按用户要求准入，活动范围见 [CURRENT](CURRENT.md)。

[CMD 和 CMake 优先的工具审计](../proposals/tooling-cmake-first.md)已收口，状态见 [CURRENT](CURRENT.md)。

[移除项目自编宿主工具](../proposals/headless-run-and-theme-tools.md)的 S2 已收口，主任务仍开放。状态见 [CURRENT](CURRENT.md)。

[MSStyles v3／v4 主题加载与应用（Luna／Aero）](../proposals/msstyles-v3-v4.md)
已按验证范围收口，见 [CURRENT](CURRENT.md)。

[Windows XP Luna 主题加载](../proposals/windows-xp-luna.md)已按 Win32 有限范围完成，见 [CURRENT](CURRENT.md)。

[MSStyles 经典风格与共享运行时](../proposals/msstyles-classic-runtime.md)已按用户要求准入，当前调研范围见 [CURRENT](CURRENT.md)。

[MSStyles 与主题文件构建契约](../proposals/msstyles-build-contract.md)从属于前述实施任务，当前活动范围见 [CURRENT](CURRENT.md)。

[Windows 2000常用控件](../proposals/windows-2000-controls.md)已按终审范围收口。

[Windows 2000 UWP 窗口外框](../proposals/windows-2000-uwp-frame.md)已按用户要求准入，活动范围见 CURRENT。

[Windows 2000 公共对话框](../proposals/windows-2000-common-dialogs.md)已按用户批准的范围收口，记录见 [CURRENT](CURRENT.md)。

[Windows 2000 经典风格调研与准备](../proposals/windows-2000-classic.md)已由用户准入；活动状态见 CURRENT。

[样式库与通用接入重组](../proposals/style-library-reorganization.md)已准入，活动状态见 CURRENT。[现代桌面混合窗口适配](../proposals/modern-desktop-window-style.md)已按用户要求有限收口，证据见 CURRENT。

[代码质量治理](../proposals/code-quality-governance.md)已按用户决定有限收口，未完成事项见 CURRENT 及 TODO。

[run16s 手动全局样式模式](../proposals/global-style-mode.md)已按用户要求准入，活动状态由CURRENT管理。 [S41 全局进程审计](../proposals/global-process-audit.md)已完成并收口，并非新增队列候选。

[Win16 控件与对话框内部库设计](../proposals/win16-libraries.md)已按用户要求准入，活动状态由CURRENT管理。

[纯 C Win32 进程挂钩库](../proposals/process-hook-library.md)已按用户要求准入，活动状态由CURRENT管理。

[公共 Win32 基础组件](../proposals/win32-common-components.md)已按用户要求准入，活动状态由CURRENT管理。

[VB6框架控件外观](../proposals/madshow-controls.md)及[Delphi控件适配](../proposals/delphi-win32-controls.md)已按用户确认的有限范围收口，未覆盖项见TODO。

[启动器与首次自动附着](../proposals/launcher-injection.md)已关闭；
[子孙传播与创建语义](../proposals/descendant-propagation.md)已关闭。
[纯原生demo与启动对照](../proposals/native-demo.md)已关闭。
[独立包与M0产品验收](../proposals/package-acceptance.md)已关闭，证据见
CURRENT中的完成审计。待准入候选及顺序见上表。
[菜单取消修复](../proposals/menu-cancellation.md)已关闭，实际交付及复核见CURRENT。
后续项依赖前项交付，不能跨过失败项
直接发布；不增加额外 milestone、产品组件或产品文件。

[字体与布局兼容](../proposals/font-layout.md)本轮修复交付及任务按用户明确指令收口，状态由CURRENT管理。

[英文README与真实截图展示](../proposals/readme-showcase.md)为已交付收口的治理文档工作，
不是新增产品候选；状态仍由CURRENT管理。

[VDM传播诊断](../proposals/vdm-propagation.md)及其T9本地修复/原生cmd测试已交付收口，状态由CURRENT管理。

[构建与测试效率](../proposals/build-test-efficiency.md)已完成Td S9工具修复并收口，证据见其完成记录，状态由CURRENT管理。

[UWP/XAML接入](../proposals/xaml-support.md)的旧任务已取消；重新准入的T22已发布有限UWP外框支持并收口（记录见CURRENT），内部XAML仍不在范围内。

[UAC提权与样式注入](../proposals/uac-elevation.md)已完成并收口，实际支持边界和交付见CURRENT。

[旧式PE导入staging](../proposals/legacy-import-staging.md)已完成缺失IAT目录兼容修复并收口；
实际交付与验证边界见CURRENT及对应完成记录。

[英雄榜字体调查](../proposals/leaderboard-font.md)已完成；多语言保护代码和测试已按用户要求由T13 S2原样撤回并收口，状态见CURRENT。

[Win+R启动差异](../proposals/run-dialog-launch.md)已完成T14 S3条件错误路由并收口，保留S1/S2历史，状态见CURRENT。

[DoubleKiller控件适配](../proposals/doublekiller-controls.md)已按用户请求准入，当前范围由CURRENT管理。

[MD5summer控件调查](../proposals/md5summer-controls.md)为用户请求的只读兼容调查，不新增产品T。

[HD Tune Pro控件调查](../proposals/hdtune-controls.md)为只读兼容调查，不新增产品T。

[框架与公共控件完成计划](../proposals/framework-completion.md)已获自动续S授权，状态由CURRENT管理。

[Win3.x局部轮廓拖动](../proposals/outline-window-move.md)已按用户要求由T16 S2整体撤回，不重新进入候选队列；状态由CURRENT管理。

[VB5/VB6完整盘点与适配](../proposals/vb5-vb6-controls.md)已由用户准入T17，S顺序由CURRENT管理，不再占候选队列。

[Win3.x 文件夹选择与公共对话框适配](../proposals/classic-folder-dialogs.md)已按用户要求以有限范围收口；未解决边界见TODO，收口审计从CURRENT进入。
