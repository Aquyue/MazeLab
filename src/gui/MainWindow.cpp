#include "gui/MainWindow.h"
#include <QPainter>
#include "ui_mainwindow.h"
#include "gui/GameTheme.h"
#include "gui/MazeView.h"
#include "gui/MazeSetup.h"
#include "gui/GenerationComparePanel.h"
#include "gui/AlgorithmComparePanel.h"
#include "app/MazeWorkflow.h"
#include "common/MazeIO.h"
#include "search/SearchService.h"
#include "search/StateTransition.h"
#include <QApplication>
#include <QFile>
#include <QDir>
#include <QAction>
#include <QButtonGroup>
#include <QComboBox>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QThread>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <exception>
#include <set>
using namespace mazelab;
namespace {
QLabel* label(const QString& text, const char* role = nullptr) {
    auto* l = new QLabel(text);
    if (role)
        l->setProperty("role", role);
    return l;
}
QPushButton* button(const QString& text, const char* name, bool primary = false) {
    auto* b = new QPushButton(text);
    b->setObjectName(name);
    b->setProperty("primary", primary);
    return b;
}
QFrame* panel() {
    auto* f = new QFrame;
    f->setProperty("panel", true);
    return f;
}
QLabel* createMetric(QGridLayout* grid, int index, const QString& title, const char* name,
                     bool framed) {
    auto* card = new QFrame;
    card->setProperty("metric", framed);
    auto* v = new QVBoxLayout(card);
    v->setContentsMargins(framed ? 12 : 7, framed ? 10 : 5, framed ? 12 : 7, framed ? 10 : 5);
    v->setSpacing(4);
    auto* caption = label(title);
    caption->setProperty("role", "metricLabel");
    v->addWidget(caption);
    auto* value = label("0", "value");
    value->setObjectName(name);
    v->addWidget(value);
    grid->addWidget(card, index / 2, index % 2);
    return value;
}
QString message(const std::string& value) {
    const auto text = QString::fromStdString(value);
    for (const auto c : text)
        if (c.unicode() >= 0x2e80 && c.unicode() <= 0x9fff)
            return "Check the maze data and selected parameters.";
    return text;
}
QString generatorName(const std::string& value) {
    return value == "Kruskal" || value == "Prim" || value == "Manual"
               ? QString::fromStdString(value)
               : QString("Custom");
}
QString resultStatus(SearchStatus status) {
    switch (status) {
    case SearchStatus::Success:
        return "Finished";
    case SearchStatus::NoPath:
        return "No Path";
    case SearchStatus::Cancelled:
        return "Cancelled";
    case SearchStatus::ResourceLimit:
        return "Resource Limit";
    case SearchStatus::InvalidInput:
        return "Invalid Input";
    default:
        return "Error";
    }
}
} // namespace
MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), ui_(new Ui::MainWindow) {
    ui_->setupUi(this);
    setMinimumSize(1080, 650);
    resize(1440, 900);
    playback_ = new PlaybackController(this);
    playback_->setObjectName("playbackController");
    buildUi();
    GameTheme::apply(this);
    connect(mazeView_, &MazeView::feedbackChanged, this, &MainWindow::updateInventoryIcons);
    qApp->installEventFilter(this);
    connect(playback_, &PlaybackController::frameChanged, this, &MainWindow::syncPlayback);
    setup_->open(false);
    shell_->setCurrentWidget(setup_);
    setMode(Mode::Explore);
}
MainWindow::~MainWindow() {
    qApp->removeEventFilter(this);
    cancelJob();
    for (auto* thread : retired_) {
        disconnect(thread, nullptr, this, nullptr);
        thread->wait();
        delete thread;
    }
    delete ui_;
}
void MainWindow::buildUi() {
    auto* root = ui_->rootLayout;
    root->setContentsMargins(12, 10, 12, 5);
    root->setSpacing(10);
    auto* header = new QWidget;
    header->setObjectName("header");
    auto* h = new QHBoxLayout(header);
    h->setContentsMargins(16, 6, 10, 6);
    auto* logo = label("MAZELAB", "logo");
    logo->setMinimumWidth(190);
    h->addWidget(logo);
    h->addStretch();
    exploreTab_ = button("Explore", "exploreTab");
    labTab_ = button("Algorithm Lab", "labTab");
    auto* group = new QButtonGroup(this);
    group->setExclusive(true);
    for (auto* tab : {exploreTab_, labTab_}) {
        tab->setProperty("nav", true);
        tab->setCheckable(true);
        group->addButton(tab);
        h->addWidget(tab);
    }
    h->addStretch();
    newMazeButton_ = button("New Maze", "newMazeButton", true);
    h->addWidget(newMazeButton_);
    connect(newMazeButton_, &QPushButton::clicked, this, &MainWindow::newMaze);
    auto* more = new QToolButton;
    more_ = more;
    more->setText("...");
    more->setObjectName("moreButton");
    more->setToolTip("More");
    more->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(more);
    openAction_ = menu->addAction("Open Maze...");
    saveAction_ = menu->addAction("Save Maze...");
    openAction_->setObjectName("openMazeAction");
    saveAction_->setObjectName("saveMazeAction");
    more->setMenu(menu);
    h->addWidget(more);
    root->addWidget(header);
    connect(exploreTab_, &QPushButton::clicked, this, &MainWindow::enterGameMode);
    connect(labTab_, &QPushButton::clicked, this, &MainWindow::enterLabMode);
    connect(openAction_, &QAction::triggered, this, &MainWindow::openMaze);
    connect(saveAction_, &QAction::triggered, this, &MainWindow::saveMaze);
    shell_ = new QStackedWidget;
    root->addWidget(shell_, 1);
    setup_ = new MazeSetup;
    shell_->addWidget(setup_);
    workspace_ = new QWidget;
    shell_->addWidget(workspace_);
    connect(setup_, &MazeSetup::dismissed, this, &MainWindow::showWorkspace);
    connect(setup_, &MazeSetup::accepted, this, [this](const Maze& maze) {
        installMaze(maze, "Custom");
        mode_ = Mode::Explore;
        showWorkspace();
    });
    auto* work = new QVBoxLayout(workspace_);
    work->setContentsMargins(0, 0, 0, 0);
    work->setSpacing(8);
    mapInfo_ = label("");
    mapInfo_->setObjectName("mapSummary");
    mapInfo_->setProperty("entry", true);
    mapInfo_->setMargin(5);
    work->addWidget(mapInfo_);
    subnav_ = new QWidget;
    auto* nav = new QHBoxLayout(subnav_);
    nav->setContentsMargins(0, 0, 0, 0);
    labPages_ = new QButtonGroup(this);
    const QString tabs[]{"Search Visualization", "Generation Compare", "Performance Analysis"};
    const char* tabIds[]{"searchVisualizationButton", "compareButton", "performanceAnalysisButton"};
    for (int i = 0; i < 3; ++i) {
        auto* tab = button(tabs[i], tabIds[i]);
        tab->setCheckable(true);
        tab->setProperty("sectionTab", true);
        labPages_->addButton(tab, i);
        nav->addWidget(tab);
    }
    nav->addStretch();
    connect(labPages_, &QButtonGroup::idClicked, this,
            [this](int page) { setLabPage(static_cast<LabPage>(page)); });
    work->addWidget(subnav_);
    pages_ = new QStackedWidget;
    work->addWidget(pages_, 1);

    mapPage_ = new QWidget;
    pages_->addWidget(mapPage_);
    auto* page = new QVBoxLayout(mapPage_);
    page->setContentsMargins(0, 0, 0, 0);
    page->setSpacing(8);
    toolbar_ = new QWidget;
    toolbar_->setObjectName("toolbar");
    auto* tools = new QHBoxLayout(toolbar_);
    tools->setContentsMargins(12, 7, 12, 7);
    tools->setSpacing(12);
    tools->addWidget(label("Algorithm"));
    algorithm_ = new QComboBox;
    algorithm_->setObjectName("algorithmComboBox");
    algorithm_->setMinimumWidth(190);
    const char* names[]{"BFS (Iterative)", "BFS (Recursive)", "DFS (Iterative)", "DFS (Recursive)",
                        "A*"};
    for (int i = 0; i < 5; ++i)
        algorithm_->addItem(names[i], i);
    tools->addWidget(algorithm_);
    runButton_ = button("Run", "runButton", true);
    tools->addWidget(runButton_);
    cancelRun_ = button("Cancel Run", "cancelSearchButton");
    openLastRun_ = button("Open Last Run", "openLastRunButton");
    tools->addWidget(cancelRun_);
    tools->addWidget(openLastRun_);
    tools->addStretch();
    page->addWidget(toolbar_);
    connect(runButton_, &QPushButton::clicked, this, &MainWindow::solveMaze);
    connect(cancelRun_, &QPushButton::clicked, this, [this] {
        if (control_) {
            control_->cancel();
            cancelRun_->setEnabled(false);
            updateLayeredResult();
            badge_->setText("Cancelling…");
        }
    });
    connect(openLastRun_, &QPushButton::clicked, this, &MainWindow::openLastRun);
    connect(algorithm_, &QComboBox::currentIndexChanged, this, [this] {
        if (!hasResult_) {
            syncPlayback();
            updateLayeredResult();
        }
    });
    auto* body = new QHBoxLayout;
    body->setSpacing(12);
    page->addLayout(body, 1);
    auto* canvas = panel();
    auto* mapLayout = new QVBoxLayout(canvas);
    mapLayout->setContentsMargins(12, 10, 12, 10);
    mapLayout->setSpacing(8);
    auto* caption = new QHBoxLayout;
    heading_ = label("EXPLORING", "title");
    heading_->setProperty("role", "labHeading");
    badge_ = label("Ready");
    badge_->setObjectName("statusBadge");
    caption->addWidget(heading_);
    caption->addWidget(badge_);
    caption->addStretch();
    floorPicker_ = new QWidget;
    auto* floorRow = new QHBoxLayout(floorPicker_);
    floorRow->setContentsMargins(0, 0, 0, 0);
    floorTabs_ = new QButtonGroup(this);
    for (int floor = 0; floor < 4; ++floor) {
        auto* tab = button(QString("Floor %1").arg(floor + 1), "floorTab");
        tab->setProperty("sectionTab", true);
        tab->setCheckable(true);
        floorTabs_->addButton(tab, floor);
        floorRow->addWidget(tab);
    }
    connect(floorTabs_, &QButtonGroup::idClicked, this, [this](int floor) {
        previewFloors_[mode_ == Mode::Explore ? 0 : 1] = floor;
        updateFloor();
    });
    caption->addWidget(floorPicker_);
    mapLayout->addLayout(caption);
    mazeView_ = new MazeView;
    mazeView_->setObjectName("mazeView");
    mapLayout->addWidget(mazeView_, 1);
    legend_ = label("");
    legend_->setWordWrap(true);
    legend_->setMargin(6);
    mapLayout->addWidget(legend_);
    body->addWidget(canvas, 3);
    sidebar_ = new QStackedWidget;
    sidebar_->setProperty("panel", true);
    sidebar_->setMinimumWidth(285);
    sidebar_->setMaximumWidth(390);
    body->addWidget(sidebar_, 1);
    auto createSide = [this]() {
        auto* scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto* contents = new QWidget;
        contents->setObjectName("sideContents");
        auto* v = new QVBoxLayout(contents);
        v->setContentsMargins(14, 12, 14, 12);
        v->setSpacing(9);
        scroll->setWidget(contents);
        sidebar_->addWidget(scroll);
        return v;
    };
    auto* game = createSide();
    auto* restart = button("Restart", "restartButton");
    restart->setMinimumHeight(42);
    game->addWidget(restart);
    playIn3D_ = button("Play in 3D", "playIn3DButton", true);
    game->addWidget(playIn3D_);
    auto* note = label("Starts from the beginning", "muted");
    note->setAlignment(Qt::AlignCenter);
    game->addWidget(note);
    connect(playIn3D_, &QPushButton::clicked, this, &MainWindow::openExplorer);
    connect(restart, &QPushButton::clicked, this, &MainWindow::restartGame);
    game->addSpacing(4);
    game->addWidget(label("PLAYER STATUS", "title"));
    auto* playerGrid = new QGridLayout;
    playerGrid->setSpacing(8);
    steps_ = createMetric(playerGrid, 0, "Steps", "stepsValue", true);
    cost_ = createMetric(playerGrid, 1, "Total Cost", "costValue", true);
    keys_ = createMetric(playerGrid, 2, "Keys", "keysValue", true);
    switches_ = createMetric(playerGrid, 3, "Switches", "switchesValue", true);
    game->addLayout(playerGrid);
    victory_ = label("VICTORY", "title");
    victory_->setObjectName("victoryLabel");
    game->addWidget(victory_);
    victory_->hide();
    game->addWidget(label("INVENTORY", "title"));
    inventoryIcons_ = label("");
    inventoryIcons_->setObjectName("inventoryIcons");
    inventoryIcons_->setFixedHeight(30);
    game->addWidget(inventoryIcons_);
    inventory_ = label("Empty");
    inventory_->setObjectName("inventoryLabel");
    inventory_->setProperty("role", "inventoryText");
    inventory_->setWordWrap(true);
    inventory_->setMinimumHeight(54);
    game->addWidget(inventory_);
    hintButton_ = button("Hint", "hintButton");
    game->addWidget(hintButton_);
    connect(hintButton_, &QPushButton::clicked, this, &MainWindow::requestHint);
    game->addStretch(1);
    game->addWidget(label("CONTROLS", "title"));
    auto* guide = new QHBoxLayout;
    auto* caps = new QGridLayout;
    caps->setSpacing(4);
    const char* letters[]{"W", "A", "S", "D"};
    for (int i = 0; i < 4; ++i) {
        auto* key = label(letters[i]);
        key->setAlignment(Qt::AlignCenter);
        key->setFixedSize(28, 26);
        key->setProperty("entry", true);
        caps->addWidget(key, i == 0 ? 0 : 1, i == 0 ? 1 : i - 1);
    }
    guide->addLayout(caps);
    auto* controlText = label("WASD / Arrow keys\nto move", "muted");
    controlText->setWordWrap(true);
    guide->addWidget(controlText, 1);
    game->addLayout(guide);
    auto* inspector = createSide();
    inspector->addWidget(label("RUN INSPECTOR", "labHeading"));
    auto* runGrid = new QGridLayout;
    runGrid->setSpacing(4);
    discovered_ = createMetric(runGrid, 0, "Discovered", "discoveredValue", false);
    expanded_ = createMetric(runGrid, 1, "Expanded", "expandedValue", false);
    frontier_ = createMetric(runGrid, 2, "Frontier", "frontierValue", false);
    computeTime_ = createMetric(runGrid, 3, "Compute Time", "computeTimeValue", false);
    computeTime_->setToolTip("Solver computation time, excluding animation playback.");
    inspector->addLayout(runGrid);
    stateInfo_ = label("Current State: None");
    stateInfo_->setObjectName("mechanismStateLabel");
    stateInfo_->setWordWrap(true);
    stateInfo_->setProperty("role", "inspectorNote");
    inspector->addWidget(stateInfo_);
    structureTitle_ = label("QUEUE - FIFO", "queueTitle");
    inspector->addWidget(structureTitle_);
    for (int i = 0; i < 5; ++i) {
        auto* entry = label("-");
        entry->setProperty("entry", true);
        entry->setObjectName(QString("structureRow%1").arg(i));
        entry->setAlignment(Qt::AlignCenter);
        entry->setMinimumHeight(34);
        inspector->addWidget(entry);
        structureRows_.push_back(entry);
    }
    moreStates_ = label("Empty", "muted");
    inspector->addWidget(moreStates_);
    inspector->addStretch(1);
    structureHint_ = label("");
    structureHint_->setWordWrap(true);
    structureHint_->setProperty("role", "muted");
    inspector->addWidget(structureHint_);
    resultLabel_ = label("");
    resultLabel_->setObjectName("resultLabel");
    resultLabel_->setWordWrap(true);
    inspector->addWidget(resultLabel_);
    auto* overview = createSide();
    enter3D_ = button("Enter 3D", "enter3DButton", true);
    overview->addWidget(enter3D_);
    connect(enter3D_, &QPushButton::clicked, this, &MainWindow::openExplorer);
    overview->addWidget(label("MAZE INFORMATION", "title"));
    layerInfo_ = label("", "inspectorNote");
    layerInfo_->setWordWrap(true);
    overview->addWidget(layerInfo_);
    overview->addStretch();
    overview->addWidget(label("Preview only", "muted"));
    auto* layerRun = createSide();
    layerRun->addWidget(label("RUN INSPECTOR", "labHeading"));
    layerResult_ = label("", "inspectorNote");
    layerResult_->setObjectName("layeredSearchResult");
    layerResult_->setWordWrap(true);
    layerRun->addWidget(layerResult_);
    layerRun->addStretch();
    layerRun->addWidget(label("Replay and orbit controls are available in 3D.", "muted"));

    playbar_ = new QWidget;
    playbar_->setObjectName("playbar");
    auto* bar = new QHBoxLayout(playbar_);
    bar->setContentsMargins(12, 9, 12, 9);
    bar->setSpacing(10);
    playButton_ = button("Play", "playButton", true);
    stepButton_ = button("Step", "stepButton");
    resetButton_ = button("Restart", "resetButton");
    bar->addWidget(playButton_);
    bar->addWidget(stepButton_);
    bar->addWidget(resetButton_);
    progress_ = label("0 / 0 events");
    progress_->setMinimumWidth(115);
    bar->addWidget(progress_);
    timeline_ = new QSlider(Qt::Horizontal);
    timeline_->setObjectName("timelineSlider");
    timeline_->setRange(0, 0);
    timeline_->setTracking(false);
    bar->addWidget(timeline_, 1);
    speedLabel_ = label("Speed 1x");
    speedLabel_->setMinimumWidth(72);
    bar->addWidget(speedLabel_);
    speed_ = new QSlider(Qt::Horizontal);
    speed_->setObjectName("speedSlider");
    speed_->setRange(0, 6);
    speed_->setValue(2);
    speed_->setMaximumWidth(140);
    speed_->setMinimumWidth(80);
    bar->addWidget(speed_);
    page->addWidget(playbar_);
    connect(playButton_, &QPushButton::clicked, this, [this] { playback_->togglePause(); });
    connect(stepButton_, &QPushButton::clicked, playback_, &PlaybackController::stepForward);
    connect(resetButton_, &QPushButton::clicked, playback_, &PlaybackController::reset);
    connect(timeline_, &QSlider::sliderPressed, playback_, &PlaybackController::pause);
    connect(timeline_, &QSlider::valueChanged, this, [this](int value) {
        if (!timeline_->isSliderDown())
            playback_->seek(static_cast<std::size_t>(value));
    });
    connect(timeline_, &QSlider::sliderReleased, this,
            [this] { playback_->seek(static_cast<std::size_t>(timeline_->value())); });
    connect(speed_, &QSlider::valueChanged, this, [this](int index) {
        const double speeds[]{0.25, 0.5, 1, 2, 4, 8, 16};
        playback_->setSpeed(speeds[index]);
        speedLabel_->setText(QString("Speed %1x").arg(speeds[index]));
    });
}
void MainWindow::cancelJob() {
    ++epoch_;
    if (control_)
        control_->cancel();
    if (worker_) {
        auto* thread = worker_;
        worker_ = nullptr;
        disconnect(thread, nullptr, this, nullptr);
        retired_.insert(thread);
        const auto cleanup = [this, thread] {
            if (retired_.remove(thread))
                thread->deleteLater();
        };
        connect(thread, &QThread::finished, this, cleanup);
        if (thread->isFinished())
            QTimer::singleShot(0, this, cleanup);
    }
    control_.reset();
    setBusy(Job::None);
}

