#pragma once
#include "common/Maze.h"
#include "generation/GenerationTypes.h"
#include <cstdint>

namespace mazelab {

// 特殊机制布局：只负责按配置放置与结构校验，不判断完整状态可解性。
// 可解性由 B 的 SearchService 判定，重试由 C 的控制器组织。
class SpecialLayout {
  public:
    static LayoutResult place(const Maze& baseMaze, const MechanicsConfig& config,
                              std::uint32_t seed);
    static StructureValidation validateLayout(const Maze& maze, const MechanicsConfig& config);
};

} // namespace mazelab
