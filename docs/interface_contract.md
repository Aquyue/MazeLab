# MazeLab A/B 接入合同 v0.2

> 2026-12-07 机关反馈更新：MechanismPayload 新增可选完整前后状态，供候选转移预览和最终路径机关回放；算法视觉区分不变。接口与回放控制约定见 [机关反馈说明](mechanism_feedback.md)。

> 2026-12-07 布局更新：SpecialLayout 现在构造有前置支路与必经关卡的布局，并支持共享 RunControl；MazeWorkflow 同时重试布局质量失败和完整求解 NoPath。GUI 已接入，本文末尾的早期环境记录属于 2026-12-02 快照。当前布局规则、测试范围和复现示例见 [机关布局说明](layout_progression.md)。

日期：2026-12-02。当前代码位于本地 `dev`，基于 A 分支 `0267a30`；它已经包含 B 的 `f523d32` 和 main 的 PR #1 合并。此次整合增加真实工作流、生成实验默认接入及联合测试，尚不包含 C 的 GUI。

## 归属与依赖

A 维护 `common/Types`、`Maze`、`MazeIO` 与 `generation/*`；B 维护 `search/*` 与 `lab/*`；共享的 StepEvent/RunControl 由 C 后续接入。新增 `app/MazeWorkflow` 是不依赖界面的 A/B 编排，可被 C 的工作线程直接调用。

所有模块统一使用 `mazelab` 命名空间，只有一份 Maze、Position、MinHeap 和机制转移。生成不反向依赖搜索；跨模块依赖在工作流层组织。MazeCore 包含模型、生成和搜索；MazeLabServices 包含实验和工作流。

## 共享模型与结果

`Position{row,col}`，墙位 Up=1/Right=2/Down=4/Left=8。方向顺序 Up、Right、Down、Left。Maze 尺寸 1..60，允许起终点重合，Cell 只读；使用 `openPassage/setWalls/setSpecial/removeSpecial` 修改模型。传送门索引随增删维护，求解时只读。

`validateStructure` 检查边界、双向墙、起终点和机制配对，允许有环、断路；`validateBase` 额外检查 Perfect Maze。`MazeIO` 提供文件路径与字符串 parse/serialize 入口，Qt 环境另有 QString 重载。无效文件明确报错，不静默修复。

生成返回 `GenerateResult`：status、可选 Maze、actualConfig、metrics、message；另有 selectedCandidateIndex、candidateCount、selectionElapsedNs、totalElapsedNs、traceTruncated。metrics.elapsedNs 是核心生成时间；候选筛选、形态报告、结构复核不混入该值。Effect 的实际边权种子在 actualConfig.seed 和 maze.seed 中记录；记录原始请求配置才能复现难度选样。

SearchState 的比较和哈希包含位置、keysMask、switchesMask。Move.from 是完整前态，entered 是实际相邻入口，after 是完整结算后态。成功路径包含初态、全部动作及有序坐标；传送坐标含入口与落点，操作仍计一步。PathUtils 逐动作重放验证机制、状态、总代价和终点。

## 推荐的完整调用

```cpp
#include "app/MazeWorkflow.h"
#include "search/SearchService.h"
using namespace mazelab;
WorkflowConfig config;
config.generation.difficulty=Difficulty::Custom;
config.mechanics.enabled=true;
RunControl generationRun;
auto generated=MazeWorkflow::generate(config,generationRun);
if(generated.status==GenerationStatus::Success) {
    SolveConfig solve;
    solve.algorithm=SolveAlgorithm::AStar;
    RunControl searchRun;
    auto path=SearchService::solve(*generated.maze,solve,searchRun);
}
```

工作流只生成一次基础墙图，之后使用 `selectedSeed + attempt*0x85EBCA6Bu`（uint32 溢出）布置机制，attempt=0..19。SpecialLayout::place 新增可选的第四参数 RunControl*（旧三参数调用继续可用）。每次布局先验证前置支路、区域和关卡必要性，再由 B 的无追踪 BFS 检查完整状态可解性。布局返回 LayoutUnsolvable 或完整求解返回 NoPath 时重试；InvalidInput/Cancelled/ResourceLimit/InternalError 立即返回。耗尽 20 次时返回 LayoutUnsolvable，并分别报告构造失败次数、实际 NoPath 次数和最后原因，不能把未执行求解的布局失败称作 NoPath。validationStatus 只记录最近一次真正执行的完整状态验证结果。结果保留基础生成结果、实际布局种子、尝试次数和验证状态，失败不提供最终地图。

