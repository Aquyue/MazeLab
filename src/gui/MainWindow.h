#pragma once
#include "app/GameController.h"
#include "generation/GenerationTypes.h"
#include "gui/PlaybackController.h"
#include <QMainWindow>
#include <memory>
class QLabel;
class QPushButton;
class QComboBox;
class QSlider;
class QStackedWidget;
class QThread;
class QAction;
class MazeView;
namespace Ui {
class MainWindow;
}
class MainWindow final : public QMainWindow {
    Q_OBJECT
  public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;
    bool loadMazeFile(const QString& path);
    bool saveMazeFile(const QString& path);
  private slots:
    void enterGameMode();
    void enterLabMode();
    void restartGame();
    void solveMaze();
    void requestHint();
    void newMaze();
    void openMaze();
    void saveMaze();
    void showComparison();

  private:
    enum class Mode { Explore, Lab };
    enum class Job { None, Search, Hint, Generate };
    void buildUi();
    void setMode(Mode mode);
    void setBusy(Job job);
    void cancelJob();
    void installMaze(const mazelab::Maze& maze, const QString& difficulty);
    void updateGameStatus();
    void updateInventoryIcons();
    void syncPlayback();
    void movePlayer(mazelab::Direction direction);
    void adoptBase(const mazelab::GenerateConfig&, bool mechanics, mazelab::GenerateResult);
    bool eventFilter(QObject*, QEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    Ui::MainWindow* ui_;
    Mode mode_ = Mode::Explore;
    Job job_ = Job::None;
    MazeView* mazeView_ = nullptr;
    PlaybackController* playback_ = nullptr;
    mazelab::GameController game_;
    mazelab::SearchResult searchResult_;
    bool hasResult_ = false;
    QThread* worker_ = nullptr;
    std::shared_ptr<mazelab::RunControl> control_;
    std::uint64_t epoch_ = 0;
    QString difficulty_ = "Custom";
    QWidget *toolbar_, *playbar_;
    QStackedWidget* sidebar_;
    QPushButton *exploreTab_, *labTab_, *runButton_, *playButton_, *stepButton_, *resetButton_,
        *hintButton_;
    QComboBox* algorithm_;
    QSlider *timeline_, *speed_;
    QLabel *inventoryIcons_ = nullptr, *stateInfo_ = nullptr;
    QLabel *heading_, *badge_, *mapInfo_, *mazeInfo_, *steps_, *cost_, *keys_, *switches_,
        *inventory_, *victory_;
    QLabel *discovered_, *expanded_, *frontier_, *computeTime_, *structureTitle_, *structureHint_,
        *moreStates_, *resultLabel_, *progress_, *speedLabel_, *legend_;
    std::vector<QLabel*> structureRows_;
    QAction *openAction_, *saveAction_;
};
