#include "gui/MazeView.h"
#include <QImage>
#include <QFont>
#include <QPainter>
#include <QPaintEvent>
#include <algorithm>
#include <cmath>
#include <QLayout>
#include <QSizePolicy>

namespace {

using mazelab::Direction;
using mazelab::Maze;
using mazelab::Position;

constexpr int tileSize = 16;
constexpr double wallRatio = 0.19;

QRect tile(int column, int row) {
    return QRect(column * tileSize, row * tileSize, tileSize, tileSize);
}

const QImage& dungeonAtlas() {
    static const QImage atlas(QStringLiteral(":/pixel_dungeon/walls_floor.png"));
    return atlas;
}

bool hasWall(const Maze& maze, Position cell, Direction direction) {
    return maze.contains(cell) && (maze.cell(cell).walls & static_cast<unsigned>(direction)) != 0;
}

bool horizontalWall(const Maze& maze, int row, int col) {
    return col >= 0 && col < maze.cols() &&
           (hasWall(maze, {row, col}, Direction::Up) ||
            hasWall(maze, {row - 1, col}, Direction::Down));
}

bool verticalWall(const Maze& maze, int row, int col) {
    return row >= 0 && row < maze.rows() &&
           (hasWall(maze, {row, col}, Direction::Left) ||
            hasWall(maze, {row, col - 1}, Direction::Right));
}

void drawFloor(QPainter& painter, const QRectF& target, Position position) {
    // Four forest-grey flagstones in the CraftPix Tiled atlas.
    const int variant = (position.row * 3 + position.col + position.row / 2 + position.col / 3) % 4;
    painter.fillRect(target, QColor(variant < 2 ? "#2c3340" : "#303845"));
    if (!dungeonAtlas().isNull()) {
        painter.save();
        painter.setOpacity(0.12);
        painter.drawImage(target, dungeonAtlas(), tile(7 + variant % 2, 13 + variant / 2));
        painter.restore();
    }
}

void drawStartMarker(QPainter& p, const QRectF& cell) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    p.fillRect(QRectF(c.x() - 4 * u, c.y() + 2 * u, 8 * u, 2 * u), QColor("#274b47"));
    p.fillRect(QRectF(c.x() - 3 * u, c.y() + u, 6 * u, u), QColor("#79d6a2"));
    p.fillRect(QRectF(c.x() - u, c.y() - 4 * u, u, 6 * u), QColor("#263b35"));
    p.fillRect(QRectF(c.x(), c.y() - 4 * u, 3 * u, 2 * u), QColor("#a5efb8"));
    p.fillRect(QRectF(c.x(), c.y() - 2 * u, 2 * u, 2 * u), QColor("#63bc8e"));
}

void drawGoalMarker(QPainter& p, const QRectF& cell) {
    const double u = cell.width() / 12.0;
    const auto c = cell.center();
    p.fillRect(QRectF(c.x() - 4 * u, c.y() - 4 * u, 8 * u, 8 * u), QColor("#332d27"));
    p.fillRect(QRectF(c.x() - 3 * u, c.y() + u, 6 * u, 2 * u), QColor("#dca94b"));
    p.fillRect(QRectF(c.x() - u, c.y() - u, 4 * u, 2 * u), QColor("#efc563"));
    p.fillRect(QRectF(c.x() + u, c.y() - 3 * u, 2 * u, 2 * u), QColor("#ffe197"));
}

void drawKeyMarker(QPainter& p, const QRectF& cell, int id) {
    const double u = cell.width() / 16.0;
    const QPointF c = cell.center();
    const QColor gold = id % 2 ? QColor("#f1c96b") : QColor("#ffe08a");
    p.fillRect(QRectF(c.x() - 5 * u, c.y() - 4 * u, 6 * u, u), QColor("#3a2d23"));
    p.fillRect(QRectF(c.x() - 6 * u, c.y() - 3 * u, 2 * u, 5 * u), QColor("#3a2d23"));
    p.fillRect(QRectF(c.x() - 5 * u, c.y() + 2 * u, 6 * u, u), QColor("#3a2d23"));
    p.fillRect(QRectF(c.x() - 4 * u, c.y() - 3 * u, 4 * u, 4 * u), gold);
    p.fillRect(QRectF(c.x() - 3 * u, c.y() - 2 * u, 2 * u, 2 * u), QColor("#57432b"));
    p.fillRect(QRectF(c.x(), c.y() - u, 6 * u, 2 * u), gold);
    p.fillRect(QRectF(c.x() + 4 * u, c.y() + u, 2 * u, 2 * u), gold);
}

