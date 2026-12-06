#include "generation/KruskalGenerator.h"
#include "generation/UnionFind.h"
#include <algorithm>
#include <chrono>

namespace mazelab {
GenerateResult KruskalGenerator::generate(const GenerateConfig& input, RunControl& control,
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
    config.algorithm = GenerateAlgorithm::Kruskal;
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
    Maze maze = freshMaze(config, "Kruskal", "generated-kruskal-" + std::to_string(config.seed));
    auto edges = buildGridEdges(config.rows, config.cols, config.seed);
    std::sort(edges.begin(), edges.end(), EdgeByWeight{});
    const auto vertices = static_cast<std::size_t>(config.rows) * config.cols;
    UnionFind sets(vertices, events.connected() ? &events : nullptr);
    auto& metrics = result.metrics;
    metrics.vertices = vertices;
    metrics.candidateEdges = edges.size();
    std::size_t considered = 0;
    GenerationStatus status = GenerationStatus::Success;
    for (const auto& edge : edges) {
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
        if (events.connected())
            events.record(StepKind::ConsiderEdge,
                          EdgePayload{edge.from, edge.to, edge.id, edge.weight, "candidate"});
        if (sets.unite(cellIndex(edge.from, config.cols), cellIndex(edge.to, config.cols))) {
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
        } else if (events.connected())
            events.record(StepKind::RejectEdge,
                          EdgePayload{edge.from, edge.to, edge.id, edge.weight, "cycle"});
    }
    metrics.findCount = sets.findCount();
    metrics.uniteCount = sets.uniteCount();
    // Validation and shape statistics are outside the core generation timer.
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
