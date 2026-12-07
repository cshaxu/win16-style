# CMD 和 CMake 优先的工具审计

M0 T40 以 `dd6ca1ef` 为基线。S1 先迁移正式发布事务的无覆盖移动，
再审计其余工具。范围为基线 Git 跟踪的 25 个 JavaScript、13 个独立 CMake 脚本、
3 个 CMake 构建定义和治理工作流。包用例数据随入口核对；原生测试夹具和产品源码排除。

CMD 和 CMake 负责能直接表达的固定流程。只有在现有工具链无法等价且简洁地维持
可观察行为时保留 JavaScript。审计只合并或删除确有重复的职责，保留原生测试边界。

## S1 发布迁移与验证

发布的备份、部署和回滚使用同一个无覆盖移动入口。保留同卷预检、七件摘要、
退役文件身份、失败记录和对其他写入者的保护。使用 `build/t40-publish-check`
作为本次独占临时目录，验证后立即回收。

| 实测场景 | 完成判据 |
| --- | --- |
| 目标不存在 | 移动成功，源消失且目标字节原样保留。 |
| 目标已存在 | 非零退出，源和目标内容均保留。 |
| 两处更新及退役 | 两处七件内容匹配，退役文件保留在有记录的备份中。 |
| 中途失败 | 已完成替换和退役均逆序恢复，两处基线与竞争写入的文件按所有权保留。 |
| 发布预检 | 现行七件摘要与发布基线一致，预检不创建发布目录或重写产品。 |

其余工具逐项写明可迁移、合并或保留的依据。用实际构建/测试入口和用途核对，
无需为单个工具做产品发布。发布工具范围内的可运行验证必须通过。

## 基线工具逐项审计

本表的 JavaScript 处置只涉及当前工具。可内联的小模块在其调用方再次改动时处理。
独立入口、验证职责和原生夹具均保留，避免为了统一扩展名转写现行行为。

| 文件 | 调用方、可迁移边界与处置 |
| --- | --- |
| `tools/build_core.js` | 开发和整包构建。固定的配置、编译和测试已生成 CMD。编译器发现、后台 PID、计时和双宽结果汇总继续用 JS。 |
| `tools/build_package.js` | 干净候选。构建及静态门禁已经调用 CMD/CMake。复制和哈希可用 CMake，但仍需同步快照选择、Ninja 依赖记录和 JSON 证据，保留一个编排入口。 |
| `tools/check_core_binary.js` | 构建中的 ABI/PE 核对。保留共用二进制读取器，避免同时维护 objdump 文本解析。 |
| `tools/check_package.js` | 打包、回归、发布共用的七件验证。目录和哈希可用 CMake，PE、PNG 解压及像素断言继续用 JS。 |
| `tools/package_cases.js` | 包回归唯一生产调用者，读取两份 JSONL 和路径参数。可内联至 `test_package.js`，无需独立 CMD/CMake 进程。 |
| `tools/package_fixtures.js` | 包回归按选中用例准备夹具并逐项比对摘要。固定复制可用 CMake，组合条件与生成目录仍由选定计划驱动。保留。 |
| `tools/package_plan.js` | 发布、回归及选择器自测共用集合规则、结果覆盖与环境跳过识别。保留一个 JS 实现。 |
| `tools/package_progress.js` | 包回归和锁自测区分共享冲突及其他 I/O 错误。CMake 文件锁的语义与 Windows 文件共享模式不同。可并入 `package_worker.js`，保留原生退出码契约。 |
| `tools/package_publication.js` | 发布事务和夹具哈希。实际无覆盖移动下沉 CMake，账本、两处摘要核对和逆序回滚留 JS。 |
| `tools/package_worker.js` | 构建、回归和发布共用运行目录、结果及后台进程启动。CMD 的后台启动接口不足以直接返回相同的 PID、错误和记录。保留。 |
| `tools/pe_image.js` | 核心 ABI 和整包检查共用按偏移读取的 PE 解析器。CMD/CMake 无现成等价结构化接口。保留。 |
| `tools/publish_package.js` | 正式入口验证测试状态和包身份，再调用事务。保留 JS 对 JSON 证据、参数和既有包门禁的调用。 |
| `tools/run_test.js` | 构建计时和 CTest 共用。CMake 3.25 无法直接用脚本返回子进程任意退出码，CMD 转发任意参数会再做一层解释。保留。 |
| `tools/test_global.js` | 手工管理员入口。固定命令可以移至 CMD，令牌返回值、ETW 比较和原生测试状态仍需统一处理。保留。 |
| `tools/test_package.js` | 按权重并行调度、错误识别、进程树所有权及 JSON 记录。等待和复制可部分下沉，但模板替换不会减少现有协调复杂度。保留。 |
| `tools/verify_governance.js` | 构建及 CI 的文档和状态门禁。少量结构检查可用 CMake，其余跨文档规则及负例变异仍由 JS 管理。 |
| `tools/verify_source_manifest.js` | 干净构建和 CI 的来源门禁。哈希本身可用 CMake，Git 原始对象、大小写对照和负例保留分配给同一 JS 入口。 |
| `tools/windows_paths.js` | 构建和发布已经用 CMD 查询重解析点，JS 合并祖先路径检查与结果。保留。 |
| `tests/lib-win32/verify_matrix.js` | 手工公共库矩阵。固定用例可用 CMD 循环，现行流程需传递按例参数、关联 Job 和输出。保留。 |
| `tests/ntw16s-dll/virtual_print.js` | 手工打印及 PDF 输出检查。CMD 能返回 77，但有界等待、PDF 检查及临时文件回收需同一入口处理。保留。 |
| `tests/run16s-exe/cli_failures.js` | CTest 和整包使用。空参数、引号、Unicode、标准输入及两个输出流属于被测协议。保留。 |
| `tests/run16s-exe/theme_dialog_policy.js` | 整包调用原生资源夹具。固定启动可以迁移，多个策略与结果匹配和清理保留。 |
| `tests/tooling/package_case_selection.js` | 直接调用实际 JS 选择器验证规则。保留，避免为 CMD 另暴露自测接口。 |
| `tests/tooling/package_progress_lock.js` | 调用实际进度写入接口，协调现有原生夹具持锁和释放。保留同一接口自测。 |
| `tests/tooling/test_runner.js` | CTest 实测 JS 驱动的参数、环境和退出码。保留。 |

