#include "generation/PrimGenerator.h"
#include "generation/MinHeap.h"
#include <chrono>
#include <vector>

namespace mazelab {
GenerateResult PrimGenerator::generate(const GenerateConfig& input, RunControl& control,
                                       EventEmitter& events) const {
    GenerateResult result;
    result.actualConfig = input;
    std::string error;
    if (!validateGenerateConfig(input, error)) {
        result.status = GenerationStatus::InvalidInput;
        result.message = error;
        return result;
    }
    auto config = input;
    config.algorithm = GenerateAlgorithm::Prim;
    config.seed = generationSeed(config);
    result.actualConfig = config;
    const auto started = std::chrono::steady_clock::now();
    auto finish = [&](GenerationStatus status, const std::string& message = {}) {
        result.status = status;
        result.message = message;
        result.traceTruncated = events.truncated();
        result.metrics.elapsedNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                       std::chrono::steady_clock::now() - started)
                                       .count();
        return result;
    };
    if (control.cancelled())
        return finish(GenerationStatus::Cancelled, "generation cancelled");
    if (control.timedOut())
        return finish(GenerationStatus::ResourceLimit, "generation timeoutMs reached");
    Maze maze = freshMaze(config, "Prim", "generated-prim-" + std::to_string(config.seed));
    const auto vertices = static_cast<std::size_t>(config.rows) * config.cols;
    const auto edges = buildGridEdges(config.rows, config.cols, config.seed);
    std::vector<std::vector<GridEdge>> adjacency(vertices);
    for (const auto& edge : edges) {
        adjacency[cellIndex(edge.from, config.cols)].push_back(edge);
        adjacency[cellIndex(edge.to, config.cols)].push_back(
            {edge.to, edge.from, edge.weight, edge.id});
    }
    auto& metrics = result.metrics;
    metrics.vertices = vertices;
    metrics.candidateEdges = edges.size();
    using Heap = MinHeap<GridEdge, EdgeByWeight>;
    Heap::Observer observer;
    if (events.connected())
        observer = [&](const HeapChange<GridEdge>& change) {
            HeapPayload p;
            p.heapId = "prim-frontier";
            p.entryId = change.value.id;
            p.otherEntryId = change.otherValue.id;
            p.index = change.index;
            p.otherIndex = change.otherIndex;
            p.state.pos = change.value.to;
            p.state.structureId = p.heapId;
            p.priority = change.value.weight;
            events.record(change.operation == HeapOperation::Push  ? StepKind::HeapPush
                          : change.operation == HeapOperation::Pop ? StepKind::HeapPop
                                                                   : StepKind::HeapSwap,
                          p);
        };
    Heap frontier(EdgeByWeight{}, std::move(observer));
    std::vector<bool> visited(vertices, false);
    auto addEdges = [&](Position p) {
        for (const auto& edge : adjacency[cellIndex(p, config.cols)])
            if (!visited[cellIndex(edge.to, config.cols)]) {
                frontier.push(edge);
                ++metrics.heapPushCount;
            }
    };
    visited[cellIndex(config.start, config.cols)] = true;
    addEdges(config.start);
    std::size_t considered = 0;
    GenerationStatus status = GenerationStatus::Success;
    while (!frontier.empty()) {
        if (control.cancelled()) {
            status = GenerationStatus::Cancelled;
            error = "generation cancelled";
            break;
        }
        if (control.timedOut()) {
            status = GenerationStatus::ResourceLimit;
            error = "generation timeoutMs reached";
            break;
        }
        if (considered >= control.limits.maxExpandedStates) {
            status = GenerationStatus::ResourceLimit;
            error = "generation maxExpandedStates reached";
            break;
        }
        ++considered;
        auto candidate = frontier.pop();
        if (!candidate)
            break;
        ++metrics.heapPopCount;
        const auto& edge = *candidate;
        if (events.connected())
            events.record(StepKind::ConsiderEdge,
                          EdgePayload{edge.from, edge.to, edge.id, edge.weight, "candidate"});
        const auto target = cellIndex(edge.to, config.cols);
        if (visited[target]) {
            if (events.connected())
                events.record(StepKind::RejectEdge, EdgePayload{edge.from, edge.to, edge.id,
                                                                edge.weight, "already in tree"});
            continue;
        }
        visited[target] = true;
        maze.openPassage(edge.from, edge.to);
        ++metrics.acceptedEdges;
        if (events.connected()) {
            events.record(StepKind::AcceptEdge,
                          EdgePayload{edge.from, edge.to, edge.id, edge.weight, "accepted"});
            events.record(StepKind::OpenPassage,
                          EdgePayload{edge.from, edge.to, edge.id, edge.weight, "opened"});
        }
        if (metrics.acceptedEdges + 1 == vertices)
            break;
        addEdges(edge.to);
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                             std::chrono::steady_clock::now() - started)
                             .count();
    if (status == GenerationStatus::Success && control.cancelled()) {
        status = GenerationStatus::Cancelled;
        error = "generation cancelled";
    }
    if (status == GenerationStatus::Success && control.timedOut()) {
        status = GenerationStatus::ResourceLimit;
        error = "generation timeoutMs reached";
    }
    if (status == GenerationStatus::Success) {
        const auto valid = maze.validateBase();
        if (!valid) {
            status = GenerationStatus::InternalError;
            error = valid.message;
        } else
            result.maze = std::move(maze);
    }
    result.status = status;
    result.message = error;
    result.metrics.elapsedNs = elapsed;
    result.traceTruncated = events.truncated();
    return result;
}
} // namespace mazelab
