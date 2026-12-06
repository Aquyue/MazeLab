#pragma once
#include "common/RunControl.h"
#include "common/StepEvent.h"
#include "generation/GenerationTypes.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <numeric>
#include <random>
#include <chrono>
#include <exception>
#include <utility>
#include <vector>

namespace mazelab {

// 生成事件出口：统一维护任务内序号、普通事件配额与截断标记。
// RunStarted / RunFinished 是生命周期事件，不占 maxTraceEvents 配额。
class EventEmitter {
  public:
    EventEmitter(std::string taskId, std::string algorithm, StepSink sink,
                 std::size_t maxEvents = 1000000)
        : taskId_(std::move(taskId)), algorithm_(std::move(algorithm)), sink_(std::move(sink)),
          maxEvents_(maxEvents) {}

    void beginRun(const RunPayload& payload) {
        push(StepKind::RunStarted, payload);
    }
    void finishRun(const RunPayload& payload) {
        push(StepKind::RunFinished, payload);
    }
    void record(StepKind kind, StepPayload payload) {
        if (!sink_)
            return;
        if (payloadCount_ >= maxEvents_) {
            truncated_ = true;
            return;
        }
        ++payloadCount_;
        push(kind, std::move(payload));
    }

    bool truncated() const {
        return truncated_;
    }
    std::size_t payloadCount() const {
        return payloadCount_;
    }
    std::uint64_t sequenceCount() const {
        return sequence_;
    }
    const std::string& taskId() const {
        return taskId_;
    }
    bool connected() const {
        return static_cast<bool>(sink_);
    }

  private:
    void push(StepKind kind, StepPayload payload) {
        if (!sink_)
            return;
        StepEvent event;
        event.taskId = taskId_;
        event.sequence = sequence_++;
        event.algorithm = algorithm_;
        event.kind = kind;
        event.payload = std::move(payload);
        sink_(event);
    }

    std::string taskId_;
    std::string algorithm_;
    StepSink sink_;
    std::size_t maxEvents_ = 1000000;
    std::size_t payloadCount_ = 0;
    std::uint64_t sequence_ = 0;
    bool truncated_ = false;
};

// 网格边：from/to 为相邻两格，weight 为边权，id 为稳定的枚举序号。
struct GridEdge {
    Position from, to;
    std::int64_t weight = 0;
    std::size_t id = 0;
};

inline std::uint64_t splitmix64(std::uint64_t x) {
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

inline std::size_t cellIndex(Position p, int cols) {
    return static_cast<std::size_t>(p.row) * static_cast<std::size_t>(cols) +
           static_cast<std::size_t>(p.col);
}

// The same row-major edge IDs and mt19937 shuffle give both algorithms identical unique weights.
inline std::uint32_t generationSeed(const GenerateConfig& config) {
    if (config.comparisonMode == ComparisonMode::SharedWeights)
        return config.seed;
    return config.seed ^
           (config.algorithm == GenerateAlgorithm::Kruskal ? 0x9E3779B9u : 0x85EBCA6Bu);
}

inline std::vector<GridEdge> buildGridEdges(int rows, int cols, std::uint32_t seed, int = 0) {
    std::vector<GridEdge> edges;
    if (rows < 1 || cols < 1)
        return edges;
    edges.reserve(static_cast<std::size_t>(rows) * (cols - 1) +
                  static_cast<std::size_t>(cols) * (rows - 1));
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            Position p{r, c};
            if (c + 1 < cols)
                edges.push_back({p, {r, c + 1}, 0, edges.size()});
            if (r + 1 < rows)
                edges.push_back({p, {r + 1, c}, 0, edges.size()});
        }
    std::vector<std::size_t> order(edges.size());
    std::iota(order.begin(), order.end(), 0);
    std::mt19937 rng(seed);
    std::shuffle(order.begin(), order.end(), rng);
    for (std::size_t rank = 0; rank < order.size(); ++rank)
        edges[order[rank]].weight = static_cast<std::int64_t>(rank) + 1;
    return edges;
}

struct EdgeByWeight {
    bool operator()(const GridEdge& a, const GridEdge& b) const {
        return a.weight != b.weight ? a.weight < b.weight : a.id < b.id;
    }
};

class IMazeGenerator {
  public:
    virtual ~IMazeGenerator() = default;
    virtual const char* name() const = 0;
    GenerateResult generate(const GenerateConfig& config, RunControl& control,
                            StepSink sink = {}) const {
        EventEmitter events(control.taskId, name(), std::move(sink), control.limits.maxTraceEvents);
        RunPayload start;
        start.rows = config.rows;
        start.cols = config.cols;
        start.start = config.start;
        start.goal = config.goal.value_or(Position{config.rows - 1, config.cols - 1});
        start.status = "Running";
        GenerateResult result;
        try {
            if (events.connected())
                events.beginRun(start);
            result = generate(config, control, events);
            result.traceTruncated = events.truncated();
            if (events.connected()) {
                auto finish = start;
                finish.status = toString(result.status);
                finish.message = result.message;
                finish.expandedStates = result.metrics.acceptedEdges;
                finish.traceTruncated = result.traceTruncated;
                events.finishRun(finish);
            }
        } catch (const std::exception& e) {
            result = {};
            result.status = GenerationStatus::InternalError;
            result.message = e.what();
        } catch (...) {
            result = {};
            result.status = GenerationStatus::InternalError;
            result.message = "unknown generation exception";
        }
        return result;
    }
    virtual GenerateResult generate(const GenerateConfig& config, RunControl& control,
                                    EventEmitter& events) const = 0;
};

// 生成器共用的配置检查：尺寸、起终点必须合法，否则返回带说明的 InvalidInput。
inline bool validateGenerateConfig(const GenerateConfig& config, std::string& error) {
    if (config.rows < 1 || config.rows > 60 || config.cols < 1 || config.cols > 60) {
        error = "rows/cols 必须位于 1..60";
        return false;
    }
    if (config.start.row < 0 || config.start.row >= config.rows || config.start.col < 0 ||
        config.start.col >= config.cols) {
        error = "start 越界";
        return false;
    }
    if (config.goal && (config.goal->row < 0 || config.goal->row >= config.rows ||
                        config.goal->col < 0 || config.goal->col >= config.cols)) {
        error = "goal 越界";
        return false;
    }
    if (config.algorithm != GenerateAlgorithm::Kruskal &&
        config.algorithm != GenerateAlgorithm::Prim) {
        error = "invalid generation algorithm";
        return false;
    }
    if (config.difficulty != Difficulty::Easy && config.difficulty != Difficulty::Normal &&
        config.difficulty != Difficulty::Hard && config.difficulty != Difficulty::Custom) {
        error = "invalid difficulty";
        return false;
    }
    if (config.comparisonMode != ComparisonMode::Effect &&
        config.comparisonMode != ComparisonMode::SharedWeights) {
        error = "invalid comparison mode";
        return false;
    }
    return true;
}

inline Maze freshMaze(const GenerateConfig& config, const char* generatorName,
                      const std::string& id) {
    Maze maze(config.rows, config.cols);
    maze.id = id;
    maze.seed = config.seed;
    maze.generator = generatorName;
    maze.start = config.start;
    maze.goal = config.goal.value_or(Position{config.rows - 1, config.cols - 1});
    return maze;
}

} // namespace mazelab
