#pragma once
#include "common/RunControl.h"
#include "common/StepEvent.h"
#include "generation/GenerationTypes.h"
#include "search/SearchTypes.h"
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#ifdef MAZELAB_WITH_QT
class QString;
#endif
namespace mazelab {
enum class BenchmarkTask { Search, Generation };
struct BenchmarkCase {
    std::string caseId;
    Maze maze;
    std::optional<SearchState> initialState;
    std::filesystem::path inputFile;
};
using GenerationBenchmarkAdapter =
    std::function<GenerateResult(const GenerateConfig&, RunControl&, StepSink)>;
struct BenchmarkConfig {
    BenchmarkTask taskType = BenchmarkTask::Search;
    std::vector<BenchmarkCase> searchCases;
    std::vector<GenerateConfig> generationCases;
    std::vector<SolveAlgorithm> searchAlgorithms{
        SolveAlgorithm::BfsIterative, SolveAlgorithm::BfsRecursive, SolveAlgorithm::DfsIterative,
        SolveAlgorithm::DfsRecursive, SolveAlgorithm::AStar};
    std::vector<GenerateAlgorithm> generationAlgorithms{GenerateAlgorithm::Kruskal,
                                                        GenerateAlgorithm::Prim};
    std::vector<int> generationSizes{10, 20, 30};
    std::vector<std::uint32_t> generationSeeds{42, 43, 44, 45, 46};
    int warmupRuns = 1, measuredRuns = 10;
    RunLimits limits;
    // Optional override for controlled tests; empty uses the real GenerationService.
    GenerationBenchmarkAdapter generationAdapter;
};
struct BenchmarkSample {
    BenchmarkTask taskType = BenchmarkTask::Search;
    std::string caseId, algorithm, mazeHash, mechanicsSummary;
    int rows = 0, cols = 0, runIndex = 0;
    std::uint32_t seed = 0;
    SearchStatus status = SearchStatus::InternalError;
    SearchResult search;
    std::optional<GenerateResult> generation;
    std::optional<std::int64_t> elapsedNs;
    std::string message;
};
struct TimingStats {
    std::size_t successCount = 0, failureCount = 0;
    std::optional<double> meanNs, medianNs, sampleStddevNs;
};
struct BenchmarkSummary {
    BenchmarkTask taskType;
    std::string caseId, algorithm;
    TimingStats timing;
};
struct InputDigest {
    std::string caseId, fileName, sha256, mazeHash;
};
struct BenchmarkResult {
    SearchStatus status = SearchStatus::InternalError;
    BenchmarkConfig config;
    std::vector<BenchmarkSample> samples;
    std::vector<BenchmarkSummary> summaries;
    std::vector<InputDigest> inputs;
    std::string timestampUtc, message;
};
struct BenchmarkProgress {
    std::size_t completed = 0, total = 0;
    bool warmup = false;
    BenchmarkTask taskType = BenchmarkTask::Search;
    std::string caseId, algorithm;
};
using BenchmarkProgressSink = std::function<void(const BenchmarkProgress&)>;
struct ExportResult {
    bool success = false;
    std::string errorCode, message;
    std::vector<std::filesystem::path> paths;
};
class BenchmarkRunner {
  public:
    static BenchmarkResult run(const BenchmarkConfig&, RunControl&, BenchmarkProgressSink = {});
    static TimingStats statistics(const std::vector<std::int64_t>& successfulTimes,
                                  std::size_t failureCount = 0);
    static ExportResult exportCsv(const BenchmarkResult&, const std::filesystem::path& directory);
#ifdef MAZELAB_WITH_QT
    static ExportResult exportCsv(const BenchmarkResult&, const QString& directory);
#endif
    static std::string mazeHash(const Maze&);
};
} // namespace mazelab
