#pragma once
#include <cstddef>
#include <functional>
#include <optional>
#include <utility>
#include <vector>
namespace mazelab {
enum class HeapOperation { Push, Swap, Pop };
template <class T> struct HeapChange {
    HeapOperation operation;
    std::size_t index, otherIndex;
    T value, otherValue;
};
// Shared, real binary heap seed for A and B. less(a,b) means a leaves first.
template <class T, class Less = std::less<T>> class MinHeap {
  public:
    using Observer = std::function<void(const HeapChange<T>&)>;
    explicit MinHeap(Less less = {}, Observer observer = {})
        : less_(std::move(less)), observer_(std::move(observer)) {}
    void push(T value) {
        data_.push_back(std::move(value));
        auto i = data_.size() - 1;
        notify(HeapOperation::Push, i, i, data_[i], data_[i]);
        while (i > 0) {
            auto p = (i - 1) / 2;
            if (!less_(data_[i], data_[p]))
                break;
            swapAt(i, p);
            i = p;
        }
    }
    std::optional<T> pop() {
        if (empty())
            return std::nullopt;
        T value = data_.front();
        auto last = data_.size() - 1;
        if (last > 0)
            swapAt(0, last);
        data_.pop_back();
        notify(HeapOperation::Pop, last, last, value, value);
        std::size_t i = 0;
        while (2 * i + 1 < data_.size()) {
            auto child = 2 * i + 1;
            if (child + 1 < data_.size() && less_(data_[child + 1], data_[child]))
                ++child;
            if (!less_(data_[child], data_[i]))
                break;
            swapAt(i, child);
            i = child;
        }
        return value;
    }
    const T* top() const {
        return empty() ? nullptr : &data_.front();
    }
    bool empty() const {
        return data_.empty();
    }
    std::size_t size() const {
        return data_.size();
    }
    std::size_t capacity() const {
        return data_.capacity();
    }

  private:
    std::vector<T> data_;
    Less less_;
    Observer observer_;
    void notify(HeapOperation op, std::size_t i, std::size_t j, const T& a, const T& b) {
        if (observer_)
            observer_(HeapChange<T>{op, i, j, a, b});
    }
    void swapAt(std::size_t i, std::size_t j) {
        if (observer_) {
            T a = data_[i], b = data_[j];
            std::swap(data_[i], data_[j]);
            notify(HeapOperation::Swap, i, j, a, b);
        } else {
            std::swap(data_[i], data_[j]);
        }
    }
};
} // namespace mazelab
