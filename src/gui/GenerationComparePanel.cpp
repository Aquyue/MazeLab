#include "GenerationComparePanel.h"
#include "ui_GenerationComparePanel.h"
#include "gui/MazeView.h"
#include "generation/GenerationService.h"
#include <QCloseEvent>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QSpinBox>
#include <QThread>
#include <QVBoxLayout>
#include <limits>
#include <QSizePolicy>

GenerationComparePanel::GenerationComparePanel(QWidget* parent)
    : QDialog(parent), ui(new Ui::GenerationComparePanel) {
    ui->setupUi(this);
    auto* kl = ui->kruskalMazeHost->layout();
    if (!kl) {
        kl = new QVBoxLayout(ui->kruskalMazeHost);
    }
    auto* pl = ui->primMazeHost->layout();
    if (!pl) {
        pl = new QVBoxLayout(ui->primMazeHost);
    }
    // 无论布局是原有的还是新建的，都统一设置
    kl->setContentsMargins(0, 0, 0, 0);
    kl->setSpacing(0);
    pl->setContentsMargins(0, 0, 0, 0);
    pl->setSpacing(0);
    ui->kruskalMazeHost->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->primMazeHost->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    kruskalView_ = new MazeView(ui->kruskalMazeHost);
    primView_ = new MazeView(ui->primMazeHost);
    kl->addWidget(kruskalView_);
    pl->addWidget(primView_);
    connect(ui->compareButton, &QPushButton::clicked, this, &GenerationComparePanel::startComparison);
}

GenerationComparePanel::~GenerationComparePanel() {
    if (control_) control_->cancel();
    if (worker_) { worker_->wait(); }
    delete ui;
}

void GenerationComparePanel::startComparison() {
    if (worker_) return;
    bool seedOk = false;
    const auto seedValue = ui->seedLineEdit->text().trimmed().toULongLong(&seedOk);
    if (!seedOk || seedValue > std::numeric_limits<std::uint32_t>::max()) {
        ui->comparisonSummaryLabel->setText(tr("Seed must be an unsigned 32-bit integer.")); return;
    }
    mazelab::GenerateConfig config;
    config.seed = static_cast<std::uint32_t>(seedValue);
    config.rows = ui->rowsSpinBox->value(); config.cols = ui->colsSpinBox->value();
    config.comparisonMode = ui->comparisonModeComboBox->currentIndex() == 1
        ? mazelab::ComparisonMode::SharedWeights : mazelab::ComparisonMode::Effect;
    control_ = std::make_shared<mazelab::RunControl>();
    const auto control = control_;
    worker_ = QThread::create([this, config, control] {
        result_ = mazelab::GenerationService::compare(config, *control);
    });
    ui->compareButton->setEnabled(false);
    ui->comparisonSummaryLabel->setText(tr("Generating comparison…"));
    connect(worker_, &QThread::finished, this, &GenerationComparePanel::finishComparison);
    worker_->start();
}

void GenerationComparePanel::finishComparison() {
    if (worker_) { worker_->deleteLater(); worker_ = nullptr; }
    ui->compareButton->setEnabled(true);
    if (!result_) { ui->comparisonSummaryLabel->setText(tr("Comparison failed.")); return; }
    showComparison(*result_);
    control_.reset();
}

void GenerationComparePanel::showComparison(const mazelab::GenerationComparison& c) {
    auto metrics = [](const mazelab::GenerateResult& r) {
        if (r.status != mazelab::GenerationStatus::Success || !r.maze)
            return QString::fromStdString(mazelab::toString(r.status)) + QStringLiteral(": ") + QString::fromStdString(r.message);
        const auto& m = r.metrics;
        return QStringLiteral("Generation Time: %1 ms\nAccepted Edges: %2\nFind Count / Unite Count: %3 / %4\nHeap Push / Heap Pop: %5 / %6\nDead-End Ratio: %7%\nBase Distance: %8")
            .arg(m.elapsedNs / 1e6, 0, 'f', 3).arg(m.acceptedEdges).arg(m.findCount).arg(m.uniteCount)
            .arg(m.heapPushCount).arg(m.heapPopCount).arg(m.deadEndRatio * 100.0, 0, 'f', 2).arg(m.baseDistance);
    };
    if (c.kruskal.maze) kruskalView_->setMaze(*c.kruskal.maze);
    if (c.prim.maze) primView_->setMaze(*c.prim.maze);
    ui->kruskalMetricsLabel->setText(metrics(c.kruskal)); ui->primMetricsLabel->setText(metrics(c.prim));
    const QString mode = c.mode == mazelab::ComparisonMode::SharedWeights ? QStringLiteral("SharedWeights") : QStringLiteral("Effect");
    ui->comparisonSummaryLabel->setText(QStringLiteral("Mode: %1 | Seed: %2 | Identical Walls: %3 | Same Dead-End Ratio: %4")
        .arg(mode).arg(c.seed).arg(c.identicalWalls ? tr("Yes") : tr("No"))
        .arg(c.sameDeadEndRatio ? tr("Yes") : tr("No")));
}

void GenerationComparePanel::closeEvent(QCloseEvent* event) {
    if (control_) control_->cancel();
    QDialog::closeEvent(event);
}