void MainWindow::setBusy(Job job) {
    job_ = job;
    const bool busy = job != Job::None;
    const bool valid = game_.hasMaze();
    runButton_->setEnabled(!busy && valid);
    algorithm_->setEnabled(job != Job::Search);
    hintButton_->setEnabled(!busy && valid && !layered_ && !game_.won());
    openAction_->setEnabled(true);
    saveAction_->setEnabled(valid);
    enter3D_->setEnabled(!busy && valid);
    playIn3D_->setEnabled(valid);
    openLastRun_->setVisible(layered_ && run3D_.has_value());
    openLastRun_->setEnabled(!busy);
    cancelRun_->setVisible(job == Job::Search);
    cancelRun_->setEnabled(control_ && !control_->cancelled());
    playButton_->setEnabled(job != Job::Search && playback_->position() < playback_->size());
    stepButton_->setEnabled(playButton_->isEnabled());
    timeline_->setEnabled(job != Job::Search && playback_->size() > 0);
    resetButton_->setEnabled(timeline_->isEnabled());
    if (generation_)
        generation_->setAdoptionEnabled(!busy);
    if (job == Job::Search && mode_ == Mode::Lab)
        badge_->setText(control_ && control_->cancelled() ? "Cancelling…" : "Computing");
    if (job == Job::Explore3D && mode_ == Mode::Explore)
        badge_->setText("Preparing 3D");
}

