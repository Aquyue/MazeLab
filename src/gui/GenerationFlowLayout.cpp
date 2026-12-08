#include "gui/GenerationFlowLayout.h"
#include <QWidget>
GenerationFlowLayout::GenerationFlowLayout(QWidget* parent) : QLayout(parent) {
    setContentsMargins(0, 0, 0, 0);
    setSpacing(8);
}
GenerationFlowLayout::~GenerationFlowLayout() {
    while (auto* item = takeAt(0))
        delete item;
}
void GenerationFlowLayout::addItem(QLayoutItem* item) {
    items_.append(item);
}
int GenerationFlowLayout::count() const {
    return items_.size();
}
QLayoutItem* GenerationFlowLayout::itemAt(int i) const {
    return items_.value(i);
}
QLayoutItem* GenerationFlowLayout::takeAt(int i) {
    return i >= 0 && i < items_.size() ? items_.takeAt(i) : nullptr;
}
Qt::Orientations GenerationFlowLayout::expandingDirections() const {
    return {};
}
QSize GenerationFlowLayout::sizeHint() const {
    return minimumSize();
}
QSize GenerationFlowLayout::minimumSize() const {
    QSize size;
    for (auto* item : items_)
        if (!item->isEmpty())
            size = size.expandedTo(item->minimumSize());
    const auto m = contentsMargins();
    return size + QSize(m.left() + m.right(), m.top() + m.bottom());
}
int GenerationFlowLayout::heightForWidth(int width) const {
    return arrange(QRect(0, 0, width, 0), false);
}
void GenerationFlowLayout::setGeometry(const QRect& rect) {
    QLayout::setGeometry(rect);
    arrange(rect, true);
}
int GenerationFlowLayout::arrange(const QRect& rect, bool apply) const {
    const auto m = contentsMargins();
    const auto area = rect.marginsRemoved(m);
    int x = area.left(), y = area.top(), lineHeight = 0;
    for (auto* item : items_) {
        if (item->isEmpty())
            continue;
        const QSize size = item->sizeHint().expandedTo(item->minimumSize());
        if (x > area.left() && x + size.width() > area.right() + 1) {
            x = area.left();
            y += lineHeight + spacing();
            lineHeight = 0;
        }
        if (item->widget() && item->widget()->property("flowAlignEnd").toBool())
            x = qMax(x, area.right() + 1 - size.width());
        if (apply)
            item->setGeometry(QRect(QPoint(x, y), size));
        x += size.width() + spacing();
        lineHeight = qMax(lineHeight, size.height());
    }
    return y + lineHeight - rect.top() + m.bottom();
}
