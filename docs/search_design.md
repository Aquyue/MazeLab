# B：搜索与机制设计

实现位置：`src/search`。所有逻辑使用标准 C++17，与 GUI 无关。

## 状态与移动

状态是 `(row,col,keysMask,switchesMask)`，不是单独的坐标。门只检查进入条件，钥匙永久持有；开关只在进入时 XOR 切换，机关门检查对应位；传送只触发一次、代价为 1；陷阱代价为 1+penalty。朝墙或锁门移动返回 nullopt，调用方不能计步。

StateTransition 是规则的唯一实现。Maze 上的特殊元素不随玩家移动而删除或修改。传送门索引由模型构造时维护，移动查询常数时间，不为每次传送扫描全图。结构非法的地图在算法开始前被拒绝。

同位置但掩码不同是不同状态，因而钥匙支路返回、开关切换后回头都能继续搜索。初态默认来自起点，也能显式传入玩家状态；提示无需从起点重跑游戏过程。

## 五种独立实现

| 选项 | 实现与终止 | 保证 |
|---|---|---|
| BFS 非递归 | FIFO 队列，发现时标记，出队命中目标 | 最少操作步数 |
| BFS 递归 | 循环扩展一整层，建立 next，再递归处理下一层 | 与队列版相同的层序和最少步数 |
| DFS 非递归 | 帧含 state、moves、nextNeighborIndex、entered，精确模拟递归 | 找到可行路径 |
| DFS 递归 | 全局完整状态去重，按固定方向调用，返回时记录出栈 | 与显式帧版本的访问顺序、路径一致 |
| A* | 自定义 MinHeap，按 `(g+h,h,insertionSequence)` 排序，松弛父指针，跳过过期条目，目标出堆结束 | 最小总代价 |

递归 BFS 在下一层递归前完成当前整层，所以不会沿一个邻居一直深入；它仍是 BFS。递归深度以层数计算，起始层为 1。DFS 深度按活动帧数计算。递归达到配置上限或原生栈安全上限 512 时明确返回 ResourceLimit；迭代版可以处理更深的走廊。

无传送门时 A* 使用 Manhattan，移动代价至少为 1，因此启发函数一致且不会高估。有任何传送门时统一 h=0，退化为最短代价搜索；使用同一启发式的声明不会误导界面。

BFS 不因陷阱变成最小代价算法。`trap_detour` 的最少步数解为 3 步、代价 23；A* 的最小代价解为 5 步、代价 5。

## 父指针、路径与验证

parents 将完整子状态映射到产生它的 Move。PathUtils::reconstruct 从目标沿父动作回走，反转后建立状态链和坐标。父链遍历超过父表大小则判定为错误，防止循环；不需要再分配一个与状态数相同的去重表。

坐标先加入初态，逐步加入 entered；传送时再加落点。因此 coordinates 数量不用于直接计算 steps。总代价由 Move.cost 求和。

计时结束后，PathUtils::validate 从状态链首项逐动作调用 StateTransition，核对 from/entered/after/cost/teleported，确认每个状态、坐标和终点。失败清空最终路径并返回 InternalError，不能显示一条未经验证的成功路径。

## 运行状态和追踪

每个扩展及主要循环检查取消/超时；扩展数在实际枚举后继前检查。Success、NoPath、InvalidInput、Cancelled、ResourceLimit、InternalError 含义分开。异常返回保留已累计的统计。

搜索事件保存完整状态的稳定 ID、父 ID 和 g/h；A* 堆条目使用独立序号保留同状态旧条目的身份。实际 Queue/Stack/Heap 操作发出增量事件，不复制整个容器。成功后的 PathStep 来自已恢复的动作。追踪截断仅影响回放，不影响最终求解。

## 复杂度与空间统计

设基础图顶点/边为 V/E，扩展状态数/转移数为 S/T，实际搜索深度为 D。若有 k 组钥匙、s 组开关，状态上界为 `V * 2^(k+s)`；k、s 各最多 4，60×60 的理论上界为 921600，默认资源限制可能在穷尽之前终止。

在哈希表均摊常数查询假设下，BFS/DFS 为 O(S+T)，父表和去重表为 O(S)。递归 BFS 额外保留各层容器与 O(D) 调用帧，旧层容量也计入估算；DFS 同时保留活动帧的后继，网格每状态至多四条转移，仍为 O(S)。A* 使用懒删除堆，保守时间上界为 `O((S+T) log(S+T))`，存储上界 O(S+T)。

空间数是辅助容器估算，不是进程峰值内存。计算式：scores/parents 节点的 value_type 大小加每节点两个指针、bucket_count×指针大小，再加前沿容量及递归保留量。vector 使用实际 capacity；不可取得 deque 内部容量时使用活动队列元素数×sizeof(SearchState)+sizeof(queue) 的近似。递归帧以显式局部对象和每层八个指针作开销估计。排除输入 Maze、输出路径、事件缓存和 GUI。frontierPeak、discoveredStates、expandedStates 和 recursionDepthPeak 另行报告，便于核验。

标准库实现、分配器和编译优化会影响真实字节数与时间，不能用这个估算代替操作系统内存采样。计时边界和实验限制见 performance_analysis.md。
