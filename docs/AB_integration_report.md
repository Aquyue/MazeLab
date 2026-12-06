# A/B 核心整合与联合测试报告

日期：2026-12-02；整合位置：桌面 MazeLab 仓库的本地 `dev` 分支。

## 本次整合结果

基线：B 提交 f523d32 曾通过 PR #1 进入 main；A 分支 0267a30 包含该版本。Git 历史不存在两套重复的 B 代码，本次从 A 的代码建立 dev，完成实际接口、调用与测试整合。

推送前核对：origin/main 最新为 eb3a647（合并 PR #2，撤回原 B 合并）。本次 dev 保留完整 A/B 整合结果；查看本次交付应使用 dev 分支。

当前完整链路：

```text
GenerationService（Kruskal / Prim）
  → SpecialLayout（可选，统一 enabled 配置）
  → SearchService::validateSolvable（最多 20 次有据重试）
  → MazeIO 保存/载入
  → 五种搜索 / hint / PathUtils 逐动作验证
  → BenchmarkRunner 真实搜索、生成实验与 CSV
```

新增 `src/app/MazeWorkflow.h/.cpp` 是不依赖界面的应用服务。C 可以在工作线程调用它，读取拥有数据的 WorkflowResult，再展示或调用 B 搜索。生成层保持不依赖搜索。

## 实际发现和修复

1. 初次联合构建成功，但六个原测试中 test_generation 实际失败在 SharedWeights 的 identicalWalls 断言。原因是 Prim 的反向边与 Kruskal 不共享相同权重/边 ID，且原权重存在大量重复。
2. 两种算法统一按行枚举、mt19937 洗牌、唯一权重 1..E。SharedWeights 使用同一输入；Effect 按方案 XOR 派生实际种子。多尺寸、多种子、不同起点（含 60×60）确认同一唯一 MST。
3. 统一 UF 的内部查根计数和真实 FindStart 事件；生成计时包含边准备、排序、邻接和堆初始化。无回调时关闭观察载荷准备，实验不录制动画。
4. 难度改为 10 个指定候选种子、基础距离排序和最小候选编号平局；Normal 使用下中位数。返回选中编号、实际种子、筛选/总时间。
5. 按计划允许起终点重合，并确认 1×1 仍遵守取消和超时。旧测试的相反断言已更新为方案要求，其他异常测试保留。
6. MechanicsConfig.enabled 显式控制机制；默认启用后的数量为钥匙门/开关门/portal 各一组、陷阱两个。结构不足是 InvalidInput，只有 B 的完整状态 NoPath 才重试。
7. BenchmarkRunner 的 Generation 任务默认调用真实 A 服务，保留可选适配器用于受控测试。工具新增 generation/all 模式；Windows 参数采用宽字符入口，支持中文输出路径。
8. 内部 EventEmitter 使用 record，避免与 Qt emit 宏冲突；比较事件在一个任务内重新编号保持递增。Qt 分支尚未实机运行。

## 实际构建与验证

MSVC 19.38.33145 / Visual Studio 2022，C++17，Windows x64。Qt6 开发套件未找到，本次运行标准 C++/CTest 模式。

| 配置 | 结果 | 本次日志耗时 |
|---|---|---:|
| Release | 七个测试目标全部通过 | 0.62 秒 |
| Debug | 七个测试目标全部通过 | 1.44 秒 |

七个目标：test_union_find、test_min_heap、test_generation、test_search、test_mechanics、test_benchmark、test_integration。时间只记录本机这次日志，不用作性能正确性阈值。

新增集成测试覆盖：真实生成接全部五算法、合法路径重放；SharedWeights 1/2/10/30/60 方形网格与多种子；Effect 实际种子；难度选样；1×1 取消/超时；事件连续序号及截断；完整机制工作流、中文路径文件往返、手动移动一致性；布局输入错误、可解性资源限制/取消；A 的两张示例逐算法求解；无测试替身的真实生成实验及导出。

`data/demo_perfect.maze.json` 与 `data/demo_mechanics.maze.json` 都已通过真实 MazeIO、B 可解性检查和五算法路径验证。

## 真实联合实验

[数据说明](experiments/AB_release/README.md)。每组 1 次预热、10 次测量，预热不进入 raw。

| 任务 | 输入和算法 | 原始测量 | 汇总 | 结果 |
|---|---|---:|---:|---|
| 搜索 | 25 张固定地图 × 五算法 | 1250 | 125 | 1150 Success，100 个预期 NoPath |
| 生成 | 10/20/30 方形网格 × 种子 42..46 × Kruskal/Prim | 300 | 30 | 全部 Success |

25 张搜索图：原 B 的 12 张 fixtures 和 3 张人工网格，加 6 张 A 真生成地图、2 张完整机制工作流地图，以及 2 张 A 示例。相同 case 的各算法读取相同模型/初态；新增真生成输入已保存到 inputs 目录。100 个 NoPath 均来自原先的 disconnected/locked_key 两张固定无解测试图。

生成实验使用 Custom/SharedWeights，核心计时不含形态报告、文件 I/O、可解性求解或 GUI。下面是 seed=42 的本次真实均值；完整原始 ns、样本标准差和配置以 CSV/meta 为准。

| 尺寸 | 算法 | 接受边 | UF find/unite | Heap push/pop | 均值 ms |
|---|---|---:|---|---|---:|
| 10×10 | Kruskal | 99 | 280/140 | 0/0 | 0.029200 |
| 10×10 | Prim | 99 | 0/0 | 180/140 | 0.053450 |
| 20×20 | Kruskal | 399 | 1190/595 | 0/0 | 0.141600 |
| 20×20 | Prim | 399 | 0/0 | 760/595 | 0.282290 |
| 30×30 | Kruskal | 899 | 3160/1580 | 0/0 | 0.285290 |
| 30×30 | Prim | 899 | 0/0 | 1740/1580 | 0.508520 |

本次数据是单机固定输入的基线，不能证明一般速度排名；硬件未知字段填 unknown。空间指标沿用 B 公开的辅助容器估算公式，不作为进程峰值内存。

独立核验使用 Python csv/statistics/hashlib 重算全部分组成功/失败数、均值、中位数、样本标准差，并检查原始输入文件和固定地图的 SHA-256。联合两类数据及 B 的历史 750 条基线均已实际输出 PASS。

## 复现命令

在仓库根目录运行：

```powershell
.\tools\build_b.ps1 -Configuration Release -BuildDirectory .\build-integration
.\tools\build_b.ps1 -Configuration Debug -BuildDirectory .\build-integration
.\build-integration\Release\mazelab_benchmark.exe .\docs\experiments\AB_release all
python .\tools\verify_benchmark.py .\docs\experiments\AB_release
```

`build_b.ps1` 是保留的原脚本名，现构建整个 A/B 核心。通用 CMake/CTest 也能使用；运行包与 GUI 不在这些命令的交付范围内。

## 给 A/C 的接口注意事项

- A：采纳本次共享权重/统计/难度修复；启用布局需要设置 `mechanics.enabled=true`，对外入口用 StepSink。
- B：生成实验现有真实默认后端；完整状态搜索、转移和路径验证保持同一实现，原三组测试全部回归通过。
- C：复用 MazeWorkflow 和 StateTransition，UI 任务使用独立 RunControl；具体结构和结果字段见 [当前合同](interface_contract.md)。

Qt Test/QString 适配未在 Qt 环境实测；GUI、播放器、窗口线程调度、部署打包仍待 C 接入。这些没有被计入“七项核心测试全部通过”的范围。
