# M0 T37 S1 代码质量审计

基线为 main 1057e6456bbf8d70a2c5b548a011cc1f7753c9c1。以该提交的 674 个 src 文件为全集。逐文件扫描 C/H 的回调、消息投递、线程和身份判断，再按组件追踪代表性生产入口、状态所有者及调用者。扫描也计入夹在生产树内的兼容构建与第三方源码。它提供组件级覆盖和源码证据，逐函数证明、运行时回归与耗时测量留给具体变更。

| 组件 | 文件数 | 审计处置 |
| --- | ---: | --- |
| demo-exe | 8 | catalog.c 集中页面初始化、演示命令和窗口过程，按页面职责拆分。真实 WM_TIMER 是演示功能。 |
| run16s-exe | 22 | Launcher 同步返回主题和启动结果。检查托盘回调、控制线程、Explorer/Terminal 窗口发现和 Calculator 兼容路由。 |
| ntwshk-dll | 9 | 保留正式 DLL 入口与兼容导出。observed.c 的主题模型装配和窗口生命周期分离，详见下表。 |
| ntw16s-dll | 49 | 核对 attachment、窗口创建、控件及公共对话框的调度边界。Windows 调用约定和原生返回值是兼容约束。 |
| ntw2ks-dll | 6 | CMake 有独立兼容目标，controls.c 又实现观察入口。与正式 DLL 有同名定义时先以链接目标区分。 |
| lib-win32 | 93 | 覆盖 handle、module-import、process-global、process-hook、process-image、process-launch、security、tray。同步基础 API 保持直接调用。MinHook 按外部依赖与调用边界审计。 |
| lib-win32-style | 487 | access 48、application 386、appearance 53。核对启动、运行中接入、全局控制，窗口、菜单、控件、对话框、生命周期、图形、Win32/UWP 适配和三类主题实现。图形纯计算保持同步直连。 |

## 追溯与交付

以 git ls-tree 冻结全集，扫描了其中 649 个 C/H 文件。以 rg 搜索回调签名、PostMessage、
SendNotifyMessage、SetTimer、CreateThread、硬编码映像名与类名判断，结合 CMake 的目标归属、
调用点与相关夹具判定候选。消息数量和文件大小仅用于定位。生产树及正式七件沿用基线。

## 文件合并与拆分

| 优先级 | 代码位置 | 建议与验证 |
| --- | --- | --- |
| 高 | [classic_theme.c](../../src/lib-win32-style/appearance/msstyles/classic_theme.c) | 按职责拆成资源读入、主题目录与配色查找、活动主题选择。当前 palette/read_theme 与 process/thread/global 的选择及宿主路径查找共处。让查找调用解析，活动选择调用查找，保留映射资源所有权。用未知目录、未知配色、重复 ID、换资源回归。 |
| 高 | [observed_frame.c](../../src/lib-win32-style/application/window/observed_frame.c) | 先提取标题及菜单的几何计算，保持 frame_body 的消息返回和 instance 持有集中。已有 glass_source 负责背景采样；绘制、子类附着和命中拆分时使用同一模型。复验菜单拖动、最小化/最大化、移除与重入。 |
| 中 | [observed/control.c](../../src/lib-win32-style/application/control/observed/control.c)、[observed.c](../../src/ntwshk-dll/observed.c) | 先把日期弹窗及父通知与通用控件派发分开。产品模块侧按主题模型装配与附着选择区分，只有拥有独立测试和边界时才形成单独文件。覆盖日期弹窗退出、换父、reentrant remove 和主题切换。 |
| 中 | [window_titles.c](../../src/ntw16s-dll/injection/window_titles.c)、[controls.c](../../src/ntw2ks-dll/controls.c) | 按窗口创建、主题调用和公共对话框的职责核查。正式与兼容目标中同名的 native-theme 适配器各读本模块拥有的原函数状态。可以先共享相同的参数处理和纯策略，保留各自 ABI 适配与生命周期。对照 CMake 目标和 DEF，回归 A/W、取消与原始返回值。 |
| 中 | [control_class.h](../../src/lib-win32-style/application/control/control_class.h)、[control_protocol.c](../../src/lib-win32-style/application/control/control_protocol.c) | 归并重叠的原生类、VB 别名与能力判断。将较大的内联分类实现移入同一控件身份实现文件，按运行库协议继续保留适配边界。 |
| 低 | [catalog.c](../../src/demo-exe/catalog.c) | 页面填充与 page_proc 的通用布局分开。先提取公共对话框示例页，继续复用已有 dialogs.c 的实际打开动作。演示页编号、菜单命令和模式需回归。 |

## 直接调用、回调与队列

