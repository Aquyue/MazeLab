#include "lab/BenchmarkRunner.h"
#include "generation/GenerationService.h"
#include "lab/ExportUtils.h"
#include "search/PathUtils.h"
#include "search/SearchService.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <type_traits>
#ifdef MAZELAB_WITH_QT
#include <QString>
#include <QtGlobal>
#endif
#ifndef MAZELAB_BUILD_TYPE
#define MAZELAB_BUILD_TYPE "unknown"
#endif
#ifndef MAZELAB_HOST_SYSTEM
#define MAZELAB_HOST_SYSTEM "unknown"
#endif
#define MAZELAB_STRING_IMPL(x) #x
#define MAZELAB_STRING(x) MAZELAB_STRING_IMPL(x)
namespace mazelab {
namespace {
std::string canonicalMaze(const Maze& m) {
    std::ostringstream o;
    o.imbue(std::locale::classic());
    o << "{\"schemaVersion\":1,\"id\":" << detail::jsonString(m.id) << ",\"rows\":" << m.rows()
      << ",\"cols\":" << m.cols() << ",\"seed\":" << m.seed;
    o << ",\"generator\":" << detail::jsonString(m.generator) << ",\"start\":[" << m.start.row
      << ',' << m.start.col << "],\"goal\":[" << m.goal.row << ',' << m.goal.col << "],\"walls\":[";
    for (int r = 0; r < m.rows(); ++r) {
        if (r)
            o << ',';
        o << '[';
        for (int c = 0; c < m.cols(); ++c) {
            if (c)
                o << ',';
            o << static_cast<int>(m.cell({r, c}).walls);
        }
        o << ']';
    }
    o << "],\"specials\":[";
    auto specials = m.specials();
    for (std::size_t i = 0; i < specials.size(); ++i) {
        const auto& s = specials[i];
        if (i)
            o << ',';
        static const char* kinds[]{"key", "door", "portal", "trap", "switch", "gate"};
        o << "{\"kind\":" << detail::jsonString(kinds[static_cast<int>(s.kind)]) << ",\"at\":["
          << s.at.row << ',' << s.at.col << ']';
        if (s.kind == SpecialKind::Trap)
            o << ",\"penalty\":" << s.penalty;
        else
            o << ",\"id\":" << s.id;
        o << '}';
    }
    o << "]}";
    return o.str();
}
std::string mechanics(const Maze& m) {
    std::array<int, 6> counts{};
    for (const auto& s : m.specials())
        ++counts[static_cast<std::size_t>(s.kind)];
    std::ostringstream o;
    o << "key=" << counts[0] << ";door=" << counts[1] << ";portal=" << counts[2]
      << ";trap=" << counts[3] << ";switch=" << counts[4] << ";gate=" << counts[5];
    return o.str();
}
std::string nowUtc() {
    auto t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    std::ostringstream o;
    o << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
    return o.str();
}
SearchStatus convert(GenerationStatus s) {
    switch (s) {
    case GenerationStatus::Success:
        return SearchStatus::Success;
    case GenerationStatus::InvalidInput:
        return SearchStatus::InvalidInput;
    case GenerationStatus::Cancelled:
        return SearchStatus::Cancelled;
    case GenerationStatus::ResourceLimit:
        return SearchStatus::ResourceLimit;
    case GenerationStatus::LayoutUnsolvable:
        return SearchStatus::NoPath;
    default:
        return SearchStatus::InternalError;
    }
}
void summaries(BenchmarkResult& result) {
    using Key = std::pair<std::string, std::string>;
    std::map<Key, std::vector<std::int64_t>> times;
    std::map<Key, std::size_t> failures;
    for (const auto& s : result.samples) {
        Key key{s.caseId, s.algorithm};
        times[key];
        if (s.status == SearchStatus::Success && s.elapsedNs)
            times[key].push_back(*s.elapsedNs);
        else
            ++failures[key];
    }
    result.summaries.clear();
    for (const auto& pair : times)
        result.summaries.push_back(
            {result.config.taskType, pair.first.first, pair.first.second,
             BenchmarkRunner::statistics(pair.second, failures[pair.first])});
}
std::string number(double value) {
    std::ostringstream o;
    o.imbue(std::locale::classic());
    o << std::setprecision(17) << value;
    return o.str();
}
template <class T> std::string optionalNumber(const std::optional<T>& value) {
    if (!value)
        return "";
    if constexpr (std::is_integral_v<T>)
        return std::to_string(*value);
    else
        return number(*value);
}
std::string compiler() {
#ifdef _MSC_FULL_VER
    return "MSVC " MAZELAB_STRING(_MSC_FULL_VER);
#elif defined(__clang__)
    return "Clang " __clang_version__;
#elif defined(__GNUC__)
    return "GCC " __VERSION__;
#else
    return "unknown";
#endif
}
std::string metadata(const BenchmarkResult& r) {
    auto j = detail::jsonString;
    std::ostringstream o;
    o.imbue(std::locale::classic());
    o << "{\n  \"compiler\": " << j(compiler()) << ",\n  \"buildMode\": " << j(MAZELAB_BUILD_TYPE)
      << ",\n  \"qtVersion\": ";
#ifdef MAZELAB_WITH_QT
    o << j(QT_VERSION_STR);
#else
    o << j("unavailable (headless build)");
#endif
    o << ",\n  \"operatingSystem\": " << j(MAZELAB_HOST_SYSTEM)
      << ",\n  \"cpu\": \"unknown\",\n  \"ram\": \"unknown\",\n  \"timestampUtc\": "
      << j(r.timestampUtc) << ",\n  \"status\": " << j(toString(r.status));
    const auto& c = r.config;
    o << ",\n  \"config\": {\"taskType\":"
      << j(c.taskType == BenchmarkTask::Search ? "Search" : "Generation")
      << ",\"warmupRuns\":" << c.warmupRuns << ",\"measuredRuns\":" << c.measuredRuns;
    o << ",\"limits\":{\"maxExpandedStates\":" << c.limits.maxExpandedStates
      << ",\"maxRecursionDepth\":" << c.limits.maxRecursionDepth
      << ",\"timeoutMs\":" << c.limits.timeoutMs
      << ",\"maxTraceEvents\":" << c.limits.maxTraceEvents << '}';
    o << ",\"searchAlgorithms\":[";
    for (std::size_t i = 0; i < c.searchAlgorithms.size(); ++i) {
        if (i)
            o << ',';
        o << j(toString(c.searchAlgorithms[i]));
    }
    o << ']';
    o << ",\"generationAlgorithms\":[";
    for (std::size_t i = 0; i < c.generationAlgorithms.size(); ++i) {
        if (i)
            o << ',';
        o << j(toString(c.generationAlgorithms[i]));
    }
    o << ']';
    o << ",\"generationSizes\":[";
    for (std::size_t i = 0; i < c.generationSizes.size(); ++i) {
        if (i)
            o << ',';
        o << c.generationSizes[i];
    }
    o << ']';
    o << ",\"generationSeeds\":[";
    for (std::size_t i = 0; i < c.generationSeeds.size(); ++i) {
        if (i)
            o << ',';
        o << c.generationSeeds[i];
    }
    o << ']';
    o << ",\"searchCases\":[";
    for (std::size_t i = 0; i < c.searchCases.size(); ++i) {
        if (i)
            o << ',';
        const auto& item = c.searchCases[i];
        auto initial = item.initialState.value_or(SearchState{item.maze.start, 0, 0});
        o << "{\"caseId\":" << j(item.caseId)
          << ",\"mazeHash\":" << j(BenchmarkRunner::mazeHash(item.maze))
          << ",\"initialState\":{\"row\":" << initial.pos.row << ",\"col\":" << initial.pos.col
          << ",\"keysMask\":" << initial.keysMask << ",\"switchesMask\":" << initial.switchesMask
          << "}}";
    }
    o << "],\"generationCases\":[";
    for (std::size_t i = 0; i < c.generationCases.size(); ++i) {
        if (i)
            o << ',';
        const auto& g = c.generationCases[i];
        auto goal = g.goal.value_or(Position{g.rows - 1, g.cols - 1});
        o << "{\"rows\":" << g.rows << ",\"cols\":" << g.cols << ",\"seed\":" << g.seed
          << ",\"start\":[" << g.start.row << ',' << g.start.col << "],\"goal\":[" << goal.row
          << ',' << goal.col << "],\"comparisonMode\":\"SharedWeights\",\"difficulty\":\"Custom\"}";
    }
    o << "]},\n  \"inputs\": [";
    for (std::size_t i = 0; i < r.inputs.size(); ++i) {
        if (i)
            o << ',';
        const auto& d = r.inputs[i];
        o << "{\"caseId\":" << j(d.caseId) << ",\"fileName\":" << j(d.fileName)
          << ",\"sha256\":" << j(d.sha256) << ",\"mazeHash\":" << j(d.mazeHash) << '}';
    }
    o << "],\n  \"hashEncoding\": \"SHA-256; source bytes for files, compact schema-v1 row-major "
         "JSON for mazeHash\",\n  \"timingScope\": \"algorithm initialization through path "
         "reconstruction; validation and file/GUI/trace work excluded\"\n}\n";
    return o.str();
}
} // namespace
std::string BenchmarkRunner::mazeHash(const Maze& maze) {
    auto valid = maze.validateStructure();
    if (!valid)
        throw std::invalid_argument(valid.message);
    return detail::sha256(canonicalMaze(maze));
}
TimingStats BenchmarkRunner::statistics(const std::vector<std::int64_t>& input,
                                        std::size_t failures) {
    TimingStats s;
    s.successCount = input.size();
    s.failureCount = failures;
    if (input.empty())
        return s;
    auto times = input;
    std::sort(times.begin(), times.end());
    long double mean = 0;
    for (auto t : times)
        mean += t;
    mean /= times.size();
    s.meanNs = static_cast<double>(mean);
    auto n = times.size();
    s.medianNs =
        n % 2
            ? static_cast<double>(times[n / 2])
            : static_cast<double>((static_cast<long double>(times[n / 2 - 1]) + times[n / 2]) / 2);
    if (n > 1) {
        long double sum = 0;
        for (auto t : times) {
            auto d = t - mean;
            sum += d * d;
        }
        s.sampleStddevNs = static_cast<double>(std::sqrt(sum / (n - 1)));
    }
    return s;
}
BenchmarkResult BenchmarkRunner::run(const BenchmarkConfig& config, RunControl& control,
                                     BenchmarkProgressSink progress) {
    BenchmarkResult result;
    result.config = config;
    result.timestampUtc = nowUtc();
    auto invalid = [&](const std::string& message) {
        result.status = SearchStatus::InvalidInput;
        result.message = message;
        return result;
    };
    if (config.warmupRuns < 0 || config.warmupRuns > 100 || config.measuredRuns < 1 ||
        config.measuredRuns > 100)
        return invalid("warmupRuns must be 0..100 and measuredRuns 1..100");
    try {
        if (control.cancelled()) {
            result.status = SearchStatus::Cancelled;
            result.message = "cancelled";
            return result;
        }
        auto& c = result.config;
        if (c.taskType != BenchmarkTask::Search && c.taskType != BenchmarkTask::Generation)
            return invalid("unknown benchmark task");
        if (c.taskType == BenchmarkTask::Search) {
            if (c.searchCases.empty() || c.searchAlgorithms.empty())
                return invalid("search cases and algorithms are required");
            std::set<std::string> ids;
            std::set<SolveAlgorithm> algorithms;
            for (auto a : c.searchAlgorithms)
                if (std::string(toString(a)) == "Unknown" || !algorithms.insert(a).second)
                    return invalid("invalid or duplicate search algorithm");
            for (const auto& item : c.searchCases) {
                if (item.caseId.empty() || !ids.insert(item.caseId).second)
                    return invalid("case IDs must be unique and nonempty");
                auto valid = item.maze.validateStructure();
                if (!valid)
                    return invalid(valid.message);
                auto hash = mazeHash(item.maze);
                InputDigest d{item.caseId, "(in-memory maze)", hash, hash};
                if (!item.inputFile.empty()) {
                    std::ifstream in(item.inputFile, std::ios::binary);
                    if (!in)
                        return invalid("cannot read input file: " + item.inputFile.u8string());
                    std::string bytes{std::istreambuf_iterator<char>(in),
                                      std::istreambuf_iterator<char>()};
                    if (in.bad())
                        return invalid("input file read failed");
                    d.fileName = item.inputFile.u8string();
                    d.sha256 = detail::sha256(bytes);
                }
                result.inputs.push_back(std::move(d));
            }
        } else {
            if (!c.generationAdapter)
                c.generationAdapter = [](const GenerateConfig& input, RunControl& run,
                                         StepSink sink) {
                    return GenerationService::generateBase(input, run, std::move(sink));
                };
            if (c.generationAlgorithms.empty())
                return invalid("generation algorithms required");
            std::set<GenerateAlgorithm> seen;
            for (auto a : c.generationAlgorithms)
                if ((a != GenerateAlgorithm::Kruskal && a != GenerateAlgorithm::Prim) ||
                    !seen.insert(a).second)
                    return invalid("invalid or duplicate generation algorithm");
            if (c.generationCases.empty())
                for (int size : c.generationSizes)
                    for (auto seed : c.generationSeeds) {
                        GenerateConfig g;
                        g.rows = g.cols = size;
                        g.seed = seed;
                        c.generationCases.push_back(g);
                    }
            if (c.generationCases.empty())
                return invalid("generation cases required");
            for (auto& g : c.generationCases) {
                if (g.rows < 1 || g.rows > 60 || g.cols < 1 || g.cols > 60)
                    return invalid("generation dimensions must be 1..60");
                auto inside = [&](Position p) {
                    return p.row >= 0 && p.row < g.rows && p.col >= 0 && p.col < g.cols;
                };
                if (!inside(g.start) || (g.goal && !inside(*g.goal)))
                    return invalid("invalid generation endpoints");
                g.difficulty = Difficulty::Custom;
                g.comparisonMode = ComparisonMode::SharedWeights;
            }
        }
        auto caseCount =
            c.taskType == BenchmarkTask::Search ? c.searchCases.size() : c.generationCases.size();
        auto algorithmCount = c.taskType == BenchmarkTask::Search ? c.searchAlgorithms.size()
                                                                  : c.generationAlgorithms.size();
        std::size_t completed = 0, total = caseCount * algorithmCount *
                                           static_cast<std::size_t>(c.warmupRuns + c.measuredRuns);
        for (std::size_t ci = 0; ci < caseCount; ++ci)
            for (std::size_t ai = 0; ai < algorithmCount; ++ai)
                for (int run = -c.warmupRuns; run < c.measuredRuns; ++run) {
                    if (control.cancelled()) {
                        result.status = SearchStatus::Cancelled;
                        result.message = "cancelled";
                        summaries(result);
                        return result;
                    }
                    RunControl single;
                    single.limits = c.limits;
                    single.cancelFlag = control.cancelFlag;
                    single.taskId = control.taskId;
                    single.started = std::chrono::steady_clock::now();
                    BenchmarkSample sample;
                    sample.taskType = c.taskType;
                    sample.runIndex = run + 1;
                    if (c.taskType == BenchmarkTask::Search) {
                        const auto& item = c.searchCases[ci];
                        sample.caseId = item.caseId;
                        sample.rows = item.maze.rows();
                        sample.cols = item.maze.cols();
                        sample.seed = item.maze.seed;
                        sample.mazeHash = result.inputs[ci].mazeHash;
                        sample.mechanicsSummary = mechanics(item.maze);
                        sample.algorithm = toString(c.searchAlgorithms[ai]);
                        sample.search = SearchService::solve(
                            item.maze, SolveConfig{c.searchAlgorithms[ai], item.initialState},
                            single);
                        sample.status = sample.search.status;
                        sample.message = sample.search.message;
                        if (sample.search.metrics.elapsedNs > 0)
                            sample.elapsedNs = sample.search.metrics.elapsedNs;
                    } else {
                        auto g = c.generationCases[ci];
                        g.algorithm = c.generationAlgorithms[ai];
                        sample.caseId = "generation_" + std::to_string(ci);
                        sample.rows = g.rows;
                        sample.cols = g.cols;
                        sample.seed = g.seed;
                        sample.algorithm = toString(g.algorithm);
                        try {
                            sample.generation = c.generationAdapter(g, single, {});
                        } catch (const std::exception& e) {
                            sample.message = e.what();
                        } catch (...) {
                            sample.message = "unknown generation adapter exception";
                        }
                        if (sample.generation) {
                            sample.status = convert(sample.generation->status);
                            sample.message = sample.generation->message;
                            if (sample.generation->metrics.elapsedNs > 0)
                                sample.elapsedNs = sample.generation->metrics.elapsedNs;
                            if (sample.status == SearchStatus::Success &&
                                (!sample.generation->maze ||
                                 !sample.generation->maze->validateBase() || !sample.elapsedNs)) {
                                sample.status = SearchStatus::InternalError;
                                sample.message = "generation adapter returned invalid success";
                            }
                        }
                    }
                    auto status = sample.status;
                    auto caseId = sample.caseId, algorithm = sample.algorithm;
                    if (run >= 0)
                        result.samples.push_back(std::move(sample));
                    ++completed;
                    if (progress)
                        progress({completed, total, run < 0, c.taskType, caseId, algorithm});
                    if (status == SearchStatus::Cancelled || control.cancelled()) {
                        result.status = SearchStatus::Cancelled;
                        result.message = "cancelled";
                        summaries(result);
                        return result;
                    }
                }
        result.status = SearchStatus::Success;
        summaries(result);
        return result;
    } catch (const std::exception& e) {
        result.status = SearchStatus::InternalError;
        result.message = e.what();
        summaries(result);
        return result;
    } catch (...) {
        result.status = SearchStatus::InternalError;
        result.message = "unknown benchmark exception";
        summaries(result);
        return result;
    }
}
ExportResult BenchmarkRunner::exportCsv(const BenchmarkResult& r,
                                        const std::filesystem::path& directory) {
    ExportResult out;
    try {
        std::filesystem::create_directories(directory);
        auto write = [&](const std::string& name, const std::string& contents) {
            auto path = directory / std::filesystem::u8path(name);
            std::ofstream f(path, std::ios::binary | std::ios::trunc);
            if (!f)
                throw std::runtime_error("cannot open export: " + path.u8string());
            f << contents;
            f.close();
            if (!f)
                throw std::runtime_error("export write failed: " + path.u8string());
            out.paths.push_back(path);
        };
        std::ostringstream search, generation, summary;
        search.imbue(std::locale::classic());
        generation.imbue(std::locale::classic());
        summary.imbue(std::locale::classic());
        detail::csvRow(search,
                       {"caseId", "mazeHash", "rows", "cols", "seed", "mechanicsSummary",
                        "algorithm", "runIndex", "status", "elapsedNs", "discoveredStates",
                        "expandedStates", "frontierPeak", "recursionDepthPeak", "estimatedAuxBytes",
                        "steps", "totalCost", "pathCoordinates", "message"});
        detail::csvRow(generation, {"caseId", "rows", "cols", "seed", "comparisonMode", "algorithm",
                                    "runIndex", "status", "elapsedNs", "acceptedEdges", "findCount",
                                    "uniteCount", "heapPushCount", "heapPopCount", "deadEndRatio",
                                    "baseDistance", "message"});
        detail::csvRow(summary, {"taskType", "caseId", "algorithm", "successCount", "failureCount",
                                 "meanNs", "medianNs", "sampleStddevNs"});
        bool hasSearch = false, hasGeneration = false;
        for (const auto& s : r.samples) {
            bool ok = s.status == SearchStatus::Success;
            if (s.taskType == BenchmarkTask::Search) {
                hasSearch = true;
                const auto& m = s.search.metrics;
                detail::csvRow(
                    search,
                    {s.caseId, s.mazeHash, std::to_string(s.rows), std::to_string(s.cols),
                     std::to_string(s.seed), s.mechanicsSummary, s.algorithm,
                     std::to_string(s.runIndex), toString(s.status), optionalNumber(s.elapsedNs),
                     std::to_string(m.discoveredStates), std::to_string(m.expandedStates),
                     std::to_string(m.frontierPeak),
                     m.recursionDepthPeak ? std::to_string(*m.recursionDepthPeak) : "",
                     std::to_string(m.estimatedAuxBytes), ok ? std::to_string(s.search.steps) : "",
                     ok ? std::to_string(s.search.totalCost) : "",
                     ok ? PathUtils::toCoordinateText(s.search.coordinates) : "", s.message});
            } else {
                hasGeneration = true;
                std::vector<std::string> fields{
                    s.caseId,
                    std::to_string(s.rows),
                    std::to_string(s.cols),
                    std::to_string(s.seed),
                    "SharedWeights",
                    s.algorithm,
                    std::to_string(s.runIndex),
                    (s.generation && convert(s.generation->status) == s.status)
                        ? toString(s.generation->status)
                        : toString(s.status),
                    optionalNumber(s.elapsedNs)};
                if (s.generation && s.elapsedNs) {
                    const auto& m = s.generation->metrics;
                    for (auto n : {m.acceptedEdges, m.findCount, m.uniteCount, m.heapPushCount,
                                   m.heapPopCount})
                        fields.push_back(std::to_string(n));
                    fields.push_back(ok ? number(m.deadEndRatio) : "");
                    fields.push_back(ok ? std::to_string(m.baseDistance) : "");
                } else
                    fields.resize(16);
                fields.push_back(s.message);
                detail::csvRow(generation, fields);
            }
        }
        for (const auto& s : r.summaries) {
            const auto& t = s.timing;
            detail::csvRow(summary, {s.taskType == BenchmarkTask::Search ? "Search" : "Generation",
                                     s.caseId, s.algorithm, std::to_string(t.successCount),
                                     std::to_string(t.failureCount), optionalNumber(t.meanNs),
                                     optionalNumber(t.medianNs), optionalNumber(t.sampleStddevNs)});
        }
        if (hasSearch)
            write("search_raw.csv", search.str());
        if (hasGeneration)
            write("generation_raw.csv", generation.str());
        write("summary.csv", summary.str());
        write("experiment_meta.json", metadata(r));
        out.success = true;
        return out;
    } catch (const std::exception& e) {
        out.errorCode = "ExportIOError";
        out.message = e.what();
        return out;
    }
}
#ifdef MAZELAB_WITH_QT
ExportResult BenchmarkRunner::exportCsv(const BenchmarkResult& r, const QString& directory) {
#ifdef _WIN32
    return exportCsv(r, std::filesystem::path(directory.toStdWString()));
#else
    return exportCsv(r, std::filesystem::u8path(directory.toUtf8().toStdString()));
#endif
}
#endif
} // namespace mazelab
