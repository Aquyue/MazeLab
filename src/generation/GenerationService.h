#pragma once
#include "common/RunControl.h"
#include "common/StepEvent.h"
#include "generation/GenerationTypes.h"

namespace mazelab {

// 生成服务：算法分发、难度预设、种子派生、形态统计、两种比较模式。
class GenerationService {
  public:
    static GenerateResult generateFourFloors(const GenerateConfig&, RunControl&);
    static GenerateResult generateBase(const GenerateConfig& config, RunControl& control,
                                       StepSink sink = {});
    static GenerationComparison compare(const GenerateConfig& config, RunControl& control,
                                        StepSink sink = {});
    static GenerateConfig difficultyPreset(Difficulty difficulty, std::uint32_t seed);
};

} // namespace mazelab
