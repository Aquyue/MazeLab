# A/B Release 联合实验

2026-12-02 实际运行产生。完整环境与 UTC 时间见两个 experiment_meta.json。

- `search/search_raw.csv`：1250 次测量、125 组汇总，覆盖 25 张固定输入和五算法。1150 Success、100 个来自固定无解图的 NoPath。
- `generation/generation_raw.csv`：300 次真实生成、30 组汇总，尺寸 10/20/30、种子 42..46、Kruskal/Prim，全部 Success。
- `inputs/`：6 张真实生成地图、2 张带全部机制并经过 B 可解性检查的地图。其他固定输入来自 tests/fixtures 和 data；每份输入的文件哈希及模型哈希在搜索 meta 中记录。

每组 1 次预热、10 次测量；预热排除。生成使用 Custom/SharedWeights，不采集事件。未知硬件字段为 unknown。CSV 使用 UTF-8，失败路径/不适用的数值留空。

从仓库根目录复算：

```powershell
python .\tools\verify_benchmark.py .\docs\experiments\AB_release
```

重新产生数据：

```powershell
.\build-integration\Release\mazelab_benchmark.exe .\docs\experiments\AB_release all
```

重新生成会覆盖本目录相应数据，并记录新的实际时间；原始数值只描述当次运行，不能用来断言通用性能优劣。