现有 CMake 职责均保留。根构建定义、公共库矩阵和可移植进程库构建各自面向不同入口。
`build_cache.cmake` 管理编译缓存，`check_boundaries.cmake` 核对源码和静态归档，
`verify_resource_identity.cmake` 核对原始资源，`boundary.cmake` 检查演示可执行文件，
`verify-upstream.cmake` 验证固定上游来源。七个用例入口 `painter_negative.cmake`、
`vcl_mdi_ref.cmake`、`cli.cmake`、`long_path.cmake`、`shell_handle.cmake`、
`wait_contract.cmake` 和 `window_band.cmake` 均负责独立断言。
`stage_win16_fixture.cmake` 已被多个用例共用。治理工作流使用 CMD 调用现有门禁。
两份 JSONL 是标准和额外集成用例清单，由同一个加载器消费。

原生工具复核保留两条边界。构建、矩阵和包测试共用的 `process_job.c` 用
`JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE` 处理子进程树，保留测试夹具源码及旧移动模式，
发布已移除该模式的调用。`tools/theme/classic_build.c` 和 `legacy_image.c` 负责
生成主题二进制资源及图像处理，构建由 CMake 驱动。按同一字节输出迁移这类生成器
需要独立证明，当前审计保留。

## 验证结果

Windows 本机使用 CMake 4.3.3，脚本兼容门槛为项目现有的 3.25。
`file(RENAME … NO_REPLACE)` 在带空格、中文及 CMD 元字符的路径上原样移动。
已存在目标返回 `NO_REPLACE`，源、目标内容均保留。两个独立 CMake 进程竞争同一目标时，
恰有一个成功，另一个进程的源文件未被移除。

通过正式的 `planPublication` 和 `publish` 在两个临时目标目录部署七件并退役已知旧文件，
核对部署摘要、退役备份与结果回执。随后分别制造预检后第二处文件变动，以及第二处
备份目标已存在。两次均在第一处已部署后触发失败，已写入和退役的文件全部恢复，
外部写入内容与冲突文件保持原字节，回执的回滚错误清单为空。发布临时目录未生成
`publish-move.exe`。

现行 `assets` 和 `O:/winnt` 七件均逐项匹配 T38 发布摘要。只读的生产发布计划返回空变更，
正式七件的独立副本通过 `check_package.js` 包门禁。用例选择器、CTest 驱动的 4 项自测、
治理 13 个负例及来源 23 个拒绝用例和 9 个第三方拒绝用例通过。本次未重编产品，
未执行实际发布写入、完整产品矩阵和管理员桌面测试。

P1 提交 `544b577a` 已核对实际远端。临时目录 `build/t40-publish-check` 已回收，
保留稳定编译缓存、用户的 Python 草稿和额外主题目录。
