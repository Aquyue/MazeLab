# MazeLab B 接入合同 v0.1

日期：2026-12-01。依据项目方案第 4 节。当前仓库起初只有方案与 README，没有 A/C 的冻结头文件；本文记录本次实现的共享接口种子，供 A/C 合并审查，并不表示其他成员已确认。

## 文件归属与当前边界

- B 的正式实现：`src/search/*`、`src/lab/BenchmarkRunner.*`，及 B 的三组测试、fixtures、设计和实验记录。
- 为单独编译 B，补入 A 维护位置的最小真实依赖：`common/Types.h`、`Maze.h/.cpp`、`generation/MinHeap.h`、`GenerationTypes.h`。
- 补入 C 维护位置的运行控制和事件种子：`common/RunControl.h`、`common/StepEvent.h`，以及核心库/测试的 CMake 入口和构建忽略规则。
- 共享模型只有这一套，统一使用 `mazelab` 命名空间；没有测试模型替代生产模型，也没有另一份坐标或机制规则。A/C 可以在原文件上扩展并更新本文。
- 没有实现 A 的生成服务、布局服务、JSON IO，也没有实现 C 的 GUI。`GenerationTypes.h` 只定义实验适配当前需要的生成类型，其余 A 类型仍由 A 补全。

## 共享模型与结构

`Position{row,col}`，墙位 Up=1/Right=2/Down=4/Left=8；固定方向 Up、Right、Down、Left。`Maze(rows,cols)` 默认全墙，起点 `(0,0)`、终点右下角，尺寸限制 1..60。

`cell(Position)` 返回只读 `Cell`（walls、optional special）；修改通道用 `openPassage`，测试/文件适配设置墙位用 `setWalls`，特殊格用 `setSpecial`。特殊格不能重复，后续可由 A 增加安全删除/替换接口并同步维护传送门索引。每个迷宫拥有自己的单元格和传送门索引，求解期间均只读，没有惰性写缓存。

`Maze::validateStructure()` 检查墙壁、边界、坐标和机制 ID/配对，不要求通道连通或无环；`validateBase()` 另检查 Perfect Maze。后续 MazeIO 应构造同一模型并调用结构检查。断路/带环的合法测试图可以进入搜索。

共享 `MinHeap<T,Less>`：`less(a,b)` 为 true 表示 a 先出堆；`push(T)`、返回 optional 的 `pop()`、返回只读指针的 `top()`、`size/empty/capacity`。空堆安全返回。`HeapChange<T>` 按值提供 Push/Swap/Pop 以及交换前条目与下标；回调不能重新进入或修改该堆。Pop 先把堆顶交换到末尾再删除，事件可以逐项重放。

## B 的调用入口

```cpp
#include "search/SearchService.h"
using namespace mazelab;
Maze maze(1,2);
maze.openPassage({0,0},{0,1});
RunControl control;
SolveConfig config;
config.algorithm=SolveAlgorithm::AStar;
auto result=SearchService::solve(maze,config,control);
```

五个枚举固定为 BfsIterative/BfsRecursive/DfsIterative/DfsRecursive/AStar。BFS 和 DFS 类实现 `IMazeSolver`，并公开两种版本的独立入口；AStarSolver 实现同一接口。

`SearchState` 包含 pos、keysMask、switchesMask，比较和哈希均包含三项；键/开关掩码只允许低四位。`Move.from` 是完整前态，`entered` 是实际进入格，`after` 是结算后的完整状态，另有 cost 和 teleported。

`SearchService::solve`、`validateSolvable`、`hint` 与方案逻辑签名一致，均返回拥有自身数据的结果。`StateTransition::initialState/tryMove/neighbors/isGoal` 供游戏与搜索共用。手动移动时只采纳成功返回的 Move，然后累加 1 步及 move.cost。不要另外修改迷宫上的钥匙或开关。

