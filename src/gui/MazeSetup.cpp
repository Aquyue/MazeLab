#include "gui/MazeSetup.h"
#include "common/MazeIO.h"
#include "gui/GenerationPreviewWidget.h"
#include "gui/MazeView.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFile>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QSpinBox>
#include <QStackedWidget>
#include <QThread>
#include <limits>

using namespace mazelab;
namespace {
QPixmap mazeThumbnail(bool stacked) {
    QFile file(":/maze_data/demo_perfect.maze.json");
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto sample = MazeIO::parse(file.readAll().toStdString(), "setup thumbnail");
    if (!sample || !sample.maze)
        return {};
    MazeView view;
    view.resize(300, 300);
    view.setMaze(*sample.maze);
    QPixmap floor(view.size());
    view.render(&floor);
    QPixmap image(188, 154);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    if (!stacked) {
        painter.drawPixmap(QRect(20, 3, 148, 148), floor);
        return image;
    }
    for (int layer = 3; layer >= 0; --layer) {
        painter.save();
        painter.translate(50, layer * 31 + 4);
        painter.shear(-0.55, 0.02);
        painter.drawPixmap(QRect(0, 0, 128, 56), floor);
        painter.restore();
        if (layer != 3) {
            painter.fillRect(116, layer * 31 + 43, 12, 19, QColor("#84623d"));
            for (int step = 0; step < 4; ++step)
                painter.fillRect(116, layer * 31 + 44 + step * 4, 12, 2, QColor("#e5bd6f"));
        }
    }
    return image;
}
QPushButton* mapCard(const QString& name, const QString& description, bool stacked) {
    auto* card = new QPushButton;
    card->setObjectName(stacked ? "select3DMaze" : "select2DMaze");
    card->setProperty("mapCard", true);
    card->setCheckable(true);
    card->setAccessibleName(name + ", " + description);
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(24, 12, 24, 12);
    auto* title = new QLabel(name);
    title->setProperty("role", "title");
    auto* subtitle = new QLabel(description);
    auto* thumbnail = new QLabel;
    thumbnail->setPixmap(mazeThumbnail(stacked));
    thumbnail->setAlignment(Qt::AlignCenter);
    for (auto* child : {title, subtitle, thumbnail}) {
        child->setAttribute(Qt::WA_TransparentForMouseEvents);
        layout->addWidget(child);
    }
    return card;
}
} // namespace

