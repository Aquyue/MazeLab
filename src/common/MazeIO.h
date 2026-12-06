#pragma once
#include "common/Maze.h"
#include <filesystem>
#include <optional>
#include <string>

#ifdef MAZELAB_WITH_QT
#include <QString>
#endif

namespace mazelab {
// 单地图文件（.maze.json）的载入/保存结果。错误码固定，界面直接展示 message。
// 所有结果对象自带数据，不持有服务函数局部变量的引用。
struct LoadResult {
    bool success = false;
    std::string errorCode; // NotFound / ReadError / ParseError / SchemaError / InternalError
    std::string message;
    std::string path;
    std::optional<Maze> maze;
    explicit operator bool() const {
        return success;
    }
};

struct SaveResult {
    bool success = false;
    std::string errorCode; // InvalidModel / WriteError / InternalError
    std::string message;
    std::string path;
    explicit operator bool() const {
        return success;
    }
};

// 方案 4.8 节格式的实现。只依赖标准库和可选的 Qt Core（QString 重载），不依赖 Qt Widgets。
// 载入只要求结构合法，不要求 Perfect Maze；缺字段、类型错误、越界、配对不完整一律报错，
// 不静默修复、不补默认值、不把坏文件当成成功载入。
class MazeIO {
  public:
    static LoadResult load(const std::filesystem::path& filePath);
    static SaveResult save(const Maze& maze, const std::filesystem::path& filePath);

    // 供测试与界面预览使用：直接读写内存文本，不经过文件系统。
    static LoadResult parse(const std::string& text, const std::string& originPath = "<memory>");
    static std::string serialize(const Maze& maze);

#ifdef MAZELAB_WITH_QT
    static LoadResult load(const QString& filePath);
    static SaveResult save(const Maze& maze, const QString& filePath);
#endif
};
} // namespace mazelab
