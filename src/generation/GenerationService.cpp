#include "generation/GenerationService.h"
#include "generation/KruskalGenerator.h"
#include "generation/MazeGenerator.h"
#include "generation/PrimGenerator.h"
#include <cmath>
#include <cstddef>
#include <queue>
#include <string>
#include <vector>

namespace mazelab {
namespace {

constexpr int kMaxDifficultyAttempts = 16;

std::uint32_t deriveSeed(std::uint32_t seed, int attempt) {
    if (attempt == 0)
        return seed;
    const std::uint64_t mixed =
        splitmix64(static_cast<std::uint64_t>(seed) +
                   static_cast<std::uint64_t>(attempt) * 0x9E3779B97F4A7C15ULL);
    return static_cast<std::uint32_t>(mixed & 0xFFFFFFFFULL);
}

double deadEndRatioOf(const Maze& maze) {
    std::size_t deadEnds = 0;
    std::size_t total = 0;
    for (int r = 0; r < maze.rows(); ++r)
        for (int c = 0; c < maze.cols(); ++c) {
            ++total;
            if (maze.openNeighbors(Position{r, c}).size() == 1)
                ++deadEnds;
        }
    if (total == 0)
        return 0.0;
    return static_cast<double>(deadEnds) / static_cast<double>(total);
}

// 基础模型自己的网格最短步数，只用于形态统计，不调用搜索模块。
std::size_t baseDistanceOf(const Maze& maze) {
    if (maze.start == maze.goal)
        return 0;
    std::vector<int> distance(static_cast<std::size_t>(maze.rows()) *
                                  static_cast<std::size_t>(maze.cols()),
                              -1);
    std::queue<Position> queue;
    queue.push(maze.start);
    distance[static_cast<std::size_t>(maze.start.row) * static_cast<std::size_t>(maze.cols()) +
             static_cast<std::size_t>(maze.start.col)] = 0;
    while (!queue.empty()) {
        const Position here = queue.front();
        queue.pop();
        const int current = distance[static_cast<std::size_t>(here.row) *
                                         static_cast<std::size_t>(maze.cols()) +
                                     static_cast<std::size_t>(here.col)];
        for (const Position next : maze.openNeighbors(here)) {
            const std::size_t index = static_cast<std::size_t>(next.row) *
                                          static_cast<std::size_t>(maze.cols()) +
                                      static_cast<std::size_t>(next.col);
            if (distance[index] >= 0)
                continue;
            distance[index] = current + 1;
            if (next == maze.goal)
                return static_cast<std::size_t>(current + 1);
            queue.push(next);
        }
    }
    return 0;
}

void fillShapeMetrics(GenerateResult& result) {
    if (!result.maze)
        return;
    result.metrics.deadEndRatio = deadEndRatioOf(*result.maze);
    result.metrics.baseDistance = baseDistanceOf(*result.maze);
}

bool meetsDifficulty(Difficulty difficulty, const GenerationMetrics& metrics, int rows, int cols) {
    switch (difficulty) {
    case Difficulty::Easy:
        return metrics.deadEndRatio >= 0.28;
    case Difficulty::Normal:
        return metrics.deadEndRatio >= 0.10 && metrics.deadEndRatio <= 0.45;
    case Difficulty::Hard:
        return metrics.baseDistance >=
                   static_cast<std::size_t>(rows + cols) * 2U / 3U + 1U &&
               metrics.deadEndRatio <= 0.30;
    case Difficulty::Custom:
        return true;
    }
    return true;
}

double difficultyScore(Difficulty difficulty, const GenerationMetrics& metrics) {
    switch (difficulty) {
    case Difficulty::Easy:
        return metrics.deadEndRatio;
    case Difficulty::Normal:
        return -std::fabs(metrics.deadEndRatio - 0.25);
    case Difficulty::Hard:
        return static_cast<double>(metrics.baseDistance);
    case Difficulty::Custom:
        return 0.0;
    }
    return 0.0;
}

const IMazeGenerator& generatorFor(GenerateAlgorithm algorithm) {
    static const KruskalGenerator kruskal;
    static const PrimGenerator prim;
    return algorithm == GenerateAlgorithm::Prim ? static_cast<const IMazeGenerator&>(prim)
                                                : static_cast<const IMazeGenerator&>(kruskal);
}

RunPayload runPayloadOf(const GenerateConfig& config, const char* status, const std::string& message,
                        std::size_t expanded, bool truncated) {
    RunPayload payload;
    payload.rows = config.rows;
    payload.cols = config.cols;
    payload.start = config.start;
    payload.goal = config.goal.value_or(Position{config.rows - 1, config.cols - 1});
    payload.status = status;
    payload.message = message;
    payload.expandedStates = expanded;
    payload.traceTruncated = truncated;
    return payload;
}

} // namespace

GenerateResult GenerationService::generateBase(const GenerateConfig& config, RunControl& control,
                                               StepSink sink) {
    GenerateResult result;
    std::string error;
    if (!validateGenerateConfig(config, error)) {
        result.status = GenerationStatus::InvalidInput;
        result.message = error;
        result.actualConfig = config;
        return result;
    }

    const IMazeGenerator& generator = generatorFor(config.algorithm);

    // 先静默试跑挑选种子，再用最终种子带事件重跑一遍，保证事件流与返回模型完全对应。
    GenerateConfig chosen = config;
    bool found = false;
    double bestScore = 0.0;
    for (int attempt = 0; attempt < kMaxDifficultyAttempts; ++attempt) {
        GenerateConfig probe = config;
        probe.seed = deriveSeed(config.seed, attempt);
        EventEmitter silent{"probe", generator.name(), {}, 0};
        GenerateResult candidate = generator.generate(probe, control, silent);
        if (candidate.status == GenerationStatus::Cancelled ||
            candidate.status == GenerationStatus::ResourceLimit) {
            candidate.actualConfig = probe;
            return candidate;
        }
        if (candidate.status != GenerationStatus::Success)
            return candidate;
        fillShapeMetrics(candidate);
        const double score = difficultyScore(config.difficulty, candidate.metrics);
        if (!found || score > bestScore) {
            found = true;
            bestScore = score;
            chosen = probe;
        }
        if (meetsDifficulty(config.difficulty, candidate.metrics, config.rows, config.cols))
            break;
    }
    chosen.difficulty = config.difficulty;

    EventEmitter events(control.taskId, generator.name(), std::move(sink),
                        control.limits.maxTraceEvents);
    events.beginRun(runPayloadOf(chosen, "Running", "", 0, false));

    result = generator.generate(chosen, control, events);
    if (result.status == GenerationStatus::Success)
        fillShapeMetrics(result);

    const char* status = toString(result.status);
    events.finishRun(runPayloadOf(chosen, status, result.message, result.metrics.acceptedEdges,
                                  events.truncated()));
    if (events.truncated())
        result.message = result.message.empty() ? "事件数量超过上限，已截断"
                                                : result.message + "；事件数量超过上限，已截断";
    return result;
}

GenerationComparison GenerationService::compare(const GenerateConfig& config, RunControl& control,
                                                StepSink sink) {
    GenerationComparison comparison;
    comparison.mode = config.comparisonMode;
    comparison.seed = config.seed;

    GenerateConfig kruskalConfig = config;
    kruskalConfig.algorithm = GenerateAlgorithm::Kruskal;
    GenerateConfig primConfig = config;
    primConfig.algorithm = GenerateAlgorithm::Prim;

    comparison.kruskal = generateBase(kruskalConfig, control, sink);
    comparison.prim = generateBase(primConfig, control, sink);
    comparison.seed = comparison.kruskal.actualConfig.seed;

    if (comparison.kruskal.maze && comparison.prim.maze) {
        const Maze& a = *comparison.kruskal.maze;
        const Maze& b = *comparison.prim.maze;
        bool same = a.rows() == b.rows() && a.cols() == b.cols();
        if (same)
            for (int r = 0; r < a.rows() && same; ++r)
                for (int c = 0; c < a.cols() && same; ++c)
                    same = a.cell(Position{r, c}).walls == b.cell(Position{r, c}).walls;
        comparison.identicalWalls = same;
        comparison.sameDeadEndRatio =
            std::fabs(comparison.kruskal.metrics.deadEndRatio -
                      comparison.prim.metrics.deadEndRatio) < 1e-12;
    }
    return comparison;
}

GenerateConfig GenerationService::difficultyPreset(Difficulty difficulty, std::uint32_t seed) {
    GenerateConfig config;
    config.seed = seed;
    config.difficulty = difficulty;
    switch (difficulty) {
    case Difficulty::Easy:
        config.rows = 10;
        config.cols = 10;
        break;
    case Difficulty::Normal:
        config.rows = 20;
        config.cols = 20;
        break;
    case Difficulty::Hard:
        config.rows = 30;
        config.cols = 30;
        break;
    case Difficulty::Custom:
        break;
    }
    return config;
}

} // namespace mazelab
