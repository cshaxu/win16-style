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
