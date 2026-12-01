#include "lab/BenchmarkRunner.h"
#include "Fixtures.h"
#include <filesystem>
#include <iostream>
using namespace mazelab;
int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: mazelab_benchmark OUTPUT_DIRECTORY\n";
        return 2;
    }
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
    RunControl control;
    auto result = BenchmarkRunner::run(config, control);
    auto exported = BenchmarkRunner::exportCsv(result, std::filesystem::u8path(argv[1]));
    std::cout << "batch=" << toString(result.status) << ", raw=" << result.samples.size()
              << ", summaries=" << result.summaries.size() << '\n';
    if (!exported.success) {
        std::cerr << exported.message << '\n';
        return 1;
    }
    for (const auto& path : exported.paths)
        std::cout << path.u8string() << '\n';
    return result.status == SearchStatus::Success ? 0 : 1;
}
