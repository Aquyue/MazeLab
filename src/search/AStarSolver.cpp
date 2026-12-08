#include "search/AStarSolver.h"
#include "search/SearchInternals.h"
#include "generation/MinHeap.h"
#include <cstdlib>
#include <tuple>
namespace mazelab {
namespace {
struct Entry {
    SearchState state;
    std::int64_t g, h;
    std::uint64_t sequence;
};
struct Earlier {
    bool operator()(const Entry& a, const Entry& b) const {
        return std::make_tuple(a.g + a.h, a.h, a.sequence) <
               std::make_tuple(b.g + b.h, b.h, b.sequence);
    }
};
} // namespace
SearchResult AStarSolver::solve(const Maze& m, const SolveConfig& c, RunControl& r,
                                StepSink s) const {
    auto config = c;
    config.algorithm = SolveAlgorithm::AStar;
    return detail::runSearch(m, config, r, std::move(s), [](detail::SearchContext& ctx) {
        bool hasPortal = false;
        for (const auto& e : ctx.maze.specials())
            if (e.kind == SpecialKind::Portal)
                hasPortal = true;
        // A stair covers one horizontal and one vertical unit for cost 3.
        // Portals have arbitrary displacement, so use zero when any is present.
        auto heuristic = [&](const SearchState& state) -> std::int64_t {
            return hasPortal ? 0
                             : std::abs(state.pos.row - ctx.maze.goal.row) +
                                   std::abs(state.pos.col - ctx.maze.goal.col) +
                                   2 * std::abs(state.pos.floor - ctx.maze.goal.floor);
        };
        using Heap = MinHeap<Entry, Earlier>;
        typename Heap::Observer observer;
        if (ctx.sink)
            observer = [&](const HeapChange<Entry>& change) {
                HeapPayload p;
                p.heapId = "astar-open";
                p.entryId = change.value.sequence;
                p.otherEntryId = change.otherValue.sequence;
                p.index = change.index;
                p.otherIndex = change.otherIndex;
                p.state = ctx.display(change.value.state, {}, change.value.h);
                p.state.g = change.value.g;
                p.priority = change.value.g + change.value.h;
                ctx.emit(change.operation == HeapOperation::Push  ? StepKind::HeapPush
                         : change.operation == HeapOperation::Pop ? StepKind::HeapPop
                                                                  : StepKind::HeapSwap,
                         p);
            };
        Heap open(Earlier{}, std::move(observer));
        std::uint64_t sequence = 0;
        open.push({ctx.initial, 0, heuristic(ctx.initial), sequence++});
        ctx.frontier(open.size(), open.capacity() * sizeof(Entry));
        while (!open.empty()) {
            if (!ctx.poll())
                return;
            auto entry = open.pop();
            if (!entry) {
                ctx.fail(SearchStatus::InternalError, "unexpected empty heap");
                return;
            }
            if (!ctx.poll())
                return;
            const auto current = *entry;
            if (current.g != ctx.scores.at(current.state).g)
                continue;
            if (ctx.goal(current.state))
                return;
            if (!ctx.expand(current.state))
                return;
            for (const auto& move : StateTransition::neighbors(ctx.maze, current.state)) {
                if (!ctx.poll())
                    return;
                auto g = current.g + move.cost;
                auto found = ctx.scores.find(move.after);
                if (found != ctx.scores.end() && g >= found->second.g)
                    continue;
                auto h = heuristic(move.after);
                ctx.remember(move.after, move, g, h);
                open.push({move.after, g, h, sequence++});
                ctx.frontier(open.size(), open.capacity() * sizeof(Entry));
            }
        }
    });
}
} // namespace mazelab
