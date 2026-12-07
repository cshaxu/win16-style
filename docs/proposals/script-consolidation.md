# 脚本精简与迁移

用户确认关闭 T38 后准入。以 `f058af2c` 冻结清单。每项按实际调用方判断，优先删除，再选 CMake 或 CMD。涉及复杂的进程编排、跨机器一致的参数转义或二进制结构解析时，先评估 CMake 和 CMD，记录无法等价实现的具体行为后才使用 JavaScript。保留现有行为、诊断、失败退出和超时。一次性研究脚本从正常工具树退役，历史由 Git 保存。

| 顺序 | 范围 | 完成标准 |
| --- | --- | --- |
| S1 | 清单、历史研究脚本、单步骤判定 | 核对当前引用，退役无现行职责的脚本，保留并复验已有断言。 |
| S2 | CTest 驱动与原生测试适配 | 保持实际测试的参数、退出码、超时和跳过语义，核对双位宽测试清单和结果。 |
| S3 | 构建、依赖与来源检查、CI | 保持 Ninja/ccache、源与资源指纹、ABI 门禁和故障退出；有代表性的正负例。 |
| S4 | 打包、发布、包回归和最终清扫 | 验证快照身份、双位宽、七件、发布与恢复、并行隔离；删除旧入口、更新操作文档，核对剩余解释器依赖。 |

## 冻结清单

以 Git 跟踪文件为单位，覆盖 15 个 PowerShell、27 个 Python、4 个 CMake 文件及 1 个工作流。两项带 shebang 的文件已计入 Python。清单里的拟迁移项须在替代调用方验证后才删除。