void drawSwitchMarker(QPainter& p, const QRectF& cell, bool on) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    const QColor stone = on ? QColor("#407e67") : QColor("#626675");
    p.fillRect(QRectF(c.x() - 4 * u, c.y() + 2 * u, 8 * u, 2 * u), QColor("#292d38"));
    p.fillRect(QRectF(c.x() - 3 * u, c.y() + u, 6 * u, 2 * u), stone);
    p.fillRect(QRectF(c.x() - u, c.y() - 2 * u, u, 4 * u), QColor("#292d38"));
    p.fillRect(QRectF(c.x() - 2 * u, c.y() - 4 * u, 3 * u, 3 * u),
               on ? QColor("#f5d779") : QColor("#b2b5bd"));
    p.fillRect(QRectF(c.x() - u, c.y() - 3 * u, u, u), QColor("#fff0b0"));
}

void drawPortalMarker(QPainter& p, const QRectF& cell, int id) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    const QColor glow = id % 2 ? QColor("#cf8cff") : QColor("#8ea4ff");
    p.fillRect(QRectF(c.x() - 3 * u, c.y() - 5 * u, 6 * u, u), QColor("#332750"));
    p.fillRect(QRectF(c.x() - 4 * u, c.y() - 4 * u, 2 * u, 7 * u), glow);
    p.fillRect(QRectF(c.x() + 2 * u, c.y() - 4 * u, 2 * u, 7 * u), glow);
    p.fillRect(QRectF(c.x() - 3 * u, c.y() + 3 * u, 6 * u, u), QColor("#332750"));
    p.fillRect(QRectF(c.x() - 2 * u, c.y() - 3 * u, 4 * u, 5 * u), QColor("#29364f"));
    p.fillRect(QRectF(c.x() - u, c.y() - 2 * u, 2 * u, 3 * u), QColor("#9de5ff"));
}

void drawTrapMarker(QPainter& p, const QRectF& cell) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    p.fillRect(QRectF(c.x() - 5 * u, c.y() + 3 * u, 10 * u, u), QColor("#29252c"));
    for (int i = -2; i <= 2; ++i) {
        const double x = c.x() + i * 2 * u;
        p.fillRect(QRectF(x - u, c.y() - 2 * u, 2 * u, 5 * u), QColor("#3b2730"));
        p.fillRect(QRectF(x - u, c.y() - 3 * u, u, 2 * u), QColor("#e47b46"));
        p.fillRect(QRectF(x - u, c.y() - 3 * u, u, u), QColor("#ffd07a"));
    }
}

void drawDoorMarker(QPainter& p, const QRectF& cell, bool unlocked) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    const QColor wood = unlocked ? QColor("#9b6940") : QColor("#65412f");
    p.fillRect(QRectF(c.x() - 4 * u, c.y() - 5 * u, 8 * u, 10 * u), QColor("#29232a"));
    p.fillRect(QRectF(c.x() - 3 * u, c.y() - 4 * u, 6 * u, 8 * u), wood);
    p.fillRect(QRectF(c.x() - 2 * u, c.y() - 3 * u, u, 6 * u), QColor("#bd8750"));
    p.fillRect(QRectF(c.x() + u, c.y() - 3 * u, u, 6 * u), QColor("#4b342d"));
    p.fillRect(QRectF(c.x() + 2 * u, c.y(), u, 2 * u),
               unlocked ? QColor("#ffe18b") : QColor("#e9bb58"));
    if (unlocked)
        p.fillRect(QRectF(c.x() + 3 * u, c.y() - 4 * u, u, 7 * u), QColor("#d59a56"));
}