void MainWindow::showWorkspace() {
    shell_->setCurrentWidget(workspace_);
    setMode(mode_);
}

void MainWindow::setLabPage(LabPage page) {
    labPage_ = layered_ ? LabPage::Search : page;
    setMode(Mode::Lab);
}

void MainWindow::setMode(Mode mode) {
    const bool lab = mode == Mode::Lab;
    const bool configured = shell_->currentWidget() != setup_;
    if (!lab || labPage_ != LabPage::Search || !configured)
        playback_->pause();
    if (generation_ && (!lab || labPage_ != LabPage::Generation || !configured))
        generation_->suspendPreview();
    mode_ = mode;
    for (auto* action : {static_cast<QWidget*>(exploreTab_), static_cast<QWidget*>(labTab_),
                         static_cast<QWidget*>(newMazeButton_), more_})
        action->setVisible(configured);
    exploreTab_->setChecked(!lab);
    labTab_->setChecked(lab);
    labPages_->button(static_cast<int>(labPage_))->setChecked(true);
    labPages_->button(1)->setVisible(!layered_);
    labPages_->button(2)->setVisible(!layered_);
    subnav_->setVisible(lab);
    auto* current = mapPage_;
    if (lab && labPage_ == LabPage::Generation && generation_)
        current = generation_;
    if (lab && labPage_ == LabPage::Performance && performance_)
        current = performance_;
    pages_->setCurrentWidget(current);
    toolbar_->setVisible(lab);
    playbar_->setVisible(lab && !layered_);
    floorPicker_->setVisible(layered_);
    sidebar_->setCurrentIndex((layered_ ? 2 : 0) + (lab ? 1 : 0));
    mazeView_->clearFeedback();
    mazeView_->pauseFeedback(lab);
    if (layered_) {
        mazeView_->clearSearch();
        mazeView_->clearPlayer();
        heading_->setText("MAZE PREVIEW");
        legend_->setText("Start  |  Exit  |  Stairs show the destination floor");
        badge_->setVisible(!lab);
        badge_->setText("Preview");
        updateFloor();
        updateLayeredResult();
    } else if (!lab) {
        heading_->setText("EXPLORING");
        badge_->show();
        mazeView_->clearSearch();
        updateGameStatus();
        legend_->setText("<span style='color:#71d7b2'>Player</span> &nbsp; | &nbsp; "
                         "<span style='color:#8bd39d'>Start</span> &nbsp; | &nbsp; "
                         "<span style='color:#edc56c'>Exit &nbsp; | &nbsp; Key &nbsp; | &nbsp; Door</span>");
    } else {
        heading_->setText("SEARCH VISUALIZATION");
        badge_->show();
        mazeView_->clearPlayer();
        legend_->setText("<span style='color:#61b2a6'>Expanded</span> &nbsp; | &nbsp; "
                         "<span style='color:#d3a14c'>Frontier</span> &nbsp; | &nbsp; "
                         "<span style='color:#ffe16c'>Current</span> &nbsp; | &nbsp; "
                         "<span style='color:#a5d67a'>Final Path</span>");
        syncPlayback();
    }
    setBusy(job_);
    if (configured && current == mapPage_)
        setFocus();
}

