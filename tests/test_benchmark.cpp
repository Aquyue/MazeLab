#include "TestSupport.h"
#include "Fixtures.h"
#include "lab/BenchmarkRunner.h"
#include "lab/ExportUtils.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
using namespace mazelab;
using namespace mazelab::test;
namespace {
std::string read(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}
std::vector<std::vector<std::string>> parseCsv(const std::string& text) {
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> row;
    std::string field;
    bool quoted = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (c == '"') {
            if (quoted && i + 1 < text.size() && text[i + 1] == '"') {
                field += '"';
                ++i;
            } else
                quoted = !quoted;
        } else if (c == ',' && !quoted) {
            row.push_back(field);
            field.clear();
        } else if ((c == '\r' || c == '\n') && !quoted) {
            if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n')
                ++i;
            row.push_back(field);
            field.clear();
            rows.push_back(row);
            row.clear();
        } else
            field += c;
    }
    CHECK(!quoted);
    return rows;
}
struct TempDirectory {
    std::filesystem::path path =
        std::filesystem::temp_directory_path() /
        std::filesystem::u8path(
            "MazeLab_B_测试_" +
            std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    TempDirectory() {
        std::filesystem::create_directories(path);
    }
    ~TempDirectory() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};
BenchmarkConfig config() {
    BenchmarkConfig c;
    c.warmupRuns = 1;
    c.measuredRuns = 3;
    c.searchAlgorithms = {SolveAlgorithm::BfsIterative, SolveAlgorithm::AStar};
    c.searchCases.push_back({"fixed", line(4), {}, {}});
    return c;
}
} // namespace
void suite() {
    check("fixed statistics: median, mean, sample standard deviation", [] {
        auto s = BenchmarkRunner::statistics({10, 20, 30}, 2);
        CHECK(s.successCount == 3 && s.failureCount == 2);
        CHECK(s.meanNs == 20 && s.medianNs == 20 && s.sampleStddevNs == 10);
        s = BenchmarkRunner::statistics({40, 10, 20, 30});
        CHECK(s.meanNs == 25 && s.medianNs == 25);
        s = BenchmarkRunner::statistics({7}, 1);
        CHECK(s.meanNs == 7 && !s.sampleStddevNs);
        s = BenchmarkRunner::statistics({}, 4);
        CHECK(!s.meanNs && !s.medianNs && !s.sampleStddevNs && s.failureCount == 4);
    });
    check("SHA-256 independent known vectors and multi-block input", [] {
        CHECK(detail::sha256("") ==
              "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        CHECK(detail::sha256("abc") ==
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        CHECK(detail::sha256(std::string(1000000, 'a')) ==
              "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    });
    check("same snapshot, excluded warmups, progress, no trace", [] {
        auto c = config();
        RunControl r;
        std::vector<BenchmarkProgress> progress;
        auto v =
            BenchmarkRunner::run(c, r, [&](const BenchmarkProgress& p) { progress.push_back(p); });
        CHECK(v.status == SearchStatus::Success);
        CHECK(v.samples.size() == 6 && v.summaries.size() == 2 && progress.size() == 8);
        CHECK(progress.back().completed == progress.back().total);
        std::size_t warmups = 0;
        for (auto p : progress)
            if (p.warmup)
                ++warmups;
        CHECK(warmups == 2);
        for (auto sample : v.samples) {
            CHECK(sample.mazeHash == v.samples.front().mazeHash);
            CHECK(sample.search.steps == 3 && sample.search.totalCost == 3);
            CHECK(sample.runIndex >= 1 && sample.runIndex <= 3);
            CHECK(!sample.search.metrics.traceTruncated && sample.elapsedNs);
        }
        for (auto summary : v.summaries)
            CHECK(summary.timing.successCount == 3 && summary.timing.failureCount == 0);
    });
    check("failed rows retained, unknown result values blank, CSV quoting and Unicode path", [] {
        TempDirectory tmp;
        auto c = config();
        c.searchCases.front().caseId = "含逗号,\"引号\"\n换行";
        c.searchCases.push_back({"unreachable", Maze(1, 2), {}, {}});
        RunControl r;
        auto v = BenchmarkRunner::run(c, r);
        CHECK(v.samples.size() == 12);
        for (const auto& s : v.summaries)
            if (s.caseId == "unreachable")
                CHECK(s.timing.failureCount == 3 && !s.timing.meanNs);
        auto exported = BenchmarkRunner::exportCsv(v, tmp.path);
        CHECK(exported.success && exported.paths.size() == 3);
        CHECK(!std::filesystem::exists(tmp.path / "generation_raw.csv"));
        auto rows = parseCsv(read(tmp.path / "search_raw.csv"));
        CHECK(rows.size() == 13 && rows.front().size() == 19);
        for (std::size_t i = 1; i < rows.size(); ++i) {
            CHECK(rows[i].size() == 19);
            if (rows[i][0] == "unreachable") {
                CHECK(rows[i][8] == "NoPath");
                CHECK(rows[i][15].empty() && rows[i][16].empty() && rows[i][17].empty());
            } else
                CHECK(rows[i][0] == c.searchCases.front().caseId);
        }
        auto meta = read(tmp.path / "experiment_meta.json");
        CHECK(meta.find("\"cpu\": \"unknown\"") != std::string::npos);
        CHECK(meta.find("compiler") != std::string::npos);
    });
    check("per-run initial state and limits equal for all algorithms", [] {
        auto c = config();
        c.searchCases[0].initialState = SearchState{{0, 2}, 0, 0};
        RunControl r;
        auto v = BenchmarkRunner::run(c, r);
        for (auto s : v.samples)
            CHECK(s.search.steps == 1);
        c.limits.maxExpandedStates = 0;
        r = RunControl{};
        v = BenchmarkRunner::run(c, r);
        CHECK(v.samples.size() == 6);
        for (auto s : v.samples)
            CHECK(s.status == SearchStatus::ResourceLimit);
        for (auto s : v.summaries)
            CHECK(s.timing.failureCount == 3 && !s.timing.meanNs);
    });
    check("cancellation stops batch and reports partial raw data", [] {
        auto c = config();
        c.warmupRuns = 0;
        RunControl r;
        auto v = BenchmarkRunner::run(c, r, [&](const BenchmarkProgress& p) {
            if (p.completed == 1)
                r.cancel();
        });
        CHECK(v.status == SearchStatus::Cancelled && v.samples.size() == 1);
        r = RunControl{};
        r.cancel();
        CHECK(BenchmarkRunner::run(c, r).status == SearchStatus::Cancelled);
    });
    check("invalid configurations and export filesystem errors", [] {
        auto c = config();
        c.measuredRuns = 0;
        RunControl r;
        CHECK(BenchmarkRunner::run(c, r).status == SearchStatus::InvalidInput);
        c = config();
        c.searchAlgorithms.push_back(c.searchAlgorithms[0]);
        CHECK(BenchmarkRunner::run(c, r).status == SearchStatus::InvalidInput);
        c = config();
        c.searchCases.push_back(c.searchCases[0]);
        CHECK(BenchmarkRunner::run(c, r).status == SearchStatus::InvalidInput);
        c = config();
        c.searchCases[0].inputFile = std::filesystem::path("does-not-exist.maze.json");
        CHECK(BenchmarkRunner::run(c, r).status == SearchStatus::InvalidInput);
        TempDirectory tmp;
        auto file = tmp.path / "regular_file";
        {
            std::ofstream f(file);
            f << "x";
        }
        auto v = BenchmarkRunner::run(config(), r);
        auto exported = BenchmarkRunner::exportCsv(v, file / "invalid");
        CHECK(!exported.success && exported.errorCode == "ExportIOError");
    });
    check("input-file exact-byte hash and maze hash mutation", [] {
        TempDirectory tmp;
        auto path = tmp.path / "input.maze.json";
        {
            std::ofstream f(path, std::ios::binary);
            f << "abc";
        }
        auto c = config();
        c.searchCases[0].inputFile = path;
        RunControl r;
        auto v = BenchmarkRunner::run(c, r);
        CHECK(v.inputs[0].sha256 ==
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        auto m = line(4);
        auto hash = BenchmarkRunner::mazeHash(m);
        CHECK(hash == BenchmarkRunner::mazeHash(m));
        m.setSpecial({SpecialKind::Trap, {0, 1}, 0, 4});
        CHECK(hash != BenchmarkRunner::mazeHash(m));
    });
    check("invalid generation success exports InternalError; unknown exceptions stay in rows", [] {
        BenchmarkConfig c;
        c.taskType = BenchmarkTask::Generation;
        c.generationSizes = {1};
        c.generationSeeds = {42};
        c.warmupRuns = 0;
        c.measuredRuns = 1;
        c.generationAlgorithms = {GenerateAlgorithm::Kruskal};
        c.generationAdapter = [](const GenerateConfig&, RunControl&, StepSink) {
            GenerateResult g;
            g.status = GenerationStatus::Success;
            return g;
        };
        RunControl r;
        auto v = BenchmarkRunner::run(c, r);
        CHECK(v.samples[0].status == SearchStatus::InternalError);
        TempDirectory tmp;
        CHECK(BenchmarkRunner::exportCsv(v, tmp.path).success);
        auto rows = parseCsv(read(tmp.path / "generation_raw.csv"));
        CHECK(rows[1][7] == "InternalError");
        c.generationAdapter = [](const GenerateConfig&, RunControl&, StepSink) -> GenerateResult {
            throw 42;
        };
        v = BenchmarkRunner::run(c, r);
        CHECK(v.samples[0].status == SearchStatus::InternalError);
        CHECK(v.samples[0].message == "unknown generation adapter exception");
    });
    check("generation adapter receives identical seed, SharedWeights/Custom, no sink", [] {
        BenchmarkConfig c;
        c.taskType = BenchmarkTask::Generation;
        c.warmupRuns = 1;
        c.measuredRuns = 2;
        c.generationSizes = {2};
        c.generationSeeds = {42};
        RunControl r;
        CHECK(BenchmarkRunner::run(c, r).status == SearchStatus::Success);
        r = RunControl{};
        std::vector<GenerateConfig> received;
        // Contract-test adapter only; this is deliberately not a claimed Kruskal/Prim
        // implementation.
        c.generationAdapter = [&](const GenerateConfig& g, RunControl&, StepSink sink) {
            CHECK(!sink);
            CHECK(g.comparisonMode == ComparisonMode::SharedWeights &&
                  g.difficulty == Difficulty::Custom);
            received.push_back(g);
            Maze maze(g.rows, g.cols);
            for (int col = 0; col < g.cols; ++col)
                maze.openPassage({0, col}, {1, col});
            maze.openPassage({0, 0}, {0, 1});
            GenerateResult out;
            out.status = GenerationStatus::Success;
            out.maze = maze;
            out.actualConfig = g;
            out.metrics.elapsedNs = 100;
            out.metrics.acceptedEdges = 3;
            return out;
        };
        auto v = BenchmarkRunner::run(c, r);
        CHECK(v.status == SearchStatus::Success && received.size() == 6 && v.samples.size() == 4);
        for (const auto& g : received)
            CHECK(g.seed == 42);
        TempDirectory tmp;
        CHECK(BenchmarkRunner::exportCsv(v, tmp.path).success);
        CHECK(!std::filesystem::exists(tmp.path / "search_raw.csv"));
        auto rows = parseCsv(read(tmp.path / "generation_raw.csv"));
        CHECK(rows.size() == 5);
        for (const auto& row : rows)
            CHECK(row.size() == 17);
    });
}
int main(int argc, char** argv) {
    return runMain(argc, argv, suite);
}
