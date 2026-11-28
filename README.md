# Felixx Optimize

Windows x64 的 C++17 桌面优化工具。图形程序使用 EUI-NEO，同一套配置同时用于图形界面和 CLI。设置详情、取值和数据访问由 [AsulRegistryManager](https://github.com/Asultop/AsulRegistryManager) 提供。

## 从预览开始

```powershell
.\FelixxOptimize_CLI.exe --apply --dry-run --format json
.\FelixxOptimize_CLI.exe --profiles --format json
.\FelixxOptimize.exe --dry-run
```

预览返回每项的 `before` 和 `after`，`null` 表示未配置。GUI 的 `--dry-run` 在核对窗口中模拟确认。普通模式先显示差异，点击“确定”才写入，通常需要管理员权限。设置在预览后发生变化时，请重新预览。

## 模板与开关

| 模板名 | 适用场景与取舍 |
|---|---|
| `recommended` | 单机日用。更新仅通过 HTTP 下载，存储感知始终保留下载目录，关闭 Edge 登录预加载。多设备网络可能更适合局域网对等下载。 |
| `AsulGaming` | 无需游戏剪辑的 Windows 10 桌面用户可禁止录制。 |
| `AsulDelivery` | 单机带宽与磁盘预算，关闭对等下载，更新缓存设为 5 GB、3 天。 |
| `AsulStorage` | 空间不足时清理未使用的临时文件，保护下载目录。存储感知的其他规则沿用本机配置。 |
| `AsulBrowser` | 去掉 Edge 登录预加载及窗口关闭后的后台运行。可能影响后台扩展和通知。 |

在管理员终端运行以下命令会**实际应用**推荐模板。

```powershell
.\FelixxOptimize_CLI.exe --apply
```

所有 CLI 命令支持 `--format json`。下面的示例仅查询或预览。

```powershell
.\FelixxOptimize_CLI.exe --list --option-flag gaming,browser --format json
.\FelixxOptimize_CLI.exe --get edge.startup
.\FelixxOptimize_CLI.exe --disable edge.background --dry-run
.\FelixxOptimize_CLI.exe --enable game.capture --dry-run
.\FelixxOptimize_CLI.exe --set storage.cadence 7 --dry-run
.\FelixxOptimize_CLI.exe --reset edge.startup --dry-run
.\FelixxOptimize_CLI.exe --apply AsulDelivery --dry-run
```

`--reset` 删除指定策略值，使该项回到未配置。要保留已有的自定义值，请先保存 JSON 预览。CLI 失败返回非零退出码和错误详情。受域或 MDM 管理的设备应以管理员分配的策略为准。

## 构建与测试

使用 Visual Studio 2022 的 C++ 桌面开发工具、CMake 3.24+ 和 Git，在仓库根目录运行：

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\Release\FelixxOptimize_CLI.exe --apply --dry-run --format json
.\build\src\gui\Release\FelixxOptimize.exe --dry-run
```

首次配置获取固定提交的注册表 SDK 和经过 SHA-256 校验的 EUI-NEO v0.6.5 Windows x64 Release SDK。GUI 使用 Windows 字体。仅构建 CLI 时在配置命令中增加 `-DFELIXX_GUI=OFF`。

离线构建可先解压官方 SDK，再指定两个本地目录。

```powershell
cmake -S . -B build -A x64 -DFETCHCONTENT_SOURCE_DIR_REGISTRY=C:/src/AsulRegistryManager -DCMAKE_PREFIX_PATH=C:/sdk/EuiNeo
```

每个 Asul 包都是独立 CMake 库。测试枚举全部模板，对比 JSON 中声明的操作和实际规划的改动，并核对默认模板。所有测试中的 CLI 写入命令都带 `--dry-run`。注册表 SDK 的写入分支另有可注入的内存后端测试。

目录选项与取舍参考 [BoosterX 的游戏录制说明](https://wiki.boosterx.org/en/settings/basic/game-bar/)、[传递优化说明](https://wiki.boosterx.org/en/settings/basic/delivery-optimization/) 和 [Edge 后台模式说明](https://wiki.boosterx.org/en/settings/basic/edge-background-mode/)。各策略有单独的微软文档链接，见 `--get ID --format json` 的 `source` 字段。

## 优化与应用

在「优化」页的第二列选择分类。带子分类的页面可在列表上方进一步筛选，例如「基础 → 输入与界面」。搜索支持显示名称、内部名称、简短说明、子分类和 NVIDIA 设置 ID。切换左侧分类时会清空搜索和子分类条件。开关、下拉框和数值输入框直接显示本机配置，修改后显示购物车内的待应用值。点击名称或说明可查看完整说明、功能及读取错误。点击「重新读取」更新当前值。自定义整数支持十进制和 `0x` 十六进制。选择模式即加入购物车，同一选项再次选择会替换原选择。「配置」中的推荐模板和单项策略也可以加入同一个购物车。

点击右上角「应用」打开独立的核对窗口。每条调整单独显示在圆角底框里，格式为「标题：原值 → 新值」。模板按具体策略展开。长列表底端有渐变遮罩，滑到底部后固定操作栏显示「确定」和「取消」，短列表直接显示按钮。取消会保留购物车。核对期间可继续在主窗口添加项目，新加的项目留给下一次应用。对已在核对窗口里的项目重新作出选择，需要重新核对。注册表部分按事务提交，服务、计划任务和电源方案发生错误时按相反顺序尝试恢复，并报告恢复失败的项目。

「应用」页扫描 64 位 HKLM 的 Image File Execution Options。支持重新扫描、按文件名添加程序以及从 PATH 解析图标。每行可以分别选择 CPU 和 I/O 的默认、低、中、高。低到高写入原始 DWORD 1、2、3，默认删除该字段，其他已有原始值可查看。程序读取的是策略值，实际调度结果由 Windows 决定。

```powershell
.\FelixxOptimize.exe --viewer --dry-run
.\FelixxOptimize_CLI.exe --catalog --format json
.\FelixxOptimize_CLI.exe --option "基础/HAGS" ON --dry-run --format json
.\FelixxOptimize_CLI.exe --ifeo-scan --format json
```

目录编译进程序，包括 BoosterX 2.4.2.4 导出的 328 份功能说明（含 115 项 NVIDIA、24 项清理和 2 项 BIOS）、740 条服务记录和 7 项 PRO 功能说明。可应用的注册表、服务、任务和电源模式使用本地 Windows 接口。服务项按导出的默认配置和系统限制提供操作，服务必须已安装。电源方案仅切换到已安装的对应方案。仅供预演的选项在核对时标明，当前清单含这类选项时仅接受模拟确认。无操作定义或依赖在线服务的条目显示来源说明。`--catalog` 的 `reason` 非空时，可据此判断执行范围。

维护者可以用 `python tools/import_catalog.py <boosterx_export目录> [CleanUp.json路径]` 更新编译用目录。省略第二个参数时，生成器会读取导出目录旁 `_rea/extracted` 中同版本的清理资源并校验 SHA-256。生成器仅读取说明和结构化数据，构建与运行使用仓库内的目录文件。

NVIDIA 项通过固定版本的 NVIDIA NVAPI SDK 读取驱动基础配置文件。无驱动、驱动不公开该项或类型不兼容时，界面会显示读取状态。NVIDIA 自定义输入使用原始整数值，包括浮点设置的位表示。清理页的 21 个文件处理器在详情中列出原始目录、匹配规则及已声明的限制；其余 3 个处理器只提供类型。清理和固件选项支持预演。

```powershell
.\FelixxOptimize_CLI.exe --option "占位/KeyboardDataQueueSize" VALUE=0x64 --dry-run --format json
```

使用 `FelixxOptimize_CLI.exe --inspect "自定义/外观" --dry-run --format json` 可只读查询条目的本机状态。省略 ID 会检查整个目录。任务组允许跳过未安装的任务，预览中列明跳过的成员；整组缺失时无法应用。驱动未提供设置、服务未安装和读取权限不足分别显示具体原因。
## 电竞 FPS、电源与 Optimizer

桌面版的「电竞 FPS」提供 8 篇可离线阅读的操作指南，每篇附有适用设备、操作步骤、复测方法和官方原文。「优化」「应用」「配置」「电源」页顶部可跳到相应指南。游戏内专用选项由玩家在对应游戏中调整。

「优化 → Optimizer」收录 27 个 Windows 设置，支持按子分类、关键字筛选。控件读取本机状态；组合设置可同时覆盖多个值。选择后点击「应用」核对，再确认写入。设置映射与教程来源见 [来源和覆盖范围](docs/fps-optimizer.md)。

「电源」通过 AsulPowerSettingsAPI 列出本机已安装的计划。选择下拉项可浏览该计划，点击「设为活动计划」会把切换加入购物车。接电和电池分别支持最高处理器状态（百分比）、显示器关闭、睡眠及休眠超时（秒，0 表示永不）。设备缺少某项时显示读取结果。电源页的高级计划设置与 Windows 设置里的电源模式选择器是两个独立入口。

```powershell
.\FelixxOptimize.exe --dry-run
.\FelixxOptimize_CLI.exe --guides --format json
.\FelixxOptimize_CLI.exe --inspect Optimizer/EnableGamingMode --format json
.\FelixxOptimize_CLI.exe --option Optimizer/EnableGamingMode ON --dry-run --format json
.\FelixxOptimize_CLI.exe --power --format json
.\FelixxOptimize_CLI.exe --power inspect active --format json
.\FelixxOptimize_CLI.exe --power set active cpu-maximum AC 95 --dry-run --format json
.\FelixxOptimize_CLI.exe --power activate '{381b4222-f694-41f0-9685-ff5bb260df2e}' --dry-run --format json
```

`active` 可替换为 `--power` 输出的计划 ID。`--power inspect` 输出设置 ID、单位及 AC/DC 两个值。CLI 的 `set` 和 `activate` 在省略 `--dry-run` 时执行写入。
