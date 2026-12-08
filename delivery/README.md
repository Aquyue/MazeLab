# MazeLab 分包交付

版本标签：`v2026.12.08`。完整集成分支：`feature/gui-integration`。

[GitHub 下载页面](https://github.com/Aquyue/MazeLab/releases/tag/v2026.12.08)

| 分组 | 压缩包 | 内容 |
|---|---|---|
| 01 Generation | MazeLab-Generation-Source.zip | common / generation 为主体；完整求解与工作流依赖位于 deps；独立 CMake 和生成/布局测试 |
| 02 Solving | MazeLab-Solving-Source.zip | common / search / lab 为主体；生成器及工作流依赖位于 deps；独立 CMake、搜索/机关/实验测试与 benchmark CLI |
| 03 GUI | MazeLab-GUI-Source.zip | 当前完整项目源码、资源、12 组测试、构建与启动脚本；需要自行安装 Qt 开发套件 |
| 03 GUI | MazeLab-Windows-x64.zip | Release exe、Qt DLL / 插件、VC++ 运行库、示例地图、字体许可和启动入口 |

每个包包含 PACKAGE_MANIFEST.json，记录源提交和文件 SHA-256。交付目录另有 SHA256SUMS.txt 与 release_manifest.json。模块包的 deps 是相同版本的真实公共依赖，不是重新实现或另一套机制规则。

源码包均使用 C++17。生成源码包不需要 Qt / Python；求解源码包需要 Python 3 生成测试 fixtures。GUI 源码包需要 Qt 6 MSVC 2022 x64、CMake、Python 3 和 Visual Studio C++ 工具。详见各包 README。

Windows 运行包请先完整解压，再双击 Start MazeLab.cmd。默认预览地图、字体和地板图集嵌入程序，data 另提供可打开的示例。软件保持二维网格；不包含 3D 模式。

## 重新打包

先用 tools/build_gui.ps1 构建并通过 12 组测试，然后：

```powershell
python tools/package_delivery.py --output 'F:/ZXY/Desktop/MazeLab_交付_2026-12-08' --tag v2026.12.08
```

输出目录须不存在，避免覆盖旧交付。打包器只收录 Git 跟踪或明确未忽略的项目文件，不含 .git、build 目录、Qt 开发套件与临时测试缓存。运行包用本机 windeployqt 部署，并复制匹配的 VC++ CRT。

## 验证记录

完整项目：Release 构建与 12 组 CTest 通过，原生 Windows 的 QT_SCALE_FACTOR=1 / 1.5 GUI 验证通过。分包需另从压缩包解压后进行独立构建 / CRC / 文件哈希检查，运行包在独立目录清除 Qt 开发环境路径后验证启动。此次交付的实际结果附于 release_manifest.json 和 VALIDATION.md。
