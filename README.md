# MazeLab — 完整集成版本

当前包含随机迷宫生成、特殊机关依赖布局、五种求解算法、Explore 游戏界面、Algorithm Lab 搜索回放，以及 New Maze 中的 Kruskal / Prim 双算法生成与数据结构可视化。

- **生成**：Kruskal、Prim、Union-Find、自定义 MinHeap、固定 Seed 与难度选样、必经钥匙门与开关栅门布局。
- **求解**：BFS / DFS 各递归和非递归版本、A*、完整机关状态转移、路径验证和性能实验。
- **GUI**：深色像素地牢风；Explore、Algorithm Lab、机关反馈；真实 DSU / Heap / 搜索回放；Settings 和完整 Details。
- **验证**：当前 Qt Release 构建的 12 组 CTest 通过；原生 Windows 两档缩放通过。具体记录见 [交付说明](delivery/README.md)。
- **范围**：当前是二维迷宫；BFS 优化步数，A* 优化代价。3D 与并排求解算法比较页未实现。

## 下载与分包

[完整版本与压缩包](https://github.com/Aquyue/MazeLab/releases/tag/v2026.12.08)：生成源码、求解源码、GUI 完整源码、Windows x64 可运行包。模块源码包将跨模块依赖单独放在 `deps/` 并标明用途。

可运行包解压后双击 `Start MazeLab.cmd`，保留 DLL 和插件目录。默认地图、字体和地板图集已嵌入 exe，不依赖开发电脑的源码目录。

## 从源码运行

需要 C++17、CMake、Python 3，以及 Qt 6 MSVC 2022 x64 开发套件。其他电脑显式填写自己的 Qt 路径：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\build_gui.ps1 -Configuration Release -QtPrefixPath 'C:\Qt\6.12.1\msvc2022_64'
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\run_gui.ps1 -Configuration Release
```

只构建无需 Qt 的核心：

```powershell
cmake -S . -B build-core -DMAZELAB_ENABLE_QT=OFF -DBUILD_TESTING=ON
cmake --build build-core --config Release
ctest --test-dir build-core -C Release --output-on-failure
```

- [环境及操作说明](配置说明.md)
- [生成页面与回放](docs/generation_preview.md)
- [机关布局](docs/layout_progression.md) / [机关反馈](docs/mechanism_feedback.md)
- [接口合同](docs/interface_contract.md)
- [生成设计](docs/generation_design.md) / [求解设计](docs/search_design.md)
- [A/B 历史整合报告](docs/AB_integration_report.md)

以下是历史设计方案，部分目标超出本次已实现范围；当前实现情况以上述说明及实际测试为准。

---

# MazeLab — 智能迷宫生成与算法探索平台

> 文档版本：v1.0｜用途：项目设计、三人协作、AI 编程实现与验收依据  
> 团队：A 曾怡琳（Zeng Yilin）、B 曾欣玥（Zeng Xinyue）、C 刘祖芸（Liu Zuyun）  
> 技术栈：C++17、Qt 6 Widgets、Qt Test、CMake｜应用形式：本地二维桌面程序  
> 当前状态：实现规格与交付计划；文档中的功能和测试要求不代表已经实现或通过。

- A 交付迷宫模型、生成算法、并查集与堆、难度控制、特殊元素布局和迷宫文件读写。
- B 交付递归与非递归 BFS/DFS、A*、特殊机制状态搜索、路径记录与验证、性能实验。
- C 交付 Qt 界面、游戏交互、算法与数据结构动画、比较面板、工程构建与最终集成。

## 一、项目定位与功能范围

### 1.1 项目目标

MazeLab 将“生成迷宫—寻找路径—观察数据结构—分析算法”放在同一个界面中。既能让用户手动走迷宫，也能逐步播放算法，理解并查集、堆、队列、栈在实际问题中的作用。

本项目采用二维网格。**不实现 3D Maze。** 核心程序离线运行，不需要数据库、网络服务或大模型 API。名称中的“智能”指算法生成、搜索和提示，不要求接入生成式 AI。

### 1.2 四大核心特色

| 特色 | 具体功能 | 实现边界与验收依据 |
|---|---|---|
| 1. 智能迷宫生成（Smart Maze Generation） | Kruskal、Prim；随机种子；难度预设；生成过程动画；不同生成算法的结果比较 | 基础结果必须为 Perfect Maze；支持固定参数复现；比较生成结果、形态和生成过程 |
| 2. 算法实验室（Algorithm Lab） | BFS 递归/非递归、DFS 递归/非递归、A*；路径与性能比较；CSV 导出 | 所有求解算法处理同一份迷宫；报告运行时间、访问状态、路径步数、总代价和空间指标 |
| 3. 数据结构可视化（Data Structure Visualization） | Union-Find、Min-Heap、Queue、Stack；与算法过程同步播放 | 展示真实操作事件，不能使用与算法无关的模拟动画 |
| 4. 特殊机制（Special Mechanics） | 钥匙与门、传送门、陷阱、开关与机关门 | 手动游戏和自动搜索使用同一套状态转移规则；生成的机制地图必须经过可解性验证 |

### 1.3 两种使用模式

| 模式 | 用户流程 | 必须提供的功能 |
|---|---|---|
| Game Mode | 配置并生成 → 手动移动 → 获取钥匙/触发机关 → 到达终点 | 方向键及 WASD、移动次数、总代价、钥匙和开关状态、提示、重开、通关反馈 |
| Lab Mode | 生成或载入 → 选择算法 → 播放过程 → 查看结构和结果 → 批量实验 | 开始、暂停、继续、单步、速度调整、停止、重置；坐标路径；生成比较；性能表与图 |

“提示”从玩家当前完整状态出发求路径：等代价地图使用非递归 BFS，含陷阱地图使用 A*。找到路径时高亮下一次操作的目标格；无解或触发资源限制时说明原因。

### 1.4 课程要求与项目设计逐项对应

| 编号 | 课程要求 | 本项目实现 | 主责 | 验收证据 |
|---|---|---|---|---|
| R01 | Union-Find | 按集合大小合并、路径压缩；用于 Kruskal 判环 | A | 并查集测试、父节点变化动画 |
| R02 | Kruskal / Prim | 两种算法都实现，作用于矩形网格邻接图 | A | 同尺寸生成结果、生成步骤 |
| R03 | Perfect Maze | 基础通道图连通、无环，任意两格之间有唯一简单路径 | A | 连通性检查及开放边数为 V−1 |
| R04 | Heap-based Priority Queue | 自行实现二叉最小堆；Prim 和 A* 共用该实现 | A 提供，B 复用 | 堆测试、Prim/A* 的堆操作动画 |
| R05 | BFS | 非递归队列版和递归按层版，等代价时保证最少步数 | B | 两版本结果与距离一致 |
| R06 | DFS | 递归回溯版和显式栈版，返回可行路径 | B | 路径验证、递归栈与显式栈动画 |
| R07 | Recursive / Non-recursive | BFS、DFS 各提供两个独立可选择的实现 | B | 界面有四个独立算法选项，不能仅修改显示名称 |
| R08 | 路径坐标记录 | 记录完整状态、移动记录和有序坐标列表 | B | 坐标面板、结果 CSV、路径合法性测试 |
| R09 | 路径显示 | 区分起点、终点、已访问、搜索前沿和最终路径 | C | GUI 显示且可重置 |
| R10 | 逐步可视化 | 生成和搜索都提供真实步骤事件与播放控制 | A/B 产出事件，C 播放 | 暂停、单步、速度变化不改变最终结果 |
| E01 | GUI | Qt Widgets 二维窗口 | C | 完整操作流程及界面测试 |
| E02 | Algorithm Comparison | 在“智能迷宫生成”中并排比较 Kruskal 与 Prim 的生成结果 | A 计算，C 展示 | 两张独立迷宫、统一参数、形态指标及生成统计 |
| E03 | Performance Analysis | 在 Algorithm Lab 中开展时间、空间与路径实验，并解释复杂度 | B 计算，C 展示，A 提供生成指标 | 同图运行结果、重复实验、CSV、复杂度说明 |
| E04 | 3D Maze | 本次不实现 | — | 不列入交付与验收范围 |

**两个比较入口必须区分：**生成算法比较对应 E02；求解算法的性能实验对应 E03。不能只实现求解速度比较就声称已经完成 E02。

## 二、三人明确分工与详细文件交付物

### 2.1 文件责任规则

1. 下表是需要真正提交的文件清单。一个表格单元列出 `.h` 和 `.cpp` 时，两份文件均须交付。
2. 每个公共文件指定一位维护人。其他成员提出接口变更，由维护人合入，不能各自复制出另一套同名模型。
3. A/B 的算法不能读取界面控件、弹窗、调用 `sleep` 或操作 QWidget。算法通过输入对象和事件回调与 C 对接。
4. C 负责显示与调度，不在 GUI 中重新实现并查集、寻路或特殊机制规则。
5. 每人同时交付自己的模块测试、设计说明和测试记录；C 统筹集成，不能替代 A/B 的模块自测。

### 2.2 A：曾怡琳 — 迷宫生成与基础数据结构

**详细任务**

1. 定义并实现坐标、单元格、墙壁、迷宫及特殊元素的基础模型。
2. 实现 Union-Find、自定义二叉最小堆、Kruskal 和 Prim。
3. 保证基础迷宫连通、无环、边界封闭、相邻墙壁信息一致。
4. 实现种子复现、难度预设、形态统计和生成算法比较。
5. 放置特殊元素并完成结构校验；与 B/C 联调状态搜索及重试，保证自动生成的机制地图可解。
6. 提供迷宫 JSON 保存、载入、示例文件和所有生成事件。

| 必交文件 | 文件内必须实现的内容 | 对接与验收 |
|---|---|---|
| `src/common/Types.h` | `Position`、`Direction`、墙壁位、`Cell`、`SpecialKind`、`SpecialElement`；坐标相等、排序或哈希支持 | A 维护；B/C 使用同一份定义 |
| `src/common/Maze.h`、`src/common/Maze.cpp` | `Maze` 的尺寸、墙壁、起终点、特殊元素；`contains`、`cell`、`canMove`、`openPassage`、`openNeighbors`、`validateBase` | `openPassage` 必须同时更新两格；`validateBase` 能检查 Perfect Maze |
| `src/common/MazeIO.h`、`src/common/MazeIO.cpp` | 按第 4.8 节格式读写 JSON，校验版本、墙壁与特殊元素；不静默修复坏文件 | 保存后载入得到等价模型；使用 Qt Core JSON，不能依赖 Widgets |
| `src/generation/GenerationTypes.h` | 生成算法枚举、难度与比较模式、`GenerateConfig`、`GenerationMetrics`、`GenerateResult`、生成状态码 | 所有配置有明确默认值；失败结果不伪装为成功迷宫 |
| `src/generation/MazeGenerator.h` | 纯虚接口 `IMazeGenerator::generate` | 两种生成算法使用同一接口 |
| `src/generation/UnionFind.h`、`src/generation/UnionFind.cpp` | 初始化、`find`、`unite`、集合数量；路径压缩和按大小合并；父节点更新事件 | 同集合合并返回 false；索引非法有明确处理 |
| `src/generation/MinHeap.h` | 可复用的模板最小堆：`push`、`pop`、`top`、`empty`、`size`；比较器；交换/上浮/下沉事件 | Prim、A* 均使用此实现；空堆调用返回可识别失败，不能越界 |
| `src/generation/KruskalGenerator.h`、`src/generation/KruskalGenerator.cpp` | 枚举网格边、排序、并查集判环、打通通道、接受/拒绝边事件 | V 个格子恰好接受 V−1 条边 |
| `src/generation/PrimGenerator.h`、`src/generation/PrimGenerator.cpp` | 已访问集合、候选边最小堆、过期边跳过、扩展生成树 | 堆内操作可回放；始终接入一个未访问格 |
| `src/generation/GenerationService.h`、`src/generation/GenerationService.cpp` | 生成算法分发、难度预设、形态统计、种子派生、两算法比较；`generateBase`、`compare` | 比较面板需要的模型与统计都通过返回值提供 |
| `src/generation/SpecialLayout.h`、`src/generation/SpecialLayout.cpp` | 按配置放置钥匙/门、传送门、陷阱、开关/机关门；数量、ID、互斥、配对检查；`place`、`validateLayout` | 只布局和校验结构；完整状态可解性由 B 检查、C 组织重试 |
| `tests/test_union_find.cpp` | 初始化、重复合并、多集合合并、路径压缩等测试 | 可独立运行并加入 CTest |
| `tests/test_min_heap.cpp` | 空堆、重复优先级、随机入堆出堆、比较器、操作序列测试 | 出堆顺序正确；观察回调不改变数据结构结果 |
| `tests/test_generation.cpp` | 多尺寸/多种子连通无环、墙壁对称、复现、比较模式、JSON 往返、布局结构测试 | 包含 1×1、1×N、N×1 和错误输入 |
| `data/demo_perfect.maze.json`、`data/demo_mechanics.maze.json` | 一份基础示例和一份含全部机制的可解示例，严格符合格式 | 用于全组联调、演示、无随机性的回归验证 |
| `docs/generation_design.md` | Kruskal/Prim、UF/Heap 原理，难度策略，比较实验参数，事件说明 | 含与实现一致的复杂度分析 |
| `docs/test_records_A.md` | A 的测试命令、环境、结果与实际缺陷修复记录 | 不得填写未执行的“全部通过” |

**A 交付验收：**不依赖 GUI 即可生成、保存和重新载入基础迷宫；两种算法都满足 Perfect Maze；B 可复用堆，C 可直接播放事件与展示比较结果。

### 2.3 B：曾欣玥 — 迷宫求解与算法实验

**详细任务**

1. 实现四种基础搜索：BFS 非递归、BFS 递归、DFS 非递归、DFS 递归。
2. 实现 A*，复用 A 提供的最小堆。
3. 统一处理钥匙、门、传送门、陷阱、开关，供自动搜索和手动游戏共用。
4. 记录父状态、移动动作和路径坐标，验证返回结果是否合法。
5. 实现 Algorithm Lab 批量实验、统计与 CSV 导出；分别说明最少步数与最小代价。
6. 提供真实搜索事件、队列/栈/堆事件、异常状态与可解性检查。

| 必交文件 | 文件内必须实现的内容 | 对接与验收 |
|---|---|---|
| `src/search/SearchTypes.h` | `SearchState`、哈希、`Move`、算法枚举、`SolveConfig`、`SearchMetrics`、`SearchResult`、状态码 | 状态比较必须包含坐标、钥匙位、开关位 |
| `src/search/MazeSolver.h` | 纯虚接口 `IMazeSolver::solve` | 所有搜索实现使用同一输入与返回值 |
| `src/search/StateTransition.h`、`src/search/StateTransition.cpp` | `initialState`、`tryMove`、`neighbors`、`isGoal`；完整机制规则和单次移动代价 | C 的游戏移动直接调用此模块，不能另写机制判断 |
| `src/search/BfsSolver.h`、`src/search/BfsSolver.cpp` | `solveIterative` 队列版；`solveRecursive` 按层递归版；发现时去重、父状态、操作事件 | 递归 BFS 保留层序，禁止用深度优先递归冒充 BFS |
| `src/search/DfsSolver.h`、`src/search/DfsSolver.cpp` | 递归版；保存下一邻居索引的显式栈版；回溯、去重、父状态和调用栈事件 | 相同邻居顺序下两版访问顺序与路径一致；不承诺最短路径 |
| `src/search/AStarSolver.h`、`src/search/AStarSolver.cpp` | `g/h/f`、最小堆、松弛更新、过期条目跳过、路径恢复；正确启发函数 | 有传送门时 `h=0`；无传送门时可用 Manhattan；返回最小总代价 |
| `src/search/PathUtils.h`、`src/search/PathUtils.cpp` | `reconstruct`、`validate`、`toCoordinateText`；恢复状态链、动作、含传送入口的坐标序列 | 通过逐动作重放验证机制、代价与终点，不只检查几何相邻 |
| `src/search/SearchService.h`、`src/search/SearchService.cpp` | 按枚举选择算法；输入检查、状态/时间/递归限制、结果统计；`solve`、`validateSolvable`、`hint` | 返回 `NoPath`、`Cancelled`、`ResourceLimit` 等明确状态 |
| `src/lab/BenchmarkRunner.h`、`src/lab/BenchmarkRunner.cpp` | 相同地图上的重复实验；预热；统计均值/中位数/标准差；生成实验适配；进度、取消、CSV | 关闭动画与追踪后计时；保留原始单次结果 |
| `tests/test_search.cpp` | 四基础算法和 A*，最短路、起终点重合、断路、确定访问顺序、资源限制与取消 | 不依赖 GUI；BFS 两版最少步数一致 |
| `tests/test_mechanics.cpp` | 钥匙门、传送门、陷阱、开关门、组合机制；相同位置不同状态；手动与求解转移一致 | 包含“必须回到已走过的坐标但状态不同”用例 |
| `tests/test_benchmark.cpp` | 固定数据统计、实验配置一致性、失败行保留、CSV 路径与数值输出 | 不以机器速度阈值判断功能正确性 |
| `tests/fixtures/search_cases.maze.json`、`tests/fixtures/mechanics_cases.maze.json` | 结构合法且预期结果明确的测试地图集合 | 每例记录 ID、预期可达性、步数或代价；集合格式见 4.8 |
| `docs/search_design.md` | 四基础算法、A*、父指针、状态搜索、递归边界与复杂度 | 解释递归 BFS 为什么仍然是 BFS |
| `docs/performance_analysis.md` | 实验方法、原始数据位置、时间/空间/路径分析、限制 | 区分理论复杂度、结构计数和实际计时 |
| `docs/test_records_B.md` | B 的真实测试记录、异常样例及修复 | 与可运行测试对应 |

**B 交付验收：**五个算法选项均可独立调用；能输出经验证的路径和性能数据；特殊机制在自动求解、提示和手动游戏中保持一致。

### 2.4 C：刘祖芸 — GUI、可视化与系统集成

**详细任务**

1. 搭建 Qt Widgets 主界面、Game/Lab 切换、迷宫绘制和操作区。
2. 实现生成与搜索播放、路径显示、坐标记录显示和结构变化面板。
3. 实现生成结果比较面板、Algorithm Lab 性能表及简单柱状图。
4. 接入玩家移动、机制反馈、提示、重开和通关。
5. 管理后台任务、取消、事件缓冲、界面线程和模型快照。
6. 维护公共事件与运行控制合同、CMake、资源、README、集成测试和最终打包。

| 必交文件 | 文件内必须实现的内容 | 对接与验收 |
|---|---|---|
| `src/common/StepEvent.h` | 统一事件类型、序号、载荷、`StepSink`；含 UF、Heap、Queue、Stack 和机制变化事件 | C 维护，A/B 共同确认字段；不能依赖 GUI 类型 |
| `src/common/RunControl.h` | 取消标记、超时、最大状态数、递归深度、事件数量等限制 | A/B 检查同一运行控制；取消标记跨线程可安全读取 |
| `src/main.cpp` | QApplication 创建、资源加载、主窗口入口 | 程序启动只创建一套应用对象 |
| `src/app/AppController.h`、`src/app/AppController.cpp` | 统一调度 A/B 服务、工作线程、生成机制地图的可解性校验与最多 20 次重试、结果收集和模式切换 | 工作线程禁止操作控件；任务切换不读取失效模型 |
| `src/app/GameController.h`、`src/app/GameController.cpp` | 玩家完整状态、移动次数、总代价、重开、提示、终点判定 | 调用 B 的 `tryMove` 和 `hint`；重开恢复所有状态 |
| `src/gui/MainWindow.h`、`src/gui/MainWindow.cpp` | 组装页面、菜单、信号槽和状态提示，连接 AppController | 所有功能可通过界面到达 |
| `src/gui/MazeView.h`、`src/gui/MazeView.cpp` | 墙壁、起终点、玩家、特殊格、访问层、前沿、路径的 QPainter 绘制；坐标提示 | 缩放后坐标与单元格准确对应；传送路径用连接标记 |
| `src/gui/ControlPanel.h`、`src/gui/ControlPanel.cpp` | 参数、算法、模式、机制开关；生成/载入/保存；播放控制；种子和错误提示 | 不合法输入不能启动任务 |
| `src/gui/StructurePanel.h`、`src/gui/StructurePanel.cpp` | UF 父节点/集合，Heap 数组及树关系，Queue 队首队尾，Stack 栈顶；当前操作高亮 | 数据从步骤增量更新，显示真实结构内容 |
| `src/gui/GenerationComparePanel.h`、`src/gui/GenerationComparePanel.cpp` | 并排展示 Kruskal/Prim；统一配置；形态、时间和结构操作统计；比较模式说明 | 不用求解性能表替代生成比较 |
| `src/gui/PerformancePanel.h`、`src/gui/PerformancePanel.cpp` | Lab 参数、原始/汇总表、时间/访问量/路径/空间图、CSV 导出入口 | 可切换指标和单位；失败结果显示状态，不填零冒充成功 |
| `src/gui/PlaybackController.h`、`src/gui/PlaybackController.cpp` | 事件回放、定时器、暂停/继续/单步/速度/停止/重置、追踪截断提示 | 单步前进一个原子事件；无需实现回退 |
| `resources/theme.qss`、`resources/resources.qrc` | 基础主题和 Qt 资源登记 | 颜色配合文字/图例；无外网资源依赖 |
| `CMakeLists.txt` | C++17、Qt Widgets/Qt Test、核心库、应用目标、各测试目标和 CTest 注册 | Debug、Release 可构建；测试目标彼此独立 |
| `.gitignore` | 忽略构建目录、IDE 本地配置、临时结果与打包产物 | 示例输入、测试 fixtures 和正式报告数据仍提交 |
| `scripts/build.ps1`、`scripts/run_tests.ps1`、`scripts/package.ps1` | Windows 构建、测试和 Qt 运行依赖收集；通过参数接受 Qt 套件路径 | 不能写死成员电脑路径；失败返回非零退出码 |
| `tests/test_integration.cpp` | 生成→求解→验证、机制生成重试、文件往返→求解、切换/取消后结果隔离 | 全链路调用真实 A/B 实现 |
| `tests/test_gui.cpp` | 参数控件、单步/暂停状态、重置、模式切换、错误提示 | Qt Test；自动化环境可用 offscreen 平台 |
| `README.md` | 环境、配置、构建、运行、测试、模式操作、示例文件和成员分工 | 新成员按说明可启动；开发启动与打包启动分别说明 |
| `docs/interface_contract.md` | 将本方案第 4 节固化为实际头文件对应的接口说明 | 记录接口版本与变更，不再平行维护另一套定义 |
| `docs/user_guide.md` | 两模式操作、图例、五算法含义、机制规则、异常与限制说明 | 与最终 GUI 一致 |
| `docs/test_report.md`、`docs/demo_script.md` | 汇总三人实际测试与端到端结果；答辩演示顺序与输入参数 | 包含生成比较、四搜索模式、结构动画和性能实验 |

**C 交付验收：**从界面可以完成全部流程；动画可控、界面不冻结；核心算法的真实数据进入所有面板；全新目标环境可按 README 构建或运行打包程序。

### 2.5 责任边界与协作方向

| 工作 | 主维护人 | 必须协作的人 | 责任边界 |
|---|---|---|---|
| Maze / Cell / Position | A | B、C | A 负责模型实现，所有人确认字段 |
| SearchState / Move / SearchResult | B | A、C | B 定义状态及路径语义，C 不使用仅坐标状态替代 |
| StepEvent / RunControl | C | A、B | C 定义合同；A/B 从算法内部产出真实事件 |
| 特殊元素布局 | A | B、C | A 产出布局；B 验证状态可达；C 负责重试与提示 |
| 游戏移动与机制规则 | B 提供规则，C 提供交互 | A | 规则只有 `StateTransition` 一份实现 |
| 性能计量 | A 提供生成计数，B 统一实验 | C | C 展示统计，不能自行估算或硬编码结果 |
| 测试与报告 | 各自负责模块，C 汇总 | 全员 | 每个人交付真实测试记录 |
| 构建、打包和集成 | C | A、B | A/B 处理自己模块的构建或接口问题 |

## 三、推荐代码目录与依赖关系

```text
MazeLab/
├── CMakeLists.txt
├── README.md
├── .gitignore
├── src/
│   ├── main.cpp
│   ├── common/          # 模型 A；事件与运行控制 C
│   ├── generation/      # A：UF、Heap、Kruskal、Prim、生成服务与机制布局
│   ├── search/          # B：状态转移、BFS、DFS、A*、路径、搜索服务
│   ├── lab/             # B：BenchmarkRunner
│   ├── app/             # C：AppController、GameController
│   └── gui/             # C：窗口、绘制、面板、播放
├── resources/           # C：QSS、QRC
├── data/                # A：固定演示迷宫
├── tests/               # 各成员的 Qt Test 测试
│   └── fixtures/        # B：确定预期结果的地图集合
├── docs/                # 各成员设计、测试、接口、演示文档
└── scripts/             # C：构建、测试、打包脚本
```

**依赖方向：**基础模型 → 生成/搜索 → 实验与应用控制 → GUI。搜索可以复用生成目录中的 `MinHeap.h`，生成算法不能反过来依赖搜索或 GUI。特殊地图的“布局后调用求解器验证”放在 AppController，避免生成与搜索循环依赖。

核心算法优先使用 C++ 标准库；Qt 用于 GUI、线程调度、JSON 文件适配和测试。Queue/Stack 可以使用 `std::queue`、`std::vector` 等容器承载，但必须记录真实入队、出队、入栈、出栈事件；UF 和 MinHeap 必须由项目实现。性能图用 QPainter 绘制，不新增 Qt Charts 等额外依赖。

## 四、必须先冻结的接口与实现合同

本节是 A/B/C 和其他 AI 的共同实现依据。标识符、语义、状态码和文件格式必须一致；不允许只凭函数名称猜测业务含义。

### 4.1 坐标、墙壁与基础迷宫

| 项目 | 统一约定 |
|---|---|
| 坐标 | `Position{row, col}`；从 0 开始；row 向下，col 向右 |
| 固定邻居顺序 | Up、Right、Down、Left；相同条件按此顺序搜索 |
| 网格规模 | 默认 20×20；每个方向合法范围 1～60；实验须遵守相同限制 |
| 起终点 | 默认 `(0,0)` 与 `(rows-1, cols-1)`；允许在普通格中自定义，也允许重合 |
| 墙壁位 | Up=1、Right=2、Down=4、Left=8；1 表示有墙；一个 Cell 初始 walls=15 |
| 通道修改 | 仅对相邻格操作，双向同步更新；最外边界始终封闭，不以破外墙表示出入口 |
| 原图边集合 | 按行优先枚举每格的右邻、下邻，每条无向边只保存一次 |
| Perfect Maze | 将全部格子作为顶点，开放通道作为无向边；要求连通且开放边数为 V−1 |
| 绘图信息 | 已访问、前沿、玩家、最终路径属于显示覆盖层，不能写回墙壁或永久格子类型 |
| 算法输入 | 搜索持有不可变迷宫快照；玩家状态和搜索状态单独保存 |

Perfect Maze 的检查针对**加入特殊机制之前的基础通道图**。传送门会增加状态转移，门会限制通行，因此不能将扩展状态图也声称为一棵树。仅在树形基础迷宫上比较 BFS/DFS 的最终路径不足以体现差异，Algorithm Lab 还应比较访问量，或使用合法的带环测试地图。

### 4.2 核心类型与返回内容

| 类型 | 必须包含的字段与语义 | 维护人 |
|---|---|---|
| `GenerateConfig` | `rows=20`、`cols=20`、`seed=42`、默认角点起终点、`algorithm=Kruskal`、`difficulty=Normal`、`comparisonMode=Effect`；机制配置单独传给布局模块 | A |
| `GenerationMetrics` | 顶点数、候选边数、接受边数、耗时 ns、UF find/unite 次数、堆 push/pop 次数、死胡同比例、起终点基础距离 | A |
| `GenerateResult` | `status`、`optional<Maze> maze`、实际参数/种子、`metrics`、说明文本 | A |
| `SearchState` | `Position pos`、`uint32_t keysMask=0`、`uint32_t switchesMask=0`；完整状态相等与哈希 | B |
| `Move` | `from`、实际进入的相邻格 `entered`、结算后的 `SearchState after`、本步 `cost`、`teleported` | B |
| `SolveConfig` | `algorithm`、可选 `initialState`；未指定则从迷宫起点的初始状态开始 | B |
| `SearchMetrics` | 耗时 ns、发现状态数、扩展状态数、前沿峰值、递归深度峰值、辅助容器估算字节数 | B |
| `SearchResult` | `status`、`statePath`、`moves`、`coordinates`、`steps`、`totalCost`、`metrics`、说明文本 | B |
| `RunLimits` | `maxExpandedStates=200000`、`maxRecursionDepth=512`、`timeoutMs=5000`、`maxTraceEvents=1000000` | C |
| `RunControl` | 上述限制、原子取消标记、运行起始时间；每个新任务单独实例化 | C |
| `StepEvent` | 任务 ID、递增序号、算法标识、事件类型、类型化载荷；不持有 QWidget 或算法内部悬空引用 | C |

`GenerateAlgorithm` 固定为 `Kruskal`、`Prim`。`SolveAlgorithm` 固定为 `BfsIterative`、`BfsRecursive`、`DfsIterative`、`DfsRecursive`、`AStar`。界面显示友好名称，日志与 CSV 使用固定英文标识。

**搜索状态码：**`Success`、`NoPath`、`InvalidInput`、`Cancelled`、`ResourceLimit`、`InternalError`。`ResourceLimit` 的说明区分状态数、递归深度和超时；不得改写成 `NoPath`。

**生成状态码：**`Success`、`InvalidInput`、`Cancelled`、`ResourceLimit`、`LayoutUnsolvable`、`InternalError`。`LayoutUnsolvable` 由应用编排在最多 20 次机制布局验证均失败后返回。

**路径规则：**成功时 `statePath` 包含初态和每步结算后的状态，`moves.size()==steps`，`totalCost` 为动作代价之和。`coordinates` 从起点开始，逐步追加 `entered`，若发生传送再追加落点，所以有传送时坐标数可以大于 `steps+1`。起终点重合时，路径只有起点、steps=0、totalCost=0。失败时最终路径为空，但保留统计和错误说明。

### 4.3 服务函数合同

以下为固定的逻辑签名；所需类型必须在上表指定的头文件中定义，不能以 `void*` 或任意字符串代替结构化返回值。

```cpp
using StepSink = std::function<void(const StepEvent&)>;

// A：基础迷宫生成；不负责完整状态搜索。
GenerateResult GenerationService::generateBase(
    const GenerateConfig& config, RunControl& control, StepSink sink = {});

GenerationComparison GenerationService::compare(
    const GenerateConfig& config, RunControl& control, StepSink sink = {});

LayoutResult SpecialLayout::place(
    const Maze& baseMaze, const MechanicsConfig& config, uint32_t seed);

LoadResult MazeIO::load(const QString& filePath);
SaveResult MazeIO::save(const Maze& maze, const QString& filePath);

// B：搜索与手动操作共享一套转移函数。
SearchState StateTransition::initialState(const Maze& maze);
std::optional<Move> StateTransition::tryMove(
    const Maze& maze, const SearchState& state, Direction direction);
std::vector<Move> StateTransition::neighbors(
    const Maze& maze, const SearchState& state);

SearchResult SearchService::solve(
    const Maze& maze, const SolveConfig& config,
    RunControl& control, StepSink sink = {});

ValidationResult SearchService::validateSolvable(
    const Maze& maze, RunControl& control);
HintResult SearchService::hint(
    const Maze& maze, const SearchState& current, RunControl& control);
ValidationResult PathUtils::validate(
    const Maze& maze, const SearchResult& result);

BenchmarkResult BenchmarkRunner::run(
    const BenchmarkConfig& config, RunControl& control,
    BenchmarkProgressSink progress = {});
ExportResult BenchmarkRunner::exportCsv(
    const BenchmarkResult& result, const QString& directory);
```

补充返回类型统一规则：`ValidationResult` 包含 `status/message`，其中可解性判断保留 `NoPath` 与 `ResourceLimit` 的区别；`LayoutResult` 包含状态、布局后的可选迷宫与说明；`GenerationComparison` 包含比较模式、两份 GenerateResult、实际种子；`LoadResult` 还必须包含成功载入的可选 Maze，`LoadResult/SaveResult/ExportResult` 均包含成功标记、错误码、说明及文件路径；`HintResult` 包含搜索状态、可选 Move 和说明。所有结果对象不能持有服务函数局部变量的引用。

这些辅助类型的归属固定：MechanicsConfig、LayoutResult、GenerationComparison 在 `GenerationTypes.h`；LoadResult/SaveResult 在 `MazeIO.h`；ValidationResult/HintResult 在 `SearchTypes.h`；BenchmarkConfig/BenchmarkResult/ExportResult/BenchmarkProgressSink 在 `BenchmarkRunner.h`。基础模型与布局模块使用自己的结构校验结果，不反向包含 SearchTypes。C 的事件载荷只使用公共基础类型和稳定 ID，不反向包含 B 的求解器头文件。

MinHeap 的固定语义：`push(T)` 插入，`pop()` 返回并删除 `std::optional<T>`，`top()` 返回只读指针，空堆分别返回 nullopt/nullptr；`empty/size` 不修改数据。比较器 `less(a,b)==true` 表示 a 应比 b 更早出堆。观察回调接收值或安全副本，不允许通过回调修改堆。算法需要先检查返回值，不使用可能悬空的 top 指针跨越 push/pop。

`MechanicsConfig` 包含 `enabled=false`、钥匙门组数、开关门组数、传送门对数、陷阱数和 `trapPenalty=4`；启用后的默认数量分别为 1、1、1、2。数量为 0 表示不放置该机制；特殊格不够时返回 InvalidInput，不静默减少用户配置。

`IMazeGenerator` 与 `IMazeSolver` 分别使用上述生成和搜索签名的输入与返回对象。BFS/DFS 类可通过配置分发到各自两种实现；不得让递归选项调用非递归实现后仅改名称。

### 4.4 生成算法、种子、难度与比较

**生成算法：**网格边赋正整数权重。通过打乱边 ID 并依次赋 1～E 的权重，保证单次输入中边权唯一。Kruskal 按 `(weight, edgeId)` 升序处理；Prim 默认从起点开始，使用最小堆，每次接入一条跨越“已访问/未访问”集合的最小边。堆中的过期边直接跳过。记录实际使用的算法和种子。

**随机约定：**使用 `std::mt19937`；相同编译与标准库环境下，相同输入可复现。若需跨工具链逐位复现，后续另行固定洗牌实现；本版不对此作保证。禁止使用系统时间覆盖用户给定的种子。

| 比较模式 | 输入约定 | 合理的结果与用途 |
|---|---|---|
| `Effect`，默认 | 尺寸、起终点、基础种子相同；Kruskal 使用 `seed XOR 0x9E3779B9u`，Prim 使用 `seed XOR 0x85EBCA6Bu` 派生边权 | 展示各自随机样本的生成结果与形态；不能把不同权重样本的时间差当成严格的算法优劣证明 |
| `SharedWeights` | 两者使用同一份由原 seed 生成的边权 | 唯一 MST 应相同；比较操作过程与实现正确性；生成性能实验使用此模式 |

两算法生成结果相同可以是正确结果。尤其 SharedWeights 中边权唯一，**不得为了让图片看起来不同而故意破坏 MST 算法**。

**难度预设：**Easy=10×10、Normal=20×20、Hard=30×30，用户修改尺寸后显示 Custom。三种预设除尺寸外，分别优先选择起终点距离较短、中等、较长的候选；最多生成 10 个候选并按基础起终点距离排序，Easy 选最短，Normal 选中位，Hard 选最长。同分取较小候选编号。候选 i 的 seed 为 `seed + i * 0x9E3779B9u`，按 uint32_t 溢出规则计算，i=0…9。记录选中编号和实际距离。Custom 只生成指定种子的一份迷宫。

死胡同比例定义为基础图中度数为 1 的格子数 / V；1×1 的比例为 0。起终点基础距离是未添加机制时的通道步数。上述指标描述结构，不能证明每个 Hard 样本都比每个 Easy 样本更难。

生成比较默认使用 Custom，避免将候选筛选时间混入单次生成耗时。预设的总耗时和选中一次的核心生成耗时分别记录。候选筛选不录制完整追踪；选择候选后按选中种子重新执行一次用于录制，确保动画确实对应最终地图，录制执行不混入候选筛选统计。

### 4.5 搜索算法与特殊机制的精确定义

**基础移动：**每次操作只尝试四邻格。先检查边界和墙壁，再检查目标格的通行条件；合法移动基础代价为 1。朝墙或锁门移动不改变任何状态，也不增加步数和代价。

| 机制 | 状态与规则 | 实现注意 |
|---|---|---|
| 钥匙 `key` | ID 0～3 对应 keysMask 的一位；进入后该位永久置 1 | 钥匙不消耗；重复进入不重复计数；显示已获得状态但不修改 Maze |
| 门 `door` | 进入前必须持有同 ID 钥匙 | 出门不消耗钥匙；同一钥匙可以对应多扇门 |
| 传送门 `portal` | 同 ID 必须恰好两格；进入一端后立即出现在另一端；本次操作仍算一步、代价 1 | 记录入口和落点；落点不会在同一次移动中再次触发传送 |
| 陷阱 `trap` | 每次进入该格额外增加 penalty，默认 4，因此该步代价 5 | 不增加生命值、掉血或随机死亡机制 |
| 开关 `switch` | ID 0～3；每次真正进入该格，切换对应 switchesMask 位 | 站立、提示、绘图和离开该格均不能触发开关 |
| 机关门 `gate` | 对应开关位为 1 时可以进入；初始全部关闭 | 可以有多扇同 ID 机关门；规则作用于进入，不将已站在格内的角色推出 |

一格最多一种特殊类型；起点、终点不放特殊元素。钥匙组和开关组各最多 4，传送门最多 4 对。基础墙壁保持不变，特殊机制仅改变状态转移或移动代价。

搜索键必须是 `(row, col, keysMask, switchesMask)`。仅按坐标设置 visited 会错误剪掉“拿到钥匙后返回”“切换开关后返回”等可行解。

| 算法选项 | 明确实现方式 | 路径保证 |
|---|---|---|
| BFS 非递归 | FIFO 队列，发现新完整状态时标记并记录 parent；按固定方向入队 | 最少操作步数；只在所有边代价相同时也保证最小总代价 |
| BFS 递归 | 一层状态作为当前 frontier；循环扩展整层后，递归处理下一层；不是对每个邻居直接 DFS 式递归 | 与非递归 BFS 同样的最少步数保证；递归深度按层数计算 |
| DFS 递归 | 递归展开完整状态，进入/返回调用都发出事件；全局 visited 防止机制循环 | 找到一条可行路径，不保证最短 |
| DFS 非递归 | 栈帧保留 state 和 nextNeighborIndex，模拟递归调用/返回；不能只把邻居随意反向压栈 | 相同邻居顺序下与递归版一致 |
| A* | 使用 g、h、f=g+h；堆按 `(f,h,insertionSequence)` 稳定排序；松弛更优 g 时更新 parent；跳过过期堆条目；目标出堆才结束 | 最小总代价；无传送门使用 Manhattan，有传送门使用 h=0 |

存在传送门时 Manhattan 可能高估真实代价，因此不能继续声称它保证最优；本版统一退化为 h=0。存在陷阱时 BFS 的最少步数与 A* 的最小总代价可以不同，界面和报告分别显示。

`validateSolvable` 使用无追踪的非递归 BFS 检查“存在可行路径”，不负责最小代价。生成机制地图时，AppController 先生成基础迷宫，再调用 A 放置、B 检查；最多尝试 20 次，布局种子为 `selectedSeed + attempt * 0x85EBCA6Bu`，attempt=0…19。不改变选中的基础墙壁。遇到 InvalidInput 立即返回；取消立即停止；资源限制明确提示，不能当成“确实无解”。全部得到 NoPath 时返回 LayoutUnsolvable。载入的结构合法但无解地图可供 Lab 观察，Game Mode 禁止开始并提示无解。

递归深度达到限制时返回 ResourceLimit，不崩溃、不自动改用另一算法并沿用原名称。所有算法定期检查取消、超时与状态数量上限。

### 4.6 步骤事件与动画合同

`StepEvent` 采用 enum + 类型化载荷，例如 `std::variant`，不用无法校验的任意键值拼接。最小事件集合如下：

| 事件组 | 固定事件 | 必须提供的载荷 |
|---|---|---|
| 生成 | `ConsiderEdge`、`AcceptEdge`、`RejectEdge`、`OpenPassage` | 两端坐标、edgeId、权重；Accept/Reject 的原因 |
| 并查集 | `FindStart`、`ParentChange`、`UnionDone` | 元素 ID、旧/新父节点、根、集合大小 |
| 最小堆 | `HeapPush`、`HeapSwap`、`HeapPop` | heapId、条目稳定 ID、索引、优先级；交换的两个下标 |
| 搜索 | `DiscoverState`、`ExpandState`、`SetParent`、`Backtrack` | 稳定 stateId、坐标、keysMask、switchesMask、父 ID、g/h（适用时） |
| 队列/栈 | `QueuePush`、`QueuePop`、`StackPush`、`StackPop` | 结构 ID、stateId、显示状态；递归 DFS 同样显示调用栈 |
| 路径与机制 | `PathStep`、`CollectKey`、`ToggleSwitch`、`Teleport`、`EnterTrap` | 坐标、动作序号、相关机制 ID、状态变化或附加代价 |
| 生命周期 | `RunStarted`、`RunFinished` | 初始结构信息、最终状态、统计摘要 |

事件序号在一次任务内从 0 单调递增。RunStarted 提供重建初始展示状态所需的信息，后续用增量回放；不能每次操作都复制整个迷宫和所有结构。所有可能进入性能面板的计数由真实操作累计，不通过动画播放次数反推。

录制满 maxTraceEvents 后停止收集更多普通事件，设置 traceTruncated，算法继续运行并正常返回最终结果；GUI 提示“过程记录已截断”，最终路径使用 SearchResult 展示。此上限不等于搜索失败。

**播放语义：**开始计算可在工作线程先生成事件，再由 GUI 定时器回放；暂停/单步控制回放，停止同时取消仍在计算的任务。速度默认每秒 20 个事件，可调 1～200；一帧可处理多个事件。重置销毁旧播放覆盖层、恢复初始模型与结构。新建、载入或模式切换前停止旧任务，旧 taskId 的迟到结果不得污染新界面。无需实现“后退一步”。

### 4.7 Algorithm Lab：实验与性能数据

**实验配置**

- `BenchmarkConfig` 包含任务类型 `Search`/`Generation`、固定地图或生成参数列表、所选算法、`warmupRuns=1`、`measuredRuns=10`、RunLimits；测量次数可设 1～100。
- 搜索实验中，同一用例的所有算法读取相同不可变迷宫、相同起终点、相同初态、相同机制配置和限制，不得逐算法重新随机生成迷宫。
- 生成实验使用 SharedWeights，并对相同尺寸和种子准备相同边权；种子列表默认 `[42,43,44,45,46]`，尺寸列表默认 `[10,20,30]` 的方形网格。批量运行可取消，逐行显示进度。
- 使用 `std::chrono::steady_clock` 计时，内部保存整数 ns，GUI 转换为 ms。关闭事件采集、动画、文件读写和界面刷新后测量核心算法调用；基础邻接生成等必要计算计入，各算法采用相同边界。
- Release 构建用于报告时间。预热不进入统计；每个用例/算法仅在成功测量行上计算 mean、median、sampleStddev，成功数小于 2 时标准差显示 N/A。失败和超限行仍保留，并列出成功/失败数量。

**搜索指标定义**

| 指标 | 计算定义 |
|---|---|
| discoveredStates | 首次发现的完整状态数量，含初态 |
| expandedStates | 实际取出并枚举后继的状态数量；命中目标后直接返回的目标不计扩展 |
| frontierPeak | BFS 队列/按层 frontier、DFS 帧栈、A* 实际堆条目的最大数量；A* 包括尚未弹出的过期条目 |
| recursionDepthPeak | 递归算法的最大活动调用深度；非递归算法显示 N/A |
| steps | 搜索结果的实际操作次数，传送算一次 |
| totalCost | 每次操作基础代价加陷阱附加代价的总和 |
| estimatedAuxBytes | 使用的辅助容器容量×元素大小之和；包含 visited/parent/g/frontier/递归帧的估算；不含输入 Maze、输出路径、GUI 与事件记录 |

空间指标展示“估算”字样，公开计算方式。标准容器节点开销、分配器和调用栈的实际字节无法精确取得时，记录所用估算公式；不得将此值标为进程峰值内存。对空间比较，另列可直接核验的状态数、前沿峰值及递归深度。

递归 BFS 的 frontierPeak 按“当前层尚未处理的状态数 + 已生成下一层状态数”取峰值；保留在递归调用帧中的旧容器仍要计入辅助空间估算。搜索 elapsedNs 的范围从该算法初始化辅助容器开始，到路径恢复完成；路径合法性复核在计时结束后执行，若复核失败则返回 InternalError。生成计时包含枚举边、准备本算法所需边权与辅助结构、生成通道，不含候选难度筛选、事件回放或形态报告绘制。

**导出文件**

| 文件 | 必需列/内容 |
|---|---|
| `search_raw.csv` | caseId、mazeHash、rows、cols、seed、mechanicsSummary、algorithm、runIndex、status、elapsedNs、discoveredStates、expandedStates、frontierPeak、recursionDepthPeak、estimatedAuxBytes、steps、totalCost、pathCoordinates、message |
| `generation_raw.csv` | caseId、rows、cols、seed、comparisonMode、algorithm、runIndex、status、elapsedNs、acceptedEdges、findCount、uniteCount、heapPushCount、heapPopCount、deadEndRatio、baseDistance、message |
| `summary.csv` | taskType、caseId、algorithm、successCount、failureCount、meanNs、medianNs、sampleStddevNs；单次失败值不能按 0 纳入均值 |
| `experiment_meta.json` | 编译器/构建模式、Qt 版本、操作系统、实验配置、时间、输入文件名和内容 SHA-256；未知硬件字段填写 unknown，不能编造 |

仅导出对应任务有数据的 raw 文件，summary 和 meta 必须同时导出。CSV 使用 UTF-8，包含逗号、双引号或换行的字段按标准双引号转义；未知或不适用的数值留空，不能用 0 表示。

理论复杂度以基础图 V/E、扩展状态 S/转移 T 表示：Kruskal 为 `O(E log E + E α(V))`；当前采用候选边懒删除堆的 Prim 为 `O(E log E)`，在网格稀疏图中也可表为 `O(E log V)`。BFS/DFS 为 `O(S+T)`；A* 在本版一致启发函数与懒删除堆实现下按 `O((S+T) log(S+T))` 给出保守上界。若钥匙组 k、开关组 s，则状态上界为 `V×2^(k+s)`；不能把所有特殊机制地图的搜索复杂度仍简单写成只与格子数线性相关。

### 4.8 迷宫 JSON 文件格式

单地图后缀固定为 `.maze.json`，UTF-8，schemaVersion=1。下面是一个**可直接载入的合法 1×2 基础示例**：

```json
{
  "schemaVersion": 1,
  "id": "two_cells",
  "rows": 1,
  "cols": 2,
  "seed": 42,
  "generator": "Kruskal",
  "start": [0, 0],
  "goal": [0, 1],
  "walls": [[13, 7]],
  "specials": []
}
```

| 字段 | 校验要求 |
|---|---|
| `schemaVersion` | 必须为整数 1；不支持的版本返回格式错误 |
| `id` | 非空字符串，用于用例和导出关联 |
| `rows`、`cols` | 整数 1～60；walls 的实际行列必须匹配 |
| `seed` | uint32 范围整数；用于记录，不覆盖已保存的墙壁 |
| `generator` | `Kruskal`、`Prim` 或 `Manual`；外部人工测试图使用 Manual |
| `start`、`goal` | 两个整数 `[row,col]`，必须在网格内 |
| `walls` | 二维整数数组，每个值 0～15；相邻墙一致、外边界封闭 |
| `specials` | 数组；每项包含 `kind`、`at:[row,col]`；key/door/switch/gate/portal 另含 `id`，trap 另含 `penalty`，penalty 为整数 1～99 |

例：`{"kind":"key","at":[1,2],"id":0}`、`{"kind":"trap","at":[2,2],"penalty":4}`。portal 同 ID 恰好两项；door 必须有同 ID key；gate 必须有同 ID switch；特殊格不得重复或覆盖起终点。JSON 缺字段、类型错误、越界、配对不完整均报错，不静默忽略。

载入时只要求结构合法，**不强制 Perfect Maze**，以支持带环或无解的搜索测试；Perfect Maze 是生成算法输出的要求。`MazeIO::load` 可读取普通地图，也可由测试辅助函数从集合中逐个取地图对象。

测试地图集合文件采用顶层 `{ "schemaVersion":1, "cases":[...] }`；每个 case 包含 `caseId`、符合上述结构的 `maze`、`expected`。expected 包含 `reachable`，并按用例填写 `minSteps`、`minCost` 和机制断言；不能把集合文件当成普通单地图在 GUI 中载入。

### 4.9 GUI、线程与错误处理

主窗口至少包括：顶部配置/模式区、中央 MazeView、右侧 StructurePanel、底部播放与状态区；生成比较和性能实验使用独立页签。颜色图例固定包含起点、终点、玩家、已访问、前沿、路径及六种特殊格；同时提供文字或符号，不能只靠颜色区分。

GUI 状态至少有 Idle、Computing、Playing、Paused、Completed、Error。计算期间禁止修改当前任务的 Maze 和参数；停止、取消和关闭窗口仍可用。开始新任务后建立新快照，回放不引用后台容器的可变地址。

文件操作错误区分找不到文件、权限/写入失败、JSON 解析失败、格式不合法。算法错误保留具体状态。工作线程异常捕获后转成 InternalError 并通知界面；任务取消后等待线程退出再释放其模型，不能直接强制终止线程。错误文案不显示虚构的成功路径或性能值。

## 五、建议的并行开发进度

以下按 **14 个开发日**排期，仅为建议节奏，按课程实际截止时间调整。

| 日期 | A：生成与结构 | B：搜索与实验 | C：GUI 与集成 | 里程碑 |
|---|---|---|---|---|
| Day 1 | 确认 Types/Maze、墙壁和生成配置 | 确认 SearchState、路径与机制语义 | 建工程、确认事件/运行控制、画页面布局 | 全员冻结第 4 节第一版合同 |
| Day 2 | 基础模型、UF、Heap | 转移规则基础版、非递归 BFS | 控件与 MazeView，接固定示例 | 固定 1×2 地图可显示与求解 |
| Day 3 | Kruskal、生成检查 | 两种 DFS、路径验证 | 播放器、队列/栈面板 | Kruskal → BFS/DFS → 最终路径贯通 |
| Day 4 | Prim、堆事件 | 递归 BFS、递归限制 | 生成动画、UF/Heap 面板 | 两种生成和四基础搜索全部可调用 |
| Day 5 | 难度、生成比较、JSON | A*、搜索统计 | 比较页、文件保存/载入联调 | A+B、A+C、B+C 小联调 |
| Day 6 | 特殊布局与结构检查 | 全部机制、状态搜索测试 | GameController、键盘、机制显示 | 手动移动与搜索使用同一转移 |
| Day 7 | 与 B 校验机制可解性 | 与 C 联调提示/可解性 | 机制重试、两模式完整集成 | 全员 MVP 演示 |
| Day 8 | 生成指标与算法说明 | BenchmarkRunner、原始记录 | 性能表/图、导出入口 | 性能实验完整闭环 |
| Day 9 | 多种子/边界输入测试 | 特殊机制组合与性能分析 | 暂停/取消/重置/切换稳定性 | 第二轮交叉联调 |
| Day 10 | 修复生成及布局问题 | 修复路径/统计问题 | 端到端、线程、GUI 测试 | 功能冻结 |
| Day 11 | A 回归与文档 | B 回归与报告数据 | 全员问题整合、界面修复 | 核心验收用例通过 |
| Day 12 | 校验演示输入 | 校验导出与报告 | Release 构建、依赖收集、目标机试跑 | 可运行交付包 |
| Day 13 | 生成/结构演示材料 | 搜索/实验演示材料 | README、用户指南、演示整合 | 文档与程序一致 |
| Day 14 | 解释生成设计 | 解释搜索与性能 | 现场启动、整合说明 | 最终交付与演练 |

开发可以先使用**明确标注的临时适配器**联调，但功能冻结前必须替换为真实服务，删除生产入口里的虚假返回值。第一次集成不得拖到最后几天。

## 六、Git 协作与构建方案

### 6.1 分支与公共文件

| 分支 | 用途 | 维护 |
|---|---|---|
| `main` | 可演示、通过验收的稳定版本 | 全员，C 汇总发布 |
| `dev` | 集成与日常联调 | 全员 |
| `feature/generation` | A 的生成、模型、结构 | A |
| `feature/search-lab` | B 的求解、状态规则、性能实验 | B |
| `feature/gui-integration` | C 的界面、控制、公共事件、构建 | C |

每个独立功能附带测试与接口说明后提交合并请求，由至少一位依赖方检查。改公共头文件时更新 interface_contract，先同步依赖方；不要以复制、后缀 `_new` 或另一份坐标类绕过冲突。所有模块在 dev 完成集成后再进入 main。

### 6.2 构建与测试入口

Qt 使用一套 Qt 6 Desktop Widgets 开发套件，编译器必须与 Qt 套件一致，不混用 MSVC 与 MinGW 二进制。CMake 查找 Qt6 的 Widgets 和 Test；默认无需网络下载第三方库。`BUILD_TESTING=ON` 时构建全部测试目标。

建议生成目标：`MazeCore`（模型/生成/搜索）、`MazeLabServices`（实验与控制）、`MazeLab`（Qt 应用），以及 `test_union_find`、`test_min_heap`、`test_generation`、`test_search`、`test_mechanics`、`test_benchmark`、`test_integration`、`test_gui` 八个测试目标。

README 提供通用命令，Qt 的实际安装位置通过用户本机配置或脚本参数传入，不写入仓库：

```bash
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

配置前需确保 Qt 套件可被 CMake 查找；README 分别说明 Qt Creator 套件选择和命令行 CMAKE_PREFIX_PATH 配置。GUI 测试在无显示环境时设置 `QT_QPA_PLATFORM=offscreen`。Windows 打包用同一 Qt 套件的部署工具收集运行库和 platform 插件，并在未配置 Qt 开发环境的目标机器验证；仅交付裸 exe 不算完成打包。

## 七、演示场景与验收用例

### 7.1 答辩演示场景

| 场景 | 操作顺序 | 展示重点 | 讲解主责 |
|---|---|---|---|
| 1. 生成与结构 | 固定 seed 生成 Kruskal → 单步观察 UF → 切 Prim 观察 Heap → 打开生成比较 | Perfect Maze、两种 MST、真实结构操作；说明共享唯一边权时结果相同合理 | A，C 操作 |
| 2. 四种基础搜索 | 同一份基础地图依次运行 BFS 两版、DFS 两版；查看访问与路径坐标 | 队列、调用栈、显式栈、父指针和最少步数保证 | B，C 操作 |
| 3. 特殊机制游戏 | 载入固定机制地图 → 拿钥匙 → 开门 → 开关/机关门 → 传送 → 陷阱 → 到终点 | 玩家完整状态与自动搜索一致；一步传送、陷阱代价正确 | 全员 |
| 4. 性能实验 | 固定地图、多算法、1 次预热+10 次测量 → 看表/图 → 导出 CSV | 公平输入、无动画计时、步数与代价区别、空间估算 | B，C 操作 |

### 7.2 核心验收表

| 用例 | 输入/动作 | 必须观察到的结果 | 负责 |
|---|---|---|---|
| T01 | Kruskal/Prim，各用 1×1、1×10、10×1、10×10，seed 42/43/44 | 全部格子连通、开放边 V−1、墙壁对称、边界封闭 | A |
| T02 | 同环境同算法同参数重复生成 | 墙壁、布局和选中候选一致；耗时可不同 | A |
| T03 | SharedWeights 比较，使用唯一边权 | 两算法最终基础通道集合一致；操作过程可不同 | A/C |
| T04 | Effect 比较 | 展示两份结果、各自实际种子、指标；不要求所有样本图形必然不同 | A/C |
| T05 | 第 4.8 节 1×2 示例；五算法运行 | steps=1、cost=1；坐标 `(0,0)→(0,1)` | B |
| T06 | 起终点相同的 1×1 迷宫 | Success；steps=0；cost=0；只有一个坐标 | B |
| T07 | 结构合法但起终点断开的人工图 | NoPath；无最终路径；GUI 不标为 ResourceLimit | B/C |
| T08 | 带环等代价图，存在两条长度不同的路 | 两版 BFS 最少步数一致；A* 代价与 BFS 一致；DFS 只验证可行性 | B |
| T09 | 比较递归/非递归 DFS 的同一地图与方向顺序 | 首次发现、扩展顺序及最终路径一致；栈过程反映真实实现 | B/C |
| T10 | 钥匙在支路，必须原路返回才能开门 | 同坐标不同 keysMask 不被误剪枝，找到合法解 | A/B |
| T11 | 开关需切换后返回已走过位置 | switchesMask 参与判重；只在进入时切换 | B/C |
| T12 | 成对传送门；进入后检查状态与路径 | 一步到落点，不无限互传；坐标记录包含入口和落点 | B/C |
| T13 | 人工带环图：短路经过高代价陷阱，长路总代价更低 | BFS 得最少步数；A* 得最小总代价；两项分别展示 | B/C |
| T14 | 传送捷径使实际距离小于 Manhattan | A* 使用 h=0；与独立最短代价基准结果一致 | B |
| T15 | 人为降低递归深度/状态数/超时上限 | ResourceLimit，并说明具体原因；不是 NoPath 或崩溃 | B/C |
| T16 | 求解或批量实验中取消；立即新建任务 | 旧任务安全退出；旧结果不覆盖新任务；界面仍可用 | B/C |
| T17 | 播放中暂停、单步、调速、停止、重置 | 显示结构和迷宫同步；最终求解结果不受播放速度影响 | A/B/C |
| T18 | 保存→载入→重新求解；再输入缺字段、坏墙壁、孤立 portal 文件 | 合法图往返一致；错误图返回具体格式错误 | A/B/C |
| T19 | 固定数据运行实验并导出 | 原始次数正确；预热不统计；失败行保留；均值/中位数/样本标准差可复算 | B/C |
| T20 | 全新目标机器构建或启动正式包 | GUI、示例文件、保存/载入、测试和离线运行正常 | C，全员协助 |

T14 的独立代价基准由测试内的小图穷举或独立 Dijkstra 参考实现提供，不能直接调用同一个 A* 当作正确答案。T13 使用带环人工图，因为纯树形迷宫中两点间通道唯一，无法仅靠陷阱构造另一条基础绕行路线。

### 7.3 最低完成清单

- [ ] 所有 R01～R10 已完成；E01～E03 有独立可操作入口与证据。
- [ ] Kruskal/Prim 及自定义 UF/MinHeap 可独立测试。
- [ ] BFS、DFS 的递归和非递归四选项都为真实实现，A* 可运行。
- [ ] 所有成功路径经过逐动作验证，坐标、步数和代价一致。
- [ ] 四大特色与 Game/Lab 两模式可演示。
- [ ] 特殊机制的手动游戏、提示、自动搜索复用同一状态转移。
- [ ] 生成、搜索、数据结构动画均有真实事件来源。
- [ ] 性能表、原始 CSV、实验元数据与复杂度说明齐全。
- [ ] 八个测试目标、README、示例地图、成员文档和正式运行包齐全。
- [ ] 文档与已实现功能一致；未完成项如实记录，不伪造验收结果。

## 八、风险与范围控制

| 风险 | 具体应对与边界 |
|---|---|
| 公共模型不一致 | 第一阶段冻结合同；每个头文件只有一位维护人；接口改动先通知依赖方 |
| 递归 BFS 被写成 DFS | 明确按层递归；使用 T08 的最短步数测试验证 |
| 特殊机制导致状态爆炸 | 状态含 mask；限制组数、状态数、递归深度与时间；达到限制明确返回 |
| 传送导致 A* 不再最优 | 有 portal 统一 h=0；使用独立代价基准验证 |
| 生成比较出现相同迷宫被误判 | 区分 Effect/SharedWeights，承认同一唯一 MST 输入的相同结果 |
| GUI 与搜索规则不一致 | 游戏、提示与求解统一调用 StateTransition |
| 动画开销污染性能结果 | 计时关闭追踪和 GUI；空间统计排除追踪缓存 |
| 事件记录过大 | 增量事件、记录上限和截断提示；最终结果独立于动画记录 |
| 最后集成失败 | Day 3 首条链路，Day 7 MVP；正式数据替换临时适配器 |
| Windows 运行缺库 | 采用与 Qt 一致的编译器；部署运行库/platform 插件并目标机验收 |

时间不足时优先减少界面装饰、动画平滑效果、额外图表样式和超出本规格的机制数量。**不得以装饰功能替代课程基本要求，不削减五算法选项、生成比较、实验数据与路径正确性。** 若必须减少本规格中的四大特色，应在开发前明确修改范围并同步项目说明，而不是交付时隐藏缺失。

## 九、最终交付与交给其他 AI 的执行要求

### 9.1 最终交付包

| 交付项 | 必含内容 | 汇总负责人 |
|---|---|---|
| 完整源码 | 第二节全部必交文件、资源、CMake、测试、示例输入；无生产入口占位实现 | C，A/B 提供各自模块 |
| 桌面程序 | Release 运行包、Qt 必需依赖、示例迷宫；可离线启动 | C |
| 项目说明 | 本开发方案、实际接口合同、三人模块说明、用户指南、README | 各人编写，C 整合 |
| 测试材料 | 八个测试目标、fixtures、个人记录和全组测试报告 | 各人自测，C 汇总 |
| 实验材料 | 真实 raw/summary CSV、experiment_meta.json、性能分析报告 | B，A/C 协作 |
| 展示材料 | 演示脚本、最终 PPT、演示视频；内容与实际程序一致 | 全员 |

打包输出建议为 `dist/MazeLab/`，包含运行程序、依赖和 data；源码交付压缩包保留完整工程。CSV、meta 和视频由真实运行产生；当前项目文档不预先生成虚假结果。

### 9.2 其他 AI 必须遵守的实现要求

将本文件作为单一项目规格。接收任务的 AI 应先读取完整文档，再检查已有工程，然后实现被分配的文件与其测试。

1. **实现真实功能。** 不以界面按钮、硬编码成功路径、随机性能数字、空函数或 TODO 代替完成。不能只交类图或伪代码后声称可运行。
2. **保持合同一致。** 使用第 4 节的坐标、墙壁、枚举、状态、接口、JSON 与 CSV 语义；新增内部辅助类可以，但不能私自更改公共合同。
3. **遵守文件归属。** 做 A/B/C 的局部任务时，先读取已有公共头文件；缺少依赖时列出最小依赖或实现协商后的合同，不另建一份不兼容模型。全项目任务可以按依赖顺序创建全部文件。
4. **按可运行切片实现。** 第一片是“固定地图显示→非递归 BFS→合法路径”；随后补 UF/Heap 与两生成算法、四基础搜索及 A*、真实动画、生成比较、特殊机制、性能实验、打包。
5. **先保证数据与规则正确，再完善界面。** GameController 必须调用 StateTransition；GUI 必须展示真实结果；搜索不得读取控件状态。
6. **完成可复现验证。** 运行对应构建与测试，记录真实结果。构建失败、环境缺失、未测试或未完成的内容要明确列出；不能将“已编写测试”表述为“测试已通过”。
7. **交付说明可核对。** 每次交付列出新增/修改文件、已实现功能、验证命令及结果、剩余问题和依赖方需要采取的操作。接口发生必要变更时同步更新文档和所有调用方。

### 9.3 推荐的 AI 子任务输入

**交给 A 模块实现 AI：**

> 阅读 MazeLab_Project_Plan.md，负责第 2.2 节 A 的全部文件与测试。使用 C++17/Qt 6 工程，遵守第 4 节合同。先交付 Types、Maze、UF、MinHeap 与测试，再实现 Kruskal/Prim、生成服务、布局和 JSON。不得依赖 GUI 或搜索模块；特殊地图的完整可解性校验由应用层调用 B。交付实际文件、构建验证与真实测试记录。

**交给 B 模块实现 AI：**

> 阅读 MazeLab_Project_Plan.md，负责第 2.3 节 B 的全部文件与测试。读取 A/C 已冻结的公共头文件，复用 MinHeap。实现四基础搜索、A*、StateTransition、路径恢复/验证及 BenchmarkRunner。重点遵守递归 BFS 层序、完整状态判重、portal 的 h=0、steps/cost 区分、限制与取消。不得通过虚假结果或仅坐标搜索替代特殊机制。

**交给 C 模块实现 AI：**

> 阅读 MazeLab_Project_Plan.md，负责第 2.4 节 C 的全部文件、测试和工程集成。先建立公共事件/控制合同及可构建工程，再接入真实 A/B 服务。实现两模式、真实动画、UF/Heap/Queue/Stack 面板、生成比较、性能实验、文件操作、取消/重置与打包。GameController 复用 B 的规则，工作线程不操作控件。用第 7 节用例验收，并如实记录结果。

如果由一个 AI 实现全项目，仍须保留上述目录与逻辑职责，按依赖顺序完成全部文件，并通过完整构建、测试和端到端验收后再报告完成。