| 文件 | 当前职责和入口 | 处置 |
| --- | --- | --- |
| `CMakeLists.txt` | 主构建与 CTest | 保留，收敛解释器依赖 |
| `tests/lib-win32/CMakeLists.txt` | 公共库测试 | 保留 |
| `tests/lib-win32/process-hook/portable/CMakeLists.txt` | 可移植测试构建 | 保留 |
| `tools/build_cache.cmake` | Ninja 工具链缓存配置 | 保留 |
| `.github/workflows/governance.yml` | 仓库治理和来源 CI | 保留工作流，迁移步骤 |
| `tests/demo-exe/boundary.py` | CTest 及包测试的 demo 对照 | S2 共用 CMake 和工具链 objdump |
| `tests/integration/vb5_checklist_compare.py` | 可选 VB5 外部样本研究 | 退役 |
| `tests/integration/vb5_custom_compare.py` | 可选 VB5 外部样本研究 | 退役 |
| `tests/integration/vb5_picture_compare.py` | 可选 VB5 外部样本研究 | 退役 |
| `tests/integration/vb5_sorted_compare.py` | 可选 VB5 外部样本研究 | 退役 |
| `tests/integration/vb6_sorted_combo_compare.py` | 可选 VB6 外部样本研究 | 退役 |
| `tests/integration/vb_disabled_picture_compare.py` | 可选 VB6 外部样本研究 | 退役 |
| `tests/integration/vb_picture_compare.py` | 可选外部样本及上述脚本共享读图 | 同组退役 |
| `tests/lib-win32/process-hook/verify-upstream.py` | 公共库 README 的上游差异验证 | S2 迁入 CMake，保留与固定上游快照的对照 |
| `tests/lib-win32/verify-matrix.ps1` | 公共库 README 的工具链矩阵入口 | S3 收敛构建入口 |
| `tests/ntw16s-dll/painter_negative.py` | CTest 泄漏拒绝对照 | S1 迁入 CMake |
| `tests/ntw16s-dll/vcl_mdi_ref.ps1` | 包测试的 Delphi 对照 | S2 改用 CMake 编排 nm、objdump 和旧夹具 |
| `tests/ntw16s-dll/virtual_print.py` | 测试 README 的虚拟打印队列实测 | S2 改用 JavaScript 保留退出码、输出轮询及清理 |
| `tests/ntwshk-dll/separate_paths.py` | T25 七路径参数探针，要求旧四 DLL | 退役失效入口 |
| `tests/run16s-exe/cli.py` | CTest 和包测试的 CLI 矩阵 | S2 改用同一个 CMake 脚本 |
| `tests/run16s-exe/cli_failures.py` | CLI 失败矩阵 | 改用 JavaScript 传递参数和字节流，复用 C 夹具查进程 |
| `tests/run16s-exe/long_path.py` | CTest 和包测试的长路径用例 | S2 改用 CMake；保留扩展路径、实际进入和原退出码 |
| `tests/run16s-exe/shell_handle.py` | CTest 的 Shell 句柄和失败对照 | S2 改用 CMake |
| `tests/run16s-exe/theme_dialog_policy.py` | 包测试的主题对话框策略 | 改用 Node.js 和原生资源编辑夹具，保留未提交旧稿 |
| `tests/run16s-exe/wait.py` | CTest 启动等待契约 | CMake 预置双位宽包，原生夹具验证进程与事件 |
| `tests/run16s-exe/window_band.py` | CTest 的窗口层级 | S2 改用 CMake，双侧跳过由 CTest 消费 |
| `tests/tooling/package_case_selection.ps1` | 包测试选择器自测 | S4 随选择器迁移 |
| `tests/tooling/package_progress_lock.ps1` | 包测试进度锁自测 | S4 随进度管理迁移 |
| `tests/tooling/test_runner.py` | CTest 驱动自测 | S2 改为 Node.js 原生测试 |
| `tools/Build-Core.ps1` | 双位宽构建入口及包构建调用 | 保留 CMD 构建链，改用 Node.js 管理后台和证据 |
| `tools/Build-Package.ps1` | 正式包构建入口 | S4 迁移 |
| `tools/Publish-Package.ps1` | 正式包原子更新与恢复 | S4 迁移 |
| `tools/Select-PackageCases.ps1` | 包验证与发布选择 | S4 共用选择器 |
| `tools/Set-PackageProgress.ps1` | 包测试进度和并发锁 | S4 验证锁的生命周期 |
| `tools/Test-BuildExitCode.ps1` | 手工构建退出码对照，其中仍读取已退役的 Probe-Toolchain | 实际构建入口覆盖正负非零退出码后退役 |
| `tools/Test-GlobalElevated.ps1` | 手工提权的正式托盘用例 | S4 评估是否有等价原生入口 |
| `tools/Test-GlobalHeadless.ps1` | 手工无桌面的全局用例 | S4 评估和现有测试的重叠 |
| `tools/Test-Package.ps1` | 包测试公开入口 | S4 迁移 |
| `tools/Test-Vb6-BoundData.ps1` | 一次性 T18 外部 VB6 数据样本封装 | S2 退役，保留原生观察器及历史证据 |
| `tools/Verify-Governance.ps1` | CI 和构建文档治理 | 改用 Node.js 标准库，保持 13 个负例 |
| `tools/check_core_binary.py` | 构建、打包的 PE/ABI 验证 | 与发布包校验共用 Node.js PE 读取器 |
| `tools/check_package.py` | 构建、发布和测试的整包契约 | 改用 Node.js，保留 PE、版本、资源与包结构验证 |
| `tools/check_process_global_boundary.py` | 构建的公共依赖边界 | 已并入 CMake 公共边界检查 |
| `tools/check_style_boundary.py` | 构建的样式依赖边界 | 已并入 CMake 公共边界检查 |
| `tools/run_test.py` | CTest 主驱动 | S2 自动隔离及测时入口改为 JavaScript |
| `tools/verify_resource_identity.py` | 构建的资源身份 | S1 提前迁入 CMake，打包调用更新，六个实际改字节负例单独执行 |
| `tools/verify_source_manifest.py` | 构建和 CI 的来源审计 | 改用 Node.js 标准库处理回执和 Git 二进制流，保留负例 |

完整任务收口前复查所有现行入口、工作流和文档。每个 JavaScript 脚本单列使用理由。当前发布契约、二进制与主题资源独立于脚本迁移。历史记录保留其真实旧命令。

## S1 处置和验证

