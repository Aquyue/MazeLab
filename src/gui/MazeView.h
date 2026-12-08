#pragma once

#include "common/Maze.h"
#include "gui/ReplayState.h"
#include "common/StepEvent.h"
#include "search/SearchTypes.h"

#include <QWidget>
#include <QTimer>
#include <QElapsedTimer>
#include <QPixmap>
#include "gui/MechanismFeedback.h"
#include <optional>
#include <set>

class MazeView final : public QWidget {
    Q_OBJECT
  public:
    explicit MazeView(QWidget* parent = nullptr);
    void setMaze(const mazelab::Maze& maze);
    void setFloor(int floor);
    int floor() const { return floor_; }
    std::optional<mazelab::Maze> mazeSnapshot() const {
        return maze_;
    }
    void clearSearch();
    void setReplayState(const ReplayState& state);
    void setFinalPath(const std::vector<mazelab::Position>& path);
    // 设置玩家当前位置
    void setPlayerPosition(const mazelab::Position& position);
    // 清除玩家显示
    void clearPlayer();
    void setCollectedKeysMask(std::uint32_t mask);
    void setSwitchesMask(std::uint32_t mask);
    void showFeedback(const mazelab::MechanismFeedback& feedback);
    void clearFeedback();
    void pauseFeedback(bool paused);
    void advanceFeedback(int milliseconds);
    const std::optional<mazelab::MechanismFeedback>& feedback() const {
        return feedback_;
    }
    double feedbackProgress() const;
    std::uint32_t displayedKeys() const {
        return collectedKeysMask_;
    }
    std::uint32_t displayedSwitches() const {
        return switchesMask_;
    }
    static QPixmap keyIcon(int id, int size = 28);
  signals:
    void feedbackChanged();

  protected:
    void paintEvent(QPaintEvent* event) override;

  private:
    std::optional<mazelab::Maze> maze_;
    int floor_ = 0;
    std::optional<mazelab::MechanismFeedback> feedback_;
    QTimer feedbackTimer_;
    QElapsedTimer feedbackClock_;
    int feedbackAge_ = 0;
    bool feedbackPaused_ = false;
    std::set<mazelab::Position> discovered_, expanded_, frontier_;
    std::optional<mazelab::Position> current_;
    std::set<mazelab::Position> path_;

    // Game Mode：玩家当前位置
    std::optional<mazelab::Position> playerPosition_;
    std::uint32_t collectedKeysMask_ = 0;
    std::uint32_t switchesMask_ = 0;
};
