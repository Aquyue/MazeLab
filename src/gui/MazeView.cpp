#include "gui/MazeView.h"
#include <QImage>
#include <QFont>
#include <QPainter>
#include <QPaintEvent>
#include <algorithm>
#include <QLayout>
#include <QSizePolicy>

namespace {

using mazelab::Direction;
using mazelab::Maze;
using mazelab::Position;

constexpr int tileSize = 16;
constexpr double wallRatio = 0.25;

QRect tile(int column, int row) {
    return QRect(column * tileSize, row * tileSize, tileSize, tileSize);
}

const QImage& dungeonAtlas() {
    static const QImage atlas(QStringLiteral(":/pixel_dungeon/walls_floor.png"));
    return atlas;
}

bool hasWall(const Maze& maze, Position cell, Direction direction) {
    return maze.contains(cell)
        && (maze.cell(cell).walls & static_cast<unsigned>(direction)) != 0;
}

bool horizontalWall(const Maze& maze, int row, int col) {
    return col >= 0 && col < maze.cols()
        && (hasWall(maze, {row, col}, Direction::Up)
            || hasWall(maze, {row - 1, col}, Direction::Down));
}

bool verticalWall(const Maze& maze, int row, int col) {
    return row >= 0 && row < maze.rows()
        && (hasWall(maze, {row, col}, Direction::Left)
            || hasWall(maze, {row, col - 1}, Direction::Right));
}

void drawFloor(QPainter& painter, const QRectF& target, Position position) {
    // Four forest-grey flagstones in the CraftPix Tiled atlas.
    const int variant = (position.row * 3 + position.col + position.row / 2 + position.col / 3) % 4;
    painter.fillRect(target, QColor(variant < 2 ? "#858ea6" : "#7d879f"));
    if (!dungeonAtlas().isNull()) {
        painter.drawImage(target, dungeonAtlas(), tile(7 + variant % 2, 13 + variant / 2));
    }
}

void drawStartMarker(QPainter& p, const QRectF& cell) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    p.fillRect(QRectF(c.x()-4*u,c.y()+2*u,8*u,2*u), QColor("#274b47"));
    p.fillRect(QRectF(c.x()-3*u,c.y()+u,6*u,u), QColor("#79d6a2"));
    p.fillRect(QRectF(c.x()-u,c.y()-4*u,u,6*u), QColor("#263b35"));
    p.fillRect(QRectF(c.x(),c.y()-4*u,3*u,2*u), QColor("#a5efb8"));
    p.fillRect(QRectF(c.x(),c.y()-2*u,2*u,2*u), QColor("#63bc8e"));
}

void drawGoalMarker(QPainter& p, const QRectF& cell) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    p.fillRect(QRectF(c.x()-4*u,c.y()-4*u,8*u,u), QColor("#542d32"));
    p.fillRect(QRectF(c.x()-4*u,c.y()-3*u,2*u,7*u), QColor("#e9a650"));
    p.fillRect(QRectF(c.x()+2*u,c.y()-3*u,2*u,7*u), QColor("#e9a650"));
    p.fillRect(QRectF(c.x()-3*u,c.y()+3*u,6*u,u), QColor("#542d32"));
    p.fillRect(QRectF(c.x()-u,c.y()-u,2*u,3*u), QColor("#ffe19a"));
}

void drawKeyMarker(QPainter& p, const QRectF& cell, int id) {
    const double u = cell.width() / 16.0;
    const QPointF c = cell.center();
    const QColor gold = id % 2 ? QColor("#f1c96b") : QColor("#ffe08a");
    p.fillRect(QRectF(c.x()-5*u,c.y()-4*u,6*u,u), QColor("#3a2d23"));
    p.fillRect(QRectF(c.x()-6*u,c.y()-3*u,2*u,5*u), QColor("#3a2d23"));
    p.fillRect(QRectF(c.x()-5*u,c.y()+2*u,6*u,u), QColor("#3a2d23"));
    p.fillRect(QRectF(c.x()-4*u,c.y()-3*u,4*u,4*u), gold);
    p.fillRect(QRectF(c.x()-3*u,c.y()-2*u,2*u,2*u), QColor("#57432b"));
    p.fillRect(QRectF(c.x(),c.y()-u,6*u,2*u), gold);
    p.fillRect(QRectF(c.x()+4*u,c.y()+u,2*u,2*u), gold);
}

