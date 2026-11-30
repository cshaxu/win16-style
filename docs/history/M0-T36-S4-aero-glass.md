# M0 T36 S4 Aero 实时玻璃

S3 用户验收及 S4 准入已推送并从实际远端核验，提交 `93248ca2`。

## P2 Windows 11 原生合成探测

`rg -n 'glass|blur|backdrop|DwmExtendFrame' src/lib-win32-style src/ntwshk-dll`
核对共享外框和已有宿主适配。`observed_frame.c` 在目标窗口保存并应用 DWM 非客户区
策略，共用位图绘制、标题命中和窗口恢复。`v4_atlas.c` 在解析后将原图边框的
alpha 合成在静态底色上。若实时画面可用，需给玻璃底层保留图集 alpha 和主题染色，
继续复用现有边框、按钮、标题和命中。原版 Vista 与 Win7 主题描述都有
`ColorizationColor`，Win7 样本另有 `Transparency=1`。

以两个自有 Win32 窗口在普通输入桌面采样。背景从 RGB(30,10,235) 改为
RGB(245,180,12)，分别读取标题区域和实色客户区。WTS 查询返回控制台协议 0。
前景探针实际取得焦点，测试完恢复此前前台。另用独立背景进程作对照。

| 试验 | 实际像素结论 |
| --- | --- |
| `DWMSBT_TRANSIENTWINDOW` 和局部 DWM 扩展，包括激活态 | API 返回成功，采样为固定灰色 `#D3D3D3`，客户区实色绘制保持可见。 |
| 全窗扩展对照 | 前方像素等于两个输入色，客户区也一起透出。证明背景能变化，未观测到模糊或客户区隔离。 |
| 旧 Accent 模糊和 Acrylic 模式 | 属性调用返回成功，画面为固定染色或黑色。 |
| Visual Layer 宿主背景笔刷 | 同一 Visual Layer 目标的实色笔刷对照绘出指定颜色。切换到宿主背景笔刷后，两个采样均为黑色。 |
| DXGI 单像素交叉核对 | 实色笔刷对照也读到黑色，故该采样结果不作验证依据。 |

微软说明 `DwmEnableBlurBehindWindow` 从 Windows 8 起不再产生原有模糊。
Desktop Acrylic 和宿主背景笔刷也依赖系统的合成条件。本轮实测只约束所测组合，
未确定宿主未产生模糊的具体原因。未改动产品渲染、目标文件及系统设置。
S3 实包继续作为技术基线，S4 未发布新包。

继续条件是在可用宿主上看到实际背景透过标题栏，黑白分界跨多个样点呈现过渡，
且客户区保持不透光。然后接入共享 v4 外框，验证移动、激活、撤销、双位宽和回退。

[微软旧版模糊说明](https://learn.microsoft.com/en-us/windows/win32/dwm/blur-ovw)
和[宿主背景笔刷](https://learn.microsoft.com/en-us/uwp/api/windows.ui.composition.compositor.createhostbackdropbrush)。

## P3 两代 Aero 的 Win32 实时玻璃

先用自有黑白窗口确认软件模糊能从实时窗口帧生成连续过渡。随后证实离屏
DWM 缩略图在双位宽均能跟随背景重绘和正确叠放有效窗口，正式路径采用后者。
仅将与四条玻璃区域相交的底层窗口内容合成在自有代理内，并借用系统桌面
窗口作为未覆盖的背景。按 DWM 坐标裁剪后缩小采样，进行两遍盒式模糊和主题染色。
在图集保留现有静态版本与透明版本，共用标题、按钮、内线、圆角和命中逻辑。
从原始描述读取 ColorizationColor，Transparency=0 使用静态版本。
测试不启用屏幕录制，不持久化背景像素。遇受保护背景或不可用场景回退静态外框。

正式启动路径在两处发行位置覆盖 Vista、Win7 双位宽 8 轮。
每轮验证黑白分界过渡、后方窗口重绘、移动与调整窗口大小、客户区颜色不变、
受保护自有背景时回退、解除保护后恢复和移除时代理从 1 个归零。
另外双位宽验证 Transparency=0 的副本从未创建代理。原版主题文件保持原字节。
干净双宽构建使用 Ninja 和 ccache，命中 3,430 次，未命中 168 次。
同包聚焦回归 13/13，无选中项跳过。

共享缓存计数含并行的先前候选。增量 x86 Vista 的首次解除保护实验读到旧帧，
发布探针在解除后要求自有背景重绘，两处复验均通过。正式 `O:/winnt` 对两代主题
双位宽执行四次合成激活消息对照，活动和非活动时标题染色均不同。

正常可见 Win32 窗口定时刷新，最大化、分层、RTL 和无重定向窗口保留静态外框。
实现使用四分之一规格采样，按当前定时约 75 ms 更新。现代宿主、多屏跨 DPI、
真实鼠标拖动及原版 DWM 像素级一致性仍待独立验证。S4 保持开放等待视觉验收。

[DWM 缩略图文档](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmregisterthumbnail)

## P4 远端和清理

P3 生产源码增加 416 行、删除 14 行，实窗夹具增加 129 行。现有窗口实例拥有背景代理，
主题解析继续拥有图集视图。远端 P3 `4f59621c` 的七件文件、两处发布和
2,276 项快照输入摘要已复核。两个临时干净构建、发布备份和探针已清理。

## P5 Win7 最大化玻璃与模糊强度

旧版对最大化一律停用实时玻璃。原版 Win7 Aero 的主题描述含 `Transparency=1`，
原版 Vista Aero 未声明该项。公共 v4 路径按该属性决定最大化时是否继续合成标题栏。
`Transparency=0` 与 `Composition=0` 均使用静态外框。未按主题名称分流。
最大化时只采样标题栏，普通窗口仍采样四边。

采样从四分之一改为二分之一，盒式模糊半径从三个采样单元减至两个。
同一自有黑白背景上，旧版 Win7 普通窗口的 10% 至 90% 过渡实测约 20–24 像素；
候选的普通和最大化标题栏均为 8 像素。原版截图用于视觉参考，未测得原 DWM 的精确模糊核。

同一干净快照完成 C17 MinGW GCC、Ninja 双宽构建、ABI 和七件包身份门禁。
独立 ccache 计数为 1,939 次命中、177 次未命中。两处正式包核对七件摘要后，
Vista 和 Win7 各验证 x86 与 x64，共 8 次实窗。另从正式包复制运行时，双宽确认
同时声明 `Transparency=1` 与 `Composition=0` 的样本保持实色且不创建代理。
实窗夹具在原构建快照后增加了有截止时间的消息循环，并独立重编了两个位宽。
两个原版 Aero 主题的文件摘要未变。
同摘要包的 13 项聚焦回归全部通过，无跳过。S4 保持开放，等待视觉验收。

[微软 Windows 7 Aero 说明](https://download.microsoft.com/download/8/6/2/862977E5-8D21-4A1C-8DC9-C2289244C14C/Creating%20Next-Generation%20User%20Experience%20with%20Windows%20Aero%2C%20WPF%20and%20Silverlight%20on%20Windows%20Embedded%20Standard%207.pdf)
和 [.theme 属性说明](https://learn.microsoft.com/en-us/windows/win32/Controls/themesfileformat-overview)。

## P6 远端复核与清理

实际远端 P5 `6358a11f` 的七件与两处发布一致。核对 2,279 项清单记录，
发布文档和实窗夹具修订按提交内容核对，其余输入与干净快照一致。
临时干净构建、发布备份和测试目录已清理。