成功结果含完整状态链、动作与坐标。传送时坐标含入口和落点，steps 仍只增加 1。`PathUtils::validate` 逐动作重放并检查所有状态、总代价、坐标与终点；允许从配置指定的玩家状态求解。失败结果不包含最终路径。`ValidationResult` 与 `HintResult` 都保留明确状态码，提示在已到终点时为 Success 且无 Move。

## 运行控制与事件

`RunControl` 默认产生进程内唯一 taskId；C 可覆盖它。取消使用共享 `atomic_bool`，调用 `control.cancel()`。started 在新对象创建时初始化；新任务应使用新对象，不要清除一个仍在运行任务的取消标记。搜索的超时包含输入检查的等待时间，核心 elapsedNs 不包含结构检查与路径复核。

默认限制：扩展状态 200000、递归深度 512、5000ms、1000000 普通事件。递归另有 512 层原生栈安全上限，即使调用方设置更大值也明确返回 ResourceLimit，不悄悄切换算法。迭代版不受递归上限影响。目标命中本身不算一次扩展。

事件使用 `StepKind + std::variant`，载荷只有值和稳定 ID，不引用容器内部地址。stateId 由有效完整状态编码，堆条目另有 insertionSequence。任务内序号从 0 递增。RunStarted/RunFinished 是生命周期事件，不占普通事件配额；因此事件总数最多为 maxTraceEvents+2。超额仅设置 metrics.traceTruncated，不改变搜索结果。

队列、栈、堆事件对应真实操作。DFS 成功返回也逐层出栈；Backtrack 专门标识未找到目标的返回。机制事件表示搜索采用的一条父转移，不是直接驱动 Game Mode 修改迷宫；Game Mode 应使用 Move。本次事件/控制是 C 的接口种子，C 应保留这些字段语义再扩展生成或播放字段。

## 实验服务

`BenchmarkConfig` 定义任务类型、地图/生成配置列表、算法、预热/测量次数、单次 RunLimits。搜索的各次调用共享同一用例快照和初态，计时无 StepSink。批次只共享取消标记，各次测量使用新的计时起点和相同限制，避免把整个批次的时长当作单次超时。

`BenchmarkRunner::run` 返回原始 samples、分组 summaries、输入摘要及实际配置。progress 同时报告预热与测量进度，warmup 字段区分二者；预热不保存到 raw。完成批次的 status=Success 表示调度完成，不能推断所有行可达，逐行状态与 successCount/failureCount 才是求解结果。

生成实验必须由 A 注入真实服务，未提供时返回 InvalidInput，不生成虚构结果：

```cpp
config.taskType=BenchmarkTask::Generation;
config.generationAdapter=[](const GenerateConfig& c,RunControl& r,StepSink sink) {
    return GenerationService::generateBase(c,r,std::move(sink));
};
```

适配输入强制 Custom/SharedWeights，不改变固定尺寸、起终点与种子；sink 为空。默认尺寸 10/20/30，种子 42..46。A 的服务返回真实核心耗时和指标，成功迷宫会检查 Perfect Maze。测试内的适配器仅验证调度合同，不是 Kruskal/Prim 验收证据。

导出提供 `std::filesystem::path` 入口，在找到 Qt6 Core 时还编译方案要求的 `QString` 重载。`ExportResult` 含 success、errorCode、message、paths。Qt 不可用时仍能独立验证 B 的全部标准 C++ 功能。

## 给 C 的构建接入

当前目标是 MazeCore、MazeLabServices、test_search、test_mechanics、test_benchmark 和 mazelab_benchmark。尚无 MazeLab GUI 应用目标。C 应把应用、其他成员源文件和测试添加进同一工程。

有 Qt6 Core/Test 时三个测试用 Qt Test 包装运行；没有 Qt 时执行相同测试函数并由 CTest 判定退出码。本机只验证了后者，Qt 适配分支尚未实机验证。测试配置需要 Python 3，将已提交的 JSON fixtures 转为构建目录内的 C++ 数据；这不是 A 的生产 MazeIO，待 A 到位后可替换测试载入适配。