| 方向 | 代码位置 | 结论 |
| --- | --- | --- |
| 回调改直连 | [native_frame.h](../../src/lib-win32-style/application/window/native_frame.h)、[observed.c](../../src/ntwshk-dll/observed.c) | suspend_resize_theme 与 resume_resize_theme 是同一提供者的原样适配。可以把固定的 suspend/resume 直接留给已拥有原生主题函数的模块，保留原生函数本身作为可变边界。先核对 capture 的独立语义、其他提供者及重入测试。 |
| 直连优先 | [uwp.c](https://github.com/cshaxu/win16-style/blob/3231f2d99a85880dd3bb998c8be0c2a52e42d952/src/run16s-exe/uwp.c)、[module.c](../../src/lib-win32/process-global/module.c) | 两套同步文件比较多处语义相同。合并可共用的比较核心时，用参数表达分享模式、目录/重解析点、空文件契约，再由调用方直接使用。对照硬链接、两份同内容、文件被并发替换及访问失败。 |
| 回调优先于队列 | [tray.c](../../src/lib-win32/tray/tray.c)、[tray_controller.c](../../src/run16s-exe/tray_controller.c) | 菜单命令在跟踪返回后载入当前托盘状态，由同步回调交付。该通知无需再二次排队。类似主题目录枚举和线程枚举可用同步 visitor，即时支持停止及借用对象。已核实的现有消息投递中，尚无应改成同步回调的明确候选。 |
| 回调优先于直连 | [classic_theme.c](../../src/lib-win32-style/appearance/msstyles/classic_theme.c)、[dllmain.c](../../src/ntwshk-dll/dllmain.c) | 保留从消费方读取全局选择的回调，避免主题解析层反向依赖产品。拆文件后由主题选择层拥有回调。托盘菜单工厂及命令也保留回调，让平台托盘不依赖产品策略。 |
| 收窄回调 | [transaction.c](../../src/lib-win32/process-global/transaction.c)、[attach.c](../../src/lib-win32-style/access/global/attach.c)、[manager.c](../../src/lib-win32-style/access/global/manager.c) | advance 和 run 的当前生产调用方各一个。先把只属于调用方的阶段和参数校验收回调用方，公共层保留等待、取消和同步正常返回契约。两表目前承担不同职责，合并会掩盖状态所有权。 |
| 队列优先于同步调用 | [uwp_global.c](https://github.com/cshaxu/win16-style/blob/3231f2d99a85880dd3bb998c8be0c2a52e42d952/src/lib-win32-style/access/global/uwp_global.c)、[control.c](../../src/lib-win32-style/access/global/control.c) | 全局 UI 发现和工作线程之间须保留队列/异步交接。加入工作者之后的 COM 与停止顺序是必要边界。托盘使用 desired/style 表示最新意图，避免为每次反复点击积压独立操作。 |
| 消息投递优先 | [repaint.c](https://github.com/cshaxu/win16-style/blob/3231f2d99a85880dd3bb998c8be0c2a52e42d952/src/lib-win32-style/application/adapters/repaint.c)、[native_frame.h](../../src/lib-win32-style/application/window/native_frame.h)、[bar_controller.c](../../src/lib-win32-style/application/menu/bar_controller.c)、[print_shell.c](../../src/lib-win32-style/application/dialog/print_shell.c) | 保留创建完成后的刷帧、菜单退出后的命令、Shell 导航及选择通知的延迟。应在并发/重入证据下考虑合并待处理的刷新消息，保持关闭、取消、所有权与每条命令次序。 |

## 短路与特判

| 类别 | 位置 | 建议与风险 |
| --- | --- | --- |
| 可删除的判断 | [trace.c](../../src/lib-win32-style/access/global/trace.c) | stop_peer 的第二次 pid 检查已被前置检查覆盖。静态可证，可独立删除并沿用现有错误码测试。 |
| 重复模糊 | [glass_source.c](../../src/lib-win32-style/application/window/glass_source.c) | 当前在算完模糊后才交给调用者根据签名跳过绘制。用布局和输入像素未变作为短路条件，保留上次输出并独立保留本次采样。当前 PrintWindow 会覆盖 input，单加提前返回会造成未经模糊的绘制。先测 CPU、两宽、DPI、背景内容改变和失效恢复。 |
| 重复控件识别 | [control_class.h](../../src/lib-win32-style/application/control/control_class.h)、[observed/control.c](../../src/lib-win32-style/application/control/observed/control.c) | 同一分类过程读取窗口类和运行库身份后复用，匹配顺序保持原生、已验证别名及协议。跨消息缓存需要额外处理换父、子类切换及身份变化。 |
| 重复重绘投递 | [native_frame.h](../../src/lib-win32-style/application/window/native_frame.h) | refresh_pending 已用于取出待刷新状态，当前生产者始终再投递一次。可测量重复创建/调整过程，验证同消息合并时不会吞掉首个 PostMessageW 失败后的重试，之后再做短路。 |
| 可迁移的特判 | [uwp.c](https://github.com/cshaxu/win16-style/blob/3231f2d99a85880dd3bb998c8be0c2a52e42d952/src/run16s-exe/uwp.c)、[console_host.c](../../src/run16s-exe/console_host.c)、[explorer.c](../../src/run16s-exe/explorer.c) | Calculator 的 EXE 和具体包名耦合，Terminal 的 basename 比较出现两处。先统一 Terminal 的身份判断。Calculator 路由先核实能否由可验证包身份与激活契约替代，保留原生 Calculator 的回落及同名文件负例。 |
| 兼容特判 | [classic_theme.c](../../src/lib-win32-style/appearance/msstyles/classic_theme.c)、[target.c](../../src/lib-win32-style/access/startup/target.c) | legacy_profile 和 Win16/Win2K 固定回落作为旧选择契约集中管理，核对仍有的调用后再退役。splwow64 路由由共享打印宿主的边界决定，保留当前排除直到有等价身份契约，不扩大接入范围。 |
| 协议区分 | [control_protocol.c](../../src/lib-win32-style/application/control/control_protocol.c)、[v4_atlas.c](../../src/lib-win32-style/appearance/msstyles/v4_atlas.c) | 共同控件版本、窗口类及主题部件编号差异需要验证。将探测放到契约入口并集中表达。删除前必须证明原生通知、所有权和旧版资源仍一致。 |

建议先做静态可定的重复消除和文件职责拆分，再验证短路收益，最后处理涉及重入、适配或兼容范围的契约。S1 交付静态审计，不声称已验证运行时性能或完成重构。