- 七个 VB 比较器只处理 T18 的可选外部样本。用 `git grep` 核对 CMake、包工具、测试和现行文档后，仅找到同组脚本互相导入。原有 VB 原生夹具和测试注册保留。
- `separate_paths.py` 无现行调用方，要求启动器接收两个样式 DLL 和两个共享 DLL，当前正式包无法满足其旧输入。现有包里的后代传播用例保留。
- 绘制泄漏负例的 CMake 替代仍断言退出状态 1、实际引入泄漏和绘制检查拒绝。x86 及 x64 的正常绘制和泄漏负例各通过两项。
- CMake 资源验证使用原有六个 SHA-256，经实际打包入口调用。原样文件通过，在独立临时目录逐份追加一个字节，六个改动文件均被拒绝。未改动原图及来源说明。
- 来源清单通过，原有 23 项拒绝用例、CRLF 负例和 9 项第三方来源用例均通过。删除的当前来源回执只涉及项目自写脚本。治理自测通过 13 个负例。
- Python 净减少 10 个，剩余 17 个。PowerShell 15 个进入后续迁移。S1 保留了用户已有的主题对话框测试修改和三个额外主题目录。
- 双位宽干净 Ninja/ccache 构建和 ABI 检查通过，x86 命中 967、x64 命中 1052，两宽均为 0 未命中。干净树复跑泄漏负例，两宽各通过一次。七件副本单独通过现有包契约检查。四个主题与发布版逐字节相同；三个 PE 的加载映像在排除链接时间戳、校验和与 COFF 调试符号数据后相同。两处已发布七件均仍匹配 T38 发布摘要，本阶段未替换发布件。
- 默认整包构建流程因 `core-style-classic-theme` 的 `rendered` 断言退出 1。对同样字节的主题，T38 缓存基线与干净构建都在同一行失败，保留原检查。本阶段只声明双宽编译、脚本回归和独立包契约通过。

## 迁移约束

- 测试驱动返回实际子进程退出码，现有测试包含 77 和 42。仓库最低 CMake 为 3.25，`cmake_language(EXIT)` 从 3.29 才可用。CMD 转发需重新解释任意子命令和参数。JavaScript 驱动直接传递参数数组，由系统启动子进程，保留独立工作目录、空参数、原样输出和耗时报告。自测使用同一 Node.js 运行时，两个文件均只用标准库。
- CMD 可作为固定工具的薄入口。当前构建脚本已生成 CMD 命令供 Ninja 和 CTest 执行，迁移应先复用它。包测试的并行进程、逐例超时、快照和锁属于独立的迁移验证范围。

## S2 测试驱动

- 四个原有驱动合同用例均通过。两宽 ABI 和绘制泄漏负例通过，x64 CTest 驱动自测也通过。通过实际 Build-Core 入口完成两宽增量构建，配置、构建和测试耗时均写入原 JSON 位置。此批只更换测试包装，未触发产品发布。
- VB6 数据绑定 PowerShell 只包装 T18 的指定外部私有样本，无现行调用方。保留 C 观察器 `vb6-bound-data` 模式和历史结果。

## S2 原生测试适配器

- Shell 六个用例及双位宽长路径改用 CMake，共用最小 Win16 夹具。旧包装缺少主题文件，启动器返回 6。迁移补齐实际测试所需的主题及正式中性 DLL，保留原断言。CTest 七项通过，从 O:/winnt staging 的长路径实测两宽分别进入 338 字符路径并返回 42。
- 公共库上游校验改用 CMake。用钉住的提交 `39e590c8` 复验 32 项逐字节通过，额外文件被拒绝。当前树如原 Python 版一样在 `payload.c` 报差异，未改动源码或固定摘要。
- 窗口层级旧夹具尝试创建私有桌面，系统拒绝。该夹具和现行超时未修改，后续验证排除这两项。
- 剩余 Python 12 个、PowerShell 14 个。S2 其余测试适配器、S3 构建与治理、S4 包工具尚待迁移。

## S2 命令行矩阵和依赖检查

- 命令行矩阵改用 CMake，保留空参数、含空格参数、退出码诊断和重命名主题的附件策略对照。CTest 与 `O:/winnt` 发布版均通过。
- 进程库与样式库的源文件和归档审查共用 CMake 实现。原自测保留，两架构各实际检查 4 个进程归档和 36 个样式归档。打包构建已切换到新命令。
- 本批完成后，剩余 Python 9 个、PowerShell 14 个。无产品源码或发布件改动。

