#include "TestSupport.h"
#include "generation/MazeGenerator.h"
#include "generation/UnionFind.h"
#include <cstddef>
#include <vector>

using namespace mazelab;

int main(int argc, char** argv) {
    return test::runMain(argc, argv, [] {
        test::check("初始化：每个元素自成一集", [] {
            UnionFind sets(5);
            CHECK(sets.elementCount() == 5);
            CHECK(sets.setCount() == 5);
            for (std::size_t i = 0; i < 5; ++i) {
                CHECK(sets.find(i) == i);
                CHECK(sets.parentOf(i) == i);
            }
            CHECK(sets.findCount() == 5);
            CHECK(sets.uniteCount() == 0);
        });

        test::check("合并：同集合返回 false，不同集合返回 true", [] {
            UnionFind sets(4);
            CHECK(sets.unite(0, 1));
            CHECK(!sets.unite(1, 0));
            CHECK(!sets.unite(0, 0));
            CHECK(sets.setCount() == 3);
            CHECK(sets.sameSet(0, 1));
            CHECK(!sets.sameSet(0, 2));
            CHECK(sets.unite(2, 3));
            CHECK(sets.setCount() == 2);
            CHECK(sets.unite(1, 3));
            CHECK(sets.setCount() == 1);
            CHECK(sets.sameSet(0, 3));
        });

        test::check("路径压缩：链式合并后父指针直接指向根", [] {
            UnionFind sets(8);
            for (std::size_t i = 1; i < 8; ++i)
                CHECK(sets.unite(i - 1, i));
            const std::size_t root = sets.find(7);
            CHECK(sets.setCount() == 1);
            for (std::size_t i = 0; i < 8; ++i) {
                CHECK(sets.find(i) == root);
                CHECK(sets.parentOf(i) == root);
            }
        });

        test::check("按大小合并：小集合并入大集合", [] {
            UnionFind sets(6);
            CHECK(sets.unite(0, 1));
            CHECK(sets.unite(2, 3));
            CHECK(sets.unite(0, 2));
            const std::size_t root = sets.find(0);
            CHECK(sets.find(1) == root);
            CHECK(sets.find(2) == root);
            CHECK(sets.find(3) == root);
            CHECK(sets.parentOf(0) == root);
        });

        test::check("非法索引：不崩溃且返回明确结果", [] {
            UnionFind sets(3);
            CHECK(!sets.contains(3));
            CHECK(sets.find(3) == 3);
            CHECK(!sets.unite(0, 3));
            CHECK(!sets.unite(3, 99));
            CHECK(!sets.sameSet(0, 7));
            CHECK(sets.parentOf(42) == 42);
            CHECK(sets.setCount() == 3);
        });

        test::check("计数：findCount/uniteCount 反映实际调用", [] {
            UnionFind sets(4);
            sets.unite(0, 1);
            sets.unite(0, 1);
            sets.find(0);
            CHECK(sets.uniteCount() == 2);
            CHECK(sets.findCount() == 5);
        });

        test::check("事件：成功合并发 UnionDone，父指针变化发 ParentChange", [] {
            std::vector<StepKind> kinds;
            EventEmitter events(
                "task-union", "Kruskal",
                [&kinds](const StepEvent& event) { kinds.push_back(event.kind); }, 1000);
            UnionFind sets(4, &events);
            CHECK(sets.unite(0, 1));
            std::size_t unions = 0;
            std::size_t parents = 0;
            for (StepKind kind : kinds) {
                if (kind == StepKind::UnionDone)
                    ++unions;
                if (kind == StepKind::ParentChange)
                    ++parents;
            }
            CHECK(unions == 1);
            CHECK(parents == 1);

            kinds.clear();
            CHECK(!sets.unite(1, 0));
            CHECK(std::count(kinds.begin(), kinds.end(), StepKind::FindStart) == 2);
            CHECK(std::count(kinds.begin(), kinds.end(), StepKind::UnionDone) == 0);
            CHECK(std::count(kinds.begin(), kinds.end(), StepKind::ParentChange) == 0);
        });

        test::check("事件：配额耗尽后置 truncated 且不再回调", [] {
            std::size_t delivered = 0;
            EventEmitter events(
                "task-quota", "Prim", [&delivered](const StepEvent&) { ++delivered; }, 2);
            UnionFind sets(4, &events);
            sets.unite(0, 1);
            sets.unite(2, 3);
            sets.unite(1, 2);
            CHECK(delivered == 2);
            CHECK(events.truncated());
            CHECK(events.payloadCount() == 2);
        });
    });
}
