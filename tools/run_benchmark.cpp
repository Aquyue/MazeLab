#include "lab/BenchmarkRunner.h"
#include "app/MazeWorkflow.h"
#include "common/MazeIO.h"
#include "Fixtures.h"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
using namespace mazelab;
namespace {
bool runBatch(const BenchmarkConfig& config, const std::filesystem::path& directory) {
    RunControl control;
    auto result = BenchmarkRunner::run(config, control);
    auto exported = BenchmarkRunner::exportCsv(result, directory);
    std::cout << (config.taskType == BenchmarkTask::Generation ? "generation" : "search")
              << ": batch=" << toString(result.status) << ", raw=" << result.samples.size()
              << ", summaries=" << result.summaries.size() << '\n';
    if (!exported.success) {
        std::cerr << exported.message << '\n';
        return false;
    }
    for (const auto& path : exported.paths)
        std::cout << path.u8string() << '\n';
    if (result.status != SearchStatus::Success) {
        std::cerr << result.message << '\n';
        return false;
    }
    if (config.taskType == BenchmarkTask::Generation)
        return std::all_of(result.samples.begin(), result.samples.end(), [](const auto& sample) {
            return sample.status == SearchStatus::Success;
        });
    return true;
}
BenchmarkConfig searchConfig() {
    BenchmarkConfig config;
    for (const auto& f : test::searchFixtures())
        config.searchCases.push_back({f.caseId,
                                      f.maze,
                                      {},
                                      std::filesystem::u8path(MAZELAB_SOURCE_DIR) /
                                          "tests/fixtures/search_cases.maze.json"});
    for (const auto& f : test::mechanicsFixtures())
        config.searchCases.push_back({f.caseId,
                                      f.maze,
                                      {},
                                      std::filesystem::u8path(MAZELAB_SOURCE_DIR) /
                                          "tests/fixtures/mechanics_cases.maze.json"});
    for (int size : {10, 20, 30}) {
        Maze m(size, size);
        m.id = "manual_open_" + std::to_string(size);
        for (int r = 0; r < size; ++r)
            for (int c = 0; c < size; ++c) {
                if (c + 1 < size)
                    m.openPassage({r, c}, {r, c + 1});
                if (r + 1 < size)
                    m.openPassage({r, c}, {r + 1, c});
            }
        config.searchCases.push_back({m.id, std::move(m), {}, {}});
    }
    return config;
}
void addIntegratedCases(BenchmarkConfig& search, const std::filesystem::path& directory) {
    const auto inputDirectory = directory / "inputs";
    std::filesystem::create_directories(inputDirectory);
    auto add = [&](const std::string& id, const Maze& maze) {
        auto path = inputDirectory / std::filesystem::u8path(id + ".maze.json");
        auto saved = MazeIO::save(maze, path);
        if (!saved)
            throw std::runtime_error(saved.message);
        search.searchCases.push_back({id, maze, {}, std::filesystem::absolute(path)});
    };
    for (int size : {10, 20, 30})
        for (auto a : {GenerateAlgorithm::Kruskal, GenerateAlgorithm::Prim}) {
            GenerateConfig c;
            c.rows = c.cols = size;
            c.seed = 42;
            c.algorithm = a;
            c.difficulty = Difficulty::Custom;
            c.comparisonMode = ComparisonMode::SharedWeights;
            RunControl control;
            auto generated = GenerationService::generateBase(c, control);
            if (generated.status != GenerationStatus::Success || !generated.maze)
                throw std::runtime_error("real generation failed: " + generated.message);
            add(std::string("generated_") + toString(a) + "_" + std::to_string(size) + "_seed42",
                *generated.maze);
            if (size == 10) {
                WorkflowConfig flow;
                flow.generation = c;
                flow.mechanics.enabled = true;
                RunControl run;
                auto combined = MazeWorkflow::generate(flow, run);
                if (combined.status != GenerationStatus::Success || !combined.maze)
                    throw std::runtime_error("mechanism workflow failed: " + combined.message);
                add(std::string("workflow_") + toString(a) + "_10_seed42", *combined.maze);
            }
        }
    for (const auto& name : {"demo_perfect", "demo_mechanics"}) {
        auto path = std::filesystem::u8path(MAZELAB_SOURCE_DIR) / "data" /
                    (std::string(name) + ".maze.json");
        auto loaded = MazeIO::load(path);
        if (!loaded || !loaded.maze)
            throw std::runtime_error(loaded.message);
        search.searchCases.push_back({name, *loaded.maze, {}, path});
    }
}
int run(const std::filesystem::path& directory, const std::string& mode) {
    try {
        if (mode == "search")
            return runBatch(searchConfig(), directory) ? 0 : 1;
        if (mode == "generation") {
            BenchmarkConfig c;
            c.taskType = BenchmarkTask::Generation;
            return runBatch(c, directory) ? 0 : 1;
        }
        if (mode == "all") {
            auto search = searchConfig();
            addIntegratedCases(search, directory);
            if (!runBatch(search, directory / "search"))
                return 1;
            BenchmarkConfig generation;
            generation.taskType = BenchmarkTask::Generation;
            return runBatch(generation, directory / "generation") ? 0 : 1;
        }
        std::cerr << "Mode must be search, generation, or all\n";
        return 2;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
} // namespace
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
    if (argc < 2 || argc > 3) {
        std::cerr << "Usage: mazelab_benchmark OUTPUT_DIRECTORY [search|generation|all]\n";
        return 2;
    }
    return run(std::filesystem::path(argv[1]),
               argc == 3 ? std::filesystem::path(argv[2]).u8string() : "search");
}
#else
int main(int argc, char** argv) {
    if (argc < 2 || argc > 3) {
        std::cerr << "Usage: mazelab_benchmark OUTPUT_DIRECTORY [search|generation|all]\n";
        return 2;
    }
    return run(std::filesystem::u8path(argv[1]), argc == 3 ? argv[2] : "search");
}
#endif