## S2 Demo 和 Delphi MDI 检查

- Demo 的 CTest 与包测试改用同一 CMake 入口。真实 x64 demo 通过，真实 DLL 被拒绝。保留 PE 子系统、导出、延迟导入、系统依赖和源码边界检查。
- Delphi MDI 的入口改用 CMake。在 x86 和 x64 兼容 DLL 上验证符号和基址提取，缺失夹具均在启动前被拒绝。完整测试使用私有桌面，本次未运行。
- 剩余 Python 8 个、PowerShell 13 个。

## S2 窗口层级与虚拟打印

- 窗口层级用例复用 Win16 主题夹具，并用正式 DLL 名称查询公有导出。双位宽夹具编译成功，CTest 保留两项。用临时替身验证双侧成功、双侧 77、单侧失败。未运行实际私有桌面。
- 虚拟打印需保留独立入口的退出 77，以及有界等待输出、pdfinfo 检查和临时目录清理。CMake 3.25 无法原样返回 77，CMD 需重新解释操作参数，故使用 Node.js 标准库。替身验证两种位宽、两种编码、缺少 pdfinfo 和环境跳过，临时目录已清理。未实际创建私有桌面或执行打印。
- 剩余 Python 6 个、PowerShell 13 个。

## 治理和来源验证

- GitHub 治理工作流的三个步骤使用 CMD。构建和 CI 共用 Node.js 的来源、治理验证。两项需要遍历和变异嵌套结构，并按指定原因断言失败；来源研究还读取 Git 二进制对象。使用标准库实现以保留这些语义，两个入口均无需安装 npm 包。
- 来源验证重放 23 个来源拒绝案例、LF 专项和 9 个第三方拒绝案例。大小写冲突负例从现行资源目的路径构造，防止以其他错误掩盖未命中的负例。另用可选只读研究入口对比已存在的固定来源提交，124 项树、对象、长度和摘要一致，构建仍不依赖该目录。
- 治理检查重放 13 个负例，并验证具体拒绝原因。迁移后剩余 Python 5 个、PowerShell 12 个。

## CLI 回滚和输入输出

- CLI 失败矩阵改用 Node.js。测试需同时发送带引号、尾部反斜杠、空字符串和 Unicode 的参数，并保持标准输入、两个输出流及退出码。CMD 会重新解释元字符，CMake 3.25 的命令参数汇集会丢掉空参数。进程库仍由既有 C 夹具用原生快照查询，避免依赖当前会话无法运行的 tasklist。
- 双位宽夹具重新编译。发布版实际通过两套主题的 6 项回滚检查和 4 项双位宽输入输出检查，CTest `launch/cli-failures` 亦通过。临时包未部署至发布位置。
- 剩余 Python 4 个、PowerShell 12 个。用户工作区的主题对话框测试修改未纳入本批。

## PE 与正式包校验

- 构建、打包、发布、包测试改用共用的 Node.js PE 读取器。Demo 的静态边界仍使用 CMake 和 objdump。正式包还需遍历版本与资源目录、解压 PNG、比较调色板像素和掩模；CMD 和 CMake 3.25 无等价的二进制及压缩数据处理接口。Windows 额外使用固定的 CMD 目录属性查询，继续拒绝重解析点。
- `O:/winnt` 的七件发布副本和本机双位宽构建的七件副本，均已与旧 Python 校验器逐字段对照。两个版本均给出相同的文件摘要、导入清单、24 个 PNG 及 13 个掩模验证结果。
- 在副本上分别验证了错误版本、混合构建、额外文件、目录联接及内嵌 PNG 损坏的拒绝路径。现行 Build-Core 双位宽增量执行通过，两个 `core/abi` 用例均通过。未执行发布写入。
- 剩余 Python 2 个、PowerShell 12 个。

## 启动等待契约

