#pragma once
#include "search/MazeSolver.h"
namespace mazelab {
class AStarSolver final : public IMazeSolver {
  public:
    SearchResult solve(const Maze&, const SolveConfig&, RunControl&, StepSink = {}) const override;
};
} // namespace mazelab
