#pragma once
#include "search/PathUtils.h"
#include "search/StateTransition.h"
#include "common/RunControl.h"
#include "common/StepEvent.h"
#include <algorithm>
#include <chrono>
#include <exception>
#include <cstdlib>
#include <limits>
#include <new>
#include <unordered_map>
#include <utility>
namespace mazelab::detail {
struct Score {
    std::int64_t g = 0;
    std::size_t steps = 0;
};
class SearchContext {
  public:
    const Maze& maze;
    const SolveConfig& config;
    RunControl& control;
    StepSink sink;
    SearchState initial;
    SearchResult result;
    ParentMap parents;
    std::unordered_map<SearchState, Score, SearchStateHash> scores;
    std::uint64_t sequence = 0;
    std::size_t ordinaryEvents = 0;
    std::size_t retainedRecursionBytes = 0;
    bool stopped = false;
    std::chrono::steady_clock::time_point timer = std::chrono::steady_clock::now();
    SearchContext(const Maze& m, const SolveConfig& c, RunControl& r, StepSink s)
        : maze(m), config(c), control(r), sink(std::move(s)),
          initial(c.initialState.value_or(StateTransition::initialState(m))) {
        result.status = SearchStatus::NoPath;
    }
    StatePayload display(const SearchState& s, std::string structure = {},
                         std::int64_t h = 0) const {
        StatePayload p;
        p.stateId = stateId(s);
        p.pos = s.pos;
        p.keysMask = s.keysMask;
        p.switchesMask = s.switchesMask;
        p.h = h;
        p.structureId = std::move(structure);
        if (auto it = scores.find(s); it != scores.end())
            p.g = it->second.g;
        if (auto it = parents.find(s); it != parents.end())
            p.parentId = stateId(it->second.from);
        return p;
    }
    void emit(StepKind kind, StepPayload payload) {
        if (!sink)
            return;
        bool life = kind == StepKind::RunStarted || kind == StepKind::RunFinished;
        if (!life && ordinaryEvents >= control.limits.maxTraceEvents) {
            result.metrics.traceTruncated = true;
            return;
        }
        if (!life)
            ++ordinaryEvents;
        sink(StepEvent{control.taskId, sequence++, toString(config.algorithm), kind,
                       std::move(payload)});
    }
    void emitState(StepKind kind, const SearchState& state, std::string structure = {},
                   std::int64_t h = 0) {
        if (!sink)
            return;
        if (ordinaryEvents >= control.limits.maxTraceEvents) {
            result.metrics.traceTruncated = true;
            return;
        }
        emit(kind, display(state, std::move(structure), h));
    }
    bool poll() {
        if (stopped)
            return false;
        if (control.cancelled())
            return fail(SearchStatus::Cancelled, "cancelled");
        if (control.timedOut())
            return fail(SearchStatus::ResourceLimit, "timeoutMs reached");
        return true;
    }
    bool fail(SearchStatus status, std::string message) {
        result.status = status;
        result.message = std::move(message);
        stopped = true;
        return false;
    }
    bool enterDepth(std::size_t depth) {
        // A hard native-stack guard also protects callers supplying unsafe larger limits.
        const auto safeLimit = std::min<std::size_t>(control.limits.maxRecursionDepth, 512);
        if (depth > safeLimit)
            return fail(SearchStatus::ResourceLimit,
                        "maxRecursionDepth reached (native safety cap 512)");
        result.metrics.recursionDepthPeak =
            std::max(result.metrics.recursionDepthPeak.value_or(0), depth);
        return poll();
    }
    bool expand(const SearchState& s) {
        if (!poll())
            return false;
        if (result.metrics.expandedStates >= control.limits.maxExpandedStates)
            return fail(SearchStatus::ResourceLimit, "maxExpandedStates reached");
        ++result.metrics.expandedStates;
        emitState(StepKind::ExpandState, s);
        return poll();
    }
    void remember(const SearchState& s, const std::optional<Move>& move, std::int64_t g,
                  std::int64_t h = 0) {
        bool fresh = scores.find(s) == scores.end();
        std::size_t steps = move ? scores.at(move->from).steps + 1 : 0;
        scores[s] = {g, steps};
        if (move)
            parents[s] = *move;
        result.metrics.discoveredStates = scores.size();
        if (fresh)
            emitState(StepKind::DiscoverState, s, {}, h);
        if (move) {
            emitState(StepKind::SetParent, s, {}, h);
            mechanisms(*move, steps - 1);
        }
        memory(0);
    }
    void mechanisms(const Move& move, std::size_t action) {
        if (!sink)
            return;
        const auto& special = maze.cell(move.entered).special;
        if (!special)
            return;
        MechanismPayload p;
        p.from = move.from.pos;
        p.entered = move.entered;
        p.after = move.after.pos;
        p.actionIndex = action;
        p.mechanismId = special->id;
        p.fromState = display(move.from);
        p.afterState = display(move.after);
        switch (special->kind) {
        case SpecialKind::Key:
            if (move.from.keysMask != move.after.keysMask) {
                p.beforeMask = move.from.keysMask;
                p.afterMask = move.after.keysMask;
                emit(StepKind::CollectKey, p);
            }
            break;
        case SpecialKind::Switch:
            p.beforeMask = move.from.switchesMask;
            p.afterMask = move.after.switchesMask;
            emit(StepKind::ToggleSwitch, p);
            break;
        case SpecialKind::Portal:
            emit(StepKind::Teleport, p);
            break;
        case SpecialKind::Trap:
            p.extraCost = move.cost - 1;
            emit(StepKind::EnterTrap, p);
            break;
        default:
            break;
        }
    }
    void frontier(std::size_t count, std::size_t bytes) {
        result.metrics.frontierPeak = std::max(result.metrics.frontierPeak, count);
        memory(bytes);
    }
    void memory(std::size_t frontierBytes) {
        auto nodes = scores.size() * (sizeof(decltype(scores)::value_type) + 2 * sizeof(void*)) +
                     parents.size() * (sizeof(ParentMap::value_type) + 2 * sizeof(void*));
        auto buckets = (scores.bucket_count() + parents.bucket_count()) * sizeof(void*);
        result.metrics.estimatedAuxBytes =
            std::max(result.metrics.estimatedAuxBytes,
                     nodes + buckets + frontierBytes + retainedRecursionBytes);
    }
    bool goal(const SearchState& s) {
        if (!StateTransition::isGoal(maze, s))
            return false;
        auto path = PathUtils::reconstruct(initial, s, parents);
        auto metrics = result.metrics;
        result = std::move(path);
        result.metrics = metrics;
        if (result.status != SearchStatus::Success)
            stopped = true;
        return true;
    }
};
struct RetainedBytes {
    SearchContext& ctx;
    std::size_t bytes;
    RetainedBytes(SearchContext& c, std::size_t b) : ctx(c), bytes(b) {
        ctx.retainedRecursionBytes += bytes;
        ctx.memory(0);
    }
    ~RetainedBytes() {
        ctx.retainedRecursionBytes -= bytes;
    }
};
template <class Body>
SearchResult runSearch(const Maze& maze, const SolveConfig& config, RunControl& control,
                       StepSink sink, Body body) {
    SearchResult failure;
    std::optional<SearchContext> active;
    auto preserveMetrics = [&] {
        if (active) {
            failure.metrics = active->result.metrics;
            failure.metrics.elapsedNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                            std::chrono::steady_clock::now() - active->timer)
                                            .count();
        }
    };
    try {
        if (control.cancelled()) {
            failure.status = SearchStatus::Cancelled;
            failure.message = "cancelled";
            return failure;
        }
        if (control.timedOut()) {
            failure.status = SearchStatus::ResourceLimit;
            failure.message = "timeoutMs reached";
            return failure;
        }
        auto valid = maze.validateStructure();
        if (!valid ||
            !StateTransition::validState(
                maze, config.initialState.value_or(StateTransition::initialState(maze)))) {
            failure.status = SearchStatus::InvalidInput;
            failure.message = valid ? "invalid initial state" : valid.message;
            return failure;
        }
        active.emplace(maze, config, control, std::move(sink));
        auto& ctx = *active;
        if (ctx.sink) {
            RunPayload start;
            start.rows = maze.rows();
            start.cols = maze.cols();
            start.start = ctx.initial.pos;
            start.goal = maze.goal;
            start.status = "Running";
            ctx.emit(StepKind::RunStarted, start);
        }
        if (ctx.poll()) {
            std::int64_t h = 0;
            if (config.algorithm == SolveAlgorithm::AStar && ctx.sink) {
                bool portal = false;
                for (const auto& e : maze.specials())
                    if (e.kind == SpecialKind::Portal)
                        portal = true;
                if (!portal)
                    h = std::abs(ctx.initial.pos.row - maze.goal.row) +
                        std::abs(ctx.initial.pos.col - maze.goal.col) +
                        2 * std::abs(ctx.initial.pos.floor - maze.goal.floor);
            }
            ctx.remember(ctx.initial, std::nullopt, 0, h);
            body(ctx);
        }
        if (ctx.result.status == SearchStatus::NoPath && ctx.poll())
            ctx.result.message = "no reachable goal state";
        if (ctx.result.status == SearchStatus::Success &&
            !ctx.poll()) { /* cancellation may arrive through an event callback */
        }
        ctx.result.metrics.elapsedNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                           std::chrono::steady_clock::now() - ctx.timer)
                                           .count();
        if (ctx.result.status == SearchStatus::Success) {
            auto checked = PathUtils::validate(maze, ctx.result);
            if (!checked)
                ctx.fail(SearchStatus::InternalError,
                         "path verification failed: " + checked.message);
        }
        if (ctx.result.status == SearchStatus::Success) {
            std::int64_t pathCost = 0;
            for (std::size_t i = 0; i < ctx.result.moves.size(); ++i) {
                const auto& m = ctx.result.moves[i];
                MechanismPayload p;
                p.from = m.from.pos;
                p.entered = m.entered;
                p.after = m.after.pos;
                p.actionIndex = i;
                p.fromState = ctx.display(m.from);
                p.fromState->g = pathCost;
                pathCost += m.cost;
                p.afterState = ctx.display(m.after);
                p.afterState->g = pathCost;
                p.extraCost = m.cost - 1;
                ctx.emit(StepKind::PathStep, p);
            }
        } else {
            ctx.result.statePath.clear();
            ctx.result.moves.clear();
            ctx.result.coordinates.clear();
            ctx.result.steps = 0;
            ctx.result.totalCost = 0;
        }
        if (ctx.sink) {
            RunPayload finish;
            finish.rows = maze.rows();
            finish.cols = maze.cols();
            finish.start = ctx.initial.pos;
            finish.goal = maze.goal;
            finish.status = toString(ctx.result.status);
            finish.message = ctx.result.message;
            finish.discoveredStates = ctx.result.metrics.discoveredStates;
            finish.expandedStates = ctx.result.metrics.expandedStates;
            finish.frontierPeak = ctx.result.metrics.frontierPeak;
            finish.traceTruncated = ctx.result.metrics.traceTruncated;
            ctx.emit(StepKind::RunFinished, finish);
        }
        return ctx.result;
    } catch (const std::bad_alloc&) {
        failure.status = SearchStatus::ResourceLimit;
        failure.message = "memory allocation failed";
    } catch (const std::exception& e) {
        failure.status = SearchStatus::InternalError;
        failure.message = e.what();
    } catch (...) {
        failure.status = SearchStatus::InternalError;
        failure.message = "unknown search exception";
    }
    preserveMetrics();
    return failure;
}
} // namespace mazelab::detail
