#include "gui/GenerationStructureView.h"
#include "gui/GameTheme.h"
#include <QFontMetricsF>
#include <QPainter>
#include <algorithm>
#include <array>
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
    // Adapt layout coordinates to the available height without scaling the font.
    const auto y = [this](double value) { return value * height() / 96.0; };
    auto body = font();
    body.setPixelSize(14);
    p.setFont(body);
    if (!state_) {
        p.setPen(muted);
        p.drawText(rect(), Qt::AlignCenter, "Waiting for generation");
        return;
    }
    auto small = body;
    small.setPixelSize(12);
    const QFontMetricsF bodyMetrics(body, this);
    const QFontMetricsF smallMetrics(small, this);
    const QString count = QString(prim_ ? "Heap: %1" : "Components: %1")
                              .arg(prim_ ? state_->heap.size() : state_->components);
    const double countWidth = bodyMetrics.horizontalAdvance(count) + 2;
    const double right = width() - 4;

    if (prim_) {
        const auto* change = event_ ? std::get_if<HeapPayload>(&event_->payload) : nullptr;
        QString operation;
        if (change) {
            if (event_->kind == StepKind::HeapPop)
                operation = QString("Popped #%1").arg(change->entryId);
            else if (event_->kind == StepKind::HeapPush)
                operation = QString("Push #%1 [%2]").arg(change->entryId).arg(change->index);
            else if (event_->kind == StepKind::HeapSwap)
                operation = QString("Swap [%1] / [%2]").arg(change->index).arg(change->otherIndex);
        }
        std::array<QString, 3> labels;
        const auto n = std::min(labels.size(), state_->heap.size());
        double minNodeWidth = 0;
        for (std::size_t i = 0; i < n; ++i) {
            const auto& value = state_->heap[i];
            const auto entry = QString("#%1").arg(value.entryId);
            const auto weight = QString("w%1").arg(value.priority);
            labels[i] = entry + '\n' + weight;
            minNodeWidth = std::max({minNodeWidth, bodyMetrics.horizontalAdvance(entry) + 12,
                                    bodyMetrics.horizontalAdvance(weight) + 12});
        }
        const double operationWidth = smallMetrics.horizontalAdvance(operation) + 2;
        const double side = std::max({countWidth + 8, operationWidth + 8,
                                      std::min(126.0, width() * .29)});
        const bool stacked = right - side < std::max(90.0, 2 * minNodeWidth + 12);
        const double left = stacked ? 0 : side;
        const double center = (left + right) / 2;
        p.setPen(ink);
        p.drawText(stacked ? QRectF(0, 0, countWidth, y(20))
                           : QRectF(0, y(20), countWidth, y(66)),
                   Qt::AlignVCenter | Qt::AlignLeft, count);
        if (n == 0) {
            p.setPen(muted);
            p.drawText(QRectF(left, y(20), right - left, y(60)), Qt::AlignCenter, "Empty heap");
            return;
        }
        const double w = std::min(76.0, (right - left - 12) * .46), h = y(31);
        const double spread = (right - left) * .24;
        const double childY = y(stacked ? 77 : 70);
        const std::array<QPointF, 3> positions{
            QPointF(center, y(stacked ? 36 : 22)), QPointF(center - spread, childY),
            QPointF(center + spread, childY)};
        for (std::size_t i = 1; i < n; ++i)
            arrow(p, positions[0] + QPointF(0, h / 2), positions[i] - QPointF(0, h / 2));
        for (std::size_t i = 0; i < n; ++i) {
            const bool hot =
                change && (change->index == i ||
                           (event_->kind == StepKind::HeapSwap && change->otherIndex == i));
            node(p, QRectF(positions[i] - QPointF(w / 2, h / 2), QSizeF(w, h)), labels[i], hot);
        }
        if (!operation.isEmpty()) {
            p.setPen(gold);
            p.setFont(small);
            const QRectF operationBox = stacked ? QRectF(countWidth + 8, 0, right - countWidth - 8, y(20))
                                                 : QRectF(0, y(65), side - 4, y(25));
            p.drawText(operationBox, stacked ? Qt::AlignRight | Qt::AlignVCenter
                                              : Qt::AlignLeft | Qt::AlignBottom, operation);
        }
        return;
    }

    const auto caption = QStringLiteral("DSU internal parent links");
    const auto n = nodes_.size();
    const auto gaps = n > 0 ? n - 1 : 0;
    double minNodeWidth = 0;
    for (auto id : nodes_)
        minNodeWidth = std::max(minNodeWidth,
                                bodyMetrics.horizontalAdvance(QString::number(id)) + 12);
    const double side = std::max(countWidth + 8, std::min(126.0, width() * .29));
    const bool stacked = right - side < std::max(smallMetrics.horizontalAdvance(caption) + 4,
                                                 n * minNodeWidth + gaps * 22);
    const double left = stacked ? 0 : side;
    const double gap = gaps ? std::clamp((right - left - n * minNodeWidth) / gaps, 12.0, 22.0) : 0;
    const double w = std::min(62.0, (right - left - gaps * gap) / std::max<std::size_t>(1, n));
    const double total = n * w + gaps * gap;
    const double start = left + (right - left - total) / 2;
    p.setPen(ink);
    p.drawText(stacked ? QRectF(0, 0, countWidth, y(20))
                       : QRectF(0, y(20), countWidth, y(66)),
               Qt::AlignVCenter | Qt::AlignLeft, count);
    for (std::size_t i = 0; i < n; ++i) {
        const QRectF box(start + i * (w + gap), y(34), w, y(32));
        const bool hot = event_ && (event_->kind == StepKind::ParentChange ||
                                    event_->kind == StepKind::UnionDone);
        node(p, box, QString::number(nodes_[i]), hot);
        if (i == 0)
            continue;
        const QRectF link(box.left() - gap, box.top(), gap, box.height());
        if (!state_->rejected && nodes_[i - 1] != nodes_[i] &&
            nodes_[i - 1] < state_->parents.size() &&
            state_->parents[nodes_[i - 1]] == nodes_[i]) {
            arrow(p, QPointF(link.left(), box.center().y()),
                  QPointF(link.right() - 3, box.center().y()), hot);
        } else {
            p.setPen(muted);
            p.drawText(link, Qt::AlignCenter,
                       state_->rejected || nodes_[i - 1] == nodes_[i] ? "=" : "·");
        }
    }
    p.setPen(muted);
    p.setFont(small);
    p.drawText(QRectF(left, y(74), right - left, y(18)), Qt::AlignCenter, caption);
}
