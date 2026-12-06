#include "TestSupport.h"
#include "Fixtures.h"
#include "generation/MinHeap.h"
#include "search/BfsSolver.h"
#include "search/DfsSolver.h"
#include "search/AStarSolver.h"
#include <future>
#include <thread>
using namespace mazelab;
using namespace mazelab::test;
void suite() {
    check("JSON fixtures / all five options", [] {
        for (const auto& f : searchFixtures())
            for (auto algorithm : algorithms) {
                auto result = solve(f.maze, algorithm);
                CHECK(result.status ==
                      (f.reachable ? SearchStatus::Success : SearchStatus::NoPath));
                if (f.reachable) {
                    CHECK(PathUtils::validate(f.maze, result));
                    if (algorithm == SolveAlgorithm::BfsIterative ||
                        algorithm == SolveAlgorithm::BfsRecursive) {
                        CHECK(result.steps == f.minSteps);
                    }
                    if (algorithm == SolveAlgorithm::AStar)
                        CHECK(result.totalCost == f.minCost);
                } else {
                    CHECK(result.moves.empty() && result.statePath.empty() &&
                          result.coordinates.empty());
                }
            }
    });
    check("DFS recursive/explicit stack discovery and expansion order", [] {
        auto m = grid(4, 5);
        std::vector<std::pair<StepKind, std::uint64_t>> a, b;
        auto trace = [](auto& out) {
            return [&out](const StepEvent& e) {
                if (e.kind == StepKind::DiscoverState || e.kind == StepKind::ExpandState ||
                    e.kind == StepKind::StackPush || e.kind == StepKind::StackPop ||
                    e.kind == StepKind::Backtrack)
                    out.emplace_back(e.kind, std::get<StatePayload>(e.payload).stateId);
            };
        };
        auto ra = solve(m, SolveAlgorithm::DfsRecursive, trace(a));
        auto rb = solve(m, SolveAlgorithm::DfsIterative, trace(b));
        CHECK(ra.coordinates == rb.coordinates);
        CHECK(a == b);
        std::vector<std::uint64_t> active;
        for (const auto& e : a) {
            if (e.first == StepKind::StackPush)
                active.push_back(e.second);
            if (e.first == StepKind::StackPop) {
                CHECK(!active.empty() && active.back() == e.second);
                active.pop_back();
            }
        }
        CHECK(active.empty());
        CHECK(ra.metrics.expandedStates == rb.metrics.expandedStates);
        CHECK(ra.metrics.recursionDepthPeak);
        CHECK(!rb.metrics.recursionDepthPeak);
        m = Maze(3, 3);
        m.openPassage({0, 0}, {0, 1});
        m.openPassage({0, 0}, {1, 0});
        a.clear();
        b.clear();
        ra = solve(m, SolveAlgorithm::DfsRecursive, trace(a));
        rb = solve(m, SolveAlgorithm::DfsIterative, trace(b));
        CHECK(ra.status == SearchStatus::NoPath);
        CHECK(a == b);
    });
    check("BFS layer recursion matches FIFO order", [] {
        auto m = grid(5, 6);
        std::vector<std::uint64_t> a, b;
        auto trace = [](auto& out) {
            return [&out](const StepEvent& e) {
                if (e.kind == StepKind::ExpandState)
                    out.push_back(std::get<StatePayload>(e.payload).stateId);
            };
        };
        auto ra = solve(m, SolveAlgorithm::BfsIterative, trace(a));
        auto rb = solve(m, SolveAlgorithm::BfsRecursive, trace(b));
        CHECK(a == b);
        CHECK(ra.coordinates == rb.coordinates);
        CHECK(ra.metrics.frontierPeak == rb.metrics.frontierPeak);
        CHECK(rb.metrics.recursionDepthPeak == ra.steps + 1);
    });
    check("goal not counted as expanded; boundary resource limits", [] {
        auto m = line(3);
        for (auto a : algorithms) {
            RunControl r;
            r.limits.maxExpandedStates = 1;
            auto v = SearchService::solve(m, {a, {}}, r);
            CHECK(v.status == SearchStatus::ResourceLimit);
            CHECK(v.metrics.expandedStates == 1);
            CHECK(v.coordinates.empty());
            r = RunControl{};
            r.limits.maxExpandedStates = 0;
            auto zero = SearchService::solve(Maze(1, 1), {a, {}}, r);
            CHECK(zero.status == SearchStatus::Success);
            CHECK(zero.metrics.expandedStates == 0);
        }
        for (auto a : {SolveAlgorithm::BfsRecursive, SolveAlgorithm::DfsRecursive}) {
            RunControl r;
            r.limits.maxRecursionDepth = 2;
            auto v = SearchService::solve(m, {a, {}}, r);
            CHECK(v.status == SearchStatus::ResourceLimit);
            CHECK(v.message.find("maxRecursionDepth") != std::string::npos);
            CHECK(v.metrics.recursionDepthPeak == 2);
        }
    });
    check("timeout and pre-cancel statuses", [] {
        for (auto a : algorithms) {
            RunControl r;
            r.limits.timeoutMs = 0;
            CHECK(SearchService::solve(line(2), {a, {}}, r).status == SearchStatus::ResourceLimit);
            r = RunControl{};
            r.cancel();
            CHECK(SearchService::solve(line(2), {a, {}}, r).status == SearchStatus::Cancelled);
        }
    });
    check("cancel from another thread and independent new run", [] {
        RunControl r;
        std::promise<void> expanded, done;
        auto wait = done.get_future();
        bool signalled = false;
        std::thread canceller([&] {
            expanded.get_future().wait();
            r.cancel();
            done.set_value();
        });
        auto v = SearchService::solve(grid(20, 20), {}, r, [&](const StepEvent& e) {
            if (e.kind == StepKind::ExpandState && !signalled) {
                signalled = true;
                expanded.set_value();
                wait.wait();
            }
        });
        canceller.join();
        CHECK(v.status == SearchStatus::Cancelled);
        CHECK(v.coordinates.empty());
        CHECK(solve(line(2), SolveAlgorithm::BfsIterative).status == SearchStatus::Success);
    });
    check("trace cap preserves result and finish event", [] {
        for (auto a : algorithms) {
            RunControl r;
            r.limits.maxTraceEvents = 3;
            std::vector<StepEvent> events;
            auto v = SearchService::solve(grid(5, 5), {a, {}}, r,
                                          [&](const StepEvent& e) { events.push_back(e); });
            CHECK(v.status == SearchStatus::Success);
            CHECK(v.metrics.traceTruncated);
            CHECK(events.size() == 5);
            CHECK(events.front().kind == StepKind::RunStarted &&
                  events.back().kind == StepKind::RunFinished);
            for (std::size_t i = 0; i < events.size(); ++i)
                CHECK(events[i].sequence == i);
            CHECK(solve(grid(5, 5), a).coordinates == v.coordinates);
        }
    });
    check("invalid input and observer exception", [] {
        auto m = line(2);
        m.setWalls({0, 1}, 15);
        CHECK(solve(m, SolveAlgorithm::BfsIterative).status == SearchStatus::InvalidInput);
        RunControl r;
        CHECK(SearchService::solve(line(2), {static_cast<SolveAlgorithm>(99), {}}, r).status ==
              SearchStatus::InvalidInput);
        r = RunControl{};
        CHECK(SearchService::solve(line(2), {SolveAlgorithm::AStar, SearchState{{0, 0}, 16, 0}}, r)
                  .status == SearchStatus::InvalidInput);
        auto v = solve(line(2), SolveAlgorithm::BfsIterative,
                       [](const StepEvent&) { throw std::runtime_error("test observer failure"); });
        CHECK(v.status == SearchStatus::InternalError);
        CHECK(v.moves.empty());
    });
    check("exception preserves counters and returns no final path", [] {
        auto m = grid(5, 5);
        auto v = solve(m, SolveAlgorithm::AStar, [](const StepEvent& e) {
            if (e.kind == StepKind::ExpandState)
                throw std::runtime_error("observer interrupted");
        });
        CHECK(v.status == SearchStatus::InternalError);
        CHECK(v.metrics.discoveredStates == 1 && v.metrics.expandedStates == 1);
        CHECK(v.coordinates.empty() && v.moves.empty());
    });
    check("path validation rejects corrupted actions/state/coordinates/cost", [] {
        auto m = line(4);
        auto good = solve(m, SolveAlgorithm::AStar);
        CHECK(PathUtils::validate(m, good));
        auto bad = good;
        ++bad.totalCost;
        CHECK(!PathUtils::validate(m, bad));
        bad = good;
        bad.moves[0].from.pos = {0, 1};
        CHECK(!PathUtils::validate(m, bad));
        bad = good;
        bad.coordinates.pop_back();
        CHECK(!PathUtils::validate(m, bad));
        bad = good;
        bad.statePath[1].keysMask = 1;
        CHECK(!PathUtils::validate(m, bad));
        CHECK(PathUtils::toCoordinateText(good.coordinates) == "(0,0) -> (0,1) -> (0,2) -> (0,3)");
        ParentMap parents;
        CHECK(PathUtils::reconstruct({{0, 0}, 0, 0}, {{0, 2}, 0, 0}, parents).status ==
              SearchStatus::InternalError);
    });
    check("binary heap callback replays real array operations", [] {
        std::vector<int> replay;
        MinHeap<int> heap({}, [&](const HeapChange<int>& e) {
            if (e.operation == HeapOperation::Push) {
                CHECK(e.index == replay.size());
                replay.push_back(e.value);
            } else if (e.operation == HeapOperation::Swap) {
                CHECK(replay[e.index] == e.value && replay[e.otherIndex] == e.otherValue);
                std::swap(replay[e.index], replay[e.otherIndex]);
            } else {
                CHECK(e.index == replay.size() - 1 && replay.back() == e.value);
                replay.pop_back();
            }
        });
        CHECK(!heap.top() && !heap.pop());
        std::mt19937 rng(42);
        std::vector<int> values;
        for (int i = 0; i < 500; ++i) {
            int v = static_cast<int>(rng() % 50);
            heap.push(v);
            values.push_back(v);
        }
        std::sort(values.begin(), values.end());
        for (int expected : values) {
            CHECK(*heap.top() == expected);
            CHECK(heap.pop() == expected);
        }
        CHECK(heap.empty() && replay.empty());
    });
    check("maximum 60x60 grid and native recursion protection", [] {
        auto m = grid(60, 60);
        for (auto a : algorithms) {
            auto v = solve(m, a);
            CHECK(v.status == SearchStatus::Success);
            CHECK(PathUtils::validate(m, v));
        }
        Maze snake(60, 60);
        for (int row = 0; row < 60; ++row) {
            for (int c = 0; c < 59; ++c)
                snake.openPassage({row, c}, {row, c + 1});
            if (row + 1 < 60)
                snake.openPassage({row, row % 2 ? 0 : 59}, {row + 1, row % 2 ? 0 : 59});
        }
        snake.goal = {59, 0};
        for (auto a : {SolveAlgorithm::BfsRecursive, SolveAlgorithm::DfsRecursive}) {
            auto v = solve(snake, a);
            CHECK(v.status == SearchStatus::ResourceLimit);
            CHECK(v.metrics.recursionDepthPeak == 512);
        }
        CHECK(solve(snake, SolveAlgorithm::BfsIterative).steps == 3599);
    });
}
int main(int argc, char** argv) {
    return runMain(argc, argv, suite);
}
