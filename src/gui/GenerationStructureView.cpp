#include "gui/GenerationStructureView.h"
#include "gui/GameTheme.h"
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>
using namespace mazelab;
namespace {
const QColor gold("#EBC66F"), muted("#9AA8B8"), ink("#D5D9E2");
void arrow(QPainter& p, QPointF a, QPointF b, bool active = false) {
    p.setPen(QPen(active ? gold : QColor("#67717d"), 1.25));
    p.drawLine(a, b);
    const double angle = std::atan2(b.y() - a.y(), b.x() - a.x());
    const QPointF left = b - QPointF(std::cos(angle - .5) * 6, std::sin(angle - .5) * 6);
    const QPointF right = b - QPointF(std::cos(angle + .5) * 6, std::sin(angle + .5) * 6);
    p.drawLine(b, left);
    p.drawLine(b, right);
}
void node(QPainter& p, QRectF box, const QString& label, bool active) {
    p.setBrush(active ? QColor("#48412f") : QColor("#29333f"));
    p.setPen(QPen(active ? gold : QColor("#697581"), active ? 1.4 : 1));
    p.drawRoundedRect(box, 4, 4);
    p.setPen(active ? QColor("#f2dba6") : ink);
    p.drawText(box, Qt::AlignCenter, label);
}
} // namespace
GenerationStructureView::GenerationStructureView(bool prim, QWidget* parent)
    : QWidget(parent), prim_(prim) {
    setMinimumSize(210, 110);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(132);
    setToolTip(prim ? "Real heap array links: children of index i are 2i+1 and 2i+2. Only the "
                      "first three entries are drawn; Details contains the complete array. "
                      "Adjusting frames may violate heap order."
                    : "DSU internal parent links. These arrows are not maze passages. Details "
                      "contains every parent link.");
}
void GenerationStructureView::setFrame(const GenerationReplayState* state, const StepEvent* event,
                                       bool incomplete) {
    state_ = state;
    event_ = event;
    incomplete_ = incomplete;
    nodes_.clear();
    operation_ = "Ready";
    if (state_) {
        operation_ = QString::fromStdString(state_->action);
        if (!prim_) {
            if (event_)
                if (const auto* u = std::get_if<UnionPayload>(&event_->payload)) {
                    if (event_->kind == StepKind::FindStart) {
                        operation_ = "Find Root";
                        nodes_.push_back(u->element);
                        for (std::size_t i = 0; i < state_->parents.size() && nodes_.size() < 4;
                             ++i) {
                            const auto n = nodes_.back();
                            if (n >= state_->parents.size() || state_->parents[n] == n)
                                break;
                            nodes_.push_back(state_->parents[n]);
                        }
                    } else if (event_->kind == StepKind::ParentChange) {
                        operation_ = u->oldParent == u->element ? "Union" : "Path Compression";
                        nodes_ = {u->element, u->newParent};
                    } else if (event_->kind == StepKind::UnionDone) {
                        operation_ = "Union";
                        nodes_ = {u->element, u->newParent};
                    }
                }
            if (nodes_.empty() && event_ && event_->kind == StepKind::ConsiderEdge)
                nodes_ = {state_->rootA, state_->rootB};
            if (nodes_.empty() && state_->rejected && state_->edge) {
                operation_ = "Edge Rejected";
                nodes_ = {state_->rootA, state_->rootB};
            } else if (nodes_.empty() && state_->lastUnion && !state_->finished) {
                nodes_ = {state_->lastUnion->element, state_->lastUnion->newParent};
            } else if (nodes_.empty() && state_->edge)
                nodes_ = {state_->root(state_->rootA), state_->root(state_->rootB)};
            else if (nodes_.empty() && !state_->parents.empty())
                nodes_ = {state_->root(0)};
        } else if (event_) {
            if (event_->kind == StepKind::HeapPush)
                operation_ = "Heap Push / adjusting";
            else if (event_->kind == StepKind::HeapPop)
                operation_ = "Heap Pop / adjusting";
            else if (event_->kind == StepKind::HeapSwap)
                operation_ = "Heap Swap / adjusting";
        }
    }
    if (incomplete_)
        operation_ = "Trace incomplete";
    QString description = operation_;
    if (state_) {
        if (prim_) {
            description +=
                QString("; Heap Size: %1; array root and children: ").arg(state_->heap.size());
            for (std::size_t i = 0; i < std::min<std::size_t>(3, state_->heap.size()); ++i)
                description += QString("[%1] #%2 w%3; ")
                                   .arg(i)
                                   .arg(state_->heap[i].entryId)
                                   .arg(state_->heap[i].priority);
        } else {
            description += QString("; Components: %1; DSU parent links: ").arg(state_->components);
            for (auto n : nodes_)
                description += QString::number(n) + " ";
        }
    }
    setAccessibleName(prim_ ? "Prim heap view" : "Kruskal union find view");
    setAccessibleDescription(description);
    update();
}
std::vector<std::uint64_t> GenerationStructureView::displayedHeapEntries() const {
    std::vector<std::uint64_t> ids;
    if (state_ && prim_)
        for (std::size_t i = 0; i < std::min<std::size_t>(3, state_->heap.size()); ++i)
            ids.push_back(state_->heap[i].entryId);
    return ids;
}
void GenerationStructureView::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(1, height() / 96.0);
    auto body = font();
    body.setPixelSize(14);
    p.setFont(body);
    if (!state_) {
        p.setPen(muted);
        p.drawText(rect(), Qt::AlignCenter, "Waiting for generation");
        return;
    }
    const QString count = QString(prim_ ? "Heap: %1" : "Components: %1")
                              .arg(prim_ ? state_->heap.size() : state_->components);
    p.setPen(ink);
    p.drawText(QRectF(0, 20, 130, 66), Qt::AlignVCenter | Qt::AlignLeft, count);
    const double left = std::min(126.0, width() * .29), right = width() - 4;
    if (prim_) {
        const double center = (left + right) / 2;
        if (state_->heap.empty()) {
            p.setPen(muted);
            p.drawText(QRectF(left, 20, right - left, 60), Qt::AlignCenter, "Empty heap");
        } else {
            const double w = std::min(76.0, (right - left - 22) / 2), h = 31;
            const std::array<QPointF, 3> positions{QPointF(center, 22),
                                                   QPointF(center - (right - left) * .24, 70),
                                                   QPointF(center + (right - left) * .24, 70)};
            const auto n = std::min<std::size_t>(3, state_->heap.size());
            for (std::size_t i = 1; i < n; ++i)
                arrow(p, positions[0] + QPointF(0, h / 2), positions[i] - QPointF(0, h / 2));
            const auto* change = event_ ? std::get_if<HeapPayload>(&event_->payload) : nullptr;
            for (std::size_t i = 0; i < n; ++i) {
                const auto& value = state_->heap[i];
                const bool hot =
                    change && (change->index == i ||
                               (event_->kind == StepKind::HeapSwap && change->otherIndex == i));
                node(p, QRectF(positions[i] - QPointF(w / 2, h / 2), QSizeF(w, h)),
                     QString("#%1\nw%2").arg(value.entryId).arg(value.priority), hot);
            }
            if (change) {
                p.setPen(gold);
                auto small = body;
                small.setPixelSize(12);
                p.setFont(small);
                QString operation;
                if (event_->kind == StepKind::HeapPop)
                    operation = QString("Popped #%1").arg(change->entryId);
                else if (event_->kind == StepKind::HeapPush)
                    operation = QString("Push #%1 [%2]").arg(change->entryId).arg(change->index);
                else if (event_->kind == StepKind::HeapSwap)
                    operation =
                        QString("Swap [%1] / [%2]").arg(change->index).arg(change->otherIndex);
                p.drawText(QRectF(0, 65, left - 4, 25), Qt::AlignLeft | Qt::AlignBottom, operation);
            }
        }
    } else {
        const auto n = nodes_.size();
        const double w =
            std::min(62.0, (right - left - std::max(0.0, static_cast<double>(n) - 1) * 22) /
                               std::max<std::size_t>(1, n));
        const double total = n * w + (n ? n - 1 : 0) * 22;
        const double start = left + (right - left - total) / 2;
        for (std::size_t i = 0; i < n; ++i) {
            const QRectF box(start + i * (w + 22), 34, w, 32);
            const bool hot = event_ && (event_->kind == StepKind::ParentChange ||
                                        event_->kind == StepKind::UnionDone);
            node(p, box, QString::number(nodes_[i]), hot);
            if (i) {
                // Rejected edges show equality, never invent a parent relationship.
                if (state_->rejected) {
                    p.setPen(muted);
                    p.drawText(QRectF(box.left() - 22, 34, 22, 32), Qt::AlignCenter, "=");
                } else if (nodes_[i - 1] == nodes_[i]) {
                    p.setPen(muted);
                    p.drawText(QRectF(box.left() - 22, 34, 22, 32), Qt::AlignCenter, "=");
                } else if (nodes_[i - 1] < state_->parents.size() &&
                           state_->parents[nodes_[i - 1]] == nodes_[i])
                    arrow(p, QPointF(box.left() - 22, 50), QPointF(box.left() - 3, 50), hot);
                else {
                    p.setPen(muted);
                    p.drawText(QRectF(box.left() - 22, 34, 22, 32), Qt::AlignCenter, "·");
                }
            }
        }
        p.setPen(muted);
        auto small = body;
        small.setPixelSize(12);
        p.setFont(small);
        p.drawText(QRectF(left, 74, right - left, 18), Qt::AlignCenter,
                   "DSU internal parent links");
    }
}
