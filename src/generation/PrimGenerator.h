#pragma once
#include "generation/MazeGenerator.h"

namespace mazelab {

// Prim：已访问集合 + 候选边最小堆，跳过指向已访问格的过期边，每次接入一个未访问格。
class PrimGenerator final : public IMazeGenerator {
  public:
    using IMazeGenerator::generate;
    const char* name() const override {
        return "Prim";
    }
    GenerateResult generate(const GenerateConfig& config, RunControl& control,
                            EventEmitter& events) const override;
};

} // namespace mazelab