- CTest 用 CMake 预置两种位宽的候选 DLL 和 Win16 主题。等待测试需要 Win32 命名事件、进程句柄及共享控制台成员查询，交由编译后的原生夹具执行，包测试复用同一夹具。
- 从 `O:/winnt` 实测 x86/x64 控制台目标均等待释放并传回 42，GUI 目标仍运行时启动命令已返回 0。CTest 同样通过。失败日志、进程身份和原有超时保留，未创建私有桌面。
- 剩余 Python 1 个、PowerShell 12 个。

## 主题对话框策略

- 独立包的主题策略用例改用 Node.js 调度。原生 C17 夹具只编辑测试副本中的 Win32 资源，保留记录长度、标志和提交失败处理。调度保留原参数、超时、字节输出、多条结果绑定与临时目录清理。
- 以 `O:/winnt` 的七件发布版实际通过原已提交用例的双位宽文件、文件夹、打印和查找策略，涵盖客户区尺寸和 ANSI/Unicode 标记。未使用私有桌面。
- 已跟踪的 Python 脚本归零。用户的同路径未提交 Python 原稿保持原字节，留在本地作为未跟踪文件。

## S3 双位宽构建入口

- Node.js 负责参数、工具链发现、后台 PID 与结果汇总，每种架构的 CMake、Ninja、CTest 和 ABI 门禁继续由生成的 CMD 文件顺序执行。C17 引导程序在同一工作区编译后创建 Windows Job Object，为整个 CMD 进程树提供原子所有权与超时收尾。
- 双位宽前台和后台入口均通过构建及 ABI 测试。正、负非零配置退出均在构建前被拒绝，原来读取旧路径的退出码辅助脚本退役。超时替身验证了整个所属进程树退出并记录失败或无结论。
- 打包构建已调用新入口。剩余 PowerShell 10 个、已跟踪 Python 0 个。当前阶段未替换正式发布件。
- 公共库矩阵已迁移到 Node.js 调度和 C17 Job 管理。原入口与新入口在沙箱中都遇到无效句柄异常。沙箱外新入口的 13 项原生测试全部通过，覆盖双位宽、自定义路径和参数。未创建或切换私有桌面。

## S4 打包、发布和包回归

| 原入口 | 处置 |
| --- | --- |
| `Build-Package.ps1` | Node.js 管理干净快照、后台结果、哈希、来源追踪，现有 CMD、CMake、Ninja 与 ccache 负责构建和门禁。逐行处理 Ninja 依赖输出以限制内存开销。 |
| `Publish-Package.ps1` | Node.js 核对候选、两处目标、退役文件归属及回滚。C17 使用同卷无覆盖移动。 |
| `Test-Package.ps1` | Node.js 管理参数、计划、预算、夹具、日志和结果。C17 Job 管理原生进程树和超时。 |
| `Select-PackageCases.ps1`、`package_case_selection.ps1` | 计划选择、发布范围检查、按原因跳过及对应自测迁入同一模块。 |
| `Set-PackageProgress.ps1`、`package_progress_lock.ps1` | 用 Win32 文件共享状态保留锁冲突与其他 I/O 失败的区分。Node.js 写入 JSON，自测使用原生锁。 |
| `Test-GlobalHeadless.ps1`、`Test-GlobalElevated.ps1` | 合并为 `test_global.js`，复用原生管理员令牌检查与进程超时，保留中等完整性和 ETW 对照。 |

CMake 与 CMD 继续承担工具链执行和静态门禁。上述调度需保留 Windows 原始参数、
后台进程所有权、结构化进度、二进制哈希和无覆盖回滚。Node.js 调度只使用标准库，
真正依赖 Win32 的条件保留在 C17 测试工具中。

标准 1,647 项和完整 1,653 项逐项对照了旧入口的顺序、命令、参数、标记与预算。
仅计划和进度两个自测的启动方式随迁移改变。用同一候选执行调度入口下的
双宽 ABI、双宽进程生命周期、演示静态边界、启动等待契约及两项工具自测，8 项通过。
另验证空参数、引号、反斜杠、Unicode、精确环境跳过、超时和缺少标记。
管理员入口均实测非管理员退出 77。完整集成和管理员私有桌面路径本次未执行。
发布事务在独立目录上验证成功、冲突拒绝和中途失败回滚。