void MainWindow::updateFloor() {
    const auto floor = previewFloors_[mode_ == Mode::Explore ? 0 : 1];
    floorTabs_->button(floor)->setChecked(true);
    mazeView_->setFloor(floor);
}

void MainWindow::enterGameMode() {
    if (shell_->currentWidget() == workspace_)
        setMode(Mode::Explore);
}
void MainWindow::enterLabMode() {
    if (shell_->currentWidget() == workspace_)
        setMode(Mode::Lab);
}

void MainWindow::rebuildComparisons(const Maze& maze) {
    if (generation_) {
        pages_->removeWidget(generation_);
        delete generation_;
        generation_ = nullptr;
    }
    if (performance_) {
        pages_->removeWidget(performance_);
        delete performance_;
        performance_ = nullptr;
    }
    if (layered_)
        return;
    generation_ = new GenerationComparePanel(pages_, true);
    generation_->configureComparison(maze);
    pages_->addWidget(generation_);
    connect(generation_, &GenerationComparePanel::mazeChosen, this, &MainWindow::adoptBase);
    performance_ = new AlgorithmComparePanel(maze, pages_, StateTransition::initialState(maze), true);
    pages_->addWidget(performance_);
}

void MainWindow::installMaze(const Maze& maze, const QString&) {
    cancelJob();
    hasResult_ = false;
    searchResult_ = {};
    run3D_.reset();
    playback_->setEvents({});
    previewFloors_ = {maze.start.floor, maze.start.floor};
    layered_ = maze.floors() > 1;
    labPage_ = LabPage::Search;
    game_.loadMaze(maze);
    mazeView_->setMaze(maze);
    const auto size = QString("%1 × %2").arg(maze.rows()).arg(maze.cols());
    const auto dimensions = layered_ ? size + QString(" × %1 Floors").arg(maze.floors()) : size;
    mapInfo_->setText(QString("%1 Maze · %2 · %3 · Seed %4")
                          .arg(layered_ ? "3D" : "2D", dimensions, generatorName(maze.generator))
                          .arg(maze.seed));
    layerInfo_->setText(QString("Rows / Columns    %1\n\nFloors    %2\n\nStairs    %3"
                                "\n\nStart Floor    %4\n\nGoal Floor    %5")
                            .arg(size).arg(maze.floors()).arg(maze.stairs().size())
                            .arg(maze.start.floor + 1).arg(maze.goal.floor + 1));
    runButton_->setText(layered_ ? "Run && Open 3D View" : "Run");
    rebuildComparisons(maze);
    showWorkspace();
    statusBar()->showMessage("Maze ready.", 5000);
}
bool MainWindow::loadMazeFile(const QString& path) {
    const auto r = MazeIO::load(path);
    if (!r || !r.maze) {
        statusBar()->showMessage("Open failed [" + QString::fromStdString(r.errorCode) +
                                     "]: " + message(r.message),
                                 10000);
        return false;
    }
    if (r.maze->floors() != 1 && r.maze->floors() != 4) {
        statusBar()->showMessage("Only single-floor and four-floor mazes can be opened.", 10000);
        return false;
    }
    installMaze(*r.maze, "Custom");
    return true;
}
bool MainWindow::saveMazeFile(const QString& path) {
    const auto maze = game_.mazeSnapshot();
    if (!maze)
        return false;
    const auto r = MazeIO::save(*maze, path);
    statusBar()->showMessage(r ? "Maze saved: " + path
                               : "Save failed [" + QString::fromStdString(r.errorCode) +
                                     "]: " + message(r.message),
                             8000);
    return static_cast<bool>(r);
}
void MainWindow::openMaze() {
    const auto path = QFileDialog::getOpenFileName(
        this, "Open Maze", QDir(QCoreApplication::applicationDirPath()).filePath("data"),
        "Maze JSON (*.maze.json);;All Files (*)", nullptr, QFileDialog::DontUseNativeDialog);
    if (!path.isEmpty())
        loadMazeFile(path);
}
void MainWindow::saveMaze() {
    auto path =
        QFileDialog::getSaveFileName(this, "Save Maze", "maze.maze.json", "Maze JSON (*.maze.json)",
                                     nullptr, QFileDialog::DontUseNativeDialog);
    if (!path.isEmpty()) {
        if (!path.endsWith(".maze.json", Qt::CaseInsensitive))
            path += ".maze.json";
        saveMazeFile(path);
    }
}
void MainWindow::newMaze() {
    if (shell_->currentWidget() == setup_)
        return;
    statusBar()->clearMessage();
    setup_->open(game_.hasMaze());
    shell_->setCurrentWidget(setup_);
    setMode(mode_);
}

