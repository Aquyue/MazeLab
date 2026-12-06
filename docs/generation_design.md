# A：生成模块及 A/B 整合设计

当前实现依赖标准 C++17，Qt Core 仅作为可选路径适配。整合基线为 A 分支 0267a30，详细修复记录见 AB_integration_report.md。

## 基础图与随机输入

以格子为顶点，按行优先枚举每格的右边和下边，每条无向边只出现一次，edgeId 为枚举序号。使用 std::mt19937(seed) 打乱边 ID，按打乱顺序赋唯一权重 1..E。Prim 的双向邻接条目引用同一个 edgeId/weight，所以不会因遍历方向改变同一条边的权重。

SharedWeights 使用原始 seed，两算法应得到相同唯一 MST。Effect 中 Kruskal 使用原 seed XOR 0x9E3779B9u，Prim 使用原 seed XOR 0x85EBCA6Bu；actualConfig.seed 与 maze.seed 都记录该实际边权种子。相同参数在同一标准库/工具链环境可复现，不承诺跨标准库洗牌逐位一致。

## Kruskal、Prim 与共享结构

Kruskal 按 (weight,edgeId) 升序处理边；UnionFind 路径压缩、按大小合并，成功合并才打通通道，接受 V−1 条边后停止。findCount 包含 unite 内部实际查根操作；FindStart、ParentChange、UnionDone 对应真实操作。

Prim 从配置起点出发，以共享 MinHeap 保存跨越已访问/未访问集合的候选边。每次取出后跳过已经接入的目标，否则打通通道并加入新格；堆采用懒删除。candidateEdges 统一表示原网格 E；heapPushCount/heapPopCount 由实际调用计数，无追踪时也准确。

MinHeap 的比较器 true 表示先出堆，空 top/pop 返回 nullptr/nullopt。Prim 与 B 的 A* 使用同一实现；堆事件来自真实 push、swap、pop，不由界面模拟。

## 难度与比较

Easy/Normal/Hard 的尺寸预设为 10/20/30；Custom 使用指定输入。非 Custom 生成 10 个候选，候选 i 的请求种子为 seed+i*0x9E3779B9u。按基础起终点距离排序，Easy 选最短、Normal 选下中位数（10 个中的第 5 个）、Hard 选最长；目标距离并列时取最小候选编号。返回 candidateCount、selectedCandidateIndex、selectionElapsedNs 等实际信息。

选择候选时关闭事件。需要追踪时按选中的原始候选输入重跑，保证事件对应最终地图；不需要追踪时直接使用已生成的候选。Custom 只调用一次生成器。比较入口统一使用 Custom，避免候选筛选污染单次比较。

形态统计与结构复核在核心计时之外。deadEndRatio 为度数 1 的格子数/V，1×1 为 0；baseDistance 是忽略机制的通道步数，允许起终点重合时为 0。

## 特殊布局与完整可解性

MechanicsConfig.enabled 默认 false；启用后默认放置一组钥匙门、一组开关门、一对传送门和两个陷阱，代价附加默认 4。数量不足报 InvalidInput，不静默减少。布局器只处理结构、数量和配对，使用固定 seed 的 mt19937 打乱候选，不能声称结构合法就一定可解。

MazeWorkflow 位于应用服务层，调用 A 生成和布局，再调用 B validateSolvable。固定基础墙图最多重试 20 次机制布局；只有经过 B 判定的 NoPath 才进入下一次。资源限制和取消立即返回，不能转换成“地图无解”。

## JSON 和事件

MazeIO 读取 schemaVersion=1 的单地图，检查字段、类型、维度、墙对称、外边界和机制规则；允许结构合法的带环/断路地图，用于 Lab。parse/serialize 支持内存，load/save 支持 filesystem::path，Qt 环境有 QString 重载。

EventEmitter 统一维护任务序号和普通事件配额，record 与 Qt emit 宏不冲突。无 sink 时跳过录制；配额耗尽只标记 traceTruncated。生成完成并不依赖录制是否完整。

## 计时与复杂度

metrics.elapsedNs 从生成辅助状态初始化前开始，包含 Maze/边枚举、权重准备、Kruskal 排序、UF 或 Prim 邻接/堆准备及通道生成；不含结构复核、形态统计、候选筛选和界面播放。selectionElapsedNs/totalElapsedNs 另外记录服务层时间。报告实验使用 Release、Custom、SharedWeights、空 StepSink。

Kruskal 时间 O(E log E+E α(V))、辅助空间 O(V+E)；Prim 懒删除堆时间 O(E log E)、辅助空间 O(V+E)。网格稀疏图上也可写 O(E log V)。生成层不包含钥匙/开关状态搜索，其复杂度由 B 用扩展状态 S/T 单独说明。
