#include "app/GameController.h"
namespace mazelab {
void GameController::loadMaze(const Maze& maze) {
    maze_ = maze;
    reset();
}
void GameController::reset() {
    steps_ = 0;
    totalCost_ = 0;
    if (!maze_) {
        state_ = {};
        won_ = false;
        return;
    }
    state_ = StateTransition::initialState(*maze_);
    won_ = StateTransition::isGoal(*maze_, state_);
}
std::optional<Move> GameController::move(Direction direction) {
    if (!maze_ || won_) {
        return std::nullopt;
    }
    auto result = StateTransition::tryMove(*maze_, state_, direction);
    // 移动失败，不改变玩家状态
    if (!result) {
        return std::nullopt;
    }
    // 更新玩家状态
    state_ = result->after;
    // 更新统计数据
    ++steps_;
    totalCost_ += result->cost;
    // 检查是否抵达终点
    won_ = StateTransition::isGoal(*maze_, state_);
    return result;
}
HintResult GameController::hint(RunControl& control) const {
    if (!maze_) {
        HintResult result;
        result.status = SearchStatus::InvalidInput;
        result.message = "No maze loaded";
        return result;
    }
    return SearchService::hint(*maze_, state_, control);
}
} // namespace mazelab
