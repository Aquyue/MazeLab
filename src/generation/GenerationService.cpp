#include "generation/GenerationService.h"
#include "generation/KruskalGenerator.h"
#include "generation/PrimGenerator.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <queue>
#include <numeric>
#include <vector>
namespace mazelab {
namespace {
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
    std::vector<int> distance(
        static_cast<std::size_t>(maze.rows()) * static_cast<std::size_t>(maze.cols()), -1);
    std::queue<Position> queue;
    queue.push(maze.start);
    distance[static_cast<std::size_t>(maze.start.row) * static_cast<std::size_t>(maze.cols()) +
             static_cast<std::size_t>(maze.start.col)] = 0;
    while (!queue.empty()) {
        const Position here = queue.front();
        queue.pop();
        const int current =
            distance[static_cast<std::size_t>(here.row) * static_cast<std::size_t>(maze.cols()) +
                     static_cast<std::size_t>(here.col)];
        for (const Position next : maze.openNeighbors(here)) {
            const std::size_t index =
                static_cast<std::size_t>(next.row) * static_cast<std::size_t>(maze.cols()) +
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

const IMazeGenerator& generatorFor(GenerateAlgorithm a) {
    static const KruskalGenerator kruskal;
    static const PrimGenerator prim;
    return a == GenerateAlgorithm::Prim ? static_cast<const IMazeGenerator&>(prim)
                                        : static_cast<const IMazeGenerator&>(kruskal);
}
} // namespace
GenerateResult GenerationService::generateBase(const GenerateConfig& config, RunControl& control,
                                               StepSink sink) {
    const auto started = std::chrono::steady_clock::now();
    auto duration = [&] {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
                   std::chrono::steady_clock::now() - started)
            .count();
    };
    GenerateResult result;
    result.actualConfig = config;
    try {
        std::string error;
        if (!validateGenerateConfig(config, error)) {
            result.status = GenerationStatus::InvalidInput;
            result.message = error;
            return result;
        }
        const auto& generator = generatorFor(config.algorithm);
        if (config.difficulty == Difficulty::Custom) {
            result = generator.generate(config, control, std::move(sink));
            if (result.status == GenerationStatus::Success)
                fillShapeMetrics(result);
            result.totalElapsedNs = duration();
            return result;
        }
        struct Candidate {
            GenerateConfig input;
            GenerateResult output;
            std::size_t index;
        };
        std::vector<Candidate> candidates;
        for (std::size_t i = 0; i < 10; ++i) {
            auto probe = config;
            probe.seed = config.seed + static_cast<std::uint32_t>(i) * 0x9E3779B9u;
            auto generated = generator.generate(probe, control, StepSink{});
            if (generated.status != GenerationStatus::Success) {
                generated.candidateCount = i + 1;
                generated.totalElapsedNs = duration();
                return generated;
            }
            fillShapeMetrics(generated);
            candidates.push_back({probe, std::move(generated), i});
        }
        std::vector<std::size_t> ranking(candidates.size());
        std::iota(ranking.begin(), ranking.end(), 0);
        std::stable_sort(ranking.begin(), ranking.end(), [&](auto a, auto b) {
            return candidates[a].output.metrics.baseDistance <
                   candidates[b].output.metrics.baseDistance;
        });
        auto rank = config.difficulty == Difficulty::Easy   ? 0
                    : config.difficulty == Difficulty::Hard ? ranking.size() - 1
                                                            : (ranking.size() - 1) / 2;
        auto targetDistance = candidates[ranking[rank]].output.metrics.baseDistance;
        auto chosen = std::find_if(candidates.begin(), candidates.end(), [&](const auto& item) {
            return item.output.metrics.baseDistance == targetDistance;
        });
        const auto selectionTime = duration();
        result = sink ? generator.generate(chosen->input, control, std::move(sink))
                      : std::move(chosen->output);
        if (result.status == GenerationStatus::Success && result.maze)
            fillShapeMetrics(result);
        result.selectedCandidateIndex = chosen->index;
        result.candidateCount = candidates.size();
        result.selectionElapsedNs = selectionTime;
        result.totalElapsedNs = duration();
        return result;
    } catch (const std::exception& e) {
        result = {};
        result.status = GenerationStatus::InternalError;
        result.message = e.what();
    } catch (...) {
        result = {};
        result.status = GenerationStatus::InternalError;
        result.message = "unknown generation service exception";
    }
    result.totalElapsedNs = duration();
    return result;
}
GenerationComparison GenerationService::compare(const GenerateConfig& config, RunControl& control,
                                                StepSink sink) {
    GenerationComparison comparison;
    comparison.mode = config.comparisonMode;
    comparison.seed = config.seed;
    auto a = config;
    a.algorithm = GenerateAlgorithm::Kruskal;
    a.difficulty = Difficulty::Custom;
    auto b = config;
    b.algorithm = GenerateAlgorithm::Prim;
    b.difficulty = Difficulty::Custom;
    std::uint64_t sequence = 0;
    StepSink forward;
    if (sink)
        forward = [&](const StepEvent& event) {
            auto copy = event;
            copy.sequence = sequence++;
            sink(copy);
        };
    comparison.kruskal = generateBase(a, control, forward);
    comparison.prim = generateBase(b, control, forward);
    if (comparison.kruskal.maze && comparison.prim.maze) {
        const auto& ma = *comparison.kruskal.maze;
        const auto& mb = *comparison.prim.maze;
        bool same = ma.rows() == mb.rows() && ma.cols() == mb.cols();
        for (int r = 0; r < ma.rows() && same; ++r)
            for (int c = 0; c < ma.cols() && same; ++c)
                same = ma.cell({r, c}).walls == mb.cell({r, c}).walls;
        comparison.identicalWalls = same;
        comparison.sameDeadEndRatio = std::fabs(comparison.kruskal.metrics.deadEndRatio -
                                                comparison.prim.metrics.deadEndRatio) < 1e-12;
    }
    return comparison;
}
GenerateConfig GenerationService::difficultyPreset(Difficulty difficulty, std::uint32_t seed) {
    GenerateConfig config;
    config.seed = seed;
    config.difficulty = difficulty;
    if (difficulty == Difficulty::Easy)
        config.rows = config.cols = 10;
    if (difficulty == Difficulty::Hard)
        config.rows = config.cols = 30;
    return config;
}
} // namespace mazelab
