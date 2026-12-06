
#include "gui/MainWindow.h"
#include "gui/GameTheme.h"
#include <QResizeEvent>

#include "ui_mainwindow.h"

#include "common/MazeIO.h"
#include "common/RunControl.h"
#include "generation/GenerationService.h"
#include "app/MazeWorkflow.h"
#include "gui/MazeView.h"
#include "gui/GenerationComparePanel.h"
#include "gui/PlaybackController.h"
#include "search/SearchService.h"

#include <QComboBox>
#include <QFileDialog>
#include <QLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSizePolicy>
#include <QSpinBox>
#include <QStatusBar>
#include <QString>
#include <QVBoxLayout>
#include <bitset>
#include <QThread>
#include <QMetaType>
#include <QLabel>
#include <QStringList>
#include <QPainter>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QPixmap>
#include <QColor>

namespace {
QPixmap hudPixelIcon(const QColor& color, int motif) {
    QPixmap pixmap(24, 24);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.fillRect(8, 2, 8, 3, QColor("#f0d17a"));
    painter.fillRect(5, 5, 14, 12, color);
    painter.fillRect(8, 17, 8, 4, QColor("#171b22"));
    painter.fillRect(10, 21, 4, 2, QColor("#f0d17a"));
    if (motif == 0) painter.fillRect(10, 7, 4, 10, QColor("#f3dfaa"));
    else if (motif == 1) painter.fillRect(7, 10, 10, 4, QColor("#f3dfaa"));
    else { painter.fillRect(9, 8, 6, 8, QColor("#f3dfaa")); painter.fillRect(7, 10, 10, 3, QColor("#171b22")); }
    return pixmap;
}
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::MainWindow) {
    // 1. Initialize Qt Designer interface
    ui->setupUi(this);
    GameTheme::apply(this);
    ui->textlabel->setText(QStringLiteral("MAZELAB"));
    ui->textlabel->setStyleSheet(QStringLiteral("QLabel { background:#20242b; border:1px solid #80683a; border-radius:4px; padding:7px 2px; }"));
    ui->label->setText(QStringLiteral("✦ EXPLORATION MODE ✦"));
    ui->label->setWordWrap(true);
    ui->portalsLabel->setObjectName(QStringLiteral("portalSlot"));
    ui->portalsLabel->setText(QStringLiteral("Portal  ·  0"));
    ui->portalsLabel->setMinimumHeight(48);
    if (auto* inventoryLayout = ui->inventoryGroupBox->findChild<QVBoxLayout*>(QStringLiteral("verticalLayout"))) {
        inventoryLayout->removeWidget(ui->portalsLabel);
        auto* slot = new QWidget(ui->inventoryGroupBox);
        slot->setObjectName(QStringLiteral("portalSlot"));
        auto* row = new QHBoxLayout(slot);
        row->setContentsMargins(8, 5, 8, 5);
        auto* icon = new QLabel(slot);
        icon->setPixmap(hudPixelIcon(QColor("#b9954c"), 0));
        icon->setFixedSize(24, 24);
        row->addWidget(icon);
        row->addWidget(ui->portalsLabel, 1);
        inventoryLayout->addWidget(slot);
    }
    if (auto* grid = ui->groupBoxplayerStatusGroupBox->findChild<QGridLayout*>(QStringLiteral("gridLayout_2"))) {
        const QList<QLabel*> labels{ui->stepsLabel, ui->costLabel, ui->keysLabel, ui->floorLabel, ui->switchesLabel};
        const QList<QColor> colors{QColor("#c6a35a"), QColor("#e0ba68"), QColor("#d1ad55"), QColor("#9f8150"), QColor("#8ca16c")};
        for (int i = 0; i < labels.size(); ++i) {
            grid->removeWidget(labels[i]);
            auto* icon = new QLabel(ui->groupBoxplayerStatusGroupBox);
            icon->setPixmap(hudPixelIcon(colors[i], i % 3));
            icon->setFixedSize(24, 24);
            grid->addWidget(icon, i, 0, Qt::AlignLeft | Qt::AlignVCenter);
            grid->addWidget(labels[i], i, 1);
        }
        grid->setColumnStretch(1, 1);
    }
    setFocusPolicy(Qt::StrongFocus);
    // 2. Initialize maze display widget
    ui->mazeCanvasHost->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    ui->mazeCanvasHost->setMinimumSize(0, 0);

    mazeView_ = new MazeView(ui->mazeCanvasHost);

    mazeView_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    // 3. Add MazeView to mazeCanvasHost
    QLayout* canvasLayout = ui->mazeCanvasHost->layout();

    if (!canvasLayout) {
        auto* layout = new QVBoxLayout(ui->mazeCanvasHost);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        canvasLayout = layout;
    }

    canvasLayout->addWidget(mazeView_);
    playback_ = new PlaybackController(this);
    connect(playback_, &PlaybackController::eventApplied, mazeView_, &MazeView::applyEvent);
    connect(playback_, &PlaybackController::progressChanged, this, &MainWindow::updatePlaybackProgress);
    connect(ui->autoPlayButton, &QPushButton::clicked, this, &MainWindow::solveMaze);
    connect(ui->pauseButton, &QPushButton::clicked, this, [this]() {
        playback_->togglePause();

        if (playback_->isPaused()) {
            ui->pauseButton->setText("Resume");
        } else {
            ui->pauseButton->setText("Pause");
        }
    });
    connect(ui->stepButton, &QPushButton::clicked, playback_, &PlaybackController::stepForward);
    connect(ui->resetButton, &QPushButton::clicked, this, [this] {
        playback_->reset();

        mazeView_->clearSearch();

        if (!searchEvents_.empty()) {
            playback_->setEvents(searchEvents_);
        }

        ui->pauseButton->setText("Pause");
    });

    // 4. Initialize generation algorithm options
    if (ui->mazeGeneratorComboBox->findText("Kruskal") < 0) {
        ui->mazeGeneratorComboBox->addItem("Kruskal");
    }

    if (ui->mazeGeneratorComboBox->findText("Prim") < 0) {
        ui->mazeGeneratorComboBox->addItem("Prim");
    }

    if (ui->mazeGeneratorComboBox->currentIndex() < 0) {
        ui->mazeGeneratorComboBox->setCurrentText("Kruskal");
    }

    // 5. Initialize difficulty options
    const QStringList difficulties = {"Easy", "Normal", "Hard", "Custom"};

    for (const QString& difficulty : difficulties) {
        if (ui->difficultyComboBox->findText(difficulty) < 0) {
            ui->difficultyComboBox->addItem(difficulty);
        }
    }

    if (ui->difficultyComboBox->currentIndex() < 0) {
        ui->difficultyComboBox->setCurrentText("Normal");
    }

    // 6. Connect Open Maze button
    connect(ui->openMazeButton, &QPushButton::clicked, this, &MainWindow::openMaze);
    // Game Mode buttons
    connect(ui->pushButton_6, &QPushButton::clicked, this, &MainWindow::enterGameMode);

    connect(ui->pushButton_7, &QPushButton::clicked, this, &MainWindow::enterLabMode);

    connect(ui->pushButton_2, &QPushButton::clicked, this, &MainWindow::restartGame);
    connect(ui->hintButton, &QPushButton::clicked, this, &MainWindow::requestHint);
    // 7. Connect Random Seed button
    connect(ui->randomSeedButton, &QPushButton::clicked, this, &MainWindow::randomizeSeed);

    // 8. Connect Generate Maze button
    connect(ui->generateMazeButton, &QPushButton::clicked, this, &MainWindow::generateMaze);
    connect(ui->compareGenerationButton, &QPushButton::clicked, this, [this] {
        auto* panel = new GenerationComparePanel(this);
        panel->setAttribute(Qt::WA_DeleteOnClose);
        panel->show();
    });

    // 9. Load default demo maze
    const QString demoPath = QStringLiteral(MAZELAB_SOURCE_DIR "/data/demo_perfect.maze.json");

    loadMaze(demoPath);
}