禁用机制时保留基础地图，并做一次 B 可解性验证。工作流共享一次 RunControl 的取消与总超时；独立求解用新 RunControl，避免把已经耗去的工作流时间算到新搜索中。

## 本次统一的 A 接口

- `MechanicsConfig` 新增 `enabled=false`；默认数量 keyDoorPairs=1、switchGatePairs=1、portalPairs=1、traps=2、trapPenalty=4。**显式设置 enabled=true 才布局。** 启用后数量为 0 表示不放该类，不能自动减少数量。
- 特殊布局区分 InvalidInput、LayoutUnsolvable、Cancelled、ResourceLimit、InternalError 和 Success。成功表示结构、数量及新的拓扑质量检查通过；完整状态无解仍由工作流判断。validateLayout 保持通用的结构/数量语义，新增 validateProgression 仅用于新布局质量验证，不改变 Maze/MazeIO 对旧地图的接受规则。
- `IMazeGenerator/KruskalGenerator/PrimGenerator` 暴露 `(config,control,StepSink)` 调用；保留 EventEmitter 内部重载供原模块测试。内部事件方法使用 record，避免与 Qt 的 emit 宏冲突。
- UF findCount 包含 unite 内部的两次实际查根，FindStart 也是实际事件；统计含义与真实操作一致。
- SharedWeights 使用同一份唯一边权和稳定边 ID；Effect 使用计划约定的两组 XOR 种子。比较默认 Custom，actualConfig 中分别记录实际种子。

## B 的服务与实验

SearchService::solve/validateSolvable/hint 与方案签名一致。游戏移动直接调用 StateTransition::tryMove；不要在 GUI 重新判断门、开关或传送，也不要修改 Maze 上已经取得的钥匙。

BenchmarkRunner 的 Generation 任务现在默认调用真实 GenerationService，调用方不再必须提供适配器。generationAdapter 仅作为可选覆盖入口，主要用于异常/调度测试。生成实验强制 Custom/SharedWeights，相同尺寸、种子、起终点；搜索实验固定同一快照和初态。每次测量使用独立 RunControl 起点并共享批次取消标记，关闭事件回调，保留失败行。

`exportCsv(result,filesystem::path)` 可独立运行；找到 Qt Core 时另有 QString 重载。未知或不适用的数值留空，CSV 为 UTF-8，summary 排除失败行；metadata 记录环境、配置和输入 SHA-256。

## 事件、限制与 C 接入

StepEvent 使用 enum+variant、值载荷和稳定 ID，不引用内部容器地址。搜索和单生成任务的序号从 0 递增；生成比较将两种算法的事件重新编号，保持同一比较任务内递增，并保留 algorithm 区分左右面板。

默认限制：扩展/候选处理数 200000、递归深度 512、超时 5000ms、普通事件 1000000。RunStarted/RunFinished 不占普通事件配额；比较的每种算法分别应用该配额。追踪截断不导致搜索或生成失败；无 sink 时不录制、不置截断标记。RunControl 默认产生进程内唯一 taskId，取消标记为共享 atomic_bool。

C 后续可在工作线程调用 MazeWorkflow，收到 Success 后将拥有数据的结果交到界面线程；取消后等待任务退出。不同 UI 任务分别创建 RunControl，避免旧结果污染新界面。绘制、游戏控制、播放器和打包仍属于 C，当前没有 MazeLab GUI 应用目标。

## 构建与验证范围

当前七个 CTest 目标：test_union_find、test_min_heap、test_generation、test_search、test_mechanics、test_benchmark、test_integration。测试 fixture 在构建时由 Python 转为 C++ 数据；生产 JSON 由真实 MazeIO 读取。

有 Qt Core/Test 时可编译 QString 适配与 Qt Test 包装；本机未安装 Qt 开发套件，实际验证的是标准 C++ 独立模式。不要把核心测试通过描述成 GUI、Qt 部署或全项目最终验收通过。

## Cached generation previews

`MazeWorkflow::finishBase(GenerateResult, const MechanicsConfig&, RunControl&)` continues from an already generated, validated base maze. It preserves `actualConfig`, candidate selection metadata and walls, and uses the same layout retry / full-state validation path as `generate`. It does not regenerate or derive a new base seed. `generate` remains source-compatible and delegates post-processing to this entry.

`GenerationReplayState` and `GenerationTimeline` consume generator events independently of search replay. `OpenPassage` alone changes displayed walls and accepted-edge progress. New Maze and Compare share `GenerationPreviewWidget`; see [generation_preview.md](generation_preview.md) for request cancellation, immutable seeds, synchronization and truncation rules.