void drawGateMarker(QPainter& p, const QRectF& cell, double openness) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    p.fillRect(QRectF(c.x() - 5 * u, c.y() + 4 * u, 10 * u, u), QColor("#30323a"));
    const double top = -4 - openness;
    const double bottom = 4 - 6 * openness;
    for (int i = -3; i <= 3; i += 2) {
        p.fillRect(QRectF(c.x() + i * u, c.y() + top * u, u, (bottom - top) * u),
                   QColor("#353946"));
        p.fillRect(QRectF(c.x() + (i + 0.3) * u, c.y() + top * u, u, (bottom - top) * u),
                   QColor("#b4a17a"));
    }
    p.fillRect(QRectF(c.x() - 5 * u, c.y() + top * u, 10 * u, u), QColor("#c7ad78"));
}

void drawWallPiece(QPainter& painter, const QRectF& target, const QRect& source) {
    painter.fillRect(target, QColor("#393448"));
    if (!dungeonAtlas().isNull()) {
        painter.drawImage(target, dungeonAtlas(), source);
        painter.fillRect(target, QColor(185, 174, 217, 115));
    }
}

void drawWalls(QPainter& painter, const Maze& maze, QPointF origin, double cellSize) {
    // Read each shared edge once. Use a stone cap wherever perpendicular edges meet.
    const double width = cellSize * wallRatio;
    const double half = width / 2.0;
    const QRect horizontalStone(32, 58, 16, 8);
    const QRect verticalStone(20, 256, 8, 16);
    const QRect cornerStone(32, 64, 8, 8);

    for (int row = 0; row <= maze.rows(); ++row) {
        for (int col = 0; col <= maze.cols(); ++col) {
            const double x = origin.x() + col * cellSize;
            const double y = origin.y() + row * cellSize;
            if (horizontalWall(maze, row, col)) {
                drawWallPiece(painter, QRectF(x, y - half, cellSize, width), horizontalStone);
            }
            if (verticalWall(maze, row, col)) {
                drawWallPiece(painter, QRectF(x - half, y, width, cellSize), verticalStone);
            }
        }
    }

    for (int row = 0; row <= maze.rows(); ++row) {
        for (int col = 0; col <= maze.cols(); ++col) {
            const bool horizontal =
                horizontalWall(maze, row, col) || horizontalWall(maze, row, col - 1);
            const bool vertical = verticalWall(maze, row, col) || verticalWall(maze, row - 1, col);
            if (horizontal && vertical) {
                const double x = origin.x() + col * cellSize;
                const double y = origin.y() + row * cellSize;
                drawWallPiece(painter, QRectF(x - half, y - half, width, width), cornerStone);
            }
        }
    }
}

} // namespace

void MazeView::clearSearch() {
    clearFeedback();
    discovered_.clear();
    expanded_.clear();
    frontier_.clear();
    current_.reset();
    path_.clear();
    collectedKeysMask_ = 0;
    switchesMask_ = 0;
    update();
}

// 设置玩家当前位置
void MazeView::setPlayerPosition(const mazelab::Position& position) {
    playerPosition_ = position;
    update();
}
// 清除玩家显示
void MazeView::clearPlayer() {
    playerPosition_.reset();
    update();
}
void MazeView::setCollectedKeysMask(std::uint32_t mask) {
    if (collectedKeysMask_ == mask)
        return;
    collectedKeysMask_ = mask;
    update();
}
void MazeView::setSwitchesMask(std::uint32_t mask) {
    if (switchesMask_ == mask)
        return;
    switchesMask_ = mask;
    update();
}
void MazeView::setReplayState(const ReplayState& state) {
    discovered_.clear();
    for (const auto& item : state.discovered)
        discovered_.insert(item.second.pos);
    expanded_ = state.expandedCells;
    frontier_ = state.frontierCells();
    const auto viewed = state.viewedState();
    current_ = viewed ? std::optional<mazelab::Position>(viewed->pos) : std::nullopt;
    collectedKeysMask_ = viewed ? viewed->keysMask : 0;
    switchesMask_ = viewed ? viewed->switchesMask : 0;
    path_ = state.path;
    update();
}
void MazeView::setFinalPath(const std::vector<mazelab::Position>& path) {
    path_ = path;
    update();
}

