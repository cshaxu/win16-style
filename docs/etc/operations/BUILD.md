# Build and candidate package

在x64 Windows准备独立x86/x64 MinGW-w64 GCC、匹配windres/dlltool/as、ccache、
CMake 3.25+、Ninja 和 Node.js 20+。产品及原生测试使用 C17，无需 C++ 或
MSVC。MSYS2可提供构建工具；选用目标为i686-w64-mingw32 / x86_64-w64-mingw32的
原生编译器，不能选会引入msys-2.0.dll的MSYS gcc。源码不需要ntvdm64、softpc、Git、驻留服务或系统DLL安装。
工具自动从PATH、ccache邻接目录及常用MSYS2目录寻找两个编译器；可用
通过 WIN16STYLE_GCC32 / WIN16STYLE_GCC64 环境变量或 `build_core.js --gcc32 / --gcc64`
指定。实际路径、目标、版本和编译器哈希写入该次toolchains.json。静态链接GCC
支持库和线程库，包仅依赖Windows系统DLL（含系统MSVCRT/UCRT），不附带
libgcc_s、libwinpthread、libstdc++或MSYS运行库DLL。
从仓库根运行：

```powershell
cmake -P tools/headless_run.cmake
node tools/build_package.js --run-name candidate-new
```

第一条命令固定并校验 headless-run v2.0.0，可复用缓存。同一 SHA-256 的离线副本
可通过 `WIN16STYLE_HEADLESS_RUN` 指定。第三方工具负责构建和测试的进程监督。
CMake 调用 Node.js 生成经典主题资源后用既有 `windres` 和链接步骤组装主题。

命令返回隐藏worker PID、最终result.json和候选路径。须读取最终结果和worker日志，
不能将PID视为成功。精确scratch为build/t9-package/candidate-new；RunName必须未存在。
它复制当前源码（含尚未提交的当前文件），按snapshot.json记录全部输入，再在
clean-source 中使用全新 build/.ninja 双宽构建，复制正式七件到 candidate，package.json
记录PE/版本/imports/SHA；每个build/test worker预算600秒。候选构建不自动发布。

完整矩阵在该干净树运行，仍需使用新RunName：

```powershell
$projectCompilerCache = Join-Path $PWD 'build/.ccache'
cd build/t9-package/candidate-new/clean-source
node tools/build_core.js --cache-root $projectCompilerCache --task-root t9-package --run-name full-new --test-pattern '^(core|launch|propagate|demo)/.*$' --timeout-seconds 600
```

结果区分passed、passed-with-skips和failed-or-inconclusive；逐架构JUnit摘要列出
跳过名称。原生私有window-station权限不足时剪贴板77不可用，保持待验收，不等于通过。
所有失败/必需跳过均须有处置。每个产品 S 的同批包先发布、再测试、提交推送并
复核；开发包不等同M0最终通过。真实桌面验收及跨任务审计完成后才关闭M0。
T6 S1曾从干净复制树通过双宽全构建及同包测试；当前发布状态和验收边界见
[发布清单](../release.json)。完整矩阵与必要真实交互仍由后续S验证。

正式包布局见 [assets](../../../assets/README.md)。demo 是构建树中的验收程序。
普通使用：

```powershell
.\run16s.exe Win16 notepad.exe
.\run16s.exe Win2K notepad.exe
.\run16s.exe
```

程序参数原样转交目标。Console 目标返回其实际退出码，GUI 目标在恢复后返回 0。
CLI阶段错误2/3/4/5/6/7/8分别表示用法、解析、PE、创建、安装、恢复、等待。
Windows错误码在stderr，失败不继续裸运行。原始参数尾串、环境/cwd/继承保持原生语义。

包目录需ACP可往返或有效短路径，不支持时明确失败1113；不承诺任意Unicode包目录。
显式extended目标长路径单独验证，不把它扩张为所有API/命名空间支持。目标为普通
x86/x64原生程序；DOS/Win16二进制、ARM64、服务/受保护/提权目标及未覆盖创建API
不在已验收支持面。自动DLL生命周期随进程，不支持应用任意FreeLibrary后继续用hook。
字体使用本机System CP1252/FNT数据，未随包携带字体；五个图形头与固定ntvdm64原资源逐字节相同；宿主字体/调色板/DPI仍分别验收。

项目MIT与MinHook/HDE原始BSD声明保留于源码，二进制内嵌完整RCDATA声明：
RCDATA 3为四产物的项目LICENSE，RCDATA 4为两个DLL的完整MinHook/HDE LICENSE.txt。
旧Detours源码/声明只保留在其历史交付中，当前产品不使用Detours。


干净构建成功后先发布同批包至 assets 根目录和 `O:/winnt`：

```powershell
node tools/publish_package.js --package build/t9-package/candidate-new/candidate --build-result build/t9-package/candidate-new/result.json --run-name publish-new
```

