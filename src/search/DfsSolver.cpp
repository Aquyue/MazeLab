#include "search/DfsSolver.h"
#include "search/SearchInternals.h"
namespace mazelab {
namespace {
bool visit(detail::SearchContext& ctx, const SearchState& state, std::size_t depth) {
    if (!ctx.enterDepth(depth))
        return false;
    detail::RetainedBytes frame(ctx, sizeof(SearchState) + sizeof(std::vector<Move>) +
                                         8 * sizeof(void*));
    ctx.emitState(StepKind::StackPush, state, "dfs-stack");
    ctx.frontier(depth, 0);
    auto leave = [&](bool backtrack) {
        ctx.emitState(StepKind::StackPop, state, "dfs-stack");
        if (backtrack)
            ctx.emitState(StepKind::Backtrack, state);
    };
    if (!ctx.poll()) {
        leave(false);
        return false;
    }
    if (ctx.goal(state)) {
        leave(false);
        return true;
    }
    if (!ctx.expand(state)) {
        leave(false);
        return false;
    }
    auto moves = StateTransition::neighbors(ctx.maze, state);
    detail::RetainedBytes neighbors(ctx, moves.capacity() * sizeof(Move));
    for (const auto& move : moves) {
        if (!ctx.poll()) {
            leave(false);
            return false;
        }
        if (ctx.scores.count(move.after))
            continue;
        ctx.remember(move.after, move, ctx.scores.at(state).g + move.cost);
        if (visit(ctx, move.after, depth + 1)) {
            leave(false);
            return true;
        }
        if (ctx.stopped) {
            leave(false);
            return false;
        }
    }
    leave(true);
    return false;
}
struct Frame {
    SearchState state;
    std::vector<Move> moves;
    std::size_t nextNeighborIndex = 0;
    bool entered = false;
};
} // namespace
SearchResult DfsSolver::solve(const Maze& m, const SolveConfig& c, RunControl& r,
                              StepSink s) const {
    return c.algorithm == SolveAlgorithm::DfsRecursive ? solveRecursive(m, c, r, std::move(s))
                                                       : solveIterative(m, c, r, std::move(s));
}
SearchResult DfsSolver::solveIterative(const Maze& m, const SolveConfig& c, RunControl& r,
                                       StepSink s) const {
    auto config = c;
    config.algorithm = SolveAlgorithm::DfsIterative;
    return detail::runSearch(m, config, r, std::move(s), [](detail::SearchContext& ctx) {
        std::vector<Frame> stack;
        stack.push_back({ctx.initial, {}});
        std::size_t neighborBytes = 0;
        ctx.emitState(StepKind::StackPush, ctx.initial, "dfs-stack");
        ctx.frontier(stack.size(), stack.capacity() * sizeof(Frame));
        auto unwind = [&] {
            while (!stack.empty()) {
                auto state = stack.back().state;
                stack.pop_back();
                ctx.emitState(StepKind::StackPop, state, "dfs-stack");
            }
        };
        while (!stack.empty()) {
            if (!ctx.poll()) {
                unwind();
                return;
            }
            auto& frame = stack.back();
            if (!frame.entered) {
                frame.entered = true;
                if (!ctx.poll() || ctx.goal(frame.state)) {
                    unwind();
                    return;
                }
                if (!ctx.expand(frame.state)) {
                    unwind();
                    return;
                }
                frame.moves = StateTransition::neighbors(ctx.maze, frame.state);
                neighborBytes += frame.moves.capacity() * sizeof(Move);
                ctx.memory(stack.capacity() * sizeof(Frame) + neighborBytes);
            }
            if (frame.nextNeighborIndex == frame.moves.size()) {
                auto state = frame.state;
                neighborBytes -= frame.moves.capacity() * sizeof(Move);
                stack.pop_back();
                ctx.emitState(StepKind::StackPop, state, "dfs-stack");
                ctx.emitState(StepKind::Backtrack, state);
                continue;
            }
            // Keep this frame and resume at its next neighbor after the child returns.
            auto move = frame.moves[frame.nextNeighborIndex++];
            if (ctx.scores.count(move.after))
                continue;
            ctx.remember(move.after, move, ctx.scores.at(frame.state).g + move.cost);
            stack.push_back({move.after, {}});
            ctx.emitState(StepKind::StackPush, move.after, "dfs-stack");
            ctx.frontier(stack.size(), stack.capacity() * sizeof(Frame) + neighborBytes);
        }
    });
}
SearchResult DfsSolver::solveRecursive(const Maze& m, const SolveConfig& c, RunControl& r,
                                       StepSink s) const {
    auto config = c;
    config.algorithm = SolveAlgorithm::DfsRecursive;
    return detail::runSearch(m, config, r, std::move(s), [](detail::SearchContext& ctx) {
        ctx.result.metrics.recursionDepthPeak = 0;
        visit(ctx, ctx.initial, 1);
    });
}
} // namespace mazelab
