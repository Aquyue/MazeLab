#include "gui/GenerationPreviewWidget.h"
#include "gui/GenerationStructureView.h"
#include "gui/GenerationFlowLayout.h"
#include "gui/GameTheme.h"
#include <QPainter>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QRadioButton>
#include <QButtonGroup>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QComboBox>
#include <QSlider>
#include <QTimer>
#include <QSignalBlocker>
#include <QDialog>
#include <QScreen>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QScrollBar>
#include <QScrollArea>
#include <algorithm>
using namespace mazelab;
namespace {
QString pos(Position p) {
    return QString("(%1,%2)").arg(p.row).arg(p.col);
}
QString edgeText(const EdgePayload& e) {
    return QString("#%1   w%2   %3 -> %4")
        .arg(e.edgeId)
        .arg(e.weight)
        .arg(pos(e.from))
        .arg(pos(e.to));
}
QIcon controlIcon(const char* kind) {
    QPixmap pm(16, 16);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#e5c16e"), 1.7));
    p.setBrush(QColor("#e5c16e"));
    const auto name = QString::fromLatin1(kind);
    if (name == "down") {
        p.setBrush(Qt::NoBrush);
        p.drawLine(4, 6, 8, 10);
        p.drawLine(8, 10, 12, 6);
    } else if (name == "pause") {
        p.drawRect(3, 3, 2, 10);
        p.drawRect(10, 3, 2, 10);
    } else if (name == "reset") {
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(2.5, 2.5, 11, 11), 45 * 16, 290 * 16);
        p.drawLine(12, 1, 13, 5);
        p.drawLine(9, 5, 13, 5);
    } else {
        QPolygonF a;
        a << QPointF(3, 3) << QPointF(3, 13) << QPointF(10, 8);
        p.drawPolygon(a);
        if (name == "step")
            p.drawLine(12, 3, 12, 13);
        if (name == "skip") {
            QPolygonF b;
            b << QPointF(9, 3) << QPointF(9, 13) << QPointF(15, 8);
            p.drawPolygon(b);
        }
    }
    return QIcon(pm);
}
class SelectionPanel final : public QWidget {
  public:
    using QWidget::QWidget;
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(property("selectedMap").toBool() ? "#dabc76" : "#303844"), 1));
        p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 6, 6);
    }
};
class GenerationLegend final : public QWidget {
  public:
    bool prim;
    explicit GenerationLegend(bool isPrim, QWidget* parent) : QWidget(parent), prim(isPrim) {
        setFixedHeight(32);
        setMinimumWidth(140);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setToolTip(prim ? "Gold: Active Edge; teal: Growing Region"
                        : "Gold: Active Edge; colored cells: Connected Component");
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        auto f = font();
        f.setPixelSize(13);
        p.setFont(f);
        const QString component = prim ? "Growing Region" : "Connected Component";
        const int first = p.fontMetrics().horizontalAdvance("Active Edge") + 28;
        const bool wrap = first + p.fontMetrics().horizontalAdvance(component) + 20 > width();
        const int y = wrap ? 9 : 16;
        p.setPen(QPen(QColor("#e5c16e"), 2.5));
        p.drawLine(0, y, 16, y);
        p.setPen(QColor("#b1bac5"));
        p.drawText(23, y + 4, "Active Edge");
        const int x2 = wrap ? 0 : first, y2 = wrap ? 26 : y;
        p.fillRect(QRect(x2, y2 - 4, 8, 8), QColor(prim ? "#4a9a88" : "#77907b"));
        p.setPen(QColor("#b1bac5"));
        p.drawText(x2 + 15, y2 + 4, component);
    }
};
} // namespace
class GenerationCanvas final : public QWidget {
  public:
    const GenerationReplayState* state = nullptr;
    const Maze* finalMaze = nullptr;
    std::optional<EdgePayload> activeEdge;
    explicit GenerationCanvas(QWidget* p) : QWidget(p) {
        setMinimumSize(140, 110);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        const auto* m = finalMaze ? finalMaze : state && state->maze ? &*state->maze : nullptr;
        if (!m) {
            p.setPen(QColor("#9da7b5"));
            p.drawText(rect(), Qt::AlignCenter, "Preparing preview...");
            return;
        }
        const double cell = std::min((width() - 8.0) / m->cols(), (height() - 8.0) / m->rows());
        const QPointF origin((width() - cell * m->cols()) / 2, (height() - cell * m->rows()) / 2);
        auto center = [&](Position q) {
            return origin + QPointF((q.col + .5) * cell, (q.row + .5) * cell);
        };
        for (int r = 0; r < m->rows(); ++r)
            for (int c = 0; c < m->cols(); ++c) {
                const auto i = static_cast<std::size_t>(r) * m->cols() + c;
                QColor fill("#29333e");
                if (state) {
                    if (state->prim)
                        fill = state->visited[i] ? QColor("#367f70") : QColor("#202832");
                    else {
                        const auto root = state->root(i);
                        fill = QColor::fromHsv(static_cast<int>((root * 137) % 360), 73, 105);
                        if (state->edge && (root == state->root(state->rootA) ||
                                            root == state->root(state->rootB)))
                            fill = QColor::fromHsv(static_cast<int>((root * 137) % 360), 85, 125);
                    }
                }
                const QRectF box(origin + QPointF(c * cell, r * cell), QSizeF(cell, cell));
                p.fillRect(box, fill);
                const auto walls = m->cell({r, c}).walls;
                p.setPen(QPen(QColor("#88929d"), std::max(.8, std::min(1.6, cell / 18))));
                if (walls & 1)
                    p.drawLine(box.topLeft(), box.topRight());
                if (walls & 2)
                    p.drawLine(box.topRight(), box.bottomRight());
                if (walls & 4)
                    p.drawLine(box.bottomLeft(), box.bottomRight());
                if (walls & 8)
                    p.drawLine(box.topLeft(), box.bottomLeft());
            }
        if (state && state->prim) {
            p.setPen(QPen(QColor(210, 177, 103, 80), std::max(1.0, cell / 12)));
            for (const auto& h : state->heap) {
                const auto e = state->heapEdge(h);
                p.drawLine(center(e.from), center(e.to));
            }
        }
        if (state && activeEdge && !state->finished) {
            p.setPen(
                QPen(QColor(state->rejected ? "#b76d73" : "#f2d17f"), std::max(2.0, cell / 5)));
            p.drawLine(center(activeEdge->from), center(activeEdge->to));
        }
        for (const auto marker : {std::make_pair(m->start, QColor("#90e6c7")),
                                  std::make_pair(m->goal, QColor("#eac77b"))}) {
            const double side = std::max(3.0, cell * .36);
            p.fillRect(
                QRectF(center(marker.first) - QPointF(side / 2, side / 2), QSizeF(side, side)),
                marker.second);
        }
    }
};
GenerationPreviewWidget::GenerationPreviewWidget(QWidget* parent) : QWidget(parent) {
    setObjectName("generationPreview");
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);
    auto* mapsScroll = new QScrollArea(this);
    mapsScroll->setObjectName("generationMapsScrollArea");
    mapsScroll->setWidgetResizable(true);
    mapsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    mapsScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    auto* mapsContent = new QWidget;
    mapsContent->setObjectName("generationMapsContent");
    auto* columns = new QHBoxLayout(mapsContent);
    columns->setContentsMargins(0, 0, 0, 0);
    columns->setSpacing(14);
    auto* group = new QButtonGroup(this);
    for (int s = 0; s < 2; ++s) {
        panels_[s] = new SelectionPanel;
        panels_[s]->setObjectName(s ? "primGenerationPanel" : "kruskalGenerationPanel");
        panels_[s]->setProperty("generationPanel", true);
        auto* col = new QVBoxLayout(panels_[s]);
        col->setContentsMargins(16, 12, 16, 10);
        col->setSpacing(8);
        auto* heading = new QWidget;
        auto* headingLayout = new QHBoxLayout(heading);
        headingLayout->setContentsMargins(0, 0, 0, 0);
        headingLayout->setSpacing(12);
        radios_[s] = new QRadioButton;
        radios_[s]->setObjectName(s ? "selectPrim" : "selectKruskal");
        radios_[s]->setAccessibleName(s ? "Select Prim" : "Select Kruskal");
        group->addButton(radios_[s], s);
        headingLayout->addWidget(radios_[s]);
        auto* name = new QLabel(s ? "PRIM" : "KRUSKAL");
        name->setProperty("role", "generationAlgorithm");
        name->setObjectName(s ? "primAlgorithmTitle" : "kruskalAlgorithmTitle");
        headingLayout->addWidget(name);
        auto* structure = new QLabel(s ? "MIN HEAP" : "UNION-FIND");
        structure->setProperty("role", "generationModule");
        structure->setObjectName(s?"primModuleTitle":"kruskalModuleTitle");
        headingLayout->addWidget(structure);
        headingLayout->addStretch();
        col->addWidget(heading);
        maps_[s] = new GenerationCanvas(panels_[s]);
        maps_[s]->setObjectName(s ? "primGenerationMap" : "kruskalGenerationMap");
        col->addWidget(maps_[s], 1);
        actions_[s] = new QLabel("Ready");
        actions_[s]->setObjectName(s ? "primGenerationAction" : "kruskalGenerationAction");
        actions_[s]->setAlignment(Qt::AlignCenter);
        actions_[s]->setFixedHeight(23);
        col->addWidget(actions_[s]);
        graphs_[s] = new GenerationStructureView(s != 0, panels_[s]);
        graphs_[s]->setObjectName(s ? "primHeapView" : "kruskalDsuView");
        col->addWidget(graphs_[s]);
        auto* line = new QFrame;
        line->setFrameShape(QFrame::HLine);
        line->setStyleSheet("color:#414c59;");
        col->addWidget(line);
        auto* foot = new QHBoxLayout;
        foot->setSpacing(6);
        auto* key = new GenerationLegend(s != 0, panels_[s]);
        foot->addWidget(key, 1);
        detailButtons_[s] = new QPushButton("Details");
        detailButtons_[s]->setObjectName(s ? "primDetailsButton" : "kruskalDetailsButton");
        detailButtons_[s]->setProperty("quiet", true);
        detailButtons_[s]->setIcon(controlIcon("down"));
        detailButtons_[s]->setCheckable(true);
        foot->addWidget(detailButtons_[s]);
        col->addLayout(foot);
        adopt_[s] = new QPushButton("Use This Maze");
        adopt_[s]->setObjectName(s ? "usePrimMaze" : "useKruskalMaze");
        adopt_[s]->hide();
        headingLayout->addWidget(adopt_[s]);
        details_[s] = new QDialog(this, Qt::Tool);
        details_[s]->setObjectName(s ? "primDetails" : "kruskalDetails");
        details_[s]->setWindowTitle(s ? "Prim | Details" : "Kruskal | Details");
        details_[s]->resize(580, 420);
        auto* detailRoot = new QVBoxLayout(details_[s]);
        auto* title = new QLabel(s ? "PRIM | DETAILS" : "KRUSKAL | DETAILS");
        title->setProperty("role", "title");
        detailRoot->addWidget(title);
        meta_[s] = new QLabel;
        meta_[s]->setObjectName(s ? "primDetailsSummary" : "kruskalDetailsSummary");
        meta_[s]->setWordWrap(true);
        detailRoot->addWidget(meta_[s]);
        structures_[s] = new QPlainTextEdit;
        structures_[s]->setReadOnly(true);
        structures_[s]->setObjectName(s ? "primHeap" : "kruskalDsu");
        structures_[s]->setLineWrapMode(QPlainTextEdit::NoWrap);
        detailRoot->addWidget(structures_[s], 1);
        connect(detailButtons_[s], &QPushButton::toggled, this,
                [this, s](bool show) { showDetails(s, show); });
        connect(details_[s], &QDialog::finished, this, [this, s] {
            QSignalBlocker block(detailButtons_[s]);
            detailButtons_[s]->setChecked(false);
        });
        for (auto* widget :
             {panels_[s], heading, static_cast<QWidget*>(name), static_cast<QWidget*>(structure),
              static_cast<QWidget*>(maps_[s]), static_cast<QWidget*>(actions_[s]),
              static_cast<QWidget*>(graphs_[s]), static_cast<QWidget*>(key)}) {
            widget->setProperty("generationSide", s);
            widget->installEventFilter(this);
        }
        columns->addWidget(panels_[s], 1);
    }
    mapsScroll->setWidget(mapsContent);
    root->addWidget(mapsScroll, 1);
    auto* separator = new QFrame;
    separator->setFrameShape(QFrame::HLine);
    separator->setStyleSheet("color:#414c59;");
    root->addWidget(separator);
    controlsHost_ = new QWidget;
    controlsHost_->setObjectName("generationControls");
    controlsLayout_ = new GenerationFlowLayout(controlsHost_);
    auto button = [&](const char* text, const char* name, const char* icon) {
        auto* b = new QPushButton(text);
        b->setObjectName(name);
        b->setIcon(controlIcon(icon));
        b->setIconSize(QSize(14, 14));
        controlsLayout_->addWidget(b);
        return b;
    };
    play_ = button("Play", "generationPlay", "play");
    step_ = button("Step", "generationStep", "step");
    reset_ = button("Reset", "generationReset", "reset");
    auto* progressHost = new QWidget;
    auto* progressLayout = new QHBoxLayout(progressHost);
    progressLayout->setContentsMargins(0, 0, 0, 0);
    progressLayout->setSpacing(7);
    progress_ = new QLabel("K 0 / P 0 of 0");
    progress_->setObjectName("generationProgress");
    progress_->setMinimumWidth(140);
    progressLayout->addWidget(progress_);
    slider_ = new QSlider(Qt::Horizontal);
    slider_->setObjectName("generationTimeline");
    slider_->setMinimumWidth(90);
    slider_->setFixedWidth(100);
    progressLayout->addWidget(slider_);
    controlsLayout_->addWidget(progressHost);
    mode_ = new QComboBox;
    mode_->setObjectName("generationSyncMode");
    mode_->addItems({"Accepted Edges", "Event by Event"});
    mode_->setToolTip(
        "Accepted edges align construction progress. Events are not equal units of computation.");
    controlsLayout_->addWidget(mode_);
    auto* speedHost = new QWidget;
    auto* speedLayout = new QHBoxLayout(speedHost);
    speedLayout->setContentsMargins(0, 0, 0, 0);
    speedLayout->setSpacing(6);
    speedLayout->addWidget(new QLabel("Speed"));
    speed_ = new QSlider(Qt::Horizontal);
    speed_->setRange(1, 16);
    speed_->setValue(4);
    speed_->setFixedWidth(70);
    speed_->setObjectName("generationSpeed");
    speed_->setToolTip("4x playback. Playback speed does not measure algorithm speed.");
    speedLayout->addWidget(speed_);
    controlsLayout_->addWidget(speedHost);
    skip_ = button("Skip to End", "generationSkip", "skip");
    root->addWidget(controlsHost_);
    timer_ = new QTimer(this);
    timer_->setInterval(20);
    connect(timer_, &QTimer::timeout, this, [this] { advance(); });
    connect(group, &QButtonGroup::idClicked, this, [this](int s) { select(s); });
    connect(play_, &QPushButton::clicked, this, [this] { playing() ? pause() : play(); });
    connect(step_, &QPushButton::clicked, this, [this] { step(); });
    connect(reset_, &QPushButton::clicked, this, [this] { reset(); });
    connect(skip_, &QPushButton::clicked, this, [this] { skipToEnd(); });
    connect(speed_, &QSlider::valueChanged, this, [this](int v) {
        timer_->setInterval(std::max(5, 80 / v));
        speed_->setToolTip(
            QString("%1x playback. Playback speed does not measure algorithm speed.").arg(v));
    });
    connect(mode_, &QComboBox::currentIndexChanged, this, [this] { reset(); });
    connect(slider_, &QSlider::valueChanged, this, [this](int v) { seek(v); });
    select(0);
    refresh();
}
void GenerationPreviewWidget::setSingleTrack(int side) {
    singleTrack_ = side;
    for (int i = 0; i < 2; ++i) {
        panels_[i]->setVisible(i == side);
        radios_[i]->hide();
    }
    select(side);
}