MazeView::MazeView(QWidget* parent) : QWidget(parent) {
    feedbackTimer_.setInterval(16);
    connect(&feedbackTimer_, &QTimer::timeout, this,
            [this] { advanceFeedback(static_cast<int>(feedbackClock_.restart())); });
    setMinimumSize(220, 220);
    // 允许迷宫绘制区域随父窗口自动伸缩
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAutoFillBackground(true);
    QPalette colors = palette();
    colors.setColor(QPalette::Window, QColor(QStringLiteral("#f8fafc")));
    setPalette(colors);
}

void MazeView::setMaze(const mazelab::Maze& maze) {
    clearSearch();
    maze_ = maze;
    playerPosition_.reset();
    collectedKeysMask_ = 0;
    switchesMask_ = 0;
    // 通知父布局：MazeView 的内容和尺寸需求已经更新
    updateGeometry();
    // 激活顶层窗口布局，确保首次显示时尺寸已经分配
    if (QWidget* top = window()) {
        if (QLayout* layout = top->layout()) {
            layout->activate();
        }
    }
    // 请求重新绘制
    update();
}

void MazeView::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);

    painter.fillRect(rect(), QColor("#20202d"));

    if (!maze_) {
        painter.setPen(QColor(QStringLiteral("#a3afc4")));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("No maze loaded"));
        return;
    }

    constexpr int padding = 24;

    // 获取当前控件真正可用的绘制区域
    QRectF area(contentsRect());
    area.adjust(padding, padding, -padding, -padding);
    const double availableWidth = std::max(1.0, area.width());
    const double availableHeight = std::max(1.0, area.height());
    // 根据当前实际尺寸计算格子大小
    const double cellSize =
        std::max(1.0, std::min(availableWidth / maze_->cols(), availableHeight / maze_->rows()));
    const double mazeWidth = cellSize * maze_->cols();
    const double mazeHeight = cellSize * maze_->rows();
    // 始终在可用区域内居中
    const double left = area.center().x() - mazeWidth / 2.0;
    const double top = area.center().y() - mazeHeight / 2.0;

    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    for (int row = 0; row < maze_->rows(); ++row) {
        for (int col = 0; col < maze_->cols(); ++col) {
            const mazelab::Position position{row, col};
            const QRectF cellRect(left + col * cellSize, top + row * cellSize, cellSize, cellSize);

            drawFloor(painter, cellRect, position);

            if (expanded_.count(position))
                painter.fillRect(cellRect, QColor(85, 171, 157, 155));
            if (frontier_.count(position))
                painter.fillRect(cellRect, QColor(207, 155, 64, 175));
            if (std::find(path_.begin(), path_.end(), position) != path_.end())
                painter.fillRect(cellRect, QColor(166, 215, 121, 185));
            const bool isStart = (position == maze_->start);
            const bool isGoal = (position == maze_->goal);
            if (current_ && *current_ == position) {
                painter.fillRect(cellRect, QColor(255, 217, 77, 220));
            }
            if (isStart)
                drawStartMarker(painter, cellRect);
            if (isGoal)
                drawGoalMarker(painter, cellRect);
            const auto& special = maze_->cell(position).special;
            const bool collectedKey = special && special->kind == mazelab::SpecialKind::Key &&
                                      special->id >= 0 && special->id < 32 &&
                                      (collectedKeysMask_ & (1u << special->id));
            if (special.has_value() && !collectedKey) {
                if (special->kind == mazelab::SpecialKind::Key) {
                    drawKeyMarker(painter, cellRect, special->id);
                    continue;
                }
                if (special->kind == mazelab::SpecialKind::Switch) {
                    const bool isOn = special->id >= 0 && special->id < 32 &&
                                      (switchesMask_ & (1u << special->id));
                    drawSwitchMarker(painter, cellRect, isOn);
                    continue;
                }
                if (special->kind == mazelab::SpecialKind::Portal) {
                    drawPortalMarker(painter, cellRect, special->id);
                    continue;
                }
                if (special->kind == mazelab::SpecialKind::Door) {
                    const bool unlocked = special->id >= 0 && special->id < 32 &&
                                          (collectedKeysMask_ & (1u << special->id));
                    auto marker = cellRect;
                    if (feedback_ && feedback_->kind == mazelab::FeedbackKind::LockedDoor &&
                        feedback_->entered == position)
                        marker.translate(std::sin(feedbackProgress() * 6 * 3.14159) * cellSize *
                                             0.05 * (1 - feedbackProgress()),
                                         0);
                    drawDoorMarker(painter, marker, unlocked);
                    continue;
                }
                if (special->kind == mazelab::SpecialKind::Gate) {
                    const bool open = special->id >= 0 && special->id < 32 &&
                                      (switchesMask_ & (1u << special->id));
                    double openness = open ? 1.0 : 0.0;
                    if (feedback_ && feedback_->kind == mazelab::FeedbackKind::Switch &&
                        feedback_->id == special->id)
                        openness = feedback_->on ? feedbackProgress() : 1 - feedbackProgress();
                    auto marker = cellRect;
                    if (feedback_ && feedback_->kind == mazelab::FeedbackKind::LockedGate &&
                        feedback_->entered == position)
                        marker.translate(std::sin(feedbackProgress() * 6 * 3.14159) * cellSize *
                                             0.05 * (1 - feedbackProgress()),
                                         0);
                    drawGateMarker(painter, marker, openness);
                    continue;
                }
                if (special->kind == mazelab::SpecialKind::Trap) {
                    drawTrapMarker(painter, cellRect);
                    continue;
                }
                QString label;
                QColor background;
                QColor foreground = Qt::white;

                switch (special->kind) {
                case mazelab::SpecialKind::Key:
                    break;

                case mazelab::SpecialKind::Door:
                    break;

                case mazelab::SpecialKind::Portal:
                    break;

                case mazelab::SpecialKind::Trap:
                    break;

                case mazelab::SpecialKind::Switch:
                    break;

                case mazelab::SpecialKind::Gate:
                    break;
                }

                const double markerSize = cellSize * 0.76;

                QRectF markerRect(cellRect.center().x() - markerSize / 2,
                                  cellRect.center().y() - markerSize / 2, markerSize, markerSize);

                painter.setBrush(background);
                painter.setPen(Qt::NoPen);
                painter.drawRoundedRect(markerRect, 5, 5);

                painter.save();
                QFont font = painter.font();
                font.setBold(true);
                font.setPointSizeF(std::max(7.0, cellSize * 0.22));
                painter.setFont(font);

                painter.setPen(foreground);
                painter.drawText(markerRect, Qt::AlignCenter, label);
                painter.restore();
            }
        }
    }

    drawWalls(painter, *maze_, QPointF(left, top), cellSize);
    // ===== Game Mode：绘制玩家 =====

    if (playerPosition_ && maze_->contains(*playerPosition_)) {
        const QPointF center(left + (playerPosition_->col + 0.5) * cellSize,
                             top + (playerPosition_->row + 0.5) * cellSize);
        // Small bundled-by-code pixel explorer; no external sprite dependency.
        const char* sprite[]{"....OOOO....", "...OTTTTO...", "..OTTTTTTO..", "..OTSSSTTO..",
                             "..OSSESSO...", "..OOSSSOO...", "...ODDTO....", "..OTTTTTO...",
                             "..OTTTTTO...", "...OTTOO....", "...OBBO.....", "...OOOO....."};
        const double unit = cellSize * 0.065;
        painter.setPen(Qt::NoPen);
        for (int r = 0; r < 12; ++r)
            for (int c = 0; c < 12; ++c) {
                const char ch = sprite[r][c];
                if (ch == '.')
                    continue;
                const QColor color = ch == 'O'   ? QColor("#102029")
                                     : ch == 'T' ? QColor("#61c2ba")
                                     : ch == 'D' ? QColor("#327a7c")
                                     : ch == 'S' ? QColor("#f1d39b")
                                     : ch == 'E' ? QColor("#292c36")
                                                 : QColor("#ba965c");
                painter.fillRect(QRectF(center.x() + (c - 6) * unit, center.y() + (r - 6) * unit,
                                        unit + 0.15, unit + 0.15),
                                 color);
            }
    }
    if (feedback_) {
        using mazelab::FeedbackKind;
        const auto& f = *feedback_;
        const double t = feedbackProgress();
        const QColor color = f.kind == FeedbackKind::Trap     ? QColor("#ff7169")
                             : f.kind == FeedbackKind::Portal ? QColor("#b9a1ff")
                                                              : QColor("#ffe08a");
        auto cellBox = [&](Position pos) {
            return QRectF(left + pos.col * cellSize, top + pos.row * cellSize, cellSize, cellSize);
        };
        auto pulse = [&](Position pos) {
            if (!maze_->contains(pos))
                return;
            auto box = cellBox(pos).adjusted(2, 2, -2, -2);
            QColor fill = color;
            fill.setAlphaF((1 - t) * 0.28);
            painter.fillRect(box, fill);
            painter.setPen(QPen(color, 2));
            painter.setBrush(Qt::NoBrush);
            painter.setOpacity(0.35 + 0.65 * (1 - t));
            painter.drawRect(box);
            painter.setOpacity(1);
        };
        pulse(f.entered);
        for (auto pos : f.related)
            pulse(pos);
        if (f.kind == FeedbackKind::Portal)
            pulse(f.after);
        auto caption = [&](QPointF at, const QString& text, bool fading) {
            painter.save();
            QFont font = painter.font();
            font.setPixelSize(14);
            font.setBold(true);
            painter.setFont(font);
            const double w =
                std::min<double>(width() - 8, painter.fontMetrics().horizontalAdvance(text) + 16);
            QRectF box(std::clamp(at.x() - w / 2, 4.0, std::max(4.0, width() - w - 4)),
                       std::clamp(at.y(), 4.0, std::max(4.0, height() - 28.0)), w, 24);
            if (fading)
                painter.setOpacity(1 - t * 0.8);
            painter.fillRect(box, QColor(24, 26, 32, 230));
            painter.setPen(color);
            painter.drawText(box, Qt::AlignCenter, text);
            painter.restore();
        };
        if (f.kind == FeedbackKind::Portal) {
            caption(cellBox(f.entered).center(), QString("Entry %1").arg(f.id + 1), false);
            caption(cellBox(f.after).center(), QString("Exit %1").arg(f.id + 1), false);
        }
        const auto at = f.kind == FeedbackKind::Trap
                            ? cellBox(f.entered).center() - QPointF(0, 16 + t * 22)
                            : QPointF(width() / 2.0, 4);
        caption(at, QString::fromStdString(f.text), f.kind == FeedbackKind::Trap);
    }
}