void MainWindow::adoptBase(const GenerateConfig&, bool mechanics, GenerateResult base) {
    if (job_ != Job::None)
        return;
    control_ = std::make_shared<RunControl>();
    setBusy(Job::Generate);
    statusBar()->showMessage("Validating the selected maze…");
    const auto epoch = epoch_;
    auto result = std::make_shared<WorkflowResult>();
    auto* thread = QThread::create([control = control_, mechanics, result, base = std::move(base)]() mutable {
        MechanicsConfig layout;
        layout.enabled = mechanics;
        *result = MazeWorkflow::finishBase(std::move(base), layout, *control);
    });
    worker_ = thread;
    connect(thread, &QThread::finished, this, [this, thread, result, epoch] {
        if (epoch != epoch_)
            return;
        worker_ = nullptr;
        thread->deleteLater();
        control_.reset();
        setBusy(Job::None);
        if (result->status == GenerationStatus::Success && result->maze) {
            const bool configuring = shell_->currentWidget() == setup_;
            installMaze(*result->maze, "Custom");
            if (configuring)
                newMaze();
        }
        else
            statusBar()->showMessage("Generation failed. " + message(result->message), 10000);
    });
    thread->start();
}
void MainWindow::restartGame() {
    if (layered_ || !game_.hasMaze())
        return;
    if (job_ == Job::Hint)
        cancelJob();
    game_.reset();
    mazeView_->clearSearch();
    updateGameStatus();
    setFocus();
    statusBar()->showMessage("Game restarted on the same maze.", 4000);
}
void MainWindow::updateGameStatus() {
    if (!game_.hasMaze())
        return;
    steps_->setText(QString::number(game_.steps()));
    cost_->setText(QString::number(game_.totalCost()));
    const auto maze = game_.mazeSnapshot();
    std::set<int> totalKeys, totalSwitches;
    QStringList collected, active;
    for (const auto& e : maze->specials()) {
        if (e.kind == SpecialKind::Key)
            totalKeys.insert(e.id);
        if (e.kind == SpecialKind::Switch)
            totalSwitches.insert(e.id);
    }
    for (int id : totalKeys)
        if (game_.state().keysMask & (1u << id))
            collected << QString("Key %1").arg(id + 1);
    for (int id : totalSwitches)
        if (game_.state().switchesMask & (1u << id))
            active << QString::number(id + 1);
    keys_->setText(totalKeys.empty()
                       ? "None"
                       : QString("%1 / %2").arg(collected.size()).arg(totalKeys.size()));
    switches_->setText(totalSwitches.empty() ? "None"
                       : active.isEmpty()    ? "Inactive"
                                             : QString("%1 On").arg(active.size()));
    inventory_->setText(collected.isEmpty() ? "Empty" : collected.join("    "));
    updateInventoryIcons();
    switches_->setToolTip(active.isEmpty() ? "No active switches"
                                           : "Active switches: " + active.join(", "));
    victory_->setVisible(game_.won());
    hintButton_->setEnabled(job_ == Job::None && !layered_ && !game_.won());
    if (mode_ == Mode::Explore && !layered_) {
        mazeView_->setPlayerPosition(game_.state().pos);
        mazeView_->setCollectedKeysMask(game_.state().keysMask);
        mazeView_->setSwitchesMask(game_.state().switchesMask);
        badge_->setText(game_.won() ? "Victory" : "Exploring");
    }
}
void MainWindow::solveMaze() {
    if (job_ != Job::None || shell_->currentWidget() != workspace_)
        return;
    const auto maze = game_.mazeSnapshot();
    if (!maze)
        return;
    hasResult_ = false;
    run3D_.reset();
    playback_->setEvents({});
    if (layered_)
        mazeView_->clearSearch();
    control_ = std::make_shared<RunControl>();
    if (layered_)
        control_->limits.maxTraceEvents = 180000;
    setBusy(Job::Search);
    updateLayeredResult();
    const auto epoch = epoch_;
    const auto algorithm = static_cast<SolveAlgorithm>(algorithm_->currentData().toInt());
    auto out = std::make_shared<explorer::Playback>();
    out->mode = explorer::Mode::AlgorithmView;
    out->algorithm = algorithm;
    auto* thread = QThread::create([out, control = control_, maze = *maze, algorithm] {
        SolveConfig config;
        config.algorithm = algorithm;
        config.initialState = StateTransition::initialState(maze);
        out->search = SearchService::solve(maze, config, *control,
                                           [out](const StepEvent& e) { out->events.push_back(e); });
    });
    worker_ = thread;
    connect(thread, &QThread::finished, this, [this, thread, out, epoch] {
        if (epoch != epoch_)
            return;
        worker_ = nullptr;
        thread->deleteLater();
        control_.reset();
        resultAlgorithm_ = out->algorithm;
        searchResult_ = out->search;
        hasResult_ = true;
        if (layered_) {
            run3D_ = std::move(*out);
            if (run3D_->search.status == SearchStatus::Success)
                mazeView_->setFinalPath(run3D_->search.coordinates);
        } else {
            playback_->setEvents(std::move(out->events));
        }
        setBusy(Job::None);
        updateLayeredResult();
        if (mode_ == Mode::Lab && labPage_ == LabPage::Search && shell_->currentWidget() == workspace_) {
            if (layered_ && searchResult_.status != SearchStatus::Cancelled)
                openLastRun();
            if (!layered_ && searchResult_.status != SearchStatus::Cancelled)
                playback_->start();
        }
    });
    thread->start();
}

