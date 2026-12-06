#include "generation/UnionFind.h"
#include "generation/MazeGenerator.h"

namespace mazelab {

UnionFind::UnionFind(std::size_t count, EventEmitter* events)
    : parent_(count), size_(count, 1), setCount_(count), events_(events) {
    for (std::size_t i = 0; i < count; ++i)
        parent_[i] = i;
}

bool UnionFind::contains(std::size_t index) const {
    return index < parent_.size();
}

std::size_t UnionFind::parentOf(std::size_t index) const {
    return index < parent_.size() ? parent_[index] : index;
}

std::size_t UnionFind::rootOf(std::size_t index) {
    std::size_t root = index;
    while (parent_[root] != root)
        root = parent_[root];
    while (parent_[index] != root) {
        const std::size_t next = parent_[index];
        parent_[index] = root;
        if (next != root)
            emitParentChange(index, next, root, root);
        index = next;
    }
    return root;
}

std::size_t UnionFind::find(std::size_t index) {
    if (!contains(index))
        return parent_.size();
    ++findCount_;
    if (events_ && events_->connected()) {
        UnionPayload payload;
        payload.element = index;
        payload.oldParent = parent_[index];
        events_->record(StepKind::FindStart, payload);
    }
    return rootOf(index);
}

bool UnionFind::sameSet(std::size_t a, std::size_t b) {
    if (!contains(a) || !contains(b))
        return false;
    return find(a) == find(b);
}

bool UnionFind::unite(std::size_t a, std::size_t b) {
    if (!contains(a) || !contains(b))
        return false;
    ++uniteCount_;
    std::size_t rootA = find(a);
    std::size_t rootB = find(b);
    if (rootA == rootB)
        return false;
    if (size_[rootA] < size_[rootB])
        std::swap(rootA, rootB);
    parent_[rootB] = rootA;
    size_[rootA] += size_[rootB];
    --setCount_;
    emitParentChange(rootB, rootB, rootA, rootA);
    if (events_ != nullptr && events_->connected()) {
        UnionPayload payload;
        payload.element = rootB;
        payload.oldParent = rootB;
        payload.newParent = rootA;
        payload.root = rootA;
        payload.setSize = size_[rootA];
        events_->record(StepKind::UnionDone, payload);
    }
    return true;
}

void UnionFind::emitParentChange(std::size_t element, std::size_t oldParent, std::size_t newParent,
                                 std::size_t root) {
    if (events_ == nullptr || !events_->connected())
        return;
    UnionPayload payload;
    payload.element = element;
    payload.oldParent = oldParent;
    payload.newParent = newParent;
    payload.root = root;
    payload.setSize = root < size_.size() ? size_[root] : 0;
    events_->record(StepKind::ParentChange, payload);
}

} // namespace mazelab
