#include "TestSupport.h"
#include "generation/MinHeap.h"
#include <cstddef>
#include <functional>
#include <queue>
#include <random>
#include <vector>

using namespace mazelab;

int main(int argc, char** argv) {
    return test::runMain(argc, argv, [] {
        test::check("空堆：pop 返回空、top 返回空指针", [] {
            MinHeap<int> heap;
            CHECK(heap.empty());
            CHECK(heap.size() == 0);
            CHECK(heap.top() == nullptr);
            const auto popped = heap.pop();
            CHECK(!popped.has_value());
            CHECK(heap.empty());
        });

        test::check("升序出堆：乱序入堆顺序正确", [] {
            MinHeap<int> heap;
            for (int value : {5, 3, 9, 1, 7, 2, 8, 6, 4, 0})
                heap.push(value);
            CHECK(heap.size() == 10);
            CHECK(heap.top() != nullptr && *heap.top() == 0);
            int expected = 0;
            while (!heap.empty()) {
                const auto value = heap.pop();
                CHECK(value.has_value());
                CHECK(*value == expected);
                ++expected;
            }
            CHECK(expected == 10);
        });

        test::check("重复优先级：全部取出且数量正确", [] {
            MinHeap<int> heap;
            for (int i = 0; i < 5; ++i)
                heap.push(3);
            heap.push(1);
            heap.push(2);
            std::vector<int> popped;
            while (!heap.empty())
                popped.push_back(*heap.pop());
            CHECK(popped.size() == 7);
            for (std::size_t i = 1; i < popped.size(); ++i)
                CHECK(popped[i - 1] <= popped[i]);
            CHECK(popped.front() == 1);
            CHECK(popped.back() == 3);
        });

        test::check("自定义比较器：less 决定谁先出堆", [] {
            MinHeap<int, std::greater<int>> heap{std::greater<int>{}};
            for (int value : {4, 1, 9, 7})
                heap.push(value);
            CHECK(*heap.top() == 9);
            CHECK(*heap.pop() == 9);
            CHECK(*heap.pop() == 7);
            CHECK(*heap.pop() == 4);
            CHECK(*heap.pop() == 1);
            CHECK(heap.empty());
        });

        test::check("随机对拍：与 std::priority_queue 出堆序列一致", [] {
            std::mt19937 engine(20261201U);
            std::uniform_int_distribution<int> value(0, 500);
            for (int round = 0; round < 20; ++round) {
                MinHeap<int> heap;
                std::priority_queue<int, std::vector<int>, std::greater<int>> reference;
                const int count = 1 + round * 7;
                for (int i = 0; i < count; ++i) {
                    const int item = value(engine);
                    heap.push(item);
                    reference.push(item);
                }
                while (!reference.empty()) {
                    CHECK(heap.size() == reference.size());
                    const auto value = heap.pop();
                    CHECK(value.has_value());
                    CHECK(*value == reference.top());
                    reference.pop();
                }
                CHECK(heap.empty());
            }
        });

        test::check("观察回调：不改变出堆结果，且事件反映真实操作", [] {
            std::vector<int> plain;
            {
                MinHeap<int> heap;
                for (int value : {8, 2, 6, 0, 4})
                    heap.push(value);
                while (!heap.empty())
                    plain.push_back(*heap.pop());
            }

            std::size_t pushes = 0, swaps = 0, pops = 0;
            std::vector<int> observed;
            {
                MinHeap<int> heap{std::less<int>{}, [&](const HeapChange<int>& change) {
                                      switch (change.operation) {
                                      case HeapOperation::Push:
                                          ++pushes;
                                          break;
                                      case HeapOperation::Swap:
                                          ++swaps;
                                          break;
                                      case HeapOperation::Pop:
                                          ++pops;
                                          break;
                                      }
                                  }};
                for (int value : {8, 2, 6, 0, 4})
                    heap.push(value);
                while (!heap.empty())
                    observed.push_back(*heap.pop());
            }
            CHECK(observed == plain);
            CHECK(pushes == 5);
            CHECK(pops == 5);
            CHECK(swaps > 0);
        });

        test::check("容量与清空：size/capacity 随操作变化", [] {
            MinHeap<int> heap;
            CHECK(heap.capacity() >= heap.size());
            for (int i = 0; i < 32; ++i)
                heap.push(i);
            CHECK(heap.size() == 32);
            CHECK(heap.capacity() >= 32);
            while (!heap.empty())
                heap.pop();
            CHECK(heap.size() == 0);
            CHECK(heap.top() == nullptr);
        });
    });
}
