#include "search/BfsSolver.h"
#include "search/SearchInternals.h"
#include <queue>
namespace mazelab {
namespace {
bool layer(detail::SearchContext& ctx, const std::vector<SearchState>& current, std::size_t depth) {
    if (!ctx.enterDepth(depth))
        return false;
    detail::RetainedBytes retained(ctx, current.capacity() * sizeof(SearchState) +
                                            sizeof(std::vector<SearchState>) + 8 * sizeof(void*));
    std::vector<SearchState> next;
    for (std::size_t i = 0; i < current.size(); ++i) {
        if (!ctx.poll())
            return false;
        auto state = current[i];
        ctx.emitState(StepKind::QueuePop, state, "bfs-queue");
        if (!ctx.poll())
            return false;
        if (ctx.goal(state))
            return true;
        if (!ctx.expand(state))
            return false;
        for (const auto& move : StateTransition::neighbors(ctx.maze, state)) {
            if (!ctx.poll())
                return false;
            if (ctx.scores.count(move.after))
                continue;
            ctx.remember(move.after, move, ctx.scores.at(state).g + move.cost);
            next.push_back(move.after);
            ctx.emitState(StepKind::QueuePush, move.after, "bfs-queue");
            ctx.frontier(current.size() - i - 1 + next.size(),
                         next.capacity() * sizeof(SearchState));
        }
    }
    // Finish the complete current level before the only recursive call.
    if (next.empty())
        return false;
    return layer(ctx, next, depth + 1);
}
} // namespace
SearchResult BfsSolver::solve(const Maze& m, const SolveConfig& c, RunControl& r,
                              StepSink s) const {
    return c.algorithm == SolveAlgorithm::BfsRecursive ? solveRecursive(m, c, r, std::move(s))
                                                       : solveIterative(m, c, r, std::move(s));
}
SearchResult BfsSolver::solveIterative(const Maze& m, const SolveConfig& c, RunControl& r,
                                       StepSink s) const {
    auto config = c;
    config.algorithm = SolveAlgorithm::BfsIterative;
    return detail::runSearch(m, config, r, std::move(s), [](detail::SearchContext& ctx) {
        std::queue<SearchState> queue;
        queue.push(ctx.initial);
        ctx.emitState(StepKind::QueuePush, ctx.initial, "bfs-queue");
        ctx.frontier(1, sizeof(SearchState) + sizeof(queue));
        while (!queue.empty()) {
            if (!ctx.poll())
                return;
            auto state = queue.front();
            queue.pop();
            ctx.emitState(StepKind::QueuePop, state, "bfs-queue");
            if (!ctx.poll() || ctx.goal(state))
                return;
            if (!ctx.expand(state))
                return;
            for (const auto& move : StateTransition::neighbors(ctx.maze, state)) {
                if (!ctx.poll())
                    return;
                if (ctx.scores.count(move.after))
                    continue;
                ctx.remember(move.after, move, ctx.scores.at(state).g + move.cost);
                queue.push(move.after);
                ctx.emitState(StepKind::QueuePush, move.after, "bfs-queue");
                ctx.frontier(queue.size(), queue.size() * sizeof(SearchState) + sizeof(queue));
            }
        }
    });
}
SearchResult BfsSolver::solveRecursive(const Maze& m, const SolveConfig& c, RunControl& r,
                                       StepSink s) const {
    auto config = c;
    config.algorithm = SolveAlgorithm::BfsRecursive;
    return detail::runSearch(m, config, r, std::move(s), [](detail::SearchContext& ctx) {
        ctx.result.metrics.recursionDepthPeak = 0;
        std::vector<SearchState> current{ctx.initial};
        ctx.emitState(StepKind::QueuePush, ctx.initial, "bfs-queue");
        ctx.frontier(1, current.capacity() * sizeof(SearchState));
        layer(ctx, current, 1);
    });
}
} // namespace mazelab