MainWindow::~MainWindow() {
    cancelHint(true);
    if (activeControl_) activeControl_->cancel();
    if (searchThread_) { searchThread_->quit(); searchThread_->wait(); }
    delete ui;
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    GameTheme::updateScale(this);
}

void MainWindow::updatePlaybackProgress(std::size_t current, std::size_t total) {
    ui->progressLabel->setText(QStringLiteral("事件: %1 / %2").arg(current).arg(total));
}

void MainWindow::solveMaze() {
    if (searchThread_) { playback_->start(); return; }
    if (!mazeView_) return;
    // Maze is held by the view; snapshot it via loading the currently displayed input.
    const QString algorithm = ui->algorithmComboBox->currentText().trimmed();
    mazelab::SolveAlgorithm selected = mazelab::SolveAlgorithm::BfsIterative;
    if (algorithm.contains("Recursive") && algorithm.startsWith("BFS")) selected = mazelab::SolveAlgorithm::BfsRecursive;
    else if (algorithm.startsWith("DFS") && algorithm.contains("Recursive")) selected = mazelab::SolveAlgorithm::DfsRecursive;
    else if (algorithm.startsWith("DFS")) selected = mazelab::SolveAlgorithm::DfsIterative;
    else if (algorithm == "A*") selected = mazelab::SolveAlgorithm::AStar;
    const auto maze = mazeView_->mazeSnapshot();
    if (!maze) return;
    searchEvents_.clear(); searchResult_ = {};
    activeControl_ = new mazelab::RunControl;
    auto* control = activeControl_;
    auto* thread = QThread::create([this, selected, maze = *maze, control] {
        mazelab::SolveConfig config; config.algorithm = selected;
        searchResult_ = mazelab::SearchService::solve(maze, config, *control,
            [this](const mazelab::StepEvent& e) { searchEvents_.push_back(e); });
    });
    searchThread_ = thread;
    connect(thread, &QThread::finished, this, &MainWindow::finishSolve);
    thread->start();
}
void MainWindow::finishSolve() {
    if (searchThread_) { searchThread_->deleteLater(); searchThread_ = nullptr; }
    delete activeControl_; activeControl_ = nullptr;
    playback_->setEvents(searchEvents_);
    ui->pauseButton->setText("Pause");
    ui->stepsLabel->setText(QStringLiteral("发现: %1 | 扩展: %2")
        .arg(searchResult_.metrics.discoveredStates).arg(searchResult_.metrics.expandedStates));
    if (searchResult_.status == mazelab::SearchStatus::Success) {
        mazeView_->setFinalPath(searchResult_.coordinates);
        ui->costLabel->setText(QStringLiteral("Steps: %1 | Total Cost: %2").arg(searchResult_.steps).arg(searchResult_.totalCost));
        playback_->start();
    } else {
        mazeView_->setFinalPath({});
        ui->costLabel->setText(QStringLiteral("搜索无解: %1").arg(QString::fromStdString(searchResult_.message)));
        playback_->start();
    }
}