### 保留的 JavaScript

这些文件均使用 Node.js 标准库。模块与调用它的入口共用进程及数据契约。

| 文件 | 保留理由 |
| --- | --- |
| `tests/lib-win32/verify_matrix.js` | 保留矩阵逐例参数、超时、状态和日志。 |
| `tests/ntw16s-dll/virtual_print.js` | 有界等待文件与 PDF 检查，并返回退出 77。 |
| `tests/run16s-exe/cli_failures.js` | 保留空参数、Unicode、原始参数尾串和双输出流。 |
| `tests/run16s-exe/theme_dialog_policy.js` | 复用原生资源夹具，编排多个策略、进程与输出。 |
| `tests/tooling/package_case_selection.js` | 覆盖真实选择器及精确跳过条件。 |
| `tests/tooling/package_progress_lock.js` | 覆盖真实写入接口与原生共享锁。 |
| `tests/tooling/test_runner.js` | 对驱动实测参数、退出码、环境和时限。 |
| `tools/build_core.js` | 后台启动、工具链解析、结果回执。构建步骤由 CMD 执行。 |
| `tools/build_package.js` | 双宽干净快照、来源哈希、依赖流和候选身份。 |
| `tools/check_core_binary.js` | 双宽 PE、导入、导出及版本资源核对。 |
| `tools/check_package.js` | 七件目录、资源、构建身份和摘要核对。 |
| `tools/package_cases.js` | 将同一清单装入实际路径，供预览与回归共用。 |
| `tools/package_fixtures.js` | 在有所有权的临时目录内准备和核对选定夹具。 |
| `tools/package_plan.js` | 同一规则校验用例规划、发布覆盖与精确跳过。 |
| `tools/package_progress.js` | 为原生共享锁接口统一编码 JSON 和处理退出码。 |
| `tools/package_publication.js` | 两处发布的分阶段部署、摘要与回滚。 |
| `tools/package_worker.js` | 打包、发布、回归共用后台工作目录和结果。 |
| `tools/pe_image.js` | 共用 PE 和嵌入图像二进制读取。 |
| `tools/publish_package.js` | 验证证据、候选身份、发布位置和模式。 |
| `tools/run_test.js` | CTest 子进程的原生参数、输出与退出值传递。 |
| `tools/test_global.js` | 共用管理员令牌边界、两宽检查与 ETW 结果。 |
| `tools/test_package.js` | 并行调度、进程树边界和七件前后摘要。 |
| `tools/verify_governance.js` | 保留结构化治理规则及预期拒绝原因。 |
| `tools/verify_source_manifest.js` | 处理 Git 二进制对象、来源回执及精确负例。 |
| `tools/windows_paths.js` | 共用路径祖先类型和 Windows 重解析点检查。 |

### 收口记录

- 最终干净快照完成 x86/x64 MinGW、Ninja、ccache 构建和 ABI 门禁。原生经典主题门禁、过程与样式归档边界、来源和治理检查均通过。依赖追踪分别确认 1,354 和 1,508 项输入。前次沙箱触发的绘制断言及旧调度的 Ninja 输出缓冲上限均有实际对照。
- 最终同批候选通过七件身份、文件来源及发布退役路径预检，同一冻结树下 8 项非私有桌面回归通过。完整包计划和管理员私有桌面测试保留，未计入通过项。上游对照在当前树仍报告任务前已有的 `payload.c` 差异。
- 四份主题与现行发布逐字节一致。三个 PE 的加载字节在排除 COFF 时间戳及符号索引、PE 校验和、导出目录时间戳后与现行发布一致。两处现行七件均与 T38 发布清单一致。
- Git 跟踪的 Python 由 27 个减至 0，PowerShell 由 15 个减至 0。现行脚本余 13 个独立 CMake 脚本及 25 个 JavaScript 文件，CI 使用 CMD。本地 Python 草稿和三个附加主题目录保留。正式安装不作替换。
- 本轮约 844 MB 临时干净树、候选和探针已清理。保留稳定 `build/.ninja`、`build/.ccache` 及其他任务的文件。
