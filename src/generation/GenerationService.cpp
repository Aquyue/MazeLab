#include "generation/GenerationService.h"
#include "generation/KruskalGenerator.h"
#include "generation/PrimGenerator.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <numeric>
#include <random>
#include <tuple>
#include <vector>
namespace mazelab {
namespace {
double deadEndRatioOf(const Maze& maze) {
    std::size_t deadEnds = 0;
    std::size_t total = 0;
    for (int slot = 0; slot < maze.slotCount(); ++slot) {
        const auto p = maze.position(slot);
        if (maze.contains(p)) {
            ++total;
            if (maze.openNeighbors(p).size() == 1)
                ++deadEnds;
        }
    }
    if (total == 0)
        return 0.0;
    return static_cast<double>(deadEnds) / static_cast<double>(total);
}

std::vector<Position> basePath(const Maze& maze, Position start, Position goal) {
    std::vector<int> parent(maze.slotCount(), -1);
    std::vector<Position> queue{start};
    parent[maze.index(start)] = maze.index(start);
    for (std::size_t i = 0; i < queue.size(); ++i) {
        const auto here = queue[i];
        if (here == goal) {
            std::vector<Position> path{goal};
            for (auto p = goal; p != start;) {
                p = maze.position(parent[maze.index(p)]);
                path.push_back(p);
            }
            std::reverse(path.begin(), path.end());
            return path;
        }
        for (const Position next : maze.openNeighbors(here)) {
            const auto index = maze.index(next);
            if (parent[index] >= 0)
                continue;
            parent[index] = maze.index(here);
            queue.push_back(next);
        }
    }
    return {};
}

auto pathScore(const Maze& maze) {
    auto path = basePath(maze, maze.start, maze.goal);
    int climbs = 0;
    for (std::size_t i = 1; i < path.size(); ++i)
        climbs += path[i - 1].floor != path[i].floor;
    return std::make_pair(climbs, path.size());
}

void fillShapeMetrics(GenerateResult& result) {
    if (!result.maze)
        return;
    result.metrics.deadEndRatio = deadEndRatioOf(*result.maze);
    const auto distance = pathScore(*result.maze).second;
    result.metrics.baseDistance = distance ? distance - 1 : 0;
}

const IMazeGenerator& generatorFor(GenerateAlgorithm a) {
    static const KruskalGenerator kruskal;
    static const PrimGenerator prim;
    return a == GenerateAlgorithm::Prim ? static_cast<const IMazeGenerator&>(prim)
                                        : static_cast<const IMazeGenerator&>(kruskal);
}

bool reserveStair(Maze& maze, const StairConnection& stair) {
    const Position a = stair.lowerShaft(), b = stair.upperShaft();
    for (auto p : {stair.lower, stair.upper, a, b})
        if (!maze.contains(p) || maze.stairAt(p))
            return false;
    for (auto pair : {std::make_pair(a, stair.lower), std::make_pair(b, stair.upper)}) {
        const auto [shaft, landing] = pair;
        if (shaft == maze.start || shaft == maze.goal)
            return false;
        const auto branch = maze.openNeighbors(shaft);
        if (branch.size() != 1 || maze.stairAt(branch.front()) ||
            (branch.front() == landing && maze.openNeighbors(landing).size() < 2))
            return false;
    }
    for (auto p : {a, b})
        maze.closePassage(p, maze.openNeighbors(p).front());
    return true;
}

bool connectFloors(Maze& maze, int floor, bool extra, std::mt19937& rng, RunControl& control) {
    std::vector<StairConnection> candidates;
    for (int row = 0; row < maze.rows(); ++row)
        for (int col = 0; col < maze.cols(); ++col)
            for (auto d : directions) {
                const Position lower{row, col, floor};
                auto upper = adjacent(lower, d);
                ++upper.floor;
                if (maze.inBounds(upper))
                    candidates.push_back({lower, upper});
            }
    std::shuffle(candidates.begin(), candidates.end(), rng);
    std::optional<Maze> best;
    std::pair<int, std::size_t> score{-1, 0};
    int proposals = 0;
    for (const auto& stair : candidates) {
        if (control.cancelled() || control.timedOut())
            return false;
        // Rule out occupied footprints and non-leaves before copying the floor graph.
        const auto lowerShaft = stair.lowerShaft(), upperShaft = stair.upperShaft();
        if (!maze.acceptsSpecial(lowerShaft) || !maze.acceptsSpecial(upperShaft) ||
            maze.stairAt(stair.lower) || maze.stairAt(stair.upper) ||
            maze.openNeighbors(lowerShaft).size() != 1 || maze.openNeighbors(upperShaft).size() != 1)
            continue;
        Maze proposed = maze;
        if (!reserveStair(proposed, stair))
            continue;
        const auto cycle = basePath(proposed, stair.lower, stair.upper);
        proposed.addStair(stair);
        if (cycle.empty()) {
            maze = std::move(proposed);
            return true;
        }
        std::vector<std::pair<Position, Position>> cuts;
        for (std::size_t i = 1; i < cycle.size(); ++i) {
            const auto a = cycle[i - 1], b = cycle[i];
            if (a.floor == b.floor && !proposed.stairAt(a) && !proposed.stairAt(b))
                cuts.emplace_back(a, b);
        }
        if (cuts.empty())
            continue;
        std::shuffle(cuts.begin(), cuts.end(), rng);
        for (std::size_t i = 0; i < std::min<std::size_t>(cuts.size(), 10); ++i) {
            const auto [a, b] = cuts[i];
            proposed.closePassage(a, b);
            const auto ranking = pathScore(proposed);
            if (ranking > score) {
                best = proposed;
                score = ranking;
            }
            proposed.openPassage(a, b);
        }
        if (++proposals >= (extra ? 12 : 1))
            break;
    }
    if (!best)
        return false;
    maze = std::move(*best);
    return true;
}
} // namespace

GenerateResult GenerationService::generateFourFloors(const GenerateConfig& config,
                                                     RunControl& control) try {
    const auto started = std::chrono::steady_clock::now();
    GenerateResult result;
    result.actualConfig = config;
    if (!validateGenerateConfig(config, result.message) || config.rows > 30 || config.cols > 30) {
        result.status = GenerationStatus::InvalidInput;
        if (result.message.empty())
            result.message = "Four-floor mazes support at most 30 rows and 30 columns.";
        return result;
    }
    std::tuple<bool, int, int, std::size_t> bestScore{false, -1, 0, 0};
    for (int attempt = 0; attempt < 24 && !control.cancelled() && !control.timedOut(); ++attempt) {
        Maze maze(config.rows, config.cols, 4);
        maze.seed = config.seed;
        maze.generator = toString(config.algorithm);
        maze.id = "four-floor-" + maze.generator + "-" + std::to_string(config.seed);
        maze.start = config.start;
        if (config.goal)
            maze.goal = {config.goal->row, config.goal->col, 3};
        auto layer = config;
        layer.difficulty = Difficulty::Custom;
        const auto seed = config.seed + static_cast<std::uint32_t>(attempt) * 0x85EBCA6Bu;
        std::mt19937 rng(seed);
        for (int floor = 0; floor < maze.floors(); ++floor) {
            layer.seed = seed + static_cast<std::uint32_t>(floor) * 0x9E3779B9u;
            auto part = generateBase(layer, control);
            if (part.status != GenerationStatus::Success)
                return part;
            for (int row = 0; row < maze.rows(); ++row)
                for (int col = 0; col < maze.cols(); ++col)
                    maze.setWalls({row, col, floor}, part.maze->cell({row, col}).walls);
        }
        bool connected = true;
        for (int floor = 0; floor < maze.floors() - 1 && connected; ++floor)
            connected = connectFloors(maze, floor, false, rng, control);
        if (!connected)
            continue;
        const int targetPerPair = std::clamp(maze.rows() * maze.cols() / 90 + 2, 2, 4);
        int pairsWithExtras = 0;
        for (int round = 1; round < targetPerPair; ++round)
            for (int floor = 0; floor < maze.floors() - 1; ++floor)
                if (connectFloors(maze, floor, true, rng, control) && round == 1)
                    ++pairsWithExtras;
        if (!maze.validateBase())
            continue;
        const auto [climbs, length] = pathScore(maze);
        const auto score = std::make_tuple(climbs >= 5, pairsWithExtras, climbs, length);
        if (score > bestScore) {
            bestScore = score;
            result.maze = std::move(maze);
        }
        if ((climbs >= 5 && pairsWithExtras == 3) || attempt >= 7)
            break;
    }
    if (control.cancelled() || control.timedOut()) {
        result.status = control.cancelled() ? GenerationStatus::Cancelled
                                            : GenerationStatus::ResourceLimit;
        result.message = control.cancelled() ? "Generation cancelled." : "Generation timed out.";
        result.maze.reset();
    } else if (!result.maze) {
        result.status = GenerationStatus::LayoutUnsolvable;
        result.message = "No legal stair layout fits these dimensions. Increase the map size.";
    } else {
        result.status = GenerationStatus::Success;
        result.metrics.vertices = result.maze->slotCount() - 2 * result.maze->stairs().size();
        result.metrics.acceptedEdges = result.metrics.vertices - 1;
        fillShapeMetrics(result);
    }
    result.totalElapsedNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                std::chrono::steady_clock::now() - started).count();
    return result;
} catch (const std::bad_alloc&) {
    GenerateResult result;
    result.actualConfig = config;
    result.status = GenerationStatus::ResourceLimit;
    result.message = "Maze allocation failed.";
    return result;
} catch (const std::exception& error) {
    GenerateResult result;
    result.actualConfig = config;
    result.status = GenerationStatus::InternalError;
    result.message = error.what();
    return result;
}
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