void drawSwitchMarker(QPainter& p, const QRectF& cell, bool on) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    const QColor stone = on ? QColor("#407e67") : QColor("#626675");
    p.fillRect(QRectF(c.x()-4*u,c.y()+2*u,8*u,2*u), QColor("#292d38"));
    p.fillRect(QRectF(c.x()-3*u,c.y()+u,6*u,2*u), stone);
    p.fillRect(QRectF(c.x()-u,c.y()-2*u,u,4*u), QColor("#292d38"));
    p.fillRect(QRectF(c.x()-2*u,c.y()-4*u,3*u,3*u), on ? QColor("#f5d779") : QColor("#b2b5bd"));
    p.fillRect(QRectF(c.x()-u,c.y()-3*u,u,u), QColor("#fff0b0"));
}

void drawPortalMarker(QPainter& p, const QRectF& cell, int id) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    const QColor glow = id % 2 ? QColor("#cf8cff") : QColor("#8ea4ff");
    p.fillRect(QRectF(c.x()-3*u,c.y()-5*u,6*u,u), QColor("#332750"));
    p.fillRect(QRectF(c.x()-4*u,c.y()-4*u,2*u,7*u), glow);
    p.fillRect(QRectF(c.x()+2*u,c.y()-4*u,2*u,7*u), glow);
    p.fillRect(QRectF(c.x()-3*u,c.y()+3*u,6*u,u), QColor("#332750"));
    p.fillRect(QRectF(c.x()-2*u,c.y()-3*u,4*u,5*u), QColor("#29364f"));
    p.fillRect(QRectF(c.x()-u,c.y()-2*u,2*u,3*u), QColor("#9de5ff"));
}

void drawTrapMarker(QPainter& p, const QRectF& cell) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    p.fillRect(QRectF(c.x()-5*u,c.y()+3*u,10*u,u), QColor("#29252c"));
    for (int i = -2; i <= 2; ++i) {
        const double x = c.x() + i * 2*u;
        p.fillRect(QRectF(x-u,c.y()-2*u,2*u,5*u), QColor("#3b2730"));
        p.fillRect(QRectF(x-u,c.y()-3*u,u,2*u), QColor("#e47b46"));
        p.fillRect(QRectF(x-u,c.y()-3*u,u,u), QColor("#ffd07a"));
    }
}

void drawDoorMarker(QPainter& p, const QRectF& cell, bool unlocked) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    const QColor wood = unlocked ? QColor("#9b6940") : QColor("#65412f");
    p.fillRect(QRectF(c.x()-4*u,c.y()-5*u,8*u,10*u), QColor("#29232a"));
    p.fillRect(QRectF(c.x()-3*u,c.y()-4*u,6*u,8*u), wood);
    p.fillRect(QRectF(c.x()-2*u,c.y()-3*u,u,6*u), QColor("#bd8750"));
    p.fillRect(QRectF(c.x()+u,c.y()-3*u,u,6*u), QColor("#4b342d"));
    p.fillRect(QRectF(c.x()+2*u,c.y(),u,2*u), unlocked ? QColor("#ffe18b") : QColor("#e9bb58"));
    if (unlocked) p.fillRect(QRectF(c.x()+3*u,c.y()-4*u,u,7*u), QColor("#d59a56"));
}

void drawGateMarker(QPainter& p, const QRectF& cell, bool open) {
    const double u = cell.width() / 12.0;
    const QPointF c = cell.center();
    p.fillRect(QRectF(c.x()-5*u,c.y()+4*u,10*u,u), QColor("#30323a"));
    const int top = open ? -5 : -4;
    const int bottom = open ? -2 : 4;
    for (int i = -3; i <= 3; i += 2) {
        p.fillRect(QRectF(c.x()+i*u,c.y()+top*u,u,(bottom-top)*u), QColor("#353946"));
        p.fillRect(QRectF(c.x()+(i+0.3)*u,c.y()+top*u,u,(bottom-top)*u), QColor("#b4a17a"));
    }
    p.fillRect(QRectF(c.x()-5*u,c.y()+top*u,10*u,u), QColor("#c7ad78"));
}

void drawWallPiece(QPainter& painter, const QRectF& target, const QRect& source) {
    painter.fillRect(target, QColor("#393448"));
    if (!dungeonAtlas().isNull()) {
        painter.drawImage(target, dungeonAtlas(), source);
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
            const bool horizontal = horizontalWall(maze, row, col)
                                 || horizontalWall(maze, row, col - 1);
            const bool vertical = verticalWall(maze, row, col)
                               || verticalWall(maze, row - 1, col);
            if (horizontal && vertical) {
                const double x = origin.x() + col * cellSize;
                const double y = origin.y() + row * cellSize;
                drawWallPiece(painter, QRectF(x - half, y - half, width, width), cornerStone);
            }
        }
    }
}

} // namespace

