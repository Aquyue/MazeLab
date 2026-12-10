# MazeLab 演示版测试结果

**Release CTest 13/13 组通过。** 2026-12-09 从本机演示源码重建后运行，共耗时 17.80 秒。覆盖生成、搜索、机关、基准导出、布局、四层集成、会话导出和 Qt GUI。GUI 检查使用 Qt 的 offscreen 平台。详见 [CTest 日志](tests/ctest-release.txt)和 [JUnit 结果](tests/ctest-release.xml)。

## Benchmark CSV

| 测项 | 原始数据 | 汇总 | 结果 |
| --- | --- | --- | --- |
| 单层求解 | [1,250 条](search/search_raw.csv) | [125 组](search/summary.csv) | 1,150 次 Success。两个预设无解场景共 100 次 NoPath。 |
| 单层生成 | [300 条](generation/generation_raw.csv) | [30 组](generation/summary.csv) | 300 次 Success。 |
| 四层求解 | [150 条](four-floor/search_raw.csv) | [15 组](four-floor/summary.csv) | 130 次 Success。30×30 每层的 Prim 机关图中，两种递归算法各有 10 次触发 512 层深度上限，原始行标记为 ResourceLimit。 |

单层数据使用项目自带 benchmark CLI 的 `all` 模式。四层补测复用同一 Release 构建的 `MazeWorkflow::generateFourFloors` 和 `BenchmarkRunner`，采用三张演示回归配置：Kruskal 12×12 每层（seed 42，无机关），Prim 12×12 和 30×30 每层（seed 20，有机关）。每组预热 1 次并正式计时 10 次。时间单位为 ns，均值和中位数按成功样本计算。四层数据的时间仅覆盖 C++ 求解。各组的 `experiment_meta.json` 保存配置和输入哈希，地图文件随数据放在 `inputs/`。项目校验器已独立复算统计值并检查输入哈希。[基准校验输出](tests/benchmark-verification.txt)

## Unreal 四层演示检查

2026-12-09 10:56（UTC+8）的现有 UE 5.7.4 Editor 实机日志记录 Algorithm View 冒烟测试 **PASS**，验证鼠标视角和四层回放。日志记录 3,217 个事件、145 步、总代价 163。对应地图与本次四层 benchmark 的 `four_floor_prim_12_seed20` 的文件 SHA-256 一致，A* 的步数与总代价也一致。本次核对沿用这份实机记录。 [UE 测试记录](tests/ue-algorithm-view.txt)