// ============================================================
// Open an existing maze file
// ============================================================

void MainWindow::openMaze() {
    const QString filePath =
        QFileDialog::getOpenFileName(this, QStringLiteral("Open Maze"), QString(),
                                     QStringLiteral("Maze JSON (*.maze.json);;All Files (*.*)"));

    if (!filePath.isEmpty()) {
        loadMaze(filePath);
    }
}

// ============================================================
// Load maze data
// ============================================================

void MainWindow::loadMaze(const QString& filePath) {
    const mazelab::LoadResult result = mazelab::MazeIO::load(filePath);

    if (!result || !result.maze) {
        statusBar()->showMessage(
            QStringLiteral("Load failed: %1").arg(QString::fromStdString(result.message)), 8000);

        return;
    }

    // Display maze
    mazeView_->setMaze(*result.maze);
    // Initialize GameController with the loaded maze
    gameController_.loadMaze(*result.maze);

    if (currentMode_ == Mode::Game) {
        mazeView_->setPlayerPosition(gameController_.state().pos);

        updateGameStatus();
    }
    // Update status bar
    statusBar()->showMessage(QStringLiteral("Loaded: %1 x %2 | Start: (%3, %4) | Goal: (%5, %6)")
                                 .arg(result.maze->rows())
                                 .arg(result.maze->cols())
                                 .arg(result.maze->start.row)
                                 .arg(result.maze->start.col)
                                 .arg(result.maze->goal.row)
                                 .arg(result.maze->goal.col),
                             5000);
}

// ============================================================
// Generate a random seed
// ============================================================

void MainWindow::randomizeSeed() {
    const quint32 seed = QRandomGenerator::global()->generate();

    ui->seedLineEdit->setText(QString::number(seed));

    statusBar()->showMessage(QStringLiteral("Random seed generated: %1").arg(seed), 4000);
}

// ============================================================
// Generate maze using Kruskal or Prim
// ============================================================