`--validate-only`只检查干净构建、包身份与目标路径。正式发布通过 CMake 无覆盖移动
保存两处旧文件并部署新文件。失败时逆序恢复，结果记录原始错误及回滚错误。发布阶段无需额外
编译辅助程序。正常部署在一次 CMake 调用内完成，事务意外退出时使用已保存的记录恢复。
发布后从 `O:/winnt` 直接运行相关探针，并核对两处发布
文件与包的摘要；下面的同包回归随后执行，失败不能标为通过或收口。

同包运行验证使用独立观察/控制器，将候选包作为实际参数；默认执行脚本登记的
全部标准包用例，包括真实交互式cmd、等待契约、双宽菜单取消和字体布局：

```powershell
node tools/test_package.js --run-name package-test-new --package build/t9-package/candidate-new/candidate --build-root build/t9-package/candidate-new/clean-source/build/.ninja --source-root build/t9-package/candidate-new/clean-source
```

传入 `--full-integration` 另外执行字体压力、64 字段对照、回滚、八对话框及六消息框。
工具记录每例参数、退出码、必要标记和七件文件的前后哈希。后台进程总预算 1800 秒，
单例预算见用例清单。测试后确认发布文件与测试包摘要一致。

每 S 可按活动包的改动范围显式传入例如 `--focus font-layout-x86,font-layout-x64`。
工具自动加入双位宽ABI、demo边界/双行为、首次启动和传播及工具自检；未知、重复、
空计划或仅含基础用例的计划会拒绝。结果标为`passed-focused`或
`passed-focused-with-skips`，并列出请求、执行和未运行的用例；它不能与
`--full-integration` 同时使用。用 `--plan-only` 可只输出用例计划。

管理员手工入口为 `node tools/test_global.js --package <目录> --build-root <双宽构建目录>`。
带 `--elevated --medium-token-owner-pid <PID>` 执行完整管理员套件，
可另加 `--medium-only`。这两个入口会使用测试专用桌面。

原图形资源检查运行 `cmake -P tools/verify_resource_identity.cmake`。两DLL须包含
全部18个原始栅格表及RCDATA5完整来源说明；禁止构建时生成替代图形。

run16s保持Console子系统，交互cmd自然等待启动器；控制台目标默认同步，GUI目标
现用 CLI 对 GUI 启动异步返回。GUI子系统试验已被用户否决且从未发布。

占用时按EXECUTION核对实际PID/映像/启动时间，正常关闭、有限等待后可结束该已确认进程并继续替换；权限失败记录并停止，不扩大权限。无binary change记录摘要比较。
当前交互验收使用原生探针，不用computer-use；私有剪贴板权限跳过和物理输入未覆盖
如实单列，不再要求用户反复完成整套手工操作。

打包、包测试和发布入口提供 `--task` 参数，当前默认 9。此参数用于版本校验及 build/t9-package
记录目录。未来任务传入实际编号，不复用旧任务scratch。

字体策略以[UI](../../design/UI.md)为准：菜单System原比例按DPI缩放，控件保持既定原度量适配；本页不复制字号/字形配置。

## 快速开发与持久缓存

开发期优先使用稳定树，只编译quick-tests依赖并运行quick标签：

```powershell
node tools/build_core.js --task-root td-s9-efficiency --run-name quick-new --profile Quick
# 自选共同目标及测试模式；跨宽fixture仍需先准备双宽输出
node tools/build_core.js --task-root td-s9-efficiency --run-name focused-new --targets ntw16s,core-abi,launch-staging --test-pattern '^(core/abi|launch/staging)$'
# 冻结后完整集合（含显式skip的可选后端），不把quick当full
node tools/build_core.js --task-root td-s9-efficiency --run-name full-new --profile Full --timeout-seconds 600
```

工具链配置属于build/.ninja/<arch>/toolchain.cmake，不再依赖任务scratch。写入内容
未变时不更新时间；清理任务日志后直接cmake --build仍可用。编译器缓存项缺失时
读取CMake已有编译器记录，仅确认编译器确实变更才使用--fresh，不能因正常变量
没有缓存项就清空对象目录。编译默认8 jobs，CTest
默认4 slots，可用-BuildJobs/-TestJobs调整；重UI占2 slots，不共享输出目录。

ccache DIR/TEMPDIR/MAXSIZE=5G/BASEDIR写入生成的编译命令，直接cmake/ninja也
使用同一项目build/.ccache。干净复制树显式共享原项目缓存，保留独立构建目录；
默认使用现有编译缓存及其输入检查。`--cache-root` 用于受控的干净构建
调用。每宽记录cache-before/cache-after以及configure/build/test阶段耗时。

每个 CTest 由 `tools/run_test.js` 将原生命令放到 WIN16STYLE_CAPTURE_DIR 下的唯一
工作/捕获目录；原始命令、参数、返回码（含77）保持，原超时和断言保持。调用者
须提供自有scratch。包测试已有每case目录，使用相同的有界并行原则，-Jobs默认4、
重UI占2 slots，保留所有必需标记和四文件测试前后摘要。-Jobs 1可做同集合串行对照。
开发中先quick/focused，测试源码收敛后一次最终冻结、完整回归与同批包验证。


