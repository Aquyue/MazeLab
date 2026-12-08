#include "TestSupport.h"
#include "gui/ReplayState.h"
#include "generation/GenerationService.h"
#include "generation/MinHeap.h"
#include "common/MazeIO.h"
using namespace mazelab;
using namespace mazelab::test;
int main(int argc, char** argv) {
    return runMain(argc, argv, [] {
        check("real solver traces preserve metrics, complete-state identity and final path", [] {
            const auto maze = MazeIO::load(std::filesystem::path(MAZELAB_SOURCE_DIR) /
                                           "data/demo_mechanics.maze.json");
            CHECK(maze && maze.maze);
            for (auto a : algorithms) {
                std::vector<StepEvent> events;
                RunControl control;
                SolveConfig c;
                c.algorithm = a;
                const auto result = SearchService::solve(
                    *maze.maze, c, control, [&](const StepEvent& e) { events.push_back(e); });
                CHECK(result.status == SearchStatus::Success);
                ReplayState state;
                std::size_t peak = 0;
                for (const auto& e : events) {
                    state.apply(e);
                    peak = std::max(peak, state.frontierSize());
                }
                CHECK(state.finished && !state.truncated);
                CHECK(state.discovered.size() == result.metrics.discoveredStates);
                CHECK(state.expanded == result.metrics.expandedStates);
                CHECK(peak == result.metrics.frontierPeak);
                CHECK(state.path == result.coordinates);
                std::set<Position> cells;
                for (const auto& e : state.discovered)
                    cells.insert(e.second.pos);
                CHECK(cells.size() < state.discovered.size());
            }
        });
        check("actual heap callbacks reconstruct root, entry identity and pop order", [] {
            ReplayState state;
            std::uint64_t serial = 0;
            auto callback = [&](const HeapChange<int>& change) {
                HeapPayload p;
                p.entryId = static_cast<std::uint64_t>(change.value);
                p.otherEntryId = static_cast<std::uint64_t>(change.otherValue);
                p.priority = change.value;
                p.index = change.index;
                p.otherIndex = change.otherIndex;
                const auto kind = change.operation == HeapOperation::Push  ? StepKind::HeapPush
                                  : change.operation == HeapOperation::Pop ? StepKind::HeapPop
                                                                           : StepKind::HeapSwap;
                state.apply(StepEvent{"heap", serial++, "AStar", kind, p});
            };
            MinHeap<int> heap(std::less<int>{}, callback);
            for (int n : {9, 4, 7, 1, 8, 3})
                heap.push(n);
            CHECK(state.heap.size() == 6 && state.heap.front().priority == 1);
            for (int expected : {1, 3, 4, 7, 8, 9}) {
                CHECK(heap.pop() == expected);
                CHECK(state.heap.size() == heap.size());
                if (!heap.empty())
                    CHECK(state.heap.front().priority == *heap.top());
            }
        });
        check("trace truncation remains explicit without inventing omitted state", [] {
            auto loaded = MazeIO::load(std::filesystem::path(MAZELAB_SOURCE_DIR) /
                                       "data/demo_perfect.maze.json");
            CHECK(loaded && loaded.maze);
            RunControl control;
            control.limits.maxTraceEvents = 3;
            ReplayState state;
            const auto result = SearchService::solve(*loaded.maze, {}, control,
                                                     [&](const StepEvent& e) { state.apply(e); });
            CHECK(result.status == SearchStatus::Success && result.metrics.traceTruncated);
            CHECK(state.finished && state.truncated);
            CHECK(state.discovered.size() < result.metrics.discoveredStates);
            CHECK(state.path.empty());
        });
        check("coincident endpoints have a real one-cell path without movement events", [] {
            Maze maze(1, 1);
            maze.start = {0, 0};
            maze.goal = {0, 0};
            ReplayState state;
            RunControl control;
            const auto result = SearchService::solve(maze, {}, control,
                                                     [&](const StepEvent& e) { state.apply(e); });
            CHECK(result.status == SearchStatus::Success);
            CHECK(state.path == result.coordinates);
        });
    });
}
