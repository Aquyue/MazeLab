#include "generation/PrimGenerator.h"
#include "generation/MinHeap.h"
#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

namespace mazelab {
namespace {

std::size_t stableEdgeId(Position a, Position b, int cols) {
    const Position first = (cellIndex(a, cols) < cellIndex(b, cols)) ? a : b;
    const Position second = (first == a) ? b : a;
    const std::size_t direction = (first.row == second.row) ? 0U : 1U;
    return cellIndex(first, cols) * 2U + direction;
}

void pushCellEdges(std::vector<GridEdge>& out, Position cell, int rows, int cols,
                   std::uint32_t seed, int salt) {
    static constexpr Direction candidates[4] = {Direction::Up, Direction::Right, Direction::Down,
                                                Direction::Left};
    for (Direction d : candidates) {
        const Position next = adjacent(cell, d);
        if (next.row < 0 || next.row >= rows || next.col < 0 || next.col >= cols)
            continue;
        GridEdge edge;
        edge.from = cell;
        edge.to = next;
        edge.weight = edgeWeight(seed, cell, next, salt);
        edge.id = stableEdgeId(cell, next, cols);
        out.push_back(edge);
    }
}

} // namespace

GenerateResult PrimGenerator::generate(const GenerateConfig& config, RunControl& control,
                                       EventEmitter& events) const {
    GenerateResult result;
    result.actualConfig = config;

    std::string error;
    if (!validateGenerateConfig(config, error)) {
        result.status = GenerationStatus::InvalidInput;
        result.message = error;
        return result;
    }

    Maze maze = freshMaze(config, "Prim", "generated-prim-" + std::to_string(config.seed));
    const int salt = config.comparisonMode == ComparisonMode::SharedWeights ? 0 : 2;
    const std::size_t vertexCount = static_cast<std::size_t>(config.rows) *
                                    static_cast<std::size_t>(config.cols);

    GenerationMetrics metrics;
    metrics.vertices = vertexCount;

    GenerationMetrics* statistics = &metrics;
    const auto observer = [&events, statistics](const HeapChange<GridEdge>& change) {
        HeapPayload payload;
        payload.heapId = "prim-frontier";
        payload.entryId = change.value.id;
        payload.otherEntryId = change.otherValue.id;
        payload.index = change.index;
        payload.otherIndex = change.otherIndex;
        payload.state.pos = change.value.to;
        payload.state.structureId = "prim-frontier";
        payload.priority = change.value.weight;
        switch (change.operation) {
        case HeapOperation::Push:
            ++statistics->heapPushCount;
            events.emit(StepKind::HeapPush, payload);
            break;
        case HeapOperation::Swap:
            events.emit(StepKind::HeapSwap, payload);
            break;
        case HeapOperation::Pop:
            ++statistics->heapPopCount;
            events.emit(StepKind::HeapPop, payload);
            break;
        }
    };

    MinHeap<GridEdge, EdgeByWeight> frontier{EdgeByWeight{}, observer};
    std::vector<bool> visited(vertexCount, false);
    std::vector<GridEdge> staged;
    staged.reserve(4);

    const Position start = config.start;
    visited[cellIndex(start, config.cols)] = true;
    staged.clear();
    pushCellEdges(staged, start, config.rows, config.cols, config.seed, salt);
    metrics.candidateEdges += staged.size();
    for (const GridEdge& edge : staged)
        frontier.push(edge);

    const auto started = std::chrono::steady_clock::now();
    while (!frontier.empty()) {
        if (control.cancelled()) {
            result.status = GenerationStatus::Cancelled;
            result.message = "生成被取消";
            return result;
        }
        if (control.timedOut()) {
            result.status = GenerationStatus::ResourceLimit;
            result.message = "生成超时";
            return result;
        }
        const std::optional<GridEdge> candidate = frontier.pop();
        if (!candidate)
            break;
        events.emit(StepKind::ConsiderEdge, EdgePayload{candidate->from, candidate->to,
                                                       candidate->id, candidate->weight,
                                                       "candidate"});
        const std::size_t target = cellIndex(candidate->to, config.cols);
        if (visited[target]) {
            events.emit(StepKind::RejectEdge, EdgePayload{candidate->from, candidate->to,
                                                          candidate->id, candidate->weight,
                                                          "already in tree"});
            continue;
        }
        visited[target] = true;
        maze.openPassage(candidate->from, candidate->to);
        ++metrics.acceptedEdges;
        events.emit(StepKind::AcceptEdge, EdgePayload{candidate->from, candidate->to,
                                                      candidate->id, candidate->weight, "accepted"});
        events.emit(StepKind::OpenPassage, EdgePayload{candidate->from, candidate->to,
                                                       candidate->id, candidate->weight, "opened"});
        if (metrics.acceptedEdges + 1 == vertexCount)
            break;
        staged.clear();
        pushCellEdges(staged, candidate->to, config.rows, config.cols, config.seed, salt);
        for (const GridEdge& edge : staged) {
            ++metrics.candidateEdges;
            frontier.push(edge);
        }
    }
    metrics.elapsedNs =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() -
                                                             started)
            .count();

    const StructureValidation validation = maze.validateBase();
    if (!validation) {
        result.status = GenerationStatus::InternalError;
        result.message = validation.message.empty() ? "生成结果不是 Perfect Maze" : validation.message;
        result.metrics = metrics;
        return result;
    }

    result.status = GenerationStatus::Success;
    result.maze = std::move(maze);
    result.metrics = metrics;
    return result;
}

} // namespace mazelab
