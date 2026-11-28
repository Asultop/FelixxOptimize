# Felixx Optimize

Windows x64 的 C++17 桌面优化工具。图形程序使用 EUI-NEO，同一套配置同时用于图形界面和 CLI。设置详情、取值和数据访问由 [AsulRegistryManager](https://github.com/Asultop/AsulRegistryManager) 提供。

## 从预览开始

```powershell
.\FelixxOptimize_CLI.exe --apply --dry-run --format json
.\FelixxOptimize_CLI.exe --profiles --format json
.\FelixxOptimize.exe --dry-run
```

预览返回每项的 `before` 和 `after`，`null` 表示未配置。GUI 的 `--dry-run` 会锁定写入按钮。普通模式先显示差异，点击“确认应用”才写入，通常需要管理员权限。设置在预览后发生变化时，请重新预览。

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

## 注册表树

打开“注册表树”页，或运行 `FelixxOptimize.exe --viewer --dry-run`。展开 HKLM 可查看目录内的优化策略和 IFEO 程序项。选择值后，右侧显示完整路径、当前值和可选目标值。

点击“重新扫描”刷新已有程序。输入 `.exe` 文件名并点击“添加程序项”，可预览 `程序名\PerfOptions\CpuPriorityClass` 和 `IoPriority`。普通模式下选择目标值并点击“确认应用”后写入，选择“恢复未配置”可删除单个值。

```powershell
.\FelixxOptimize_CLI.exe --ifeo-scan --format json
.\FelixxOptimize_CLI.exe --ifeo-set 示例.exe IoPriority 1 --dry-run --format json
```
