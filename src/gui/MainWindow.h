#pragma once
#include "app/GameController.h"
#include "generation/GenerationTypes.h"
#include "gui/PlaybackController.h"
#include "gui/ExplorerBridge.h"
#include <QSet>
#include <array>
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
class MazeSetup;
class QButtonGroup;
class GenerationComparePanel;
class AlgorithmComparePanel;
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
    void openExplorer();
    void openLastRun();

  private:
    enum class Mode { Explore, Lab };
    enum class Job { None, Search, Hint, Generate, Explore3D };
    enum class LabPage { Search, Generation, Performance };
    void buildUi();
    void setMode(Mode mode);
    void setLabPage(LabPage page);
    void showWorkspace();
    void updateFloor();
    void updateLayeredResult();
    void launchExplorer(const mazelab::Maze&, const mazelab::explorer::Playback* = nullptr);
    void rebuildComparisons(const mazelab::Maze&);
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
    mazelab::SolveAlgorithm resultAlgorithm_ = mazelab::SolveAlgorithm::BfsIterative;
    QThread* worker_ = nullptr;
    std::shared_ptr<mazelab::RunControl> control_;
    std::uint64_t epoch_ = 0;
    LabPage labPage_ = LabPage::Search;
    std::array<int, 2> previewFloors_{};
    bool layered_ = false;
    MazeSetup* setup_ = nullptr;
    QStackedWidget *shell_, *pages_;
    QWidget *workspace_, *mapPage_, *subnav_, *floorPicker_, *more_;
    QPushButton *newMazeButton_, *cancelRun_, *playIn3D_, *enter3D_, *openLastRun_;
    QButtonGroup *labPages_, *floorTabs_;
    QLabel *layerInfo_, *layerResult_;
    GenerationComparePanel* generation_ = nullptr;
    AlgorithmComparePanel* performance_ = nullptr;
    std::optional<mazelab::explorer::Playback> run3D_;
    QSet<QThread*> retired_;
    QWidget *toolbar_, *playbar_;
    QStackedWidget* sidebar_;
    QPushButton *exploreTab_, *labTab_, *runButton_, *playButton_, *stepButton_, *resetButton_,
        *hintButton_;
    QComboBox* algorithm_;
    QSlider *timeline_, *speed_;
    QLabel *inventoryIcons_ = nullptr, *stateInfo_ = nullptr;
    QLabel *heading_, *badge_, *mapInfo_, *steps_, *cost_, *keys_, *switches_,
        *inventory_, *victory_;
    QLabel *discovered_, *expanded_, *frontier_, *computeTime_, *structureTitle_, *structureHint_,
        *moreStates_, *resultLabel_, *progress_, *speedLabel_, *legend_;
    std::vector<QLabel*> structureRows_;
    QAction *openAction_, *saveAction_;
};
