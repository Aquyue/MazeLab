#pragma once
#include "generation/MazeGenerator.h"

namespace mazelab {

// Kruskal：枚举网格边、按边权排序、并查集判环，接受 V-1 条边后停止。
class KruskalGenerator final : public IMazeGenerator {
  public:
    using IMazeGenerator::generate;
    const char* name() const override {
        return "Kruskal";
    }
    GenerateResult generate(const GenerateConfig& config, RunControl& control,
                            EventEmitter& events) const override;
};

} // namespace mazelab
