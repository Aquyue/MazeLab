#pragma once
#include "search/MazeSolver.h"
namespace mazelab {
class DfsSolver final : public IMazeSolver {
  public:
    SearchResult solve(const Maze&, const SolveConfig&, RunControl&, StepSink = {}) const override;
    SearchResult solveIterative(const Maze&, const SolveConfig&, RunControl&, StepSink = {}) const;
    SearchResult solveRecursive(const Maze&, const SolveConfig&, RunControl&, StepSink = {}) const;
};
} // namespace mazelab
