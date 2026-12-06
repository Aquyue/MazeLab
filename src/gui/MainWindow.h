
#pragma once

#include <QMainWindow>
#include <QString>
#include <QKeyEvent>

#include <vector>

#include "common/StepEvent.h"
#include "common/RunControl.h"
#include "search/SearchTypes.h"
#include "app/GameController.h"

class PlaybackController;
class QThread;
class MazeView;

namespace Ui {
class MainWindow;
}

class MainWindow final : public QMainWindow {
    Q_OBJECT

  public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

  private slots:
    // 原有功能
    void openMaze();
    void loadMaze(const QString& filePath);
    void randomizeSeed();
    void generateMaze();
    void solveMaze();
    void finishSolve();
    void updatePlaybackProgress(std::size_t current, std::size_t total);

    // Game Mode
    void enterGameMode();
    void enterLabMode();
    void restartGame();
    void requestHint();
    void finishHint();

  protected:
    void resizeEvent(QResizeEvent* event) override;
    // 键盘事件
    void keyPressEvent(QKeyEvent* event) override;

  private:
    enum class Mode { Lab, Game };

    // 更新游戏状态显示
    void updateGameStatus();

    // 处理玩家移动
    void handleGameMove(mazelab::Direction direction);

  private:
    Ui::MainWindow* ui = nullptr;

    // 原有 GUI 组件
    MazeView* mazeView_ = nullptr;
    PlaybackController* playback_ = nullptr;

    // 原有搜索任务
    QThread* searchThread_ = nullptr;
    std::vector<mazelab::StepEvent> searchEvents_;
    mazelab::SearchResult searchResult_;
    mazelab::RunControl* activeControl_ = nullptr;
    QThread* hintThread_ = nullptr;
    mazelab::RunControl* hintControl_ = nullptr;
    mazelab::HintResult hintResult_;
    mazelab::SearchState hintState_;
    std::uint64_t hintTaskId_ = 0;
    bool winAnnounced_ = false;
    void cancelHint(bool wait);

    // Game Mode
    mazelab::GameController gameController_;
    Mode currentMode_ = Mode::Lab;
};
