# A 模块实际测试记录

更新：2026-12-02。原 A 分支 0267a30 中本文件标注“未执行”；本次在本地 dev 完成实际构建与 A/B 联合验证后更新。详细命令、故障和实验材料见 AB_integration_report.md。

## 本次实际环境

Windows x64，Visual Studio 2022/MSVC 19.38.33145，CMake，C++17；Qt6 开发套件未找到，测试运行标准 C++/CTest 入口。Debug 与 Release 结果分别记录在联合报告。

## 测试与结果

| 套件 | 验证内容 | 结果 |
|---|---|---|
| test_union_find | 初始化、重复合并、按大小、路径压缩、非法索引、内部/外部查根计数、真实事件与截断 | 通过 |
| test_min_heap | 空堆、重复优先级、比较器、随机对照、观察回调、容量 | 通过 |
| test_generation | 多尺寸/种子、Perfect Maze、复现、比较、JSON、布局、无效输入、取消、追踪、难度和直接入口 | 通过 |
| test_search / test_mechanics / test_benchmark | A 的共享类型、模型、堆与生成接口变更后，B 的全部回归 | 通过 |
| test_integration | 真实生成接五算法、最大尺寸 SharedWeights、难度选样、完整机制工作流、实际文件往返、两个示例、真实生成实验 | 通过 |

## 示例文件的实际验证

`data/demo_perfect.maze.json` 与 `data/demo_mechanics.maze.json` 均已通过真实 MazeIO 载入、B 的 validateSolvable 以及五个搜索选项，成功路径均逐动作验证。

## 修复记录

- 原 SharedWeights 测试实际失败：Prim 从反向看边时权重不同，且边 ID/平局不统一。改为共享唯一边权输入后，多尺寸多种子（含 60×60）通过。
- 原 UF 生成统计漏计 unite 内部查根。现在统一为真实操作数，更新对应计数/事件测试。
- 原生成计时从枚举/排序或堆准备之后才开始；已将必要准备纳入核心时间，并关闭未连接的观察回调。
- 按方案允许起终点重合；修正原测试的相反断言，另验证 1×1 的取消/超时。
- 非 Custom 的难度选样统一为 10 个指定种子、距离排序和候选编号平局规则。
- 配置增加 enabled 开关；原模块测试显式启用机制。布局参数错误不再误标成完整状态无解。

## 复现

```powershell
.\tools\build_b.ps1 -Configuration Release -BuildDirectory .\build-integration
.\tools\build_b.ps1 -Configuration Debug -BuildDirectory .\build-integration
.\build-integration\Release\mazelab_benchmark.exe .\docs\experiments\AB_release all
python .\tools\verify_benchmark.py .\docs\experiments\AB_release
```

联合实验生成了真实的 generation_raw.csv（300 条）和搜索 raw（1250 条）。具体计时和硬件未知项以 experiment_meta.json 为准，不以单机耗时证明通用性能排名。

Qt 包装、GUI 和部署未执行，不包含在上述通过范围内。
