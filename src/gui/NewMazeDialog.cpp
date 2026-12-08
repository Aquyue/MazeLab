#include "gui/NewMazeDialog.h"
#include "gui/GenerationPreviewWidget.h"
#include "gui/GenerationFlowLayout.h"
#include "gui/GameTheme.h"
#include "generation/GenerationService.h"
#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QToolButton>
#include <QRandomGenerator>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QSignalBlocker>
#include <QScreen>
#include <QFrame>
#include <QResizeEvent>
#include <QPainter>
#include <QThread>
#include <QTimer>
#include <limits>
using namespace mazelab;
namespace {
class SettingsButton final : public QToolButton {
  public:
    using QToolButton::QToolButton;
    void paintEvent(QPaintEvent* e) override {
        QToolButton::paintEvent(e);
        QPainter p(this);
        p.setPen(QPen(QColor("#d4bb80"), 1.2));
        const int x = width() - 13, y = height() / 2;
        p.drawLine(x - 3, y - 2, x, y + 1);
        p.drawLine(x, y + 1, x + 3, y - 2);
    }
};
} // namespace
NewMazeDialog::NewMazeDialog(QWidget* parent, bool comparisonOnly, RunLimits limits, bool embedded)
    : QDialog(parent), limits_(limits), embedded_(embedded) {
    if (embedded_)
        setWindowFlags(Qt::Widget);
    setObjectName("newMazeDialog");
    setWindowTitle(comparisonOnly ? "MazeLab | Generation Comparison"
                                  : "MazeLab | New Maze / Generation");
    GameTheme::apply(this);
    setStyleSheet(styleSheet() + QString::fromUtf8(R"QSS(
QLabel[role="generationAlgorithm"] { font-family:"%1"; color:#EBC66F; font-size:20pt; font-weight:600; }
QLabel[role="generationModule"] { font-family:"%1"; color:#9AA8B8; font-size:12pt; }
QPushButton, QToolButton { padding:7px 11px; min-height:26px; font-size:12pt; }
QPushButton[quiet="true"], QToolButton[quiet="true"] { background:transparent; border:1px solid transparent; color:#c6ccd4; }
QPushButton[quiet="true"]:hover, QToolButton[quiet="true"]:hover { color:#e5c16e; border-color:#665b44; }
QPushButton#cancelGenerationButton { background:transparent; border-color:#665b44; }
QRadioButton { spacing:0; background:transparent; }
QRadioButton::indicator { width:17px; height:17px; border-radius:9px; border:1px solid #7d704e; background:transparent; }
QRadioButton::indicator:checked { background:#e5c16e; border:1px solid #b49b60; }
QComboBox, QLineEdit, QSpinBox { padding:6px 8px; min-height:28px; font-size:12pt; }
QFrame#mazeSettingsPanel { background:#202731; border:1px solid #83714b; border-radius:5px; }
QPlainTextEdit { background:#1b232d; color:#D5D9E2; border:1px solid #414c59; font-family:"Segoe UI"; font-size:12pt; }
)QSS")
                                     .arg(GameTheme::pixelFontFamily()));
    if (!embedded_) {
        setMinimumSize(760, 540);
        const auto area = screen()->availableGeometry();
        resize(std::min(1440, area.width() - 48), std::min(900, area.height() - 70));
    }
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);
    auto* title = new QLabel(comparisonOnly ? "MAZELAB  |  GENERATION" : "MAZELAB  |  NEW MAZE");
    title->setProperty("role", "logo");
    title->setObjectName("generationPageTitle");
    root->addWidget(title);
    auto* separator = new QFrame;
    separator->setFrameShape(QFrame::HLine);
    separator->setStyleSheet("color:#414c59;");
    root->addWidget(separator);
    title->setVisible(!embedded_);
    separator->setVisible(!embedded_);
    // The full settings remain the SAME production controls, now in a small popup.
    settingsPanel_ = new QFrame(this, Qt::Popup);
    settingsPanel_->setObjectName("mazeSettingsPanel");
    settingsPanel_->setFixedWidth(350);
    auto* settingsRoot = new QVBoxLayout(settingsPanel_);
    settingsRoot->setContentsMargins(18, 14, 18, 16);
    settingsRoot->setSpacing(12);
    auto* settingsTitle = new QLabel("MAZE SETTINGS");
    settingsTitle->setProperty("role", "title");
    settingsRoot->addWidget(settingsTitle);
    auto* form = new QFormLayout;
    form->setSpacing(9);
    difficulty_ = new QComboBox;
    difficulty_->setObjectName("difficultyComboBox");
    difficulty_->addItems({"Easy", "Normal", "Hard", "Custom"});
    difficulty_->setCurrentIndex(comparisonOnly ? 3 : 1);
    rows_ = new QSpinBox;
    cols_ = new QSpinBox;
    rows_->setObjectName("rowsSpinBox");
    cols_->setObjectName("colsSpinBox");
    rows_->setRange(1, 60);
    cols_->setRange(1, 60);
    rows_->setValue(20);
    cols_->setValue(20);
    seed_ = new QLineEdit;
    seed_->setObjectName("seedLineEdit");
    seed_->setPlaceholderText("Blank = random seed");
    form->addRow("Difficulty", difficulty_);
    form->addRow("Rows", rows_);
    form->addRow("Columns", cols_);
    form->addRow("Seed", seed_);
    mechanics_ = new QCheckBox("Include Special Elements");
    mechanics_->setObjectName("mechanicsCheckBox");
    mechanics_->setToolTip("This page previews Base Maze Generation. Existing mechanisms are added "
                           "and fully validated on Use, without changing base walls.");
    form->addRow(mechanics_);
    if (comparisonOnly)
        mechanics_->hide();
    comparison_ = new QComboBox;
    comparison_->setObjectName("comparisonModeComboBox");
    comparison_->addItems({"Different Seeds", "Same Weights"});
    comparison_->setToolTip("Different Seeds uses the existing algorithm-derived inputs. Shape "
                            "differences also reflect these random inputs. Same Weights uses "
                            "identical unique edge weights and yields identical final base walls.");
    form->addRow("Compare Inputs", comparison_);
    settingsRoot->addLayout(form);
    auto* note = new QLabel("Changes apply automatically.");
    note->setProperty("role", "muted");
    settingsRoot->addWidget(note);
    auto* settingsDone = new QPushButton("Done");
    settingsDone->setObjectName("generationSettingsDoneButton");
    settingsRoot->addWidget(settingsDone, 0, Qt::AlignRight);
    connect(settingsDone, &QPushButton::clicked, settingsPanel_, &QWidget::hide);
    settingsPanel_->hide();
    auto* bar = new QWidget;
    bar->setObjectName("generationParameterBar");
    auto* tools = new GenerationFlowLayout(bar);
    tools->setSpacing(12);
    summary_ = new QLabel;
    summary_->setObjectName("generationConfigSummary");
    tools->addWidget(summary_);
    auto divider = [&] {
        auto* label = new QLabel("|");
        label->setStyleSheet("color:#b69b60; padding:0 4px;");
        tools->addWidget(label);
    };
    divider();
    seedSummary_ = new QLabel;
    seedSummary_->setObjectName("generationSeedSummary");
    tools->addWidget(seedSummary_);
    divider();
    settingsButton_ = new SettingsButton;
    settingsButton_->setText("Settings    ");
    settingsButton_->setObjectName("generationSettingsButton");
    tools->addWidget(settingsButton_);
    auto* random = new QPushButton("Random");
    random->setObjectName("randomSeedButton");
    tools->addWidget(random);
    divider();
    inputModeButton_ = new QToolButton;
    inputModeButton_->setProperty("quiet", true);
    inputModeButton_->setObjectName("generationInputModeButton");
    tools->addWidget(inputModeButton_);
    root->addWidget(bar);
    if (embedded_) {
        for (auto* widget : {static_cast<QWidget*>(settingsButton_), static_cast<QWidget*>(random),
                            static_cast<QWidget*>(inputModeButton_), static_cast<QWidget*>(summary_),
                            static_cast<QWidget*>(seedSummary_)})
            widget->hide();
        for (auto* label : bar->findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly))
            label->hide();
        for (auto* field : {static_cast<QWidget*>(rows_), static_cast<QWidget*>(cols_),
                           static_cast<QWidget*>(seed_), static_cast<QWidget*>(comparison_)}) {
            auto* caption = form->labelForField(field);
            form->removeWidget(caption);
            form->removeWidget(field);
            tools->addWidget(caption);
            field->setMaximumWidth(field == comparison_ ? 210 : 120);
            tools->addWidget(field);
        }
        auto* regenerate = new QPushButton("Generate");
        regenerate->setProperty("primary", true);
        tools->addWidget(regenerate);
        connect(regenerate, &QPushButton::clicked, this, [this] {
            invalidate();
            debounce_->stop();
            prepare();
        });
    }
    status_ = new QLabel;
    status_->setObjectName("comparisonSummaryLabel");
    status_->setProperty("role", "muted");
    status_->setWordWrap(true);
    root->addWidget(status_);
    status_->hide();
    preview_ = new GenerationPreviewWidget;
    root->addWidget(preview_, 1);
    auto* cancel = new QPushButton(comparisonOnly ? "Close" : "Cancel");
    cancel->setObjectName("cancelGenerationButton");
    use_ = new QPushButton("Use Kruskal");
    use_->setObjectName("confirmGenerateButton");
    use_->setProperty("primary", true);
    use_->setEnabled(false);
    preview_->setFooterActions(cancel, use_);
    if (comparisonOnly)
        use_->hide();
    if (embedded_) {
        cancel->hide();
        preview_->enableAdoption([this](int side) {
            if (!previewReady())
                return;
            auto config = batch_->input;
            config.algorithm = side ? GenerateAlgorithm::Prim : GenerateAlgorithm::Kruskal;
            emit mazeChosen(config, includeMechanics(), batch_->tracks[side].result);
        });
    }
    debounce_ = new QTimer(this);
    debounce_->setSingleShot(true);
    debounce_->setInterval(300);
    connect(debounce_, &QTimer::timeout, this, [this] { prepare(); });
    preview_->selectionChanged = [this](int) { refreshUse(); };
    connect(settingsButton_, &QToolButton::clicked, this, [this] { showSettings(); });
    connect(inputModeButton_, &QToolButton::clicked, this, [this] {
        showSettings();
        comparison_->setFocus();
    });
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(use_, &QPushButton::clicked, this, [this] { validateAndAccept(); });
    connect(difficulty_, &QComboBox::currentIndexChanged, this, [this] {
        syncPreset();
        invalidate();
    });
    connect(rows_, &QSpinBox::valueChanged, this, [this] { invalidate(); });
    connect(cols_, &QSpinBox::valueChanged, this, [this] { invalidate(); });
    connect(seed_, &QLineEdit::textChanged, this, [this] { invalidate(); });
    connect(comparison_, &QComboBox::currentIndexChanged, this, [this] { invalidate(); });
    connect(random, &QPushButton::clicked, this,
            [this] { seed_->setText(QString::number(QRandomGenerator::global()->generate())); });
    connect(mechanics_, &QCheckBox::toggled, this, [this] { updateSummary(); });
    syncPreset();
    invalidate();
}
void NewMazeDialog::configureComparison(const Maze& maze) {
    const QSignalBlocker rowsBlock(rows_), colsBlock(cols_), seedBlock(seed_), mechanicsBlock(mechanics_);
    rows_->setValue(maze.rows());
    cols_->setValue(maze.cols());
    seed_->setText(QString::number(maze.seed));
    mechanics_->setChecked(!maze.specials().empty());
    invalidate();
}

void NewMazeDialog::setAdoptionEnabled(bool enabled) {
    preview_->setAdoptionEnabled(enabled);
}

void NewMazeDialog::suspendPreview() {
    preview_->suspend();
    settingsPanel_->hide();
}

void NewMazeDialog::resizeEvent(QResizeEvent* event) {
    QDialog::resizeEvent(event);
    const int margin = width() < 1000 ? 8 : 12;
    const bool compact = height() < 650;
    layout()->setContentsMargins(margin, compact ? 10 : 18, margin, compact ? 10 : 16);
    layout()->setSpacing(compact ? 7 : 10);
}
void NewMazeDialog::updateSummary() {
    summary_->setText(QString("%1 × %2 · %3")
                          .arg(rows_->value())
                          .arg(cols_->value())
                          .arg(difficulty_->currentText()));
    seedSummary_->setText("Seed " + (seed_->text().trimmed().isEmpty() ? QString("Random")
                                                                       : seed_->text().trimmed()));
    inputModeButton_->setText(comparison_->currentText());
    inputModeButton_->setToolTip(comparison_->toolTip());
    summary_->setToolTip(mechanics_->isChecked()
                             ? "Base Maze Generation; special elements will be added on Use."
                             : "Base Maze Generation; no special elements.");
}
void NewMazeDialog::showSettings() {
    settingsPanel_->adjustSize();
    auto position = settingsButton_->mapToGlobal(QPoint(0, settingsButton_->height() + 6));
    const auto area = settingsButton_->screen()->availableGeometry();
    position.setX(
        std::clamp(position.x(), area.left() + 6, area.right() - settingsPanel_->width() - 6));
    position.setY(
        std::clamp(position.y(), area.top() + 6, area.bottom() - settingsPanel_->height() - 6));
    settingsPanel_->move(position);
    settingsPanel_->show();
    settingsPanel_->raise();
}
NewMazeDialog::~NewMazeDialog() {
    if (cancellation_)
        cancellation_->store(true);
    if (worker_) {
        disconnect(worker_, nullptr, this, nullptr);
        worker_->wait();
        delete worker_;
    }
}
void NewMazeDialog::done(int result) {
    if (embedded_)
        return;
    closing_ = true;
    ++revision_;
    debounce_->stop();
    preview_->pause();
    if (cancellation_)
        cancellation_->store(true);
    settingsPanel_->hide();
    QDialog::done(result);
}
void NewMazeDialog::syncPreset() {
    const auto d = static_cast<Difficulty>(difficulty_->currentIndex());
    QSignalBlocker a(rows_), b(cols_);
    rows_->setEnabled(d == Difficulty::Custom);
    cols_->setEnabled(d == Difficulty::Custom);
    if (d != Difficulty::Custom) {
        const auto c = GenerationService::difficultyPreset(d, 42);
        rows_->setValue(c.rows);
        cols_->setValue(c.cols);
    }
}
GenerateConfig NewMazeDialog::config() const {
    GenerateConfig c;
    c.rows = rows_->value();
    c.cols = cols_->value();
    c.difficulty = static_cast<Difficulty>(difficulty_->currentIndex());
    c.algorithm = preview_->selected() ? GenerateAlgorithm::Prim : GenerateAlgorithm::Kruskal;
    c.comparisonMode =
        comparison_->currentIndex() ? ComparisonMode::SharedWeights : ComparisonMode::Effect;
    c.seed = seed_->text().trimmed().isEmpty() ? resolvedSeed_ : seed_->text().trimmed().toUInt();
    return c;
}
bool NewMazeDialog::includeMechanics() const {
    return mechanics_->isChecked();
}
bool NewMazeDialog::previewReady() const {
    return current_ && batch_ && !closing_;
}
const GenerateResult* NewMazeDialog::selectedResult() const {
    if (!current_ || !batch_)
        return nullptr;
    const auto& r = batch_->tracks[preview_->selected()].result;
    return r.status == GenerationStatus::Success && r.maze ? &r : nullptr;
}
void NewMazeDialog::refreshUse() {
    use_->setText(preview_->selected() ? "Use Prim" : "Use Kruskal");
    use_->setEnabled(!closing_ && selectedResult());
}
void NewMazeDialog::invalidate() {
    if (closing_)
        return;
    ++revision_;
    updateSummary();
    status_->hide();
    current_ = false;
    batch_.reset();
    if (cancellation_)
        cancellation_->store(true);
    preview_->invalidate();
    refreshUse();
    status_->setText("Parameters changed - preparing a new preview...");
    debounce_->start();
}
void NewMazeDialog::prepare() {
    if (closing_ || worker_)
        return;
    const auto text = seed_->text().trimmed();
    bool ok = true;
    auto value = text.toULongLong(&ok);
    if (!text.isEmpty() && (!ok || value > std::numeric_limits<std::uint32_t>::max())) {
        status_->setText("InvalidInput: Seed must be an unsigned 32-bit integer.");
        status_->show();
        return;
    }
    if (text.isEmpty()) {
        resolvedSeed_ = QRandomGenerator::global()->generate();
        QSignalBlocker block(seed_);
        seed_->setText(QString::number(resolvedSeed_));
    } else
        resolvedSeed_ = static_cast<std::uint32_t>(value);
    updateSummary();
    auto batch = std::make_shared<GenerationPreview>();
    batch->input = config();
    const auto revision = revision_;
    const auto limits = limits_;
    cancellation_ = std::make_shared<std::atomic_bool>(false);
    const auto cancel = cancellation_;
    status_->setText("Generating Kruskal and Prim candidates…");
    status_->setVisible(embedded_);
    auto* thread = QThread::create([batch, cancel, limits] {
        for (int side = 0; side < 2; ++side) {
            // Each algorithm starts its own equivalent budget ONCE, sharing cancellation only.
            RunControl control;
            control.cancelFlag = cancel;
            control.limits = limits;
            auto c = batch->input;
            c.algorithm = side ? GenerateAlgorithm::Prim : GenerateAlgorithm::Kruskal;
            auto& track = batch->tracks[side];
            track.result = GenerationService::generateBase(
                c, control, [&](const StepEvent& e) { track.events.push_back(e); });
        }
    });
    worker_ = thread;
    connect(thread, &QThread::finished, this, [this, thread, batch, revision] {
        worker_ = nullptr;
        thread->deleteLater();
        if (closing_)
            return;
        if (revision != revision_) {
            if (!debounce_->isActive())
                debounce_->start(0);
            return;
        }
        batch_ = batch;
        current_ = true;
        preview_->load(batch_);
        refreshUse();
        const auto& a = batch->tracks[0].result;
        const auto& b = batch->tracks[1].result;
        const bool comparable = a.maze && b.maze;
        const bool same = comparable && sameBaseWalls(*a.maze, *b.maze);
        const auto mode = batch->input.comparisonMode == ComparisonMode::SharedWeights
                              ? "Same Weights: identical unique MST; different operation order."
                              : "Different Seeds: algorithm-derived inputs; shape differences also "
                                "reflect the random inputs.";
        status_->setText(QString("%1  Input seed: %2\nIdentical Walls: %3. Select either "
                                 "successful map, or inspect the replay.")
                             .arg(mode)
                             .arg(batch->input.seed)
                             .arg(comparable ? (same ? "Yes" : "No") : "Unavailable"));
        inputModeButton_->setToolTip(status_->text());
        settingsButton_->setToolTip(status_->text());
        status_->setVisible(embedded_);
    });
    thread->start();
}
void NewMazeDialog::validateAndAccept() {
    if (!closing_ && selectedResult())
        accept();
}