MazeSetup::MazeSetup(QWidget* parent) : QWidget(parent) {
    setObjectName("mazeSetup");
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    pages_ = new QStackedWidget;
    outer->addWidget(pages_);

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    pages_->addWidget(scroll);
    auto* center = new QWidget;
    center->setObjectName("setupCanvas");
    auto* centered = new QVBoxLayout(center);
    centered->setContentsMargins(12, 6, 12, 6);
    centered->addStretch();
    scroll->setWidget(center);
    auto* frame = new QFrame;
    form_ = frame;
    form_->setProperty("panel", true);
    form_->setMaximumWidth(950);
    form_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* lane = new QHBoxLayout;
    lane->addStretch(1);
    lane->addWidget(form_, 5);
    lane->addStretch(1);
    centered->addLayout(lane);
    centered->addStretch();
    auto* form = new QVBoxLayout(form_);
    form->setContentsMargins(24, 14, 24, 18);
    form->setSpacing(12);
    auto* title = new QLabel("MAZE SETUP");
    title->setProperty("role", "pageTitle");
    title->setAlignment(Qt::AlignCenter);
    form->addWidget(title);
    auto* cards = new QHBoxLayout;
    type2D_ = mapCard("2D Maze", "Single-floor maze", false);
    type3D_ = mapCard("3D Maze", "Four-floor maze", true);
    auto* types = new QButtonGroup(this);
    types->addButton(type2D_);
    types->addButton(type3D_);
    type2D_->setChecked(true);
    cards->addWidget(type2D_, 1);
    cards->addWidget(type3D_, 1);
    form->addLayout(cards);

    auto* params = new QGridLayout;
    params->setVerticalSpacing(8);
    params->setRowMinimumHeight(0, 42);
    params->setRowMinimumHeight(1, 42);
    params->setColumnStretch(1, 1);
    params->setColumnStretch(3, 1);
    rows_ = new QSpinBox;
    cols_ = new QSpinBox;
    rows_->setObjectName("setupRows");
    cols_->setObjectName("setupColumns");
    for (auto* size : {rows_, cols_}) {
        size->setRange(1, 60);
        size->setValue(20);
    }
    generator_ = new QComboBox;
    generator_->setObjectName("setupGenerator");
    generator_->addItems({"Kruskal", "Prim"});
    seed_ = new QLineEdit;
    seed_->setObjectName("setupSeed");
    seed_->setPlaceholderText("Leave blank for a random seed");
    auto* random = new QPushButton("Random");
    random->setObjectName("setupRandom");
    random->setToolTip("Clear the seed to generate a new random seed.");
    connect(random, &QPushButton::clicked, seed_, &QLineEdit::clear);
    params->addWidget(new QLabel("Rows"), 0, 0);
    params->addWidget(rows_, 0, 1);
    params->addWidget(new QLabel("Columns"), 0, 2);
    params->addWidget(cols_, 0, 3, 1, 2);
    params->addWidget(new QLabel("Generator"), 1, 0);
    params->addWidget(generator_, 1, 1);
    params->addWidget(new QLabel("Seed"), 1, 2);
    params->addWidget(seed_, 1, 3);
    params->addWidget(random, 1, 4);
    form->addLayout(params);
    auto* options = new QHBoxLayout;
    mechanics_ = new QCheckBox("Include Special Elements");
    mechanics_->setObjectName("setupMechanics");
    options->addWidget(mechanics_);
    options->addStretch();
    details_ = new QLabel;
    details_->setMinimumWidth(190);
    details_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    options->addWidget(details_);
    form->addLayout(options);

    status_ = new QLabel;
    status_->setObjectName("setupStatus");
    status_->setWordWrap(true);
    form->addWidget(status_);
    auto* actions = new QHBoxLayout;
    cancel_ = new QPushButton("Cancel");
    cancel_->setObjectName("cancelSetup");
    generate_ = new QPushButton("Generate Maze");
    generate_->setObjectName("generateSetupMaze");
    generate_->setProperty("primary", true);
    actions->addWidget(cancel_);
    actions->addWidget(generate_, 1);
    form->addLayout(actions);

    previewPage_ = new QWidget;
    auto* previewLayout = new QVBoxLayout(previewPage_);
    previewLayout->setContentsMargins(0, 0, 0, 0);
    preview_ = new GenerationPreviewWidget;
    auto* back = new QPushButton("Back to Setup");
    back->setObjectName("backToSetup");
    auto* use = new QPushButton("Use This Maze");
    use->setObjectName("useSetupMaze");
    use->setProperty("primary", true);
    preview_->setFooterActions(back, use);
    previewLayout->addWidget(preview_);
    pages_->addWidget(previewPage_);
    connect(back, &QPushButton::clicked, this, &MazeSetup::showForm);
    connect(use, &QPushButton::clicked, this, &MazeSetup::finish);
    connect(type3D_, &QPushButton::toggled, this, &MazeSetup::updateDimensions);
    connect(generate_, &QPushButton::clicked, this, &MazeSetup::generate);
    connect(cancel_, &QPushButton::clicked, this, [this] {
        if (control_) {
            abandon_ = true;
            control_->cancel();
            cancel_->setEnabled(false);
            status_->setText("Cancelling…");
        } else if (canCancel_) {
            dismiss();
        }
    });
    updateDimensions();
    open(false);
}

MazeSetup::~MazeSetup() {
    if (control_)
        control_->cancel();
    if (worker_) {
        disconnect(worker_, nullptr, this, nullptr);
        worker_->wait();
        delete worker_;
    }
}

void MazeSetup::open(bool canCancel) {
    canCancel_ = canCancel;
    openedWith_ = {type3D_->isChecked(), mechanics_->isChecked(), rows_->value(), cols_->value(),
                   generator_->currentIndex(), seed_->text()};
    showForm();
}

