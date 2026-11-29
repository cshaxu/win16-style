# M0 T36 S2 Vista 与 Windows 7 原版 Aero 读取

使用本机 7-Zip 22.01 将两张安装镜像中的 `sources/install.wim` 提取到临时目录，
从 WIM 索引 1 读取 `Windows/Resources/Themes/aero.theme` 和
`Windows/Resources/Themes/Aero/aero.msstyles`。提取过程使用普通文件读取，
原版主题样本不进入 Git 或正式安装包。

| 文件 | Vista x86 | Windows 7 SP1 x64 |
| --- | --- | --- |
| 本机镜像 | `mswinnt600_cn_iso_VISTA_32_LRMCFRE_CN_DVD.iso` | `mswinnt61_en_windows_7_home_premium_sp1_x64_dvd.iso` |
| 镜像 SHA-256 | `5cbaec38c6bb9585b9d3c80ec7ce592be742fbdd7fd78c9cde5b250ee8203a3f` | `c10a9da74a34e3ab57446cddd7a0f825d526da78d9796d442db5022c33e3cb7f` |
| aero.theme SHA-256 | `915ac95d45d3b8000609b8fbaecb9116e9bd95441863b736e5a55968180e1315` | `9569c8e3c546aceeb56ace1bdf10ddcc7f188dd1b8ebc9617e5f88213f402b2b` |
| aero.msstyles SHA-256 | `db5c0481ff922d307a93f7076c8bf577a62ddc023791c75904cd2bd322c49f70` | `6da5ef369e56d81ba737b65d69a3316d40096e52b1a1bedb87a90f5dbf6925e2` |

两份描述均指定 NormalSize / NormalColor。两份资源均标记为 v4，分别有 251 和
257 条 CMAP 名称。普通 `Window` 标题图来自 `IMAGE`，两个样本原图均为 66×58。
玻璃外框使用 `DWMWindow` 的 `STREAM` 图集和部件矩形，Vista 的图集为 1199×774，
Win7 为 1357×780。S3 使用图集来复现 Aero 外框，普通 Window 图像作为 Basic 路径依据。

Win7 的原版短记录包含非零的未用头字段。新读取入口仅对短记录兼容该字段，经典主题
仍走现有严格校验。公共只读视图接受数据资源模块，复用现有 VMAP、CMAP 和属性读取，
查询部件、状态、基类及全局属性，也能返回原始 PNG 资源和尺寸。
实包运行时接入留给 S3，避免在托盘把只有读取能力的样本显示成可应用主题。

双宽探针从两份原版描述读取变体，通过 Vista / Win7 的标题资源、基类继承、DWM
图集及边界检查，覆盖错误配色和缺失资源。双宽原版 Luna 九变体和 v4／描述单元回归
继续通过。S2 的读取器和探针未接入正式运行路径，正式七件沿用 T35。