void MainWindow::updateLayeredResult() {
    if (!layered_)
        return;
    const auto name = run3D_ ? algorithm_->itemText(static_cast<int>(run3D_->algorithm)) : algorithm_->currentText();
    if (!hasResult_) {
        layerResult_->setText("Algorithm: " + name + "\nSearch Status: " +
                              (job_ == Job::Search ? (control_ && control_->cancelled() ? "Cancelling…" : "Computing") : "Ready") +
                              "\nVisited States: —\nSteps: —\nTotal Cost: —\nCompute Time: —");
        return;
    }
    const auto& result = searchResult_;
    const bool solved = result.status == SearchStatus::Success;
    layerResult_->setText(QString("Algorithm: %1\nSearch Status: %2\nVisited States: %3\n"
                                  "Steps: %4\nTotal Cost: %5\nCompute Time: %6 ms\n\n%7")
                              .arg(name, solved ? QString("Success") : resultStatus(result.status))
                              .arg(result.metrics.expandedStates)
                              .arg(solved ? QString::number(result.steps) : "—",
                                   solved ? QString::number(result.totalCost) : "—")
                              .arg(result.metrics.elapsedNs / 1e6, 0, 'f', 2)
                              .arg(result.metrics.traceTruncated ? "Search trace truncated" :
                                   result.status == SearchStatus::Cancelled ? "Run cancelled" : "Trace complete"));
    layerResult_->setToolTip(message(result.message));
    if (mode_ == Mode::Lab && solved)
        mazeView_->setFinalPath(result.coordinates);
}

void MainWindow::launchExplorer(const Maze& maze, const explorer::Playback* playback) {
    const auto opened = explorer::launch(maze, playback);
    if (opened)
        statusBar()->showMessage("3D view opened.", 5000);
    else
        QMessageBox::warning(this, "MazeLab 3D", opened.error);
}

void MainWindow::openLastRun() {
    const auto maze = game_.mazeSnapshot();
    if (maze && run3D_)
        launchExplorer(*maze, &*run3D_);
}

