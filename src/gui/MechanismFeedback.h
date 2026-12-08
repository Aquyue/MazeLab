#pragma once
#include "search/StateTransition.h"
#include <string>
namespace mazelab {
enum class FeedbackKind { Key, Switch, Trap, Portal, LockedDoor, LockedGate };
struct MechanismFeedback {
    FeedbackKind kind;
    Position entered, after;
    int id = 0, extraCost = 0;
    bool on = false;
    std::vector<Position> related;
    std::string text;
    int durationMs = 300;
};
std::optional<MechanismFeedback> feedbackForMove(const Maze&, const Move&);
std::optional<MechanismFeedback> feedbackForBlockedMove(const Maze&, const SearchState&, Direction);
} // namespace mazelab
