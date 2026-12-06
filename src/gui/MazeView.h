#pragma once

#include "common/Maze.h"
#include "common/StepEvent.h"
#include "search/SearchTypes.h"

#include <QWidget>
#include <optional>
#include <set>

class MazeView final : public QWidget {
  public:
    explicit MazeView(QWidget* parent = nullptr);
    void setMaze(const mazelab::Maze& maze);
    std::optional<mazelab::Maze> mazeSnapshot() const { return maze_; }
    void clearSearch();
    void applyEvent(const mazelab::StepEvent& event);
    void setFinalPath(const std::vector<mazelab::Position>& path);
    // 设置玩家当前位置
    void setPlayerPosition(const mazelab::Position& position);
    // 清除玩家显示
    void clearPlayer();
    void setCollectedKeysMask(std::uint32_t mask);
    void setSwitchesMask(std::uint32_t mask);

  protected:
    void paintEvent(QPaintEvent* event) override;

  private:
    std::optional<mazelab::Maze> maze_;
    std::set<mazelab::Position> discovered_, expanded_;
    std::optional<mazelab::Position> current_;
    std::vector<mazelab::Position> path_;

    // Game Mode：玩家当前位置
    std::optional<mazelab::Position> playerPosition_;
    std::uint32_t collectedKeysMask_ = 0;
    std::uint32_t switchesMask_ = 0;
};