void MainWindow::openExplorer() {
    const auto maze = game_.mazeSnapshot();
    if (!maze)
        return;
    if (!layered_) {
        launchExplorer(*maze);
        return;
    }
    if (job_ != Job::None)
        return;
    control_ = std::make_shared<RunControl>();
    setBusy(Job::Explore3D);
    const auto epoch = epoch_;
    auto reference = std::make_shared<explorer::Playback>();
    reference->algorithm = SolveAlgorithm::AStar;
    auto* thread = QThread::create([reference, control = control_, maze = *maze] {
        SolveConfig config;
        config.algorithm = SolveAlgorithm::AStar;
        config.initialState = StateTransition::initialState(maze);
        reference->search = SearchService::solve(maze, config, *control);
    });
    worker_ = thread;
    connect(thread, &QThread::finished, this, [this, thread, reference, maze = *maze, epoch] {
        if (epoch != epoch_)
            return;
        worker_ = nullptr;
        thread->deleteLater();
        control_.reset();
        setBusy(Job::None);
        if (mode_ == Mode::Explore && shell_->currentWidget() == workspace_) {
            badge_->setText("Preview");
            launchExplorer(maze, reference.get());
        }
    });
    thread->start();
}
void MainWindow::updateInventoryIcons() {
    if (!inventoryIcons_) return;
    QPixmap pix(144, 30); pix.fill(Qt::transparent);
    QPainter painter(&pix);
    int slot = 0;
    for (int id = 0; id < 4; ++id) if (game_.state().keysMask & (1u << id)) {
        const auto& effect = mazeView_->feedback();
        if (mode_ == Mode::Explore && effect && effect->kind == FeedbackKind::Key && effect->id == id) {
            QColor gold("#ffe08a"); gold.setAlphaF(0.5 * (1 - mazeView_->feedbackProgress()));
            painter.fillRect(QRect(slot * 36, 0, 32, 30), gold);
        }
        painter.drawPixmap(slot++ * 36, 0, MazeView::keyIcon(id));
    }
    inventoryIcons_->setPixmap(pix);
}
void MainWindow::syncPlayback() {
    const auto& s = playback_->state();
    const auto pos = playback_->position();
    const auto total = playback_->size();
    {
        QSignalBlocker block(timeline_);
        timeline_->setRange(0, static_cast<int>(total));
        if (!timeline_->isSliderDown())
            timeline_->setValue(static_cast<int>(pos));
    }
    progress_->setText(QString("%1 / %2 events").arg(pos).arg(total));
    discovered_->setText(QString::number(s.discovered.size()));
    expanded_->setText(QString::number(s.expanded));
    frontier_->setText(QString::number(s.frontierSize()));
    computeTime_->setText(
        hasResult_ ? QString("%1 ms").arg(searchResult_.metrics.elapsedNs / 1e6, 0, 'f', 2) : "--");
    const auto selected = hasResult_ ? resultAlgorithm_ : static_cast<SolveAlgorithm>(algorithm_->currentData().toInt());
    const int visibleRows = height() < 800 ? 3 : 5;
    QStringList entries;
    std::vector<StatePayload> states;
    if (selected == SolveAlgorithm::AStar) {
        structureTitle_->setText("MIN-HEAP");
        structureHint_->setText("Real heap array order. Lowest f = g + h at the root.");
        for (std::size_t i = 0; i < std::min<std::size_t>(visibleRows, s.heap.size()); ++i) {
            const auto& e = s.heap[i];
            entries << QString("#%1  (%2, %3)   f=%4")
                           .arg(i)
                           .arg(e.state.pos.row)
                           .arg(e.state.pos.col)
                           .arg(e.priority);
            states.push_back(e.state);
        }
    } else if (selected == SolveAlgorithm::DfsIterative ||
               selected == SolveAlgorithm::DfsRecursive) {
        structureTitle_->setText("STACK - LIFO");
        structureHint_->setText("Top first. DFS follows a branch, then backtracks.");
        for (auto i = s.stack.rbegin(); i != s.stack.rend() && entries.size() < visibleRows; ++i) {
            entries << QString("(%1, %2)").arg(i->pos.row).arg(i->pos.col);
            states.push_back(*i);
        }
    } else {
        structureTitle_->setText("QUEUE - FIFO");
        structureHint_->setText("Front first. BFS explores one layer at a time.");
        for (const auto& e : s.queue) {
            if (entries.size() == visibleRows)
                break;
            entries << QString("(%1, %2)").arg(e.pos.row).arg(e.pos.col);
            states.push_back(e);
        }
    }
    for (int i = 0; i < 5; ++i) {
        structureRows_[i]->setVisible(i < entries.size());
        if (i >= entries.size())
            continue;
        structureRows_[i]->setText(entries[i]);
        structureRows_[i]->setToolTip(QString("State %1 | Keys: %2 | Switches: %3")
                                          .arg(states[i].stateId)
                                          .arg(states[i].keysMask)
                                          .arg(states[i].switchesMask));
    }
    const auto remaining = s.frontierSize() - static_cast<std::size_t>(entries.size());
    moreStates_->setText(remaining           ? QString("+%1 more states").arg(remaining)
                         : entries.isEmpty() ? "Empty"
                                             : "All entries shown");
    QString status = pos == total && hasResult_ ? resultStatus(searchResult_.status)
                     : total == 0               ? "Ready"
                     : pos == 0               ? "Ready"
                     : playback_->isPlaying() ? "Playing"
                     : pos < total            ? "Paused"
                     : hasResult_             ? resultStatus(searchResult_.status)
                                              : "Finished";
    if (s.truncated)
        status += " - Trace truncated";
    resultLabel_->setText(pos == total && hasResult_
                              ? searchResult_.status == SearchStatus::Success
                                    ? QString("Solution: %1 steps | Cost: %2%3")
                                          .arg(searchResult_.steps)
                                          .arg(searchResult_.totalCost)
                                          .arg(s.truncated ? "\nTrace incomplete; final solver "
                                                             "metrics are available in the tooltip."
                                                           : "")
                                    : resultStatus(searchResult_.status) + ": " +
                                          message(searchResult_.message)
                              : "Run an algorithm, then inspect its recorded steps.");
    resultLabel_->setVisible(pos == total && hasResult_);
    resultLabel_->setToolTip(
        hasResult_ ? QString("Final discovered: %1 | Final expanded: %2 | Peak frontier: %3")
                         .arg(searchResult_.metrics.discoveredStates)
                         .arg(searchResult_.metrics.expandedStates)
                         .arg(searchResult_.metrics.frontierPeak)
                   : "");
    playButton_->setText(playback_->isPlaying()   ? "Pause"
                         : pos > 0 && pos < total ? "Resume"
                                                  : "Play");
    setBusy(job_);
    playButton_->setEnabled(job_ == Job::None && pos < total);
    stepButton_->setEnabled(job_ == Job::None && pos < total);
    if (mode_ == Mode::Lab && !layered_) {
        const auto cause = playback_->frameCause();
        if (cause != PlaybackController::FrameCause::Refresh) mazeView_->clearFeedback();
        mazeView_->setReplayState(s);
        if (pos == total && hasResult_ && searchResult_.status == SearchStatus::Success &&
            searchResult_.metrics.traceTruncated)
            mazeView_->setFinalPath(searchResult_.coordinates);
        mazeView_->pauseFeedback(!playback_->isPlaying());
        QString eventText;
        if (s.transition &&
            s.transition->fromState && s.transition->afterState) {
            const auto& t = *s.transition;
            const auto& a = *t.fromState; const auto& b = *t.afterState;
            Move move{{a.pos, a.keysMask, a.switchesMask}, t.entered,
                      {b.pos, b.keysMask, b.switchesMask}, 1 + t.extraCost, t.entered != t.after};
            const auto maze = game_.mazeSnapshot();
            if (maze) if (auto effect = feedbackForMove(*maze, move)) {
                eventText = "\nEvent: " + QString::fromStdString(effect->text);
                if (cause == PlaybackController::FrameCause::Advance) mazeView_->showFeedback(*effect);
            }
        }
        const auto viewed = s.viewedState();
        if (viewed) {
            QStringList keys, switches;
            for (int id = 0; id < 4; ++id) {
                if (viewed->keysMask & (1u << id)) keys << QString("Key %1").arg(id + 1);
                if (viewed->switchesMask & (1u << id)) switches << QString("%1 ON").arg(id + 1);
            }
            stateInfo_->setText(QString("%1 | (%2, %3)\nKeys: %4 | Switches: %5%6")
                .arg(s.finalPath ? "Final Path" : s.transition ? "Transition Preview" : "Current State")
                .arg(viewed->pos.row).arg(viewed->pos.col)
                .arg(keys.isEmpty() ? "None" : keys.join(", "))
                .arg(switches.isEmpty() ? "None" : switches.join(", "))
                .arg(eventText + (s.missingContext || s.truncated ? "\nTrace context incomplete" : "")));
        } else stateInfo_->setText("Current State: None");
        if (job_ == Job::None)
            badge_->setText(status);
    }
}
void MainWindow::requestHint() {
    if (mode_ != Mode::Explore || layered_ || job_ != Job::None || !game_.hasMaze() || game_.won())
        return;
    cancelJob();
    control_ = std::make_shared<RunControl>();
    setBusy(Job::Hint);
    badge_->setText("Hint Search");
    const auto control = control_;
    const auto epoch = epoch_;
    const auto snapshot = game_;
    auto result = std::make_shared<HintResult>();
    auto* thread =
        QThread::create([result, snapshot, control] { *result = snapshot.hint(*control); });
    worker_ = thread;
    connect(thread, &QThread::finished, this, [this, thread, result, epoch] {
        if (epoch != epoch_)
            return;
        worker_ = nullptr;
        thread->deleteLater();
        control_.reset();
        setBusy(Job::None);
        updateGameStatus();
        if (result->status != SearchStatus::Success || !result->move) {
            statusBar()->showMessage("Hint unavailable: " + message(result->message), 6000);
            return;
        }
        const auto& m = *result->move;
        const auto d = m.entered.row < m.from.pos.row   ? "Up"
                       : m.entered.row > m.from.pos.row ? "Down"
                       : m.entered.col < m.from.pos.col ? "Left"
                                                        : "Right";
        statusBar()->showMessage(
            QString("Hint: move %1%2").arg(d).arg(m.teleported ? " into the portal." : "."), 6000);
    });
    thread->start();
}
void MainWindow::movePlayer(Direction direction) {
    if (layered_ || !game_.hasMaze() || game_.won())
        return;
    if (job_ == Job::Hint)
        cancelJob();
    const auto moved = game_.move(direction);
    if (!moved) {
        const auto maze = game_.mazeSnapshot();
        if (maze) if (auto effect = feedbackForBlockedMove(*maze, game_.state(), direction)) {
            mazeView_->showFeedback(*effect);
            statusBar()->showMessage(QString::fromStdString(effect->text), 1200);
            return;
        }
        mazeView_->clearFeedback();
        statusBar()->showMessage("Movement blocked.", 1200);
        return;
    }
    updateGameStatus();
    const auto map = game_.mazeSnapshot();
    const auto effect = map ? feedbackForMove(*map, *moved) : std::nullopt;
    mazeView_->clearFeedback();
    if (effect) mazeView_->showFeedback(*effect);
    QString feedback = "Moved.";
    if (const auto e = game_.specialAt(moved->entered)) {
        switch (e->kind) {
        case SpecialKind::Key:
            if (effect) feedback = QString::fromStdString(effect->text);
            break;
        case SpecialKind::Switch:
            feedback = QString("Switch %1 is %2.")
                           .arg(e->id + 1)
                           .arg((moved->after.switchesMask & (1u << e->id)) ? "ON" : "OFF");
            break;
        case SpecialKind::Portal:
            feedback = QString("Teleported to (%1, %2).")
                           .arg(moved->after.pos.row)
                           .arg(moved->after.pos.col);
            break;
        case SpecialKind::Trap:
            feedback = QString("Trap: +%1 cost.").arg(e->penalty);
            break;
        case SpecialKind::Door:
            feedback = "Passed an unlocked door.";
            break;
        case SpecialKind::Gate:
            feedback = "Passed an open gate.";
            break;
        }
    }
    statusBar()->showMessage(game_.won() ? QString("Victory! %1 steps | Total cost: %2")
                                               .arg(game_.steps())
                                               .arg(game_.totalCost())
                                         : feedback,
                             game_.won() ? 10000 : 3500);
}
bool MainWindow::eventFilter(QObject* object, QEvent* event) {
    if (shell_ && shell_->currentWidget() == workspace_ && !layered_ && mode_ == Mode::Explore &&
        event->type() == QEvent::KeyPress &&
        QApplication::activeWindow() == this && !QApplication::activeModalWidget()) {
        auto* widget = qobject_cast<QWidget*>(object);
        if (widget && widget->window() == this && !qobject_cast<QLineEdit*>(widget) &&
            !qobject_cast<QAbstractSpinBox*>(widget) && !qobject_cast<QComboBox*>(widget)) {
            const auto key = static_cast<QKeyEvent*>(event)->key();
            if (key == Qt::Key_W || key == Qt::Key_Up) {
                movePlayer(Direction::Up);
                return true;
            }
            if (key == Qt::Key_S || key == Qt::Key_Down) {
                movePlayer(Direction::Down);
                return true;
            }
            if (key == Qt::Key_A || key == Qt::Key_Left) {
                movePlayer(Direction::Left);
                return true;
            }
            if (key == Qt::Key_D || key == Qt::Key_Right) {
                movePlayer(Direction::Right);
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(object, event);
}
void MainWindow::showComparison() {
    if (!layered_ && generation_)
        setLabPage(LabPage::Generation);
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    QTimer::singleShot(0, this, [this] {
        if (playback_ && mazeView_ && !layered_)
            syncPlayback();
    });
}