void MazeSetup::dismiss() {
    if (openedWith_.layered)
        type3D_->setChecked(true);
    else
        type2D_->setChecked(true);
    rows_->setValue(openedWith_.rows);
    cols_->setValue(openedWith_.cols);
    generator_->setCurrentIndex(openedWith_.generator);
    seed_->setText(openedWith_.seed);
    mechanics_->setChecked(openedWith_.mechanics);
    showForm();
    emit dismissed();
}

void MazeSetup::showForm() {
    preview_->invalidate();
    ready_.reset();
    pages_->setCurrentIndex(0);
    status_->clear();
    status_->hide();
    setBusy(false);
}

void MazeSetup::updateDimensions() {
    const bool layered = type3D_->isChecked();
    rows_->setMaximum(layered ? 30 : 60);
    cols_->setMaximum(layered ? 30 : 60);
    details_->setText(layered ? "Size per floor · 4 Floors" : "1 Floor");
}

void MazeSetup::setBusy(bool busy) {
    for (auto* field : {static_cast<QWidget*>(type2D_), static_cast<QWidget*>(type3D_),
                        static_cast<QWidget*>(rows_), static_cast<QWidget*>(cols_),
                        static_cast<QWidget*>(generator_), static_cast<QWidget*>(seed_),
                        static_cast<QWidget*>(mechanics_), static_cast<QWidget*>(generate_)})
        field->setEnabled(!busy);
    form_->findChild<QPushButton*>("setupRandom")->setEnabled(!busy);
    cancel_->setEnabled(true);
    cancel_->setVisible(busy || canCancel_);
}

void MazeSetup::generate() {
    if (worker_)
        return;
    const auto input = seed_->text().trimmed();
    bool valid = false;
    const auto number = input.toULongLong(&valid);
    status_->show();
    if (!input.isEmpty() && (!valid || number > std::numeric_limits<std::uint32_t>::max())) {
        status_->setText("Seed must be an unsigned 32-bit integer.");
        seed_->setFocus();
        return;
    }
    WorkflowConfig config;
    config.generation.rows = rows_->value();
    config.generation.cols = cols_->value();
    config.generation.seed = input.isEmpty() ? QRandomGenerator::global()->generate() : static_cast<std::uint32_t>(number);
    config.generation.algorithm = static_cast<GenerateAlgorithm>(generator_->currentIndex());
    config.generation.difficulty = Difficulty::Custom;
    config.mechanics.enabled = mechanics_->isChecked();
    const bool layered = type3D_->isChecked();
    if (!layered)
        config.generation.comparisonMode = ComparisonMode::SharedWeights;
    const int side = generator_->currentIndex();
    abandon_ = false;
    setBusy(true);
    status_->setText(layered ? "Generating four floors…" : "Generating maze and preview…");
    auto batch = std::make_shared<GenerationPreview>();
    batch->input = config.generation;
    auto result = std::make_shared<WorkflowResult>();
    control_ = std::make_shared<RunControl>();
    auto* thread = QThread::create([batch, result, config, layered, side, control = control_] {
        if (layered) {
            *result = MazeWorkflow::generateFourFloors(config, *control);
        } else {
            auto& track = batch->tracks[side];
            *result = MazeWorkflow::generate(config, *control,
                                             [&track](const StepEvent& e) { track.events.push_back(e); });
            track.result = std::move(result->base);
        }
    });
    worker_ = thread;
    connect(thread, &QThread::finished, this, [this, thread, batch, result, layered, side] {
        worker_ = nullptr;
        thread->deleteLater();
        control_.reset();
        setBusy(false);
        if (abandon_) {
            if (canCancel_) {
                dismiss();
            } else {
                status_->setText("Generation cancelled.");
            }
            return;
        }
        if (result->status != GenerationStatus::Success || !result->maze) {
            status_->setText("Generation failed. " + QString::fromStdString(result->message));
            return;
        }
        ready_ = std::move(result->maze);
        if (layered) {
            finish();
        } else {
            preview_->setSingleTrack(side);
            preview_->load(batch);
            preview_->skipToEnd();
            pages_->setCurrentWidget(previewPage_);
        }
    });
    thread->start();
}

void MazeSetup::finish() {
    if (!ready_)
        return;
    auto maze = std::move(*ready_);
    ready_.reset();
    preview_->invalidate();
    emit accepted(maze);
}
