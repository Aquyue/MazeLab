#pragma once
#include "common/Maze.h"
#include "search/SearchService.h"
#include "search/StateTransition.h"
#include "search/PathUtils.h"
#include <array>
#include <functional>
#include <iostream>
#include <limits>
#include <queue>
#include <random>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>
#ifdef MAZELAB_WITH_QT_TEST
#include <QCoreApplication>
#include <QTest>
#endif
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__)) {                                                                      \
            std::ostringstream failure;                                                            \
            failure << __FILE__ << ':' << __LINE__ << ": " << #__VA_ARGS__;                        \
            throw std::runtime_error(failure.str());                                               \
        }                                                                                          \
    } while (false)
namespace mazelab::test {
inline constexpr std::array<SolveAlgorithm, 5> algorithms{
    SolveAlgorithm::BfsIterative, SolveAlgorithm::BfsRecursive, SolveAlgorithm::DfsIterative,
    SolveAlgorithm::DfsRecursive, SolveAlgorithm::AStar};
inline std::size_t checksRun = 0;
inline void check(const std::string& name, const std::function<void()>& body) {
    body();
    ++checksRun;
    std::cout << "PASS " << name << '\n';
}
inline Maze line(int length) {
    Maze m(1, length);
    for (int i = 0; i + 1 < length; ++i)
        m.openPassage({0, i}, {0, i + 1});
    return m;
}
inline Maze grid(int rows, int cols) {
    Maze m(rows, cols);
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            if (c + 1 < cols)
                m.openPassage({r, c}, {r, c + 1});
            if (r + 1 < rows)
                m.openPassage({r, c}, {r + 1, c});
        }
    return m;
}
inline SearchResult solve(const Maze& maze, SolveAlgorithm algorithm, StepSink sink = {}) {
    RunControl r;
    return SearchService::solve(maze, SolveConfig{algorithm, {}}, r, std::move(sink));
}
// Independent shortest-cost reference: std::priority_queue, own distance table, no A* or project
// heap.
inline std::optional<std::int64_t> dijkstra(const Maze& maze) {
    struct Item {
        std::int64_t distance;
        SearchState state;
    };
    struct Greater {
        bool operator()(const Item& a, const Item& b) const {
            return a.distance > b.distance;
        }
    };
    std::priority_queue<Item, std::vector<Item>, Greater> queue;
    std::unordered_map<SearchState, std::int64_t, SearchStateHash> distance;
    auto initial = StateTransition::initialState(maze);
    distance[initial] = 0;
    queue.push({0, initial});
    while (!queue.empty()) {
        auto item = queue.top();
        queue.pop();
        if (distance.at(item.state) != item.distance)
            continue;
        if (item.state.pos == maze.goal)
            return item.distance;
        for (auto d : directions)
            if (auto move = StateTransition::tryMove(maze, item.state, d)) {
                auto cost = item.distance + move->cost;
                auto it = distance.find(move->after);
                if (it == distance.end() || cost < it->second) {
                    distance[move->after] = cost;
                    queue.push({cost, move->after});
                }
            }
    }
    return std::nullopt;
}
#ifdef MAZELAB_WITH_QT_TEST
class QtSuite final : public QObject {
    Q_OBJECT
  public:
    std::function<void()> body;
  private slots:
    void suite() {
        try {
            body();
        } catch (const std::exception& e) {
            QFAIL(e.what());
        }
    }
};
#endif
inline int runMain(int argc, char** argv, const std::function<void()>& body) {
#ifdef MAZELAB_WITH_QT_TEST
    QCoreApplication app(argc, argv);
    QtSuite suite;
    suite.body = body;
    return QTest::qExec(&suite, argc, argv);
#else
    (void)argc;
    (void)argv;
    try {
        body();
        std::cout << checksRun << " groups passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
#endif
}
} // namespace mazelab::test
