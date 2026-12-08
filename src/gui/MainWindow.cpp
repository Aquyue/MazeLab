#include "gui/MainWindow.h"
#include <QPainter>
#include "ui_mainwindow.h"
#include "gui/GameTheme.h"
#include "gui/MazeView.h"
#include "gui/NewMazeDialog.h"
#include "gui/GenerationComparePanel.h"
#include "gui/AlgorithmComparePanel.h"
#include "app/MazeWorkflow.h"
#include "common/MazeIO.h"
#include "search/SearchService.h"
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
    QFile preview(QStringLiteral(":/maze_data/demo_perfect.maze.json"));
    if (preview.open(QIODevice::ReadOnly)) {
        const auto loaded = MazeIO::parse(preview.readAll().toStdString(), "embedded demo_perfect");
        if (loaded && loaded.maze) installMaze(*loaded.maze, "Custom");
    }
    setMode(Mode::Explore);
}
MainWindow::~MainWindow() {
    qApp->removeEventFilter(this);
    cancelJob();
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
    auto* more = new QToolButton;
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
    tools->addSpacing(6);
    mazeInfo_ = label("");
    tools->addWidget(mazeInfo_);
    auto* change = button("Change Maze", "changeMazeButton");
    tools->addWidget(change);
    tools->addStretch();
    auto* compare = button("Generation Compare", "compareButton");
    compare->setToolTip("Compare Kruskal and Prim generation algorithms");
    tools->addWidget(compare);
    auto* performance = button("Performance Analysis", "performanceAnalysisButton");
    tools->addWidget(performance);
    root->addWidget(toolbar_);
    connect(runButton_, &QPushButton::clicked, this, &MainWindow::solveMaze);
    connect(change, &QPushButton::clicked, this, &MainWindow::newMaze);
    connect(compare, &QPushButton::clicked, this, &MainWindow::showComparison);
    connect(performance, &QPushButton::clicked, this, [this] {
        cancelJob();
        playback_->pause();
        auto* dialog = new AlgorithmComparePanel(mazeView_->mazeSnapshot(), this, game_.state());
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowModality(Qt::WindowModal);
        dialog->show();
    });
    connect(algorithm_, &QComboBox::currentIndexChanged, this, [this] {
        cancelJob();
        hasResult_ = false;
        playback_->setEvents({});
        syncPlayback();
    });
    auto* body = new QHBoxLayout;
    body->setSpacing(12);
    root->addLayout(body, 1);
    auto* canvas = panel();
    auto* mapLayout = new QVBoxLayout(canvas);
    mapLayout->setContentsMargins(12, 10, 12, 10);
    mapLayout->setSpacing(8);
    auto* caption = new QHBoxLayout;
    heading_ = label("EXPLORING", "title");
    heading_->setProperty("role", "labHeading");
    badge_ = label("Ready");
    badge_->setObjectName("statusBadge");
    mapInfo_ = label("");
    caption->addWidget(heading_);
    caption->addWidget(badge_);
    caption->addStretch();
    caption->addWidget(mapInfo_);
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
    auto* newButton = button("New Maze", "newMazeButton", true);
    auto* restart = button("Restart", "restartButton");
    newButton->setMinimumHeight(42);
    restart->setMinimumHeight(42);
    game->addWidget(newButton);
    game->addWidget(restart);
    connect(newButton, &QPushButton::clicked, this, &MainWindow::newMaze);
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
    playbar_ = new QWidget;
    playbar_->setObjectName("playbar");
    auto* bar = new QHBoxLayout(playbar_);
    bar->setContentsMargins(12, 9, 12, 9);
    bar->setSpacing(10);
    playButton_ = button("Play", "playButton", true);
    stepButton_ = button("Step", "stepButton");
    resetButton_ = button("Reset", "resetButton");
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
    root->addWidget(playbar_);
    connect(playButton_, &QPushButton::clicked, this, [this] { playback_->togglePause(); });
    connect(stepButton_, &QPushButton::clicked, playback_, &PlaybackController::stepForward);
    connect(resetButton_, &QPushButton::clicked, this, [this] {
        cancelJob();
        playback_->reset();
    });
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
    if (mazeView_) mazeView_->clearFeedback();
    ++epoch_;
    if (control_)
        control_->cancel();
    if (worker_) {
        disconnect(worker_, nullptr, this, nullptr);
        worker_->wait();
        delete worker_;
        worker_ = nullptr;
    }
    control_.reset();
    setBusy(Job::None);
}
void MainWindow::setBusy(Job job) {
    job_ = job;
    const bool busy = job != Job::None;
    runButton_->setEnabled(!busy);
    algorithm_->setEnabled(!busy);
    hintButton_->setEnabled(!busy && !game_.won());
    openAction_->setEnabled(!busy);
    saveAction_->setEnabled(!busy && game_.hasMaze());
    playButton_->setEnabled(!busy && playback_->size() > 0);
    stepButton_->setEnabled(!busy && playback_->size() > 0);
    timeline_->setEnabled(!busy && playback_->size() > 0);
    resetButton_->setEnabled(busy || playback_->size() > 0);
    if (busy)
        badge_->setText(job == Job::Generate ? "Generating"
                        : job == Job::Hint   ? "Hint Search"
                                             : "Computing");
}
void MainWindow::setMode(Mode mode) {
    if (mode_ != mode)
        cancelJob();
    playback_->pause();
    mode_ = mode;
    mazeView_->clearFeedback();
    mazeView_->pauseFeedback(mode == Mode::Lab);
    exploreTab_->setChecked(mode == Mode::Explore);
    labTab_->setChecked(mode == Mode::Lab);
    toolbar_->setVisible(mode == Mode::Lab);
    playbar_->setVisible(mode == Mode::Lab);
    sidebar_->setCurrentIndex(mode == Mode::Explore ? 0 : 1);
    if (mode == Mode::Explore) {
        heading_->setText("EXPLORING");
        mazeView_->clearSearch();
        updateGameStatus();
        legend_->setText("<span style='color:#71d7b2'>Player</span> &nbsp; | &nbsp; <span "
                         "style='color:#8bd39d'>Start</span> &nbsp; | &nbsp; <span "
                         "style='color:#edc56c'>Exit &nbsp; | &nbsp; Key</span>");
    } else {
        heading_->setText("SEARCH VISUALIZATION");
        mazeView_->clearPlayer();
        legend_->setText("<span style='color:#61b2a6'>Expanded</span> &nbsp; | &nbsp; <span "
                         "style='color:#d3a14c'>Frontier</span> &nbsp; | &nbsp; <span "
                         "style='color:#ffe16c'>Current</span> &nbsp; | &nbsp; <span "
                         "style='color:#a5d67a'>Final Path</span>");
        syncPlayback();
    }
    setFocus();
}
void MainWindow::enterGameMode() {
    setMode(Mode::Explore);
}
void MainWindow::enterLabMode() {
    setMode(Mode::Lab);
}
void MainWindow::installMaze(const Maze& maze, const QString& difficulty) {
    playback_->setEvents({});
    hasResult_ = false;
    searchResult_ = {};
    difficulty_ = difficulty;
    game_.loadMaze(maze);
    mazeView_->setMaze(maze);
    const auto dimensions = QString("%1 x %2").arg(maze.rows()).arg(maze.cols());
    mapInfo_->setText(dimensions + " | " + difficulty);
    mazeInfo_->setText(dimensions + " | " + generatorName(maze.generator));
    const auto detail =
        QString("Seed: %1 | Generator: %2").arg(maze.seed).arg(generatorName(maze.generator));
    mapInfo_->setToolTip(detail);
    mazeInfo_->setToolTip(detail);
    setMode(mode_);
    statusBar()->showMessage("Maze ready. " + detail, 8000);
}
bool MainWindow::loadMazeFile(const QString& path) {
    cancelJob();
    playback_->pause();
    const auto r = MazeIO::load(path);
    if (!r || !r.maze) {
        statusBar()->showMessage("Open failed [" + QString::fromStdString(r.errorCode) +
                                     "]: " + message(r.message),
                                 10000);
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
    cancelJob();
    playback_->pause();
    NewMazeDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted)
        adoptBase(dialog.config(), dialog.includeMechanics(), *dialog.selectedResult());
    else
        setMode(mode_);
}
void MainWindow::adoptBase(const GenerateConfig& config, bool mechanics, GenerateResult base) {
    cancelJob();
    setBusy(Job::Generate);
    control_ = std::make_shared<RunControl>();
    const auto control = control_;
    const auto epoch = epoch_;
    auto result = std::make_shared<WorkflowResult>();
    auto* thread = QThread::create([control, mechanics, result, base = std::move(base)]() mutable {
        MechanicsConfig layout;
        layout.enabled = mechanics;
        *result = MazeWorkflow::finishBase(std::move(base), layout, *control);
    });
    worker_ = thread;
    connect(thread, &QThread::finished, this, [this, thread, result, epoch, config] {
        if (epoch != epoch_)
            return;
        worker_ = nullptr;
        thread->deleteLater();
        control_.reset();
        setBusy(Job::None);
        if (result->status == GenerationStatus::Success && result->maze) {
            const char* names[]{"Easy", "Normal", "Hard", "Custom"};
            installMaze(*result->maze, names[static_cast<int>(config.difficulty)]);
            const auto parameters =
                QString("Input seed: %1 | Selected map seed: %2 | Difficulty: %3 | Generator: %4")
                    .arg(config.seed)
                    .arg(result->maze->seed)
                    .arg(names[static_cast<int>(config.difficulty)])
                    .arg(generatorName(result->maze->generator));
            mapInfo_->setToolTip(parameters);
            mazeInfo_->setToolTip(parameters);
            statusBar()->showMessage(QString("Generated %1 x %2 | Seed: %3 | %4 ms")
                                         .arg(result->maze->rows())
                                         .arg(result->maze->cols())
                                         .arg(config.seed)
                                         .arg(result->base.totalElapsedNs / 1e6, 0, 'f', 2),
                                     10000);
        } else {
            statusBar()->showMessage("Generation failed: " + message(result->message), 10000);
            setMode(mode_);
        }
    });
    thread->start();
}
void MainWindow::restartGame() {
    cancelJob();
    playback_->pause();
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
    hintButton_->setEnabled(job_ == Job::None && !game_.won());
    if (mode_ == Mode::Explore) {
        mazeView_->setPlayerPosition(game_.state().pos);
        mazeView_->setCollectedKeysMask(game_.state().keysMask);
        mazeView_->setSwitchesMask(game_.state().switchesMask);
        badge_->setText(game_.won() ? "Victory" : "Exploring");
    }
}
void MainWindow::solveMaze() {
    if (job_ != Job::None)
        return;
    const auto maze = game_.mazeSnapshot();
    if (!maze)
        return;
    cancelJob();
    hasResult_ = false;
    playback_->setEvents({});
    setBusy(Job::Search);
    control_ = std::make_shared<RunControl>();
    const auto control = control_;
    const auto epoch = epoch_;
    const auto algorithm = static_cast<SolveAlgorithm>(algorithm_->currentData().toInt());
    struct Output {
        SearchResult result;
        std::vector<StepEvent> events;
    };
    auto out = std::make_shared<Output>();
    auto* thread = QThread::create([out, control, maze = *maze, algorithm] {
        SolveConfig c;
        c.algorithm = algorithm;
        out->result = SearchService::solve(maze, c, *control,
                                           [out](const StepEvent& e) { out->events.push_back(e); });
    });
    worker_ = thread;
    connect(thread, &QThread::finished, this, [this, thread, out, epoch] {
        if (epoch != epoch_)
            return;
        worker_ = nullptr;
        thread->deleteLater();
        control_.reset();
        searchResult_ = std::move(out->result);
        hasResult_ = true;
        playback_->setEvents(std::move(out->events));
        setBusy(Job::None);
        playback_->start();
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
    const auto selected = static_cast<SolveAlgorithm>(algorithm_->currentData().toInt());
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
    QString status = total == 0               ? "Ready"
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
    if (mode_ == Mode::Lab) {
        const auto cause = playback_->frameCause();
        if (cause != PlaybackController::FrameCause::Refresh) mazeView_->clearFeedback();
        mazeView_->setReplayState(s);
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
    if (mode_ != Mode::Explore || !game_.hasMaze() || game_.won())
        return;
    cancelJob();
    setBusy(Job::Hint);
    control_ = std::make_shared<RunControl>();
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
    if (job_ == Job::Generate || job_ == Job::Search || game_.won())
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
    if (mode_ == Mode::Explore && event->type() == QEvent::KeyPress &&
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
    cancelJob();
    playback_->pause();
    auto* dialog = new GenerationComparePanel(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowModality(Qt::WindowModal);
    dialog->show();
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    QTimer::singleShot(0, this, [this] {
        if (playback_ && mazeView_)
            syncPlayback();
    });
}
