# 电竞 FPS 指南与 Optimizer 设置来源

## 教程依据

界面中的操作步骤使用中文重新编写，适用条件来自维护该功能的厂商。复测建议使用同一场景、分辨率及供电状态控制变量。这里没有将教程中的硬件特定测试成绩换算成通用的 FPS 增幅。

|指南|依据与适用条件|
|---|---|
|记录帧时间基线|在 Windows 上捕获游戏呈现数据。固定回放、分别采集调整前后结果是本项目的对比方法。[Intel PresentMon](https://game.intel.com/us/intel-presentmon/)|
|检查显示刷新率|在高级显示设置中选择目标屏幕与可用刷新率，部分档位会改变分辨率。[Microsoft 支持](https://support.microsoft.com/en-us/windows/hardware/display-graphics/change-the-refresh-rate-on-your-monitor-in-windows)|
|窗口化游戏优化|适用于 Windows 11 上以窗口或无边框运行的 DX10/11 游戏，调整后重启游戏。[Microsoft 支持](https://support.microsoft.com/en-us/windows/hardware/display-graphics/optimizations-for-windowed-games-in-windows-11)|
|Reflex 与 GPU 负载对比（两篇）|支持 Reflex 的游戏可在游戏内开启；降低 GPU 负载可用于判断当前场景的渲染延迟。[NVIDIA 系统延迟指南](https://www.nvidia.com/en-us/geforce/guides/system-latency-optimization-guide/)|
|Radeon Anti-Lag 2|需要游戏集成和兼容硬件，尤其针对 GPU 受限时的延迟。[AMD GPUOpen](https://gpuopen.com/anti-lag-2/)|
|VALORANT 垂直同步|对比显示刷新率、画面撕裂与响应，在游戏内调整 VSync。[Riot Games 支持](https://support.riotgames.com/en-us/valorant/support-tools/refresh-rate-and-vsync)|
|接电和电池电源模式|Windows 支持分别选择电源模式；自定义计划可能会限制模式选择。[Microsoft 支持](https://support.microsoft.com/en-us/windows/experience/change-the-power-mode-for-your-windows-pc)|

## Optimizer 的配置映射

对照 hellzerg/optimizer 的 `OptimizeHelper.cs` 建立 27 对操作映射，固定提交为 `475ff86ca13db27aef665eee6ac6614b4a5a6097`。设置标题、说明及 C++ 执行逻辑由 Felixx Optimize 提供。条目详情保留上游方法名与注册表目标，清除策略的操作映射为删除对应值。桌面、浏览器及输入偏好属于可选配置，各项的适用范围取决于 Windows 版本或对应软件。此范围覆盖设置页的注册表开关；上游独立的卸载器、清理器、网络工具、服务启停和安全组件管理未移植。[上游源码](https://github.com/hellzerg/optimizer/blob/475ff86ca13db27aef665eee6ac6614b4a5a6097/Optimizer/OptimizeHelper.cs) · [上游 GPL-3.0 许可证](https://github.com/hellzerg/optimizer/blob/475ff86ca13db27aef665eee6ac6614b4a5a6097/LICENSE)

游戏模式组合的 `HwSchMode` 与已有 HAGS 项指向同一个 DWORD。购物车合并一致值，冲突时中止核对；该组合仅作为手动选择提供。不同功能共用的系统目标按路径及值名进行大小写无关比较。

## 电源 SDK

固定使用 AsulPowerSettingsAPI 提交 `9080517a41dd6e57a10f98eb28704ac285c2742f` 的 SDK 库目标，读取计划名称、活动计划及各供电方式的值。Windows 应用程序使用接电和电池值索引写入目标计划；成功写入当前活动计划后重新加载该计划。测试仅调用只读接口与 dry-run 路径。[SDK 源码](https://github.com/AsulTop/AsulPowerSettingsAPI/tree/9080517a41dd6e57a10f98eb28704ac285c2742f)
