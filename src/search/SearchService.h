#pragma once
#include "search/MazeSolver.h"
namespace mazelab {
class SearchService {
  public:
    static SearchResult solve(const Maze&, const SolveConfig&, RunControl&, StepSink = {});
    static ValidationResult validateSolvable(const Maze&, RunControl&);
    static HintResult hint(const Maze&, const SearchState&, RunControl&);
};
} // namespace mazelab
