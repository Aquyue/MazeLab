#pragma once
#include "common/Maze.h"
#include "search/SearchTypes.h"
namespace mazelab {
class StateTransition {
  public:
    static SearchState initialState(const Maze& maze);
    static bool validState(const Maze& maze, const SearchState& state);
    static std::optional<Move> tryMove(const Maze& maze, const SearchState& state,
                                       Direction direction);
    static std::vector<Move> neighbors(const Maze& maze, const SearchState& state);
    static bool isGoal(const Maze& maze, const SearchState& state);
};
} // namespace mazelab
