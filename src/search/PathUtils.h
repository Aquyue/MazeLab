#pragma once
#include "common/Maze.h"
#include "search/SearchTypes.h"
namespace mazelab {
class PathUtils {
  public:
    static SearchResult reconstruct(const SearchState& initial, const SearchState& goal,
                                    const ParentMap& parents);
    static ValidationResult validate(const Maze& maze, const SearchResult& result);
    static std::string toCoordinateText(const std::vector<Position>& coordinates);
};
} // namespace mazelab