void MazeView::showFeedback(const mazelab::MechanismFeedback& feedback) {
    if (feedback_ &&
        (feedback.kind == mazelab::FeedbackKind::LockedDoor ||
         feedback.kind == mazelab::FeedbackKind::LockedGate) &&
        feedback_->kind == feedback.kind && feedback_->entered == feedback.entered)
        return;
    feedback_ = feedback;
    feedbackAge_ = feedbackPaused_ && feedback.kind == mazelab::FeedbackKind::Switch ? 150 : 0;
    if (!feedbackPaused_) {
        feedbackClock_.restart();
        feedbackTimer_.start();
    }
    emit feedbackChanged();
    update();
}
void MazeView::clearFeedback() {
    feedbackTimer_.stop();
    feedback_.reset();
    feedbackAge_ = 0;
    emit feedbackChanged();
    update();
}
void MazeView::pauseFeedback(bool paused) {
    if (feedbackPaused_ == paused)
        return;
    feedbackPaused_ = paused;
    if (paused)
        feedbackTimer_.stop();
    else if (feedback_) {
        feedbackClock_.restart();
        feedbackTimer_.start();
    }
}
void MazeView::advanceFeedback(int milliseconds) {
    if (!feedback_)
        return;
    feedbackAge_ += std::max(0, milliseconds);
    if (feedbackAge_ >= feedback_->durationMs) {
        clearFeedback();
        return;
    }
    emit feedbackChanged();
    update();
}
double MazeView::feedbackProgress() const {
    return feedback_ ? std::clamp(double(feedbackAge_) / feedback_->durationMs, 0.0, 1.0) : 1.0;
}
QPixmap MazeView::keyIcon(int id, int size) {
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter painter(&pix);
    drawKeyMarker(painter, QRectF(0, 0, size, size), id);
    return pix;
}
