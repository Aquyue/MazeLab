#pragma once
#include "common/Maze.h"
#include "common/RunControl.h"
#include "search/StateTransition.h"
#include "search/SearchService.h"
#include "search/SearchTypes.h"
#include <cstddef>
#include <cstdint>
#include <optional>
namespace mazelab {

class GameController final {
  public:
    // 加载迷宫
    void loadMaze(const Maze& maze);
    // 重新开始游戏
    void reset();
    // 尝试移动玩家
    std::optional<Move> move(Direction direction);
    // 获取下一步提示
    HintResult hint(RunControl& control) const;
    std::optional<SpecialElement> specialAt(Position position) const {
        if (!maze_ || !maze_->contains(position)) return std::nullopt;
        return maze_->cell(position).special;
    }
    std::optional<Maze> mazeSnapshot() const { return maze_; }
    // 获取当前游戏状态
    const SearchState& state() const noexcept {
        return state_;
    }
    // 获取移动步数
    std::size_t steps() const noexcept {
        return steps_;
    }
    // 获取总代价
    std::int64_t totalCost() const noexcept {
        return totalCost_;
    }
    // 是否已经通关
    bool won() const noexcept {
        return won_;
    }
    // 是否已经加载迷宫
    bool hasMaze() const noexcept {
        return maze_.has_value();
    }
  private:
    std::optional<Maze> maze_;
    SearchState state_;
    std::size_t steps_ = 0;
    std::int64_t totalCost_ = 0;
    bool won_ = false;
};
} // namespace mazelab
