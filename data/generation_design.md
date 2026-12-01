# A 模块设计说明：迷宫生成、并查集、最小堆

> 对应方案 2.2 / 4.3 / 4.8 节。本文只描述 A 的实现，B 的求解与 C 的界面不在范围内。

## 1. 文件地图

| 文件 | 职责 |
|---|---|
| `src/common/Types.h` | `Position`、`Direction`、`Cell`、`SpecialKind`、`SpecialElement`（B 提供种子，A 维护） |
| `src/common/Maze.h/.cpp` | 网格模型、墙壁、起终点、特殊元素、`validateStructure`、`validateBase`、`removeSpecial` |
| `src/common/MazeIO.h/.cpp` | `.maze.json` 读写；严格校验，不静默修复 |
| `src/generation/MazeGenerator.h` | `EventEmitter`、`GridEdge`、边权派生、`IMazeGenerator`、配置检查 |
| `src/generation/UnionFind.h/.cpp` | 路径压缩 + 按大小合并的并查集 |
| `src/generation/MinHeap.h` | 二叉最小堆模板（B 的 A* 复用，A 维护） |
| `src/generation/KruskalGenerator.h/.cpp` | Kruskal 生成 Perfect Maze |
| `src/generation/PrimGenerator.h/.cpp` | Prim 生成 Perfect Maze |
| `src/generation/GenerationService.h/.cpp` | 算法分发、难度预设、种子派生、形态统计、两种比较模式 |
| `src/generation/SpecialLayout.h/.cpp` | 特殊机制放置与结构校验 |
| `tests/test_union_find.cpp`、`test_min_heap.cpp`、`test_generation.cpp` | 单元测试 |
| `data/demo_perfect.maze.json`、`demo_mechanics.maze.json` | 全组联调示例 |

## 2. 数据模型

墙壁用 4 位掩码存储：`Up=1、Right=2、Down=4、Left=8`，`15` 表示四面皆墙。`openPassage(a,b)` 同时清掉 `a` 朝 `b` 的位与 `b` 朝 `a` 的反向位，这是"墙壁双向一致"的唯一写入入口。

`Maze::validateStructure()` 检查：墙壁位在 0..15、外边界封闭、相邻墙对称、特殊格不重复不压起终点、机制 ID 在 0..3、portal 恰好两个端点、door 有同 ID key、gate 有同 ID switch。
`Maze::validateBase()` 在此基础上再做连通性 + 边数检查：`访问格数 == rows*cols` 且 `开放边数/2 == 格子数-1`，即 Perfect Maze 的充要条件。

两者分工很重要：**载入地图只要求结构合法**（允许带环、无解，供 B 做算法测试），**生成器输出必须通过 `validateBase`**。

## 3. Kruskal

流程：
1. 枚举全部网格边（每格向右、向下各一条），共 `2*R*C - R - C` 条；
2. 按 `(weight, edgeId)` 排序，保证同权时结果确定；
3. 依次取边，并查集判断两端是否已连通；不连通则合并并对 `maze.openPassage`；
4. 接受 `V-1` 条边后提前结束。

复杂度：排序主导，`O(E log E)`，`E = O(R*C)`；并查集部分近似 `O(E α(V))`。空间 `O(E + V)`。

不变量：每接受一条边 `acceptedEdges + 1`，结束时必等于 `V`；排序 + 判环保证无环，`V-1` 条边保证连通。

## 4. Prim

流程：
1. 起点入树；
2. 把起点四周可走的边压入 `MinHeap`；
3. 反复取堆顶最小边：若另一端已入树则跳过（过期边），否则接受、打通、把新格四周的边压堆；
4. 直到接受 `V-1` 条边或堆空。

复杂度：每条边最多入堆一次，`O(E log E)`；空间 `O(E)`。

与 Kruskal 的区别落在数据结构上：Prim 的候选集是**堆**，Kruskal 的判环结构是**并查集**。因此 Prim 的统计字段是 `heapPushCount/heapPopCount`，Kruskal 的是 `findCount/uniteCount`。

## 5. 并查集

- `parent_` + `size_` 双数组，`find` 两轮迭代实现路径压缩（先找根，再逐级指向根）；
- `unite` 按集合大小合并，小树挂到大树上，高度 `O(log V)`；
- 同集合合并返回 `false`，不改结构；
- 非法索引：`find` 返回 `elementCount()`，`unite` 返回 `false`，`contains` 返回 `false`，不抛异常；
- 每次父指针变化发 `StepKind::ParentChange`（`UnionPayload`），每次成功合并发 `StepKind::UnionDone`。

均摊复杂度 `O(α(V))`，`α` 为反阿克曼函数，实际可视为常数。

## 6. 最小堆

`MinHeap<T, Less>` 为二叉堆：`push` 上浮、`pop` 下沉、`top` 返回只读指针。
`less(a,b) == true` 表示 `a` 先出堆；空堆 `pop()` 返回 `std::nullopt`、`top()` 返回 `nullptr`，不越界。
`HeapChange<T>` 记录 `Push / Swap / Pop` 及交换前后的条目与下标，观察者只读，不允许重入或修改堆。
`pop` 的实现是"堆顶先与末尾交换，再删除末尾，再下沉"，因此事件可逐项重放成动画。

## 7. 边权派生与两种比较模式

```
edgeWeight(seed, a, b, salt) = splitmix64(seed, a, b, salt) % 100 + 1
```

