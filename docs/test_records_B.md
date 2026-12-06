# B 模块实际测试记录

2026-12-02 更新：A/B 已在本地 dev 接通，B 的三个原测试和新增 test_integration 全部通过；生成实验默认调用真实 GenerationService。最新状态与 1250+300 条联合数据见 [联合报告](AB_integration_report.md)。以下保留 12 月 1 日独立 B 模块的原始记录。

日期：2026-12-01。源码分支：feature/search-lab。本记录只覆盖已执行的 B 模块测试。

## 环境

Windows x64；Visual Studio 2022/MSVC 19.38.33145；Windows SDK 10.0.26100.0；C++17，CMake 使用 Visual Studio 17 2022 生成器。确切 Release 实验编译标识、操作系统和时间另见 experiments/B_release/experiment_meta.json。

本机未找到 Qt6 Core/Test 开发套件；已验证的是标准 C++/CTest 模式。Qt Test 包装器、QString 导出适配尚未在 Qt 环境运行，不声称 Qt GUI 或全项目集成已通过。

## 构建与执行命令

从仓库根目录执行（脚本能自动发现 PATH 或 Visual Studio 内的 CMake）：

```powershell
.\tools\build_b.ps1 -Configuration Release
.\tools\build_b.ps1 -Configuration Debug
.\build\Release\mazelab_benchmark.exe .\docs\experiments\B_release
python .\tools\verify_benchmark.py
```

通用 CMake 对应命令：

```text
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

## 已执行用例

| 目标 | 覆盖 | 实际结果 |
|---|---|---|
| test_search | 五算法、1×1/1×2、断路、带环、BFS 层序、DFS 两版事件顺序及出栈重放、路径篡改、深度/状态/超时限制、跨线程取消、事件截断、异常保留计数、60×60 边界、自定义堆回放 | Release/Debug 均通过 |
| test_mechanics | 钥匙支路返回、开关再次进入、门的进入语义、一步传送及入口坐标、portal h=0、陷阱代价、当前状态提示、全部机制手动重放、200 张固定种子随机图与独立 Dijkstra 对照 | Release/Debug 均通过 |
| test_benchmark | 固定数据统计、SHA-256 已知向量/长输入、公平初态和限制、预热排除、失败保留、CSV 转义/中文路径、导出失败、取消、输入哈希、生成适配与异常状态 | Release/Debug 均通过 |

测试编译期间会读取两份真实 JSON fixture 集合，转换为 C++ 模型数据；每张地图在测试中还检查结构并对照期望可达性/步数/代价。生成实验测试中的小图适配器仅检验 BenchmarkRunner 的接口，不作为 A 的算法实现或性能数据。

## 实验与独立核验

Release 实验：15 个用例 × 5 算法 × 10 次 = 750 条测量，另每组预热 1 次。75 组汇总。650 条 Success、100 条 NoPath；后者来自 disconnected 与 locked_key 两个预期无解用例。预热不在 raw 中。

`verify_benchmark.py` 使用 Python csv/json/statistics/hashlib 独立重算所有成功次数、均值、中位数、样本标准差，检查失败行空值、输入文件 SHA-256 和 12 张固定地图的规范化 SHA-256。实际输出 PASS。

## 本次发现并修复

1. 首次编译发现 const cell 函数定义与声明不一致，已修正并重编译。
2. 传送索引改为构造时维护，避免只读搜索中写惰性缓存以及每步传送扫描整图。
3. 异常返回保留已累计统计；无效生成适配的“Success”在 CSV 中正确显示 InternalError。
4. DFS 成功返回时也记录逐层出栈；递归/显式栈重放顺序一致。
5. 规范化地图哈希按行列排序特殊格，独立核验也按同一公开规则处理；源文件哈希始终是原始字节的 SHA-256。

6. 关闭追踪时直接跳过状态事件载荷构造和堆观察副本，确保无追踪的基线计时不混入动画数据准备。

最终回归：Release 三目标全通过（0.18 秒），Debug 三目标全通过（0.49 秒）；最终源码重新生成的 750 条实验记录通过独立复算。测试时长仅作为本次日志，不是性能阈值。

## 尚待其他模块集成验证

A 的真实 MinHeap/模型扩展合入、GenerationService 生成实验、MazeIO JSON 文件往返；C 的 Qt 界面、播放器、GameController、GUI 线程调度和整包部署。这些项目不在本次测试的“通过”范围内。
