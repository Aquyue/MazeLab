#pragma once
#include "common/Maze.h"
#include "common/RunControl.h"
#include "generation/GenerationTypes.h"
#include <cstdint>
#include <functional>
namespace mazelab {
struct ProgressionValidation {
    GenerationStatus status = GenerationStatus::InternalError;
    std::string message;
    explicit operator bool() const {
        return status == GenerationStatus::Success;
    }
};
// Builds mandatory, staged controls on unchanged base walls. Full-state solving
// remains in MazeWorkflow. A null control keeps the original three-argument API.
class SpecialLayout {
  public:
    // Optional full-state check. LayoutUnsolvable rejects only this candidate.
    using SolverValidation = std::function<ProgressionValidation(const Maze&)>;
    static LayoutResult place(const Maze& baseMaze, const MechanicsConfig& config,
                              std::uint32_t seed, RunControl* control = nullptr,
                              const SolverValidation& validate = {});
    // General structure/count check, also usable for older non-staged maps.
    static StructureValidation validateLayout(const Maze&, const MechanicsConfig&);
    // Quality contract for newly generated layouts only; never used by MazeIO.
    static ProgressionValidation validateProgression(const Maze&, RunControl* control = nullptr);
};
} // namespace mazelab
