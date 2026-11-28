# BoosterX 2.4.2.4 优化目录复核

- 本次 REA 静态检查的输入为 BoosterX.exe，51,955,096 字节，SHA-256 为 `c1c17604c0331df5fc3a9fc5220b2db2bad11d1ff25f31c5faf7e2240808b0c2`，与旧导出的目标一致。Windows 文件版本为 2.4.2.4。
- REA 记录 `ev_f7b821ef9810c3fdf4505c4335fce30aa02047e739af9cd4211b7412eeda1698` 识别到 PE32、IL-only 和 43,433,780 字节的 CLI 资源区。托管元数据检查达到工具的表示预算，资源内容的复核取自上次解包留存的 JSON。本次没有运行 BoosterX。原程序界面的具体交互和运行时硬件枚举未验证。
- BasicSettingsTweaks.json 的 21 个 Name 均能与本项目基础条目对应。CustomSettingNames.json 的 115 个 HexSettingID 与目录逐项一致，GroupName 对应 7 个 NVIDIA 子分类。旧导出的中文子分类可覆盖 9 个主分类中的 311 条记录。选择用下拉框筛选这些子分类属于 Felixx Optimize 的界面设计。
- 留存的 BoosterX.Resources.Data.Json.CleanUp.json 的 SHA-256 为 `34e57dd26732700e90e67bb179f201029f3c4d89f5a417a6fb9e2307e130f4a1`。24 个条目中，21 项定义了 paths 和 searchPattern；例如 TempFiles 定义 3 个目录、1 天最短文件年龄和排除规则。其余 3 项为专用处理器，资源没有列出目标。生成器按内部名称关联定义，目录、筛选条件和运行前提只用于显示。

## IDA Pro 9.3 静态复核

使用 CLI 处理器打开同次留存的解包程序集。解包文件 SHA-256 为 `b55e67c60706102e2cd24855eae32ba456cdea2ede0a6461de213ef015f546cf`。下列地址为本次 IDA 数据库内的地址。未启动目标程序。

| 方法起点 | 调用位置 | 观察 |
| --- | --- | --- |
| 0x251C0 | 0x251EE、0x2520B、0x25282 | 同一方法包含打开子键、删除单值和按 RegistryValueKind 写值的调用。 |
| 0x24F40 | 0x24FA0、0x24FE2 | 打开指定注册表视图，另有删除单值分支。 |
| 0x73C20 | 0x73C78 | 查询实际的注册表值类型。 |

这些调用说明处理器具备的操作。每个具体选项使用的路径、值名、取值与模式另按选项资源核对。例如，RegistryTweaks.json 把 NtfsDisableLastAccessUpdate 的 ValueFormat 明确写成 HEX，OFF 和 ON 分别为 0x80000001 和 0x80000002。先前保存的 IL 调用索引中，MethodDef 行 3067 包含按路径查询计划任务及读取 Enabled 的调用。

Felixx Optimize 使用 Windows 事务注册表、任务计划和服务接口重建对应操作。计划任务在本机安装情况不同，核对时只对已安装成员生成有效改动，并在确认前重新检查快照。这是本项目的处理规则。本轮在本机使用只读探测及 dry-run 验证。