void MainWindow::generateMaze() {
    // 1. Read rows and columns
    mazelab::GenerateConfig config;

    config.rows = ui->rowsSpinBox->value();
    config.cols = ui->colsSpinBox->value();

    if (config.rows <= 0 || config.cols <= 0) {
        statusBar()->showMessage(QStringLiteral("Invalid maze dimensions"), 5000);

        return;
    }

    // 2. Read difficulty
    const QString difficulty = ui->difficultyComboBox->currentText().trimmed();

    if (difficulty == "Easy") {
        config.difficulty = mazelab::Difficulty::Easy;
    } else if (difficulty == "Normal") {
        config.difficulty = mazelab::Difficulty::Normal;
    } else if (difficulty == "Hard") {
        config.difficulty = mazelab::Difficulty::Hard;
    } else if (difficulty == "Custom") {
        config.difficulty = mazelab::Difficulty::Custom;
    } else {
        statusBar()->showMessage(QStringLiteral("Unknown difficulty"), 5000);

        return;
    }

    // 3. Read generation algorithm
    const QString algorithm = ui->mazeGeneratorComboBox->currentText().trimmed();

    if (algorithm == "Kruskal") {
        config.algorithm = mazelab::GenerateAlgorithm::Kruskal;
    } else if (algorithm == "Prim") {
        config.algorithm = mazelab::GenerateAlgorithm::Prim;
    } else {
        statusBar()->showMessage(QStringLiteral("Unknown generation algorithm"), 5000);

        return;
    }

    // 4. Read seed
    const QString seedText = ui->seedLineEdit->text().trimmed();

    if (seedText.isEmpty()) {
        config.seed = QRandomGenerator::global()->generate();
    } else {
        bool seedOk = false;

        const uint seed = seedText.toUInt(&seedOk, 10);

        if (!seedOk) {
            statusBar()->showMessage(
                QStringLiteral("Invalid seed. Please enter an unsigned 32-bit integer."), 6000);

            return;
        }

        config.seed = static_cast<std::uint32_t>(seed);
    }

    // Display the actual seed used
    ui->seedLineEdit->setText(QString::number(config.seed));

    // 5. Create run control
    mazelab::RunControl control;

    // 6. Call generation service
    statusBar()->showMessage(QStringLiteral("Generating maze..."));

    mazelab::GenerateResult result;
    std::optional<mazelab::Maze> generatedMaze;
    if (ui->includeSpecialElementsCheckBox->isChecked()) {
        mazelab::WorkflowConfig workflow;
        workflow.generation = config;
        workflow.mechanics.enabled = true;
        workflow.mechanics.keyDoorPairs = 1;
        workflow.mechanics.switchGatePairs = 1;
        workflow.mechanics.portalPairs = 1;
        workflow.mechanics.traps = 2;
        auto generated = mazelab::MazeWorkflow::generate(workflow, control);
        result = generated.base;
        generatedMaze = std::move(generated.maze);
        if (generated.status != mazelab::GenerationStatus::Success || !generatedMaze) {
            statusBar()->showMessage(QStringLiteral("Special maze generation failed: %1").arg(QString::fromStdString(generated.message)), 8000);
            return;
        }
    } else {
        result = mazelab::GenerationService::generateBase(config, control);
        generatedMaze = result.maze;
    }

    // 7. Check generation result
    if (result.status != mazelab::GenerationStatus::Success || !generatedMaze) {

        statusBar()->showMessage(
            QStringLiteral("Generation failed: %1").arg(QString::fromStdString(result.message)),
            8000);

        return;
    }

    // 8. Display generated maze
    mazeView_->setMaze(*generatedMaze);
    gameController_.loadMaze(*generatedMaze);
    if (currentMode_ == Mode::Game) {
        mazeView_->setPlayerPosition(gameController_.state().pos);
        updateGameStatus();
    }
    // 9. Calculate generation time
    const double elapsedMs = result.metrics.elapsedNs / 1000000.0;

    // 10. Update status bar
    statusBar()->showMessage(
        QStringLiteral("Generated: %1 | Size: %2 x %3 | Seed: %4 | Time: %5 ms")
            .arg(QString::fromLatin1(mazelab::toString(config.algorithm)))
            .arg(generatedMaze->rows())
            .arg(generatedMaze->cols())
            .arg(config.seed)
            .arg(elapsedMs, 0, 'f', 3),
        10000);
}
void MainWindow::enterGameMode() {
    cancelHint(true);
    if (searchThread_) {
        statusBar()->showMessage("Please wait for search to finish.", 3000);
        return;
    }
    const auto maze = mazeView_->mazeSnapshot();
    if (!maze) {
        statusBar()->showMessage("Please load a maze first.", 3000);
        return;
    }
    currentMode_ = Mode::Game;
    playback_->reset();
    mazeView_->clearSearch();
    gameController_.loadMaze(*maze);
    mazeView_->setPlayerPosition(gameController_.state().pos);
    ui->algorithmPanel->hide();
    updateGameStatus();
    setFocus();
    statusBar()->showMessage("Game Mode: Use WASD or arrow keys to move.");
}
void MainWindow::enterLabMode() {
    cancelHint(true);
    currentMode_ = Mode::Lab;
    mazeView_->clearPlayer();
    ui->algorithmPanel->show();
    statusBar()->showMessage("Lab Mode activated.", 3000);
    setFocus();
}
void MainWindow::restartGame() {
    cancelHint(true);
    if (currentMode_ != Mode::Game) {
        statusBar()->showMessage("Please enter Game Mode first.", 3000);
        return;
    }
    gameController_.reset();
    winAnnounced_ = false;
    mazeView_->clearSearch();
    mazeView_->setPlayerPosition(gameController_.state().pos);
    updateGameStatus();
    setFocus();
    statusBar()->showMessage("Game restarted.", 3000);
}
void MainWindow::updateGameStatus() {
    ui->stepsLabel->setText(QString("Steps: %1").arg(gameController_.steps()));
    ui->costLabel->setText(QString("Total Cost: %1").arg(gameController_.totalCost()));
    // Count collected keys
    std::uint32_t mask = gameController_.state().keysMask;
    std::size_t keyCount = 0;
    while (mask != 0) {
        keyCount += mask & 1u;
        mask >>= 1;
    }
    QStringList keyIds, switchIds;
    for (int id = 0; id < 4; ++id) {
        if (gameController_.state().keysMask & (1u << id)) keyIds << QString::number(id);
        if (gameController_.state().switchesMask & (1u << id)) switchIds << QString::number(id);
    }
    const auto maze = gameController_.mazeSnapshot();
    QStringList availableKeys, availableSwitches;
    int portals = 0;
    if (maze) for (const auto& element : maze->specials()) {
        if (element.kind == mazelab::SpecialKind::Key) availableKeys << QString::number(element.id);
        if (element.kind == mazelab::SpecialKind::Switch) availableSwitches << QString::number(element.id);
        if (element.kind == mazelab::SpecialKind::Portal) ++portals;
    }
    ui->keysLabel->setText(QStringLiteral("Keys: %1 | Collected: %2")
        .arg(keyCount)
        .arg(keyIds.isEmpty() ? QStringLiteral("none") : keyIds.join(", ")));
    mazeView_->setCollectedKeysMask(gameController_.state().keysMask);
    mazeView_->setSwitchesMask(gameController_.state().switchesMask);
    ui->switchesLabel->setText(switchIds.isEmpty() ? QStringLiteral("Switches: none") : QStringLiteral("Switches ON: %1").arg(switchIds.join(", ")));
    if (availableSwitches.isEmpty()) ui->switchesLabel->setText(QStringLiteral("Switches: none"));
    ui->portalsLabel->setText(QStringLiteral("Portal  ·  %1").arg(portals / 2));
    ui->groupBoxplayerStatusGroupBox->setTitle(
        gameController_.won() ? QStringLiteral("PLAYER STATUS · WON")
                              : QStringLiteral("PLAYER STATUS · PLAYING"));
}
void MainWindow::handleGameMove(mazelab::Direction direction) {
    if (currentMode_ != Mode::Game) {
        return;
    }
    cancelHint(false);
    const auto result = gameController_.move(direction);
    if (!result) {
        statusBar()->showMessage("Movement blocked!", 1000);
        return;
    }
    mazeView_->setPlayerPosition(gameController_.state().pos);
    updateGameStatus();
    const auto special = gameController_.specialAt(result->entered);
    QString feedback = QStringLiteral("Moved.");
    if (special) {
        switch (special->kind) {
        case mazelab::SpecialKind::Key: feedback = QStringLiteral("Collected key %1.").arg(special->id); break;
        case mazelab::SpecialKind::Door: feedback = QStringLiteral("Passed door %1.").arg(special->id); break;
        case mazelab::SpecialKind::Gate: feedback = QStringLiteral("Passed gate %1.").arg(special->id); break;
        case mazelab::SpecialKind::Switch: feedback = QStringLiteral("Switch %1 %2.").arg(special->id).arg((result->after.switchesMask & (1u << special->id)) ? "ON" : "OFF"); break;
        case mazelab::SpecialKind::Portal: feedback = QStringLiteral("Portal: (%1,%2) → (%3,%4).").arg(result->entered.row).arg(result->entered.col).arg(result->after.pos.row).arg(result->after.pos.col); break;
        case mazelab::SpecialKind::Trap: feedback = QStringLiteral("Trap: +%1 cost.").arg(special->penalty); break;
        }
    }
    if (result->teleported) feedback = QStringLiteral("Portal: (%1,%2) → (%3,%4).").arg(result->entered.row).arg(result->entered.col).arg(result->after.pos.row).arg(result->after.pos.col);
    statusBar()->showMessage(feedback, 3500);
    if (gameController_.won() && !winAnnounced_) {
        winAnnounced_ = true;
        statusBar()->showMessage(QStringLiteral("Victory! Steps: %1 | Total cost: %2").arg(gameController_.steps()).arg(gameController_.totalCost()), 10000);
    }
}
void MainWindow::cancelHint(bool wait) {
    ++hintTaskId_;
    if (hintControl_) hintControl_->cancel();
    if (hintThread_ && wait) {
        hintThread_->wait();
        hintThread_->deleteLater();
        hintThread_ = nullptr;
        delete hintControl_;
        hintControl_ = nullptr;
    }
}
void MainWindow::requestHint() {
    if (currentMode_ != Mode::Game || !gameController_.hasMaze()) {
        statusBar()->showMessage(QStringLiteral("Enter Game Mode to request a hint."), 3000);
        return;
    }
    cancelHint(true);
    const auto maze = gameController_.mazeSnapshot();
    if (!maze) return;
    hintState_ = gameController_.state();
    auto controllerSnapshot = gameController_;
    hintControl_ = new mazelab::RunControl;
    const auto task = ++hintTaskId_;
    auto* control = hintControl_;
    hintResult_ = {};
    hintThread_ = QThread::create([this, snapshot = std::move(controllerSnapshot), control]() mutable {
        hintResult_ = snapshot.hint(*control);
    });
    hintThread_->setProperty("hintTaskId", QVariant::fromValue<qulonglong>(task));
    connect(hintThread_, &QThread::finished, this, &MainWindow::finishHint);
    statusBar()->showMessage(QStringLiteral("Searching for a hint…"));
    hintThread_->start();
}
void MainWindow::finishHint() {
    auto* completed = hintThread_;
    const auto task = completed ? completed->property("hintTaskId").toULongLong() : 0;
    if (completed) { completed->deleteLater(); hintThread_ = nullptr; }
    if (hintControl_) { delete hintControl_; hintControl_ = nullptr; }
    if (task != hintTaskId_ || currentMode_ != Mode::Game || hintState_ != gameController_.state()) return;
    if (hintResult_.status != mazelab::SearchStatus::Success || !hintResult_.move) {
        QString message = QString::fromStdString(hintResult_.message);
        if (message.isEmpty()) message = QString::fromLatin1(mazelab::toString(hintResult_.status));
        statusBar()->showMessage(QStringLiteral("Hint unavailable: %1").arg(message), 5000);
        return;
    }
    const auto& move = *hintResult_.move;
    QString direction;
    if (move.entered.row < move.from.pos.row) direction = QStringLiteral("Up");
    else if (move.entered.row > move.from.pos.row) direction = QStringLiteral("Down");
    else if (move.entered.col < move.from.pos.col) direction = QStringLiteral("Left");
    else direction = QStringLiteral("Right");
    QString message = QStringLiteral("Hint: %1").arg(direction);
    if (move.teleported) message += QStringLiteral("; portal to (%1,%2)").arg(move.after.pos.row).arg(move.after.pos.col);
    statusBar()->showMessage(message, 5000);
}
void MainWindow::keyPressEvent(QKeyEvent* event) {
    if (currentMode_ != Mode::Game) {
        QMainWindow::keyPressEvent(event);
        return;
    }
    switch (event->key()) {
    case Qt::Key_W:
    case Qt::Key_Up:
        handleGameMove(mazelab::Direction::Up);
        break;
    case Qt::Key_S:
    case Qt::Key_Down:
        handleGameMove(mazelab::Direction::Down);
        break;
    case Qt::Key_A:
    case Qt::Key_Left:
        handleGameMove(mazelab::Direction::Left);
        break;
    case Qt::Key_D:
    case Qt::Key_Right:
        handleGameMove(mazelab::Direction::Right);
        break;
    default:
        QMainWindow::keyPressEvent(event);
        return;
    }
    event->accept();
}
