#include "gui/MechanismFeedback.h"
namespace mazelab {
std::optional<MechanismFeedback> feedbackForMove(const Maze& maze, const Move& move) {
    if (!maze.contains(move.entered))
        return {};
    auto item = maze.cell(move.entered).special;
    if (!item)
        return {};
    const auto& e = *item;
    MechanismFeedback f{};
    f.entered = move.entered;
    f.after = move.after.pos;
    f.id = e.id;
    auto name = std::to_string(e.id + 1);
    switch (e.kind) {
    case SpecialKind::Key:
        if (move.from.keysMask == move.after.keysMask)
            return {};
        f.kind = FeedbackKind::Key;
        f.text = "Collected Key " + name;
        for (auto other : maze.specials())
            if (other.kind == SpecialKind::Door && other.id == e.id)
                f.related.push_back(other.at);
        break;
    case SpecialKind::Switch:
        f.kind = FeedbackKind::Switch;
        f.on = (move.after.switchesMask & (1u << e.id)) != 0;
        f.text = "Switch " + name + (f.on ? " ON | Gate Open" : " OFF | Gate Closed");
        for (auto other : maze.specials())
            if (other.kind == SpecialKind::Gate && other.id == e.id)
                f.related.push_back(other.at);
        break;
    case SpecialKind::Trap:
        f.kind = FeedbackKind::Trap;
        f.extraCost = move.cost - 1;
        f.text = "+" + std::to_string(f.extraCost) + " Cost";
        f.durationMs = 700;
        break;
    case SpecialKind::Portal:
        if (!move.teleported)
            return {};
        f.kind = FeedbackKind::Portal;
        f.durationMs = 450;
        f.text = "Portal " + name + ": (" + std::to_string(f.entered.row) + ", " +
                 std::to_string(f.entered.col) + ") -> (" + std::to_string(f.after.row) + ", " +
                 std::to_string(f.after.col) + ")";
        break;
    default:
        return {};
    }
    return f;
}
std::optional<MechanismFeedback> feedbackForBlockedMove(const Maze& maze, const SearchState& s,
                                                        Direction d) {
    if (!StateTransition::validState(maze, s) || !maze.canMove(s.pos, d))
        return {};
    auto pos = adjacent(s.pos, d);
    auto e = maze.cell(pos).special;
    if (!e || e->id < 0 || e->id > 3)
        return {};
    auto bit = 1u << e->id;
    MechanismFeedback f{};
    f.entered = f.after = pos;
    f.id = e->id;
    f.durationMs = 240;
    if (e->kind == SpecialKind::Door && !(s.keysMask & bit)) {
        f.kind = FeedbackKind::LockedDoor;
        f.text = "Requires Key " + std::to_string(e->id + 1);
    } else if (e->kind == SpecialKind::Gate && !(s.switchesMask & bit)) {
        f.kind = FeedbackKind::LockedGate;
        f.text = "Activate Switch " + std::to_string(e->id + 1);
    } else
        return {};
    return f;
}
} // namespace mazelab