- `SharedWeights`：两算法都用 `salt = 0`。边权只由 `seed` 与两端格决定，两算法看到的是同一组带权边，最小生成树唯一，因此**输出必须逐格一致**。这是本模块最重要的正确性判据，`GenerationComparison::identicalWalls` 直接比 2R×C 个墙位。
- `Effect`：Kruskal 用 `salt=1`、Prim 用 `salt=2`，边权不同，用于观察形态差异（死胡同比例、路径长度）。

`splitmix64` 是自己实现的确定性混淆函数，不依赖 `std::mt19937` 的实现差异，保证跨编译器、跨平台复现。

## 8. 难度策略

难度不改变算法，只改变**候选筛选**与默认尺寸：

| 难度 | 默认尺寸 | 接受条件 |
|---|---|---|
| Easy | 10×10 | 死胡同比例 ≥ 0.28（岔路多、更容易迷路） |
| Normal | 20×20 | 死胡同比例在 0.10..0.45 |
| Hard | 30×30 | 起点到终点步数 ≥ (R+C)×2/3+1 且死胡同比例 ≤ 0.30 |
| Custom | 由调用方给定 | 不筛选，第一个种子即采用 |

实现方式：`generateBase` 先用静默 `EventEmitter`（无 sink）试跑最多 16 个派生种子，挑最接近难度目标的一次；**再用该种子带真实事件重跑一遍**。所以事件流与返回的迷宫严格对应，不会出现"事件来自 A 种子、模型来自 B 种子"。

## 9. 事件与配额

生成阶段会发出的 `StepKind`：

| 事件 | 载荷 | 时机 |
|---|---|---|
| `RunStarted` / `RunFinished` | `RunPayload` | 任务生命周期，不占配额 |
| `ConsiderEdge` | `EdgePayload`（from/to/edgeId/weight/reason） | 取到一条待判边 |
| `AcceptEdge` | `EdgePayload` | 该边被接受 |
| `RejectEdge` | `EdgePayload`，`reason` 为 `cycle` 或 `already in tree` | 该边被拒绝 |
| `OpenPassage` | `EdgePayload` | 实际打通两格 |
| `UnionDone` | `UnionPayload` | 并查集合并成功 |
| `ParentChange` | `UnionPayload` | 路径压缩或挂接导致父指针变化 |
| `HeapPush` / `HeapSwap` / `HeapPop` | `HeapPayload`（`heapId = "prim-frontier"`） | Prim 堆操作 |

配额来自 `RunControl::limits.maxTraceEvents`，超限只置 `EventEmitter::truncated()` 并停止回调，**不改变算法结果**。因此事件总数最多为 `maxTraceEvents + 2`。序号从 0 开始逐条递增，生命周期事件也占序号但不占配额。

## 10. 运行控制

所有生成入口都接收 `RunControl&`：

- `control.cancelled()` 为真 → 立即返回 `GenerationStatus::Cancelled`，不产出迷宫；
- `control.timedOut()` 为真 → 返回 `ResourceLimit`；
- 超时判定从 `RunControl` 创建时开始，包含调用方传入的等待时间；
- `metrics.elapsedNs` 只统计核心生成循环，不含配置校验与末尾的 `validateBase`。

## 11. 特殊机制布局

`SpecialLayout::place(baseMaze, config, seed)`：

1. 校验数量：每类最多 4 对（ID 只能是 0..3）、`trapPenalty` 在 1..99、所需格数不超过 `R*C-2`；
2. 从起点在基础迷宫上做 BFS，得到每个可到达格的距离；
3. 候选格按距离排序，桶内用 `splitmix64` 派生顺序打乱，保证同种子可复现；
4. 钥匙/开关从**近端**取，门/机关门从**远端**取，因此结构上钥匙一定在门之前、开关一定在机关门之前；
5. 传送门取距离最远的一对，陷阱取剩余格；
6. 最后跑 `validateStructure` 和 `validateLayout`（数量、配对、不压起终点）。

**边界**：本模块只保证结构与配对合法，不判断完整状态是否可解。可解性由 B 的 `SearchService::validateSolvable` 判定，重试由 C 的控制器组织（方案要求最多 20 次）。A 的代码不含任何 `search/` 头文件。

## 12. JSON 读写

格式固定 `schemaVersion = 1`，字段 `id / rows / cols / seed / generator / start / goal / walls / specials`。

- 载入：字段缺失、类型不符、重复键、版本不为 1、`rows/cols` 不在 1..60、`walls` 行列数不匹配、墙值不在 0..15、`start/goal` 越界、`generator` 非 `Kruskal/Prim/Manual`、机制 `id` 不在 0..3、`penalty` 不在 1..99、配对不完整 —— 全部返回 `SchemaError`，`message` 带精确字段路径（如 `maze.walls[2][3] 必须位于 0..15，实际为 16`）；
- 载入只要求结构合法，不要求 Perfect Maze；
- 保存前先跑 `validateStructure`，结构不合法返回 `InvalidModel`，不写出坏文件；
- 主体实现不依赖 Qt；`QString` 重载在 `MAZELAB_WITH_QT` 下才编译，因此没有 Qt6 的环境也能完整构建与测试。

## 13. 已知限制

- `SpecialLayout` 只做结构启发式布局，机制地图的可解性未在 A 侧证明，需要 B 校验 + C 重试；
- 难度筛选最多试 16 个种子，若都不满足会返回最接近的一次，`message` 不额外声明这一点（当前实现接受"最接近"）；
- `Maze::setSpecial` 仍不允许覆盖已有特殊格，替换需要先 `removeSpecial`；
- 事件中的 `StatePayload.g`/`h` 在生成阶段恒为 0，只对搜索阶段有意义。
