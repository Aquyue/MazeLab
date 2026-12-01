#include "generation/KruskalGenerator.h"
#include "generation/UnionFind.h"
#include <algorithm>
#include <chrono>
#include <string>

namespace mazelab {

GenerateResult KruskalGenerator::generate(const GenerateConfig& config, RunControl& control,
                                          EventEmitter& events) const {
    GenerateResult result;
    result.actualConfig = config;

    std::string error;
    if (!validateGenerateConfig(config, error)) {
        result.status = GenerationStatus::InvalidInput;
        result.message = error;
        return result;
    }

    Maze maze = freshMaze(config, "Kruskal", "generated-kruskal-" + std::to_string(config.seed));
    const int salt = config.comparisonMode == ComparisonMode::SharedWeights ? 0 : 1;
    std::vector<GridEdge> edges = buildGridEdges(config.rows, config.cols, config.seed, salt);
    std::sort(edges.begin(), edges.end(), EdgeByWeight{});

    const std::size_t vertexCount = static_cast<std::size_t>(config.rows) *
                                    static_cast<std::size_t>(config.cols);
    UnionFind sets(vertexCount, &events);

    GenerationMetrics metrics;
    metrics.vertices = vertexCount;
    metrics.candidateEdges = edges.size();

    const auto started = std::chrono::steady_clock::now();
    for (const GridEdge& edge : edges) {
        if (control.cancelled()) {
            result.status = GenerationStatus::Cancelled;
            result.message = "生成被取消";
            result.actualConfig = config;
            return result;
        }
        if (control.timedOut()) {
            result.status = GenerationStatus::ResourceLimit;
            result.message = "生成超时";
            result.actualConfig = config;
            return result;
        }
        events.emit(StepKind::ConsiderEdge,
                    EdgePayload{edge.from, edge.to, edge.id, edge.weight, "candidate"});
        if (sets.unite(cellIndex(edge.from, config.cols), cellIndex(edge.to, config.cols))) {
            maze.openPassage(edge.from, edge.to);
            ++metrics.acceptedEdges;
            events.emit(StepKind::AcceptEdge,
                        EdgePayload{edge.from, edge.to, edge.id, edge.weight, "accepted"});
            events.emit(StepKind::OpenPassage,
                        EdgePayload{edge.from, edge.to, edge.id, edge.weight, "opened"});
            if (metrics.acceptedEdges + 1 == vertexCount)
                break;
        } else {
            events.emit(StepKind::RejectEdge,
                        EdgePayload{edge.from, edge.to, edge.id, edge.weight, "cycle"});
        }
    }
    metrics.elapsedNs =
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() -
                                                             started)
            .count();
    metrics.findCount = sets.findCount();
    metrics.uniteCount = sets.uniteCount();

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
