#pragma once
#include "common/Maze.h"
#include "common/RunControl.h"
#include "common/StepEvent.h"
#include "search/SearchTypes.h"
namespace mazelab {
class IMazeSolver {
  public:
    virtual ~IMazeSolver() = default;
    virtual SearchResult solve(const Maze&, const SolveConfig&, RunControl&,
                               StepSink = {}) const = 0;
};
} // namespace mazelab
