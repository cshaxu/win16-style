# M0 T36 S5 后续 v4 兼容矩阵与终审

用户批准执行 S5 并收口 T36。对原版 Aero 和 AeroLite，以 x86 和 x64 原生程序将 PE 映射为数据，调用公共读取器、外框模型和外框位图加载入口。下列两宽结果相同。

| 样本 | CMAP 类数 | Aero 标题 IMAGE ID | Aero / AeroLite 外框资源 | 正式启动路径 |
| --- | ---: | ---: | --- | --- |
| Windows 8 x64，6.2.9200 | 280 | 949 | 两者均为 ERROR_NOT_SUPPORTED | 未验证外框 |
| Windows RT 8.1，6.3.9600 | 279 | 955 | 两者均为 ERROR_NOT_SUPPORTED | 未验证外框 |
| Windows 10 x64，10.0.19041 系列 | 329 | 1212 | 两者均成功 | Aero 双宽 96 DPI 通过 |
| 本机 Windows 11 | 376 | 1661 | 两者均成功 | Aero 双宽 96 DPI 通过 |

所有样本均成功读取 NormalSize / NormalColor。四版 AeroLite 对 Window 标题指定 IMAGE 属性的查询均返回 ERROR_NOT_FOUND。RT 8.1 为 ARM 资源样本，本轮验证的是两种宿主读取该样本。Windows 8 和 RT 8.1 的 DWM 外框兼容性仍有缺口。

前三份主题分别来自本地镜像 mswinnt62_en_windows_8_x64_dvd_915440.iso、Surface RT 8.1 North America.iso、mswinnt100_en_windows10.iso 的安装映像。按 Windows/Resources/Themes 取原始数据，11 使用当前 Windows 目录。

| 来源 | aero.msstyles SHA-256 | aerolite.msstyles SHA-256 |
| --- | --- | --- |
| 8 | 3fd7755a137be5d5208b00a457640e7e916f7c1f787c5066545ac79100d21723 | af9eaa21b08f27847d972edcaf07767da4de2d2b4fb91f600a4b182b6e1a39b6 |
| RT 8.1 | 22fbe57346a6d0374129a63abb673cb455a3fdf6babc26a5707980a6665b3f27 | 022f5c707b759520a1ab947071b8279b0d1a093d5ce7d6cce33a209e22de37ac |
| 10 | 33ec7c8693e1d073cf659b9bcf013956b045af7e620f581e4ce03356e127331f | 54445537b74f1fa332808b997e71e4d6db567061f072eb75aed636f702c68df4 |

Win10、Win11 的原版描述和位图由已发布的 run16s 及同批 DLL 副本加载。aero-frame-target 的 modern 用例在 96 DPI 四次均通过，含标题按钮命中、最大化、还原和撤除。实测左边框 8 像素，按钮组右侧留白 6 像素。此处覆盖普通 Win32 窗口。

## T36 退出证据

- [S1](M0-T36-S1-luna-v3-baseline.md) 的 Luna 三配色已人工验收。本轮双宽各重跑九个字号／配色组合和负例。
- [S2](M0-T36-S2-aero-v4-readback.md) 的 Vista 与 Win7 原版样本本轮双宽分别重跑主题读取、12 个图集部件及 96 DPI 合成。
- [S3](M0-T36-S3-aero-atlas.md) 静态外框与 [S4](M0-T36-S4-aero-glass.md) 实时玻璃已通过用户验收。Win16、Win2K 沿用 S4 的双宽构建与 13 项聚焦实包回归。
- S5 只交付兼容范围审计。发布基线为 29b1ebb3。仓库 assets、O:/winnt 与该发布提交的七件 SHA-256 逐项一致。S5 和 T36 按上述覆盖面收口。