void MazeView::clearSearch() { discovered_.clear(); expanded_.clear(); current_.reset(); path_.clear(); collectedKeysMask_ = 0; switchesMask_ = 0; update(); }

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
    if (collectedKeysMask_ == mask) return;
    collectedKeysMask_ = mask;
    update();
}
void MazeView::setSwitchesMask(std::uint32_t mask) {
    if (switchesMask_ == mask) return;
    switchesMask_ = mask;
    update();
}
void MazeView::applyEvent(const mazelab::StepEvent& e) {
    // 处理普通搜索状态事件
    if (const auto* s = std::get_if<mazelab::StatePayload>(&e.payload)) {
        if (e.kind == mazelab::StepKind::DiscoverState) {
            discovered_.insert(s->pos);
        }
        if (e.kind == mazelab::StepKind::ExpandState) {
            expanded_.insert(s->pos);
            current_ = s->pos;
            collectedKeysMask_ = s->keysMask;
            switchesMask_ = s->switchesMask;
        }
        // BFS：队列弹出节点
        if (e.kind == mazelab::StepKind::QueuePop) {
            current_ = s->pos;
            collectedKeysMask_ = s->keysMask;
            switchesMask_ = s->switchesMask;
        }
        // DFS：节点进入搜索栈
        if (e.kind == mazelab::StepKind::StackPush) {
            current_ = s->pos;
            collectedKeysMask_ = s->keysMask;
            switchesMask_ = s->switchesMask;
        }
    }
    // 处理 A* 优先队列事件
    if (const auto* h = std::get_if<mazelab::HeapPayload>(&e.payload)) {
        if (e.kind == mazelab::StepKind::HeapPop) {
            current_ = h->state.pos;
            collectedKeysMask_ = h->state.keysMask;
            switchesMask_ = h->state.switchesMask;
        }
    }
    // 触发迷宫重新绘制
    update();
}
void MazeView::setFinalPath(const std::vector<mazelab::Position>& path) { path_ = path; update(); }

MazeView::MazeView(QWidget* parent) : QWidget(parent) {
    setMinimumSize(320, 320);
    // 允许迷宫绘制区域随父窗口自动伸缩
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAutoFillBackground(true);
    QPalette colors = palette();
    colors.setColor(QPalette::Window, QColor(QStringLiteral("#f8fafc")));
    setPalette(colors);
}

void MazeView::setMaze(const mazelab::Maze& maze) {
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
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("尚未载入迷宫"));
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

            if (discovered_.count(position))
                painter.fillRect(cellRect, QColor(56, 189, 248, 100));
            if (expanded_.count(position))
                painter.fillRect(cellRect, QColor(251, 191, 36, 110));
            if (std::find(path_.begin(), path_.end(), position) != path_.end())
                painter.fillRect(cellRect, QColor(34, 197, 94, 150));
            const bool isStart = (position == maze_->start);
            const bool isGoal = (position == maze_->goal);
            if (current_ && *current_ == position) {
                painter.fillRect(cellRect, QColor(244, 63, 94, 190));
            }
            if (isStart) drawStartMarker(painter, cellRect);
            if (isGoal) drawGoalMarker(painter, cellRect);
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
                    drawDoorMarker(painter, cellRect, unlocked);
                    continue;
                }
                if (special->kind == mazelab::SpecialKind::Gate) {
                    const bool open = special->id >= 0 && special->id < 32 &&
                                      (switchesMask_ & (1u << special->id));
                    drawGateMarker(painter, cellRect, open);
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
                case mazelab::SpecialKind::Key: break;

                case mazelab::SpecialKind::Door: break;

                case mazelab::SpecialKind::Portal: break;

                case mazelab::SpecialKind::Trap: break;

                case mazelab::SpecialKind::Switch: break;

                case mazelab::SpecialKind::Gate: break;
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

    if (playerPosition_) {

        const int playerRow = playerPosition_->row;
        const int playerCol = playerPosition_->col;

        // 确认玩家位置在迷宫范围内
        if (playerRow >= 0 && playerRow < maze_->rows() && playerCol >= 0 &&
            playerCol < maze_->cols()) {

            // 计算玩家所在格子的中心
            const QPointF center(left + (playerCol + 0.5) * cellSize,
                                 top + (playerRow + 0.5) * cellSize);

            // 玩家圆形标记大小
            const double radius = cellSize * 0.28;

            // 开启抗锯齿，让圆形更加平滑
            painter.setRenderHint(QPainter::Antialiasing, true);

            // 白色外边框
            painter.setPen(QPen(QColor("#FFFFFF"), std::max(1.5, cellSize * 0.06)));

            // 蓝色玩家角色
            painter.setBrush(QColor("#2563EB"));

            painter.drawEllipse(center, radius, radius);

            // 恢复原来的绘制设置
            painter.setRenderHint(QPainter::Antialiasing, false);
        }
    }
}


