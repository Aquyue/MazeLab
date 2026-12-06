#include "TestSupport.h"
#include "app/MazeWorkflow.h"
#include "common/MazeIO.h"
#include "generation/GenerationService.h"
#include "generation/SpecialLayout.h"
#include "lab/BenchmarkRunner.h"
#include <filesystem>
#include <fstream>
#include <set>
using namespace mazelab;
using namespace mazelab::test;
namespace {
struct TempDirectory {
    std::filesystem::path path =
        std::filesystem::temp_directory_path() /
        std::filesystem::u8path(
            "MazeLab_AB_联调_" +
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    TempDirectory() {
        std::filesystem::create_directories(path);
    }
    ~TempDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};
GenerateConfig custom(int size, GenerateAlgorithm a, std::uint32_t seed = 42) {
    GenerateConfig c;
    c.rows = c.cols = size;
    c.algorithm = a;
    c.seed = seed;
    c.difficulty = Difficulty::Custom;
    c.comparisonMode = ComparisonMode::SharedWeights;
    return c;
}
bool sameWalls(const Maze& a, const Maze& b) {
    if (a.rows() != b.rows() || a.cols() != b.cols())
        return false;
    for (int r = 0; r < a.rows(); ++r)
        for (int c = 0; c < a.cols(); ++c)
            if (a.cell({r, c}).walls != b.cell({r, c}).walls)
                return false;
    return true;
}
} // namespace
int main(int argc, char** argv) {
    return runMain(argc, argv, [] {
        check("real generation -> five solvers -> path replay", [] {
            for (auto a : {GenerateAlgorithm::Kruskal, GenerateAlgorithm::Prim})
                for (auto seed : {42u, 43u, 44u}) {
                    RunControl run;
                    auto generated = GenerationService::generateBase(custom(10, a, seed), run);
                    CHECK(generated.status == GenerationStatus::Success && generated.maze);
                    for (auto algorithm : algorithms) {
                        auto result = solve(*generated.maze, algorithm);
                        CHECK(result.status == SearchStatus::Success);
                        CHECK(PathUtils::validate(*generated.maze, result));
                        CHECK(result.steps == generated.metrics.baseDistance);
                    }
                }
        });
        check("SharedWeights identical MST across dimensions, seeds and start positions", [] {
            for (int size : {1, 2, 10, 30, 60})
                for (auto seed : {0u, 42u, 43u}) {
                    auto c = custom(size, GenerateAlgorithm::Kruskal, seed);
                    c.start = {size - 1, 0};
                    RunControl run;
                    auto comparison = GenerationService::compare(c, run);
                    CHECK(comparison.kruskal.status == GenerationStatus::Success &&
                          comparison.prim.status == GenerationStatus::Success);
                    CHECK(comparison.identicalWalls);
                    CHECK(comparison.kruskal.actualConfig.seed == seed &&
                          comparison.prim.actualConfig.seed == seed);
                    CHECK(comparison.kruskal.metrics.candidateEdges ==
                          static_cast<std::size_t>(2 * size * (size - 1)));
                    CHECK(comparison.prim.metrics.candidateEdges ==
                          comparison.kruskal.metrics.candidateEdges);
                }
        });
        check("Effect records the actual algorithm-derived seeds", [] {
            auto c = custom(10, GenerateAlgorithm::Kruskal);
            c.comparisonMode = ComparisonMode::Effect;
            RunControl r;
            auto result = GenerationService::compare(c, r);
            CHECK(result.kruskal.actualConfig.seed == (42u ^ 0x9E3779B9u));
            CHECK(result.prim.actualConfig.seed == (42u ^ 0x85EBCA6Bu));
            CHECK(result.kruskal.maze->seed == result.kruskal.actualConfig.seed);
        });
        check("difficulty picks specified distance rank and earliest tie", [] {
            for (auto difficulty : {Difficulty::Easy, Difficulty::Normal, Difficulty::Hard}) {
                auto c = custom(8, GenerateAlgorithm::Kruskal, 123);
                std::vector<std::size_t> distances;
                for (std::size_t i = 0; i < 10; ++i) {
                    auto probe = c;
                    probe.seed += static_cast<std::uint32_t>(i) * 0x9E3779B9u;
                    RunControl r;
                    auto result = GenerationService::generateBase(probe, r);
                    CHECK(result.status == GenerationStatus::Success);
                    distances.push_back(result.metrics.baseDistance);
                }
                auto sorted = distances;
                std::sort(sorted.begin(), sorted.end());
                auto target = sorted[difficulty == Difficulty::Easy   ? 0
                                     : difficulty == Difficulty::Hard ? 9
                                                                      : 4];
                c.difficulty = difficulty;
                RunControl r;
                auto chosen = GenerationService::generateBase(c, r);
                CHECK(chosen.status == GenerationStatus::Success && chosen.candidateCount == 10);
                CHECK(chosen.metrics.baseDistance == target);
                CHECK(
                    chosen.selectedCandidateIndex ==
                    static_cast<std::size_t>(std::find(distances.begin(), distances.end(), target) -
                                             distances.begin()));
                CHECK(chosen.actualConfig.seed ==
                      c.seed +
                          static_cast<std::uint32_t>(chosen.selectedCandidateIndex) * 0x9E3779B9u);
            }
        });
        check("one-cell generation honors cancellation and timeout; coincident endpoints allowed",
              [] {
                  auto c = custom(1, GenerateAlgorithm::Kruskal);
                  c.goal = Position{0, 0};
                  for (auto a : {GenerateAlgorithm::Kruskal, GenerateAlgorithm::Prim}) {
                      c.algorithm = a;
                      RunControl r;
                      CHECK(GenerationService::generateBase(c, r).status ==
                            GenerationStatus::Success);
                      r = RunControl{};
                      r.cancel();
                      CHECK(GenerationService::generateBase(c, r).status ==
                            GenerationStatus::Cancelled);
                      r = RunControl{};
                      r.limits.timeoutMs = 0;
                      CHECK(GenerationService::generateBase(c, r).status ==
                            GenerationStatus::ResourceLimit);
                  }
              });
        check("generation comparison event sequence and trace-independent results", [] {
            auto c = custom(8, GenerateAlgorithm::Kruskal);
            RunControl r;
            r.limits.maxTraceEvents = 10;
            std::vector<StepEvent> events;
            auto traced =
                GenerationService::compare(c, r, [&](const StepEvent& e) { events.push_back(e); });
            RunControl plain;
            auto untraced = GenerationService::compare(c, plain);
            CHECK(traced.identicalWalls && untraced.identicalWalls);
            CHECK(sameWalls(*traced.kruskal.maze, *untraced.kruskal.maze));
            for (std::size_t i = 0; i < events.size(); ++i)
                CHECK(events[i].sequence == i);
            CHECK(traced.kruskal.traceTruncated && traced.prim.traceTruncated);
            CHECK(!untraced.kruskal.traceTruncated && !untraced.prim.traceTruncated);
        });
        check("mechanism workflow -> JSON disk roundtrip -> manual replay", [] {
            TempDirectory tmp;
            for (auto a : {GenerateAlgorithm::Kruskal, GenerateAlgorithm::Prim}) {
                WorkflowConfig c;
                c.generation = custom(10, a);
                c.mechanics.enabled = true;
                RunControl control;
                auto flow = MazeWorkflow::generate(c, control);
                CHECK(flow.status == GenerationStatus::Success && flow.maze);
                CHECK(flow.validationStatus == SearchStatus::Success);
                CHECK(flow.layoutAttempts >= 1 && flow.layoutAttempts <= 20);
                CHECK(sameWalls(*flow.base.maze, *flow.maze));
                CHECK(flow.layoutSeed ==
                      flow.base.actualConfig.seed +
                          static_cast<std::uint32_t>(flow.layoutAttempts - 1) * 0x85EBCA6Bu);
                CHECK(SpecialLayout::validateLayout(*flow.maze, c.mechanics));
                auto path = tmp.path /
                            std::filesystem::u8path(std::string(toString(a)) + "_机制.maze.json");
                CHECK(MazeIO::save(*flow.maze, path));
                auto loaded = MazeIO::load(path);
                CHECK(loaded && loaded.maze);
                CHECK(MazeIO::serialize(*loaded.maze) == MazeIO::serialize(*flow.maze));
                auto result = solve(*loaded.maze, SolveAlgorithm::AStar);
                CHECK(result.status == SearchStatus::Success &&
                      PathUtils::validate(*loaded.maze, result));
                auto player = StateTransition::initialState(*loaded.maze);
                std::int64_t cost = 0;
                for (const auto& move : result.moves) {
                    bool matched = false;
                    for (auto d : directions)
                        if (auto manual = StateTransition::tryMove(*loaded.maze, player, d);
                            manual && *manual == move) {
                            player = manual->after;
                            cost += manual->cost;
                            matched = true;
                            break;
                        }
                    CHECK(matched);
                }
                CHECK(player.pos == loaded.maze->goal && cost == result.totalCost);
            }
        });
        check("workflow aborts invalid layouts and preserves validation resource status", [] {
            WorkflowConfig c;
            c.generation = custom(10, GenerateAlgorithm::Kruskal);
            c.mechanics.enabled = true;
            c.mechanics.keyDoorPairs = 5;
            RunControl r;
            auto bad = MazeWorkflow::generate(c, r);
            CHECK(bad.status == GenerationStatus::InvalidInput && !bad.maze &&
                  bad.layoutAttempts == 1);
            c.mechanics.enabled = false;
            r = RunControl{};
            auto limited = MazeWorkflow::generate(c, r, [&](const StepEvent& e) {
                if (e.kind == StepKind::RunFinished)
                    r.limits.maxExpandedStates = 0;
            });
            CHECK(limited.status == GenerationStatus::ResourceLimit);
            CHECK(limited.validationStatus == SearchStatus::ResourceLimit);
            CHECK(!limited.maze);
            r = RunControl{};
            auto cancelled = MazeWorkflow::generate(c, r, [&](const StepEvent& e) {
                if (e.kind == StepKind::RunFinished)
                    r.cancel();
            });
            CHECK(cancelled.status == GenerationStatus::Cancelled && !cancelled.maze);
        });
        check("committed A example files are solvable through real MazeIO", [] {
            for (const auto& name : {"demo_perfect.maze.json", "demo_mechanics.maze.json"}) {
                auto path = std::filesystem::u8path(MAZELAB_SOURCE_DIR) / "data" / name;
                auto loaded = MazeIO::load(path);
                CHECK(loaded && loaded.maze);
                RunControl r;
                auto valid = SearchService::validateSolvable(*loaded.maze, r);
                CHECK(valid.status == SearchStatus::Success);
                for (auto a : algorithms) {
                    auto result = solve(*loaded.maze, a);
                    CHECK(result.status == SearchStatus::Success &&
                          PathUtils::validate(*loaded.maze, result));
                }
            }
        });
        check("real generation benchmark and CSV export; no injected adapter", [] {
            BenchmarkConfig c;
            c.taskType = BenchmarkTask::Generation;
            c.generationSizes = {4};
            c.generationSeeds = {42, 43};
            c.measuredRuns = 2;
            RunControl r;
            auto result = BenchmarkRunner::run(c, r);
            CHECK(result.status == SearchStatus::Success && result.samples.size() == 8 &&
                  result.summaries.size() == 4);
            for (const auto& row : result.samples) {
                CHECK(row.status == SearchStatus::Success && row.elapsedNs);
                CHECK(row.generation && row.generation->maze);
                CHECK(row.generation->metrics.acceptedEdges == 15 &&
                      row.generation->metrics.candidateEdges == 24);
                CHECK(row.generation->actualConfig.comparisonMode == ComparisonMode::SharedWeights);
                CHECK(row.generation->actualConfig.difficulty == Difficulty::Custom);
            }
            TempDirectory tmp;
            CHECK(BenchmarkRunner::exportCsv(result, tmp.path).success);
            CHECK(std::filesystem::exists(tmp.path / "generation_raw.csv") &&
                  std::filesystem::exists(tmp.path / "experiment_meta.json"));
            CHECK(!std::filesystem::exists(tmp.path / "search_raw.csv"));
        });
    });
}
