#include "search/PathUtils.h"
#include "search/StateTransition.h"
#include <algorithm>
#include <sstream>
namespace mazelab {
SearchResult PathUtils::reconstruct(const SearchState& initial, const SearchState& goal,
                                    const ParentMap& parents) {
    SearchResult result;
    SearchState state = goal;
    std::size_t links = 0;
    while (state != initial) {
        if (++links > parents.size()) {
            result.message = "cycle in parent chain";
            return result;
        }
        auto it = parents.find(state);
        if (it == parents.end() || it->second.after != state) {
            result.message = "missing or inconsistent parent";
            return result;
        }
        result.moves.push_back(it->second);
        state = it->second.from;
    }
    std::reverse(result.moves.begin(), result.moves.end());
    result.statePath.push_back(initial);
    result.coordinates.push_back(initial.pos);
    for (const auto& move : result.moves) {
        result.statePath.push_back(move.after);
        result.coordinates.push_back(move.entered);
        if (move.teleported)
            result.coordinates.push_back(move.after.pos);
        result.totalCost += move.cost;
    }
    result.steps = result.moves.size();
    result.status = SearchStatus::Success;
    return result;
}
ValidationResult PathUtils::validate(const Maze& maze, const SearchResult& result) {
    if (result.status != SearchStatus::Success)
        return {SearchStatus::InvalidInput, "cannot validate a failed search"};
    if (auto s = maze.validateStructure(); !s)
        return {SearchStatus::InvalidInput, s.message};
    if (result.statePath.empty() || result.steps != result.moves.size() ||
        result.statePath.size() != result.steps + 1)
        return {SearchStatus::InvalidInput, "path size mismatch"};
    auto state = result.statePath.front();
    if (!StateTransition::validState(maze, state))
        return {SearchStatus::InvalidInput, "invalid initial state"};
    std::vector<Position> coordinates{state.pos};
    std::int64_t cost = 0;
    for (std::size_t i = 0; i < result.moves.size(); ++i) {
        const auto& move = result.moves[i];
        bool valid = false;
        for (auto d : directions) {
            auto actual = StateTransition::tryMove(maze, state, d);
            if (actual && *actual == move) {
                valid = true;
                break;
            }
        }
        if (!valid || move.after != result.statePath[i + 1])
            return {SearchStatus::InvalidInput,
                    "illegal move or state at action " + std::to_string(i)};
        coordinates.push_back(move.entered);
        if (move.teleported)
            coordinates.push_back(move.after.pos);
        cost += move.cost;
        state = move.after;
    }
    if (!StateTransition::isGoal(maze, state) || coordinates != result.coordinates ||
        cost != result.totalCost)
        return {SearchStatus::InvalidInput, "goal/coordinates/cost mismatch"};
    return {SearchStatus::Success, {}};
}
std::string PathUtils::toCoordinateText(const std::vector<Position>& positions) {
    std::ostringstream out;
    const bool multiFloor = std::any_of(positions.begin(), positions.end(),
                                       [](Position p) { return p.floor != 0; });
    for (std::size_t i = 0; i < positions.size(); ++i) {
        if (i)
            out << " -> ";
        out << '(' << positions[i].row << ',' << positions[i].col;
        if (multiFloor)
            out << ',' << positions[i].floor;
        out << ')';
    }
    return out.str();
}
} // namespace mazelab
