#pragma once
#include "common/StepEvent.h"
#include <cstddef>
#include <vector>

namespace mazelab {

class EventEmitter;

// 并查集：路径压缩 + 按集合大小合并。父节点变化通过 StepKind::ParentChange 输出，
// 合并成功通过 StepKind::UnionDone 输出，供界面回放而无需伪造动画。
class UnionFind {
  public:
    explicit UnionFind(std::size_t count, EventEmitter* events = nullptr);

    bool contains(std::size_t index) const;
    std::size_t find(std::size_t index);
    bool unite(std::size_t a, std::size_t b);
    bool sameSet(std::size_t a, std::size_t b);
    std::size_t setCount() const {
        return setCount_;
    }
    std::size_t elementCount() const {
        return parent_.size();
    }
    std::size_t findCount() const {
        return findCount_;
    }
    std::size_t uniteCount() const {
        return uniteCount_;
    }
    std::size_t parentOf(std::size_t index) const;

  private:
    std::vector<std::size_t> parent_;
    std::vector<std::size_t> size_;
    std::size_t setCount_ = 0;
    std::size_t findCount_ = 0;
    std::size_t uniteCount_ = 0;
    EventEmitter* events_ = nullptr;

    std::size_t rootOf(std::size_t index);
    void emitParentChange(std::size_t element, std::size_t oldParent, std::size_t newParent,
                          std::size_t root);
};

} // namespace mazelab
