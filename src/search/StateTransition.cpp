#include "search/StateTransition.h"
namespace mazelab {
SearchState StateTransition::initialState(const Maze& maze) {
    return {maze.start, 0, 0};
}
bool StateTransition::validState(const Maze& maze, const SearchState& state) {
    return maze.contains(state.pos) && (state.keysMask & ~15u) == 0 &&
           (state.switchesMask & ~15u) == 0;
}
std::optional<Move> StateTransition::tryMove(const Maze& maze, const SearchState& state,
                                             Direction d) {
    if (!validState(maze, state))
        return std::nullopt;
    if (!maze.canMove(state.pos, d)) {
        const auto landing = maze.stairNeighbor(state.pos);
        const auto* stair = maze.stairAt(state.pos);
        if (landing && d == (state.pos == stair->lower ? stair->ascent() : opposite(stair->ascent())))
            return Move{state, *landing, {*landing, state.keysMask, state.switchesMask}, 3, false, true};
        return std::nullopt;
    }
    Position entered = adjacent(state.pos, d);
    Move move{state, entered, {entered, state.keysMask, state.switchesMask}, 1, false};
    const auto& item = maze.cell(entered).special;
    if (!item)
        return move;
    const auto& e = *item;
    if (e.kind != SpecialKind::Trap && (e.id < 0 || e.id > 3))
        return std::nullopt;
    auto bit = e.kind == SpecialKind::Trap ? 0u : (1u << e.id);
    switch (e.kind) {
    case SpecialKind::Key:
        move.after.keysMask |= bit;
        break;
    case SpecialKind::Door:
        if (!(state.keysMask & bit))
            return std::nullopt;
        break;
    case SpecialKind::Switch:
        move.after.switchesMask ^= bit;
        break;
    case SpecialKind::Gate:
        if (!(state.switchesMask & bit))
            return std::nullopt;
        break;
    case SpecialKind::Trap:
        if (e.penalty < 1 || e.penalty > 99)
            return std::nullopt;
        move.cost += e.penalty;
        break;
    case SpecialKind::Portal: {
        auto partner = maze.portalPartner(entered, e.id);
        if (!partner)
            return std::nullopt;
        move.after.pos = *partner;
        move.teleported = true;
        break;
    }
    default:
        return std::nullopt;
    }
    return move;
}
std::vector<Move> StateTransition::neighbors(const Maze& maze, const SearchState& state) {
    std::vector<Move> result;
    result.reserve(4);
    for (auto d : directions)
        if (auto move = tryMove(maze, state, d))
            result.push_back(*move);
    return result;
}
bool StateTransition::isGoal(const Maze& maze, const SearchState& state) {
    return state.pos == maze.goal;
}
} // namespace mazelab
