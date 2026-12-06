#pragma once
#include "generation/GenerationService.h"
#include "search/SearchTypes.h"
namespace mazelab {
struct WorkflowConfig {
    GenerateConfig generation;
    MechanicsConfig mechanics;
};
struct WorkflowResult {
    GenerationStatus status = GenerationStatus::InternalError;
    std::optional<Maze> maze;
    GenerateResult base;
    std::size_t layoutAttempts = 0;
    std::optional<std::uint32_t> layoutSeed;
    std::optional<SearchStatus> validationStatus;
    std::string message;
};
// Headless A/B orchestration. C can reuse it from a worker thread.
class MazeWorkflow {
  public:
    static WorkflowResult generate(const WorkflowConfig&, RunControl&, StepSink = {});
};
} // namespace mazelab