原生超类回归入口：`core-superclass.exe <absolute-run16s.exe>`（分别运行x86/x64构建），
自有私有桌面中覆盖裸/注入与96/144 DPI、初始化器重设窗口过程、实际经典填充/卸载、
输入协议和清理。`core-theme-stage.exe`编译生产theme.c并核对暂存/提交/取消/终结、
失败和所有私有分配归零。Test-Package两种位宽各收一例，FullIntegration总计35例。

可选真实DoubleKiller检查：使用与实际目标相同位宽的
`doublekiller-driver.exe <absolute-run16s.exe-or-bare> <absolute-target.exe> <absolute-doublekiller-probe.dll> <owned-output-prefix>`。
从登记scratch运行；只操作本次Job中新建实例，四页只读检查及实际Run按钮绘制/卸载，
截图在卸载之前生成；不点击业务扫描/删除/移动/注册表命令。该检查需要用户提供的真实应用，
不加入核心必需测试、不构成构建依赖。实际覆盖及限制见CURRENT和本S证据。

T15 S8树回归入口：`core-tree-v5.exe <absolute-run16s.exe>`及`core-tree-v6.exe`，
x86/x64分别执行；自包含原生/注入、96/144 DPI、三种已验证类、两档源字体、三种
custom-draw路径、独立System位图、字体更新、数据/图像/几何、选择/展开取消、键盘/
滚动、移除/延后销毁及RTL/伪类拒绝。`core-pending-frame-owner.exe <absolute-dll>`
覆盖早显安装取消、独立所有者和正常卸载。包矩阵收六个新case，总数75。
上述及报告行ASCII夹具仅关闭自己的GUI线程IME，以隔离已实测的无DLL原生MSCTF
私有桌面退出等待；不修改产品/系统设置，不证明IME。COMCTL v6同步custom-draw中
直接DestroyWindow的原生访问冲突单列，不计作支持。受控真实MD5及DK检查按本S证据，
HD Tune管理员实测按用户要求默认skip、不计通过。

T15 S9进度入口：`core-progress-v5.exe <absolute-run16s.exe>`及v6，两宽分别运行；
旧v5/特殊模式是原生保留，不计已换肤。v6覆盖8类/方向/平滑组合、颜色/状态/范围/
步长、32位极值、1x1零范围、PRINT/PAINT、字体/几何/数据、重入卸载/销毁/变化。
Test-Package加四例，总79；每例独立输出路径和有限等待/自有Job。树消息输入验证
Ctrl与neutral两种契约并恢复本线程256字节键盘状态，当前包288+288次检查通过；
不改变产品输入或系统全局状态，不追认S8那次未记录修饰键的历史根因。

T15 S10滑块入口：`core-trackbar-v5.exe <absolute-run16s.exe>`及v6，x86/x64分别执行；
真实原生/注入和96/144 DPI、两种验证类、横纵及五种刻度/固定长度组合。核对正常
可见WM_PAINT与PRINT像素、原生CDIS_SELECTED按下、捕获/键盘/步长、应用整控件及
逐部件自绘/通知、卸载/销毁/伪类/特殊模式和64次资源循环。Test-Package加四个
独立case至83；构建目录中的x64启动器目录未必含x86 DLL，跨宽检查使用实际完整
四文件candidate或正式发布根目录，不能把缺文件安装错误当产品控件失败。

S10原生新旧对照证明四份树用例并发会让约5秒线程CPU变成近10秒墙钟，触及未变的
子用例10秒期限；部分已输出全部变体/释放标记后在进程退出前超时。树case沿用已有
重型两slot权重，Jobs4时最多两份树并行；其他轻用例仍并行。保留首次失败及旧/新
四并发对照，不通过增大等待或修改功能断言制造通过。


T15 S11微调入口：双宽`core-updown-v5.exe <absolute-run16s.exe>`和v6；实际完整四文件
目录，原生/注入、96/实际144 DPI、canonical/精确TUpDown、横纵/大小、真实可见绘制及
打印像素。覆盖UDN取消/改delta、buddy键盘、鼠标捕获/移出/取消后仍pressed、反向范围、
base、字体/几何、卸载/销毁及共享HTHEME未附着控件像素不变。`core-updown-owner.exe`
直接链接生产绘制模块，验证32弱DC容量/溢出/回收、嵌套屏障/调用者/线程拒绝、退役清除、
引用归零及165个自有DC释放。`launch-startup-hooks.exe`核对48槽及第49槽失败/abort恢复。
实际包加8项至91；全局GDI/USER计数仅记录观察值，原生无DLL基线亦波动，不计作严格
资源通过；精确所有权以独立生产模块夹具断言证明。HD Tune提权仍默认skip。
