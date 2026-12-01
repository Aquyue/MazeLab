# A 模块测试记录

> 状态：**未执行**。本文只登记"应该怎么跑、要记录什么"，不填写任何未实际执行的结果。
> 方案 2.2 节的要求是"不得填写未执行的'全部通过'"。跑完请按下面的表格逐项补真实输出。

## 1. 环境登记（跑之前先填）

| 项目 | 值 |
|---|---|
| 操作系统 | 待填（例：Windows 11 23H2 / Ubuntu 24.04） |
| 编译器 | 待填（例：MSVC 19.40 / g++ 13.2） |
| CMake | 待填（需 ≥ 3.20） |
| Qt6 | 待填（Core/Test 是否找到，或 `MAZELAB_ENABLE_QT=OFF`） |
| Python3 | 待填（fixture 生成脚本需要） |
| 代码版本 | 待填（`git rev-parse --short HEAD`） |

## 2. 构建与测试命令

Windows PowerShell：

```powershell
cmake -S . -B build -DMAZELAB_ENABLE_QT=OFF
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Linux：

```bash
cmake -S . -B build -DMAZELAB_ENABLE_QT=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

只跑 A 的三套：

```powershell
ctest --test-dir build -C Release -R "test_union_find|test_min_heap|test_generation" --output-on-failure
.\build\Release\test_generation.exe
```

装了 Qt6 时去掉 `-DMAZELAB_ENABLE_QT=OFF`，测试会换成 Qt Test 包装跑同一批用例。

## 3. 用例执行登记

| 套件 | 用例数 | 结果 | 耗时 | 备注 |
|---|---|---|---|---|
| `test_union_find` | 8 | 待填 | 待填 | 初始化 / 合并 / 路径压缩 / 按大小合并 / 非法索引 / 计数 / 事件 / 配额 |
| `test_min_heap` | 7 | 待填 | 待填 | 空堆 / 升序 / 重复优先级 / 自定义比较器 / 随机对拍 / 观察者 / 容量 |
| `test_generation` | 17 | 待填 | 待填 | 1×1、1×N、N×1 / 多尺寸多种子 / 复现 / 形态差异 / SharedWeights / Effect / JSON 往返 / 带机制往返 / 坏文件 / 布局 / 布局错误 / 参数非法 / 取消 / 事件流 / 配额为 0 / 难度预设 / 生成器直调 |

## 4. 回归约束（每次改动 A 的公共头文件后必须重跑）

```powershell
ctest --test-dir build -C Release --output-on-failure
```

B 的三套 `test_search`、`test_mechanics`、`test_benchmark` 必须同时保持通过。
改动点若涉及 `Types.h`、`Maze.h`、`MinHeap.h`、`GenerationTypes.h`，在下面的"影响面"列写明。

## 5. 缺陷记录

| 编号 | 发现时间 | 现象 | 定位 | 修复 | 回归用例 |
|---|---|---|---|---|---|
| A-001 | 待填 | 待填 | 待填 | 待填 | 待填 |

## 6. 示例数据核对

`data/demo_perfect.maze.json`、`data/demo_mechanics.maze.json` 由 `tools/make_demo_mazes.py` 生成，脚本内置四项自检：墙壁 0..15、外边界封闭、相邻墙对称、连通且开放边数 = V−1，另加机制配对检查。生成时输出：

```
demo_perfect.maze.json  : 10x10, seed 42, specials 0
demo_mechanics.maze.json: 10x10, seed 7, specials 7
both files passed symmetry / exterior / perfect-maze / pairing checks
```

注意：这两项是**结构自检**，机制地图的完整状态可解性仍需用 B 的 `SearchService::validateSolvable` 确认，确认结果补在下面：

| 文件 | 结构自检 | B 的可解性校验 |
|---|---|---|
| `demo_perfect.maze.json` | 通过 | 待填 |
| `demo_mechanics.maze.json` | 通过 | 待填 |

## 7. 性能数据（可选）

`GenerationService` 已在 `metrics` 中给出 `elapsedNs`、`candidateEdges`、`acceptedEdges`、`findCount`/`uniteCount`、`heapPushCount`/`heapPopCount`、`deadEndRatio`、`baseDistance`。如需对比表，请在实际跑过的机器上记录，不要凭空估算：

| 尺寸 | 算法 | 种子 | 耗时(ms) | 接受边 | find/unite 或 push/pop |
|---|---|---|---|---|---|
| 10×10 | Kruskal | 42 | 待填 | 待填 | 待填 |
| 10×10 | Prim | 42 | 待填 | 待填 | 待填 |
| 20×20 | Kruskal | 42 | 待填 | 待填 | 待填 |
| 20×20 | Prim | 42 | 待填 | 待填 | 待填 |
| 30×30 | Kruskal | 42 | 待填 | 待填 | 待填 |
| 30×30 | Prim | 42 | 待填 | 待填 | 待填 |
