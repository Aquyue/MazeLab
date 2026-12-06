# B：搜索性能实验与分析

2026-12-02 更新：当前 A/B 真实生成与搜索已接通，新增联合实验见 [AB_integration_report.md](AB_integration_report.md)。下文保留最初 B 独立实现的 750 条历史基线；其中“尚未接入生成器”描述的是当时状态。

本报告使用本仓库真实 Release 运行结果，不代表 Qt GUI 或官方评测结果。

## 输入和复现

实验数据：`experiments/B_release/search_raw.csv`、`summary.csv`、`experiment_meta.json`。

15 个用例：search_cases 的 5 张图、mechanics_cases 的 7 张图、人工全连通 10×10/20×20/30×30 网格。后面三张图通过打开相邻格通道确定性构造，generator=Manual，不能称为 A 的随机生成结果。

每用例五算法，先预热 1 次，测量 10 次；共 750 条 raw、75 组汇总，650 Success、100 NoPath。断路和锁门用例的失败符合设计，失败耗时不混入成功均值。单算法无成功时均值/中位数/标准差留空。

从仓库根目录：

```powershell
.\tools\build_b.ps1 -Configuration Release
.\build\Release\mazelab_benchmark.exe .\docs\experiments\B_release
python .\tools\verify_benchmark.py
```

C++ 内保存整数 ns，统计为成功样本的算术平均数、中位数和分母 n−1 的样本标准差；少于两个成功样本时标准差为空。`steady_clock` 的计时从初始化辅助状态到路径恢复结束，不含输入结构检查、结果重放复核、导出、GUI 或动画。运行时不传事件回调，文件摘要在单次测量之外计算。

每次调用读取同一份地图、起终点、初态和机制，设置相同资源限制。原始 CSV 对路径、消息及中文按 UTF-8/标准双引号规则处理。源文件按原始字节计算 SHA-256；mazeHash 是 compact schema-v1 JSON（字段固定顺序，单元格/特殊格行优先）摘要。

## 结构指标与路径

下表取各组 runIndex=1；这些结构计数由真实操作累计，与计时噪声分开看。

| 用例 | 算法 | 步数 | 代价 | 发现状态 | 扩展状态 | 前沿峰值 | 递归深度 | 辅助空间估算 bytes |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| trap_detour | BfsIterative | 3 | 23 | 7 | 5 | 2 | N/A | 1016 |
| trap_detour | BfsRecursive | 3 | 23 | 7 | 5 | 2 | 4 | 1408 |
| trap_detour | DfsIterative | 3 | 23 | 4 | 3 | 4 | N/A | 1360 |
| trap_detour | DfsRecursive | 3 | 23 | 4 | 3 | 4 | 4 | 1552 |
| trap_detour | AStar | 5 | 5 | 7 | 5 | 2 | N/A | 1024 |
| combined | BfsIterative | 11 | 15 | 19 | 17 | 4 | N/A | 3480 |
| combined | BfsRecursive | 11 | 15 | 19 | 17 | 4 | 12 | 4736 |
| combined | DfsIterative | 11 | 15 | 12 | 11 | 12 | N/A | 5320 |
| combined | DfsRecursive | 11 | 15 | 12 | 11 | 12 | 12 | 5840 |
| combined | AStar | 11 | 15 | 19 | 17 | 3 | N/A | 3496 |
| manual_open_30 | BfsIterative | 58 | 58 | 900 | 899 | 30 | N/A | 131576 |
| manual_open_30 | BfsRecursive | 58 | 58 | 900 | 899 | 30 | 59 | 153656 |
| manual_open_30 | DfsIterative | 58 | 58 | 59 | 58 | 59 | N/A | 23160 |
| manual_open_30 | DfsRecursive | 58 | 58 | 59 | 58 | 59 | 59 | 25768 |
| manual_open_30 | AStar | 58 | 58 | 115 | 58 | 57 | N/A | 25352 |

陷阱用例展示优化目标的差异：BFS 的 3 步短路代价 23；A* 的 5 步绕路代价 5。DFS 在该图按固定方向碰巧先走短路，但没有最少步数或最小代价保证。

全连通网格上 A* 的 Manhattan 与固定平局顺序使扩展集中在目标方向；DFS 也会因邻居顺序很快找到一条路线。这是特定输入上的现象，不能推断 DFS 通常更好。递归与非递归 DFS 的路径和访问顺序相同，空间估算因调用帧与 vector 容量不同而不同。

## 一组真实时间

下面仅报告 30×30 人工网格的本次成功样本（ms）；完整原始 ns 与其他地图见 CSV。

| 算法 | 均值 ms | 中位数 ms | 样本标准差 ms |
|---|---:|---:|---:|
| AStar | 0.054250 | 0.052850 | 0.003446 |
| BfsIterative | 0.709080 | 0.713500 | 0.018445 |
| BfsRecursive | 0.802940 | 0.759350 | 0.112453 |
| DfsIterative | 0.049220 | 0.045900 | 0.017320 |
| DfsRecursive | 0.044750 | 0.037600 | 0.015222 |

## 复杂度、空间和限制

基础顶点/边 V/E 与扩展状态/转移 S/T 要分开；状态上界 `V×2^(k+s)`。BFS/DFS 平均哈希查找下 O(S+T)，A* 懒删除堆保守为 `O((S+T)log(S+T))`。详细估算公式见 search_design.md；estimatedAuxBytes 不是进程峰值内存，不包含输入、输出路径、事件缓存和 GUI。

这是单台机器、较小地图、固定方向、短时间调用的基线，受分配器、调度、缓存和系统后台任务影响；不能据此证明一般速度排名。CPU/内存硬件字段填 unknown。递归有明确深度保护，长走廊可正常返回 ResourceLimit，不将其记作 NoPath。

生成实验已经提供强类型适配入口，但没有 A 的真实 GenerationService，因此本报告没有 generation_raw.csv，也没有 Kruskal/Prim 性能结论。Qt 套件未找到，本次数据来自标准 C++ 独立核心；Qt 适配和 GUI 集成仍需接入后再测。