void GenerationPreviewWidget::enableAdoption(std::function<void(int)> handler) {
    for (int i = 0; i < 2; ++i) {
        radios_[i]->hide();
        adopt_[i]->show();
        connect(adopt_[i], &QPushButton::clicked, this, [handler, i] { handler(i); });
    }
    refresh();
}

void GenerationPreviewWidget::setAdoptionEnabled(bool enabled) {
    if (adoptionEnabled_ == enabled)
        return;
    adoptionEnabled_ = enabled;
    refresh();
}

void GenerationPreviewWidget::suspend() {
    pause();
    for (auto* details : details_)
        details->close();
}

void GenerationPreviewWidget::setFooterActions(QWidget* cancel, QWidget* use) {
    auto* actions = new QWidget;
    actions->setProperty("flowAlignEnd", true);
    auto* row = new QHBoxLayout(actions);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(8);
    row->addWidget(cancel);
    row->addWidget(use);
    controlsLayout_->addWidget(actions);
}
void GenerationPreviewWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    const bool compact = height() < 490 || width() < 950;
    layout()->setSpacing(compact ? 7 : 10);
    for (int s = 0; s < 2; ++s) {
        panels_[s]->layout()->setContentsMargins(compact ? 12 : 16, compact ? 8 : 12,
                                                 compact ? 12 : 16, compact ? 8 : 10);
        panels_[s]->layout()->setSpacing(compact ? 5 : 8);
        graphs_[s]->setFixedHeight(compact ? 110 : 132);
        actions_[s]->setFixedHeight(compact ? 20 : 23);
    }
}
bool GenerationPreviewWidget::eventFilter(QObject* object, QEvent* event) {
    if (event->type() == QEvent::MouseButtonPress &&
        static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton &&
        object->property("generationSide").isValid())
        select(object->property("generationSide").toInt());
    return QWidget::eventFilter(object, event);
}
void GenerationPreviewWidget::showDetails(int side, bool visible) {
    if (visible) {
        details_[side]->show();
        refresh();
        details_[side]->raise();
    } else
        details_[side]->hide();
}
void GenerationPreviewWidget::invalidate() {
    pause();
    timeline_.load({});
    finalOnly_ = false;
    refresh();
}
void GenerationPreviewWidget::load(std::shared_ptr<const GenerationPreview> p) {
    pause();
    timeline_.load(std::move(p));
    finalOnly_ = false;
    refresh();
    play();
}
void GenerationPreviewWidget::select(int s) {
    selected_ = s ? 1 : 0;
    radios_[selected_]->setChecked(true);
    for (int i = 0; i < 2; ++i) {
        panels_[i]->setProperty("selectedMap", i == selected_);
        panels_[i]->update();
    }
    if (selectionChanged)
        selectionChanged(selected_);
}
bool GenerationPreviewWidget::playing() const {
    return timer_->isActive();
}
void GenerationPreviewWidget::pause() {
    timer_->stop();
    singleStep_ = false;
    refresh();
}
void GenerationPreviewWidget::play() {
    if (!timeline_.ended() && !finalOnly_) {
        singleStep_ = false;
        timer_->start();
    }
    refresh();
}
void GenerationPreviewWidget::step() {
    pause();
    if (timeline_.ended() || finalOnly_)
        return;
    timeline_.beginStep(mode_->currentIndex() == 1);
    if (mode_->currentIndex() == 1) {
        timeline_.tick();
        refresh();
    } else {
        singleStep_ = true;
        timer_->start();
        refresh();
    }
}
void GenerationPreviewWidget::advance() {
    if (!timeline_.pending())
        timeline_.beginStep(mode_->currentIndex() == 1);
    const bool pending = timeline_.tick();
    if (timeline_.ended() || (singleStep_ && !pending)) {
        timer_->stop();
        singleStep_ = false;
    }
    refresh();
}
void GenerationPreviewWidget::reset() {
    pause();
    finalOnly_ = false;
    timeline_.reset();
    refresh();
}
void GenerationPreviewWidget::seek(int n) {
    pause();
    finalOnly_ = false;
    timeline_.seek(static_cast<std::size_t>(std::max(0, n)), mode_->currentIndex() == 1);
    refresh();
}
void GenerationPreviewWidget::skipToEnd() {
    pause();
    timeline_.seek(timeline_.maximum(true), true);
    finalOnly_ = true;
    refresh();
}
void GenerationPreviewWidget::refresh() {
    const auto* preview = timeline_.preview();
    const bool events = mode_->currentIndex() == 1;
    for (int s = 0; s < 2; ++s) {
        auto& state = timeline_.states[s];
        adopt_[s]->setEnabled(adoptionEnabled_ && preview && preview->tracks[s].result.maze &&
                              preview->tracks[s].result.status == GenerationStatus::Success);
        maps_[s]->state = preview ? &state : nullptr;
        maps_[s]->finalMaze = nullptr;
        const StepEvent* event = preview && timeline_.positions[s]
                                     ? &preview->tracks[s].events[timeline_.positions[s] - 1]
                                     : nullptr;
        maps_[s]->activeEdge = preview ? state.edge : std::nullopt;
        if (event && s == 1)
            if (auto h = std::get_if<HeapPayload>(&event->payload))
                maps_[s]->activeEdge = state.heapEdge(*h);
        if (!preview) {
            graphs_[s]->setFrame(nullptr, nullptr);
            meta_[s]->setText("Waiting for current parameters");
            actions_[s]->setText("Ready");
            structures_[s]->clear();
            maps_[s]->update();
            continue;
        }
        const auto& result = preview->tracks[s].result;
        if (result.status != GenerationStatus::Success || !result.maze) {
            maps_[s]->state = nullptr;
            graphs_[s]->setFrame(nullptr, nullptr);
            meta_[s]->setText(QString::fromLatin1(toString(result.status)));
            actions_[s]->setText(QString::fromLatin1(toString(result.status)) + " - open Details");
            actions_[s]->setToolTip(QString::fromStdString(result.message));
            structures_[s]->setPlainText(QString::fromStdString(result.message));
            maps_[s]->update();
            continue;
        }
        const bool mismatch =
            state.finished && !state.incomplete && !sameBaseWalls(*state.maze, *result.maze);
        const bool incomplete = result.traceTruncated || state.incomplete || mismatch;
        if (finalOnly_) {
            maps_[s]->finalMaze = &*result.maze;
            if (incomplete)
                maps_[s]->state = nullptr;
        }
        graphs_[s]->setFrame(&state, event, incomplete);
        const auto& m = result.metrics;
        const auto phase = incomplete
                               ? (finalOnly_ ? "Trace incomplete - verified final walls shown"
                                             : "Trace incomplete")
                           : finalOnly_ ? "Verified final map"
                                        : "Base Maze Generation";
        meta_[s]->setText(
            QString("%1\nInput Seed: %2 | Actual Seed: %3\nCandidate: %4 / %5 | Base Distance: %6")
                .arg(phase)
                .arg(preview->input.seed)
                .arg(result.actualConfig.seed)
                .arg(result.selectedCandidateIndex + 1)
                .arg(result.candidateCount)
                .arg(m.baseDistance));
        QString current = graphs_[s]->operation();
        if (state.rejected)
            current = state.prim ? "Skipped: already connected" : "Edge Rejected: cycle";
        actions_[s]->setText(current);
        actions_[s]->setToolTip(state.edge ? edgeText(*state.edge) : current);
        // Full, untruncated technical data is only formatted while the inspector is visible.
        if (details_[s]->isVisible()) {
            QString text = QString("Action: %1\nEvent: %2 / %3\nAccepted Edges: %4 / %5\n")
                               .arg(QString::fromStdString(state.action))
                               .arg(timeline_.positions[s])
                               .arg(preview->tracks[s].events.size())
                               .arg(state.accepted)
                               .arg(timeline_.maximum(false));
            if (maps_[s]->activeEdge)
                text += "Current Edge: " + edgeText(*maps_[s]->activeEdge) + "\n";
            if (!s) {
                text += QString("Components: %1 | Root A: %2 | Root B: %3\nDSU Parent Links "
                                "(internal, not maze passages):\n")
                            .arg(state.components)
                            .arg(state.rootA)
                            .arg(state.rootB);
                if (state.lastUnion) {
                    const auto& u = *state.lastUnion;
                    text += QString("Latest Update: %1 -> %2 | Root: %3 | Set Size: %4\n")
                                .arg(u.element)
                                .arg(u.newParent)
                                .arg(u.root)
                                .arg(u.setSize);
                }
                for (std::size_t i = 0; i < state.parents.size(); ++i)
                    text += QString("[%1] %1 -> %2\n").arg(i).arg(state.parents[i]);
            } else {
                text += QString("Heap Size: %1\nHeap Array (actual order; adjustments can be in "
                                "progress):\n")
                            .arg(state.heap.size());
                if (state.popped)
                    text += "Last Pop: " + edgeText(state.heapEdge(*state.popped)) + "\n";
                for (std::size_t i = 0; i < state.heap.size(); ++i)
                    text += QString("[%1]%2 %3\n")
                                .arg(i)
                                .arg(i == 0 ? " ROOT" : "")
                                .arg(edgeText(state.heapEdge(state.heap[i])));
            }
            text += QString("\nRecorded generation: %1 ms\nFind / Unite: %2 / %3\nHeap Push / Pop: "
                            "%4 / %5\nDead-End Ratio: %6%\nSelection + trace preparation: %7 ms")
                        .arg(m.elapsedNs / 1e6, 0, 'f', 3)
                        .arg(m.findCount)
                        .arg(m.uniteCount)
                        .arg(m.heapPushCount)
                        .arg(m.heapPopCount)
                        .arg(m.deadEndRatio * 100.0, 0, 'f', 2)
                        .arg(result.totalElapsedNs / 1e6, 0, 'f', 3);
            if (finalOnly_ && incomplete)
                text.prepend(
                    "Structure snapshot is incomplete; final walls are shown separately.\n");
            const auto scrollbar = structures_[s]->verticalScrollBar();
            const int scroll = scrollbar->value();
            structures_[s]->setPlainText(text);
            scrollbar->setValue(scroll);
        }
        maps_[s]->update();
    }
    const auto maximum = timeline_.maximum(events);
    QSignalBlocker block(slider_);
    slider_->setRange(0, static_cast<int>(maximum));
    const auto position = singleTrack_ >= 0 && !events
                              ? timeline_.states[singleTrack_].accepted : timeline_.progress(events);
    slider_->setValue(static_cast<int>(finalOnly_ ? maximum : position));
    progress_->setText(
        events
            ? QString("K %1 / P %2 events").arg(timeline_.positions[0]).arg(timeline_.positions[1])
            : QString("K %1 / P %2 of %3")
                  .arg(timeline_.states[0].accepted)
                  .arg(timeline_.states[1].accepted)
                  .arg(timeline_.maximum(false)));
    if (singleTrack_ >= 0) {
        const auto side = singleTrack_;
        progress_->setText(events ? QString("%1 / %2 events").arg(timeline_.positions[side]).arg(maximum)
                                  : QString("%1 / %2 edges").arg(position).arg(maximum));
    }
    progress_->setToolTip(QString("Real events: K %1 / %2; P %3 / %4")
                              .arg(timeline_.positions[0])
                              .arg(preview ? preview->tracks[0].events.size() : 0)
                              .arg(timeline_.positions[1])
                              .arg(preview ? preview->tracks[1].events.size() : 0));
    play_->setText(playing() ? "Pause" : "Play");
    play_->setIcon(controlIcon(playing() ? "pause" : "play"));
    play_->setEnabled(preview && (!timeline_.ended() || playing()) && !finalOnly_);
    step_->setEnabled(preview && !timeline_.ended() && !finalOnly_ && !singleStep_);
    reset_->setEnabled(preview);
    skip_->setEnabled(preview);
    slider_->setEnabled(preview);
}
