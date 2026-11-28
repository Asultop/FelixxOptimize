#pragma once
#include <array>
namespace felixx {
struct Guide { const char *id, *title, *metric, *scope, *steps, *check, *source, *url; };
inline constexpr std::array<Guide,8> fpsGuides{{
  {"baseline", "记录帧时间基线", "帧时间", "Windows 游戏 · Intel PresentMon", "打开 PresentMon 并选择游戏进程。固定分辨率、画质和场景，记录一段可重复的回放。每次只改一项，再录一次。", "比较两次采集的平均 FPS 和帧时间曲线。相同平均帧率下，持续出现的长帧也值得单独检查。", "Intel · PresentMon", "https://game.intel.com/us/intel-presentmon/"},
  {"refresh", "检查比赛用显示器的刷新率", "刷新率", "Windows 10 / 11 · 多屏时先选游戏所在屏幕", "在设置 → 系统 → 显示 → 高级显示中选择目标显示器，再从列表选择所需刷新率。部分带星号的档位也会改变分辨率。", "返回高级显示，核对实际分辨率和 Hz。游戏渲染帧率可另用游戏计数器查看。", "Microsoft 支持 · 显示刷新率", "https://support.microsoft.com/en-us/windows/hardware/display-graphics/change-the-refresh-rate-on-your-monitor-in-windows"},
  {"windowed", "启用窗口化游戏优化", "帧延迟", "Windows 11 · DirectX 10/11 · 窗口或无边框模式", "打开设置 → 系统 → 显示 → 图形，进入默认图形设置，启用窗口化游戏优化，然后重启游戏。也可在单个应用的图形选项中调整。", "保持同一游戏、窗口模式和分辨率进行对比。兼容游戏可以使用更新的画面呈现方式。", "Microsoft 支持 · 窗口化游戏优化", "https://support.microsoft.com/en-us/windows/hardware/display-graphics/optimizations-for-windowed-games-in-windows-11"},
  {"reflex", "在游戏内开启 NVIDIA Reflex", "系统延迟", "支持 Reflex 的游戏和 GeForce 显卡", "在游戏的视频设置中找到 NVIDIA Reflex Low Latency 并选择 On。在相同场景对比；On + Boost 会增加功耗，可单独测试。", "优先查看游戏支持的延迟读数，记录测试时的 GPU 负载。平均 FPS 无法单独衡量点击到显示的延迟。", "NVIDIA GeForce · 系统延迟指南", "https://www.nvidia.com/en-us/geforce/guides/system-latency-optimization-guide/"},
  {"antilag", "在支持的游戏内开启 Anti-Lag 2", "输入延迟", "兼容的 AMD Radeon 硬件 · 游戏已集成 Anti-Lag 2", "在游戏的图形设置中查找 AMD Radeon Anti-Lag 2。用相同画质和帧率限制分别测试关闭与开启。", "在 GPU 负载较高的场景比较延迟。游戏须集成该功能，具体入口随游戏变化。", "AMD GPUOpen · Radeon Anti-Lag 2", "https://gpuopen.com/anti-lag-2/"},
  {"valorant", "在 VALORANT 中权衡垂直同步", "延迟与撕裂", "VALORANT · 视频设置", "进入设置 → 视频 → 图形质量，找到 VSync。在同一训练场路线分别测试开关，观察快速横移时的画面撕裂和操作响应。", "同时记录显示器刷新率与游戏帧率，将可接受的撕裂程度纳入选择。", "Riot Games · Refresh Rate and VSYNC", "https://support.riotgames.com/en-us/valorant/support-tools/refresh-rate-and-vsync"},
  {"power", "分别比较接电和电池的电源模式", "性能与续航", "Windows 11 · 提供电源模式选择的设备", "进入设置 → 系统 → 电源和电池 → 电源模式。在同一供电条件下比较平衡与最佳性能。若模式不可选，检查当前是否使用自定义电源计划。", "在固定游戏场景记录帧时间、温度和供电状态。本程序的电源页可查看计划及接电、电池的高级设置。", "Microsoft 支持 · Windows 电源模式", "https://support.microsoft.com/en-us/windows/experience/change-the-power-mode-for-your-windows-pc"},
  {"gpu-load", "用画质对比检查 GPU 瓶颈", "渲染时间", "有可重复场景和可调画质的 PC 游戏", "先记录原画质的帧率、GPU 负载和渲染延迟，再只降低分辨率或一项 GPU 特效，重跑同一场景。", "如果 GPU 原本接近满载且渲染时间随之下降，可继续逐项调节画质。保留原值以便复测。", "NVIDIA GeForce · 系统延迟指南", "https://www.nvidia.com/en-us/geforce/guides/system-latency-optimization-guide/"}
}};
}
