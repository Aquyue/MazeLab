#pragma once
#include "common/Maze.h"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
namespace mazelab {
// Shared A/B generation contract.
enum class GenerateAlgorithm { Kruskal, Prim };
enum class Difficulty { Easy, Normal, Hard, Custom };
enum class ComparisonMode { Effect, SharedWeights };
enum class GenerationStatus {
    Success,
    InvalidInput,
    Cancelled,
    ResourceLimit,
    LayoutUnsolvable,
    InternalError
};
inline const char* toString(GenerateAlgorithm a) {
    return a == GenerateAlgorithm::Kruskal ? "Kruskal"
           : a == GenerateAlgorithm::Prim  ? "Prim"
                                           : "Unknown";
}
inline const char* toString(GenerationStatus s) {
    switch (s) {
    case GenerationStatus::Success:
        return "Success";
    case GenerationStatus::InvalidInput:
        return "InvalidInput";
    case GenerationStatus::Cancelled:
        return "Cancelled";
    case GenerationStatus::ResourceLimit:
        return "ResourceLimit";
    case GenerationStatus::LayoutUnsolvable:
        return "LayoutUnsolvable";
    case GenerationStatus::InternalError:
        return "InternalError";
    }
    return "Unknown";
}
struct GenerateConfig {
    int rows = 20, cols = 20;
    std::uint32_t seed = 42;
    Position start{0, 0};
    std::optional<Position> goal;
    GenerateAlgorithm algorithm = GenerateAlgorithm::Kruskal;
    Difficulty difficulty = Difficulty::Normal;
    ComparisonMode comparisonMode = ComparisonMode::Effect;
};
struct GenerationMetrics {
    std::size_t vertices = 0, candidateEdges = 0, acceptedEdges = 0, findCount = 0, uniteCount = 0,
                heapPushCount = 0, heapPopCount = 0;
    std::int64_t elapsedNs = 0;
    double deadEndRatio = 0;
    std::size_t baseDistance = 0;
};
struct GenerateResult {
    GenerationStatus status = GenerationStatus::InternalError;
    std::optional<Maze> maze;
    GenerateConfig actualConfig;
    GenerationMetrics metrics;
    std::string message;
    std::size_t selectedCandidateIndex = 0, candidateCount = 1;
    std::int64_t selectionElapsedNs = 0, totalElapsedNs = 0;
    bool traceTruncated = false;
};

// 特殊机制布局配置：数量按“机制对”计，ID 由布局器按 0..3 分配。
struct MechanicsConfig {
    bool enabled = false;
    int keyDoorPairs = 1;
    int portalPairs = 1;
    int traps = 2;
    int switchGatePairs = 1;
    int trapPenalty = 4;
    bool empty() const {
        return !enabled ||
               (keyDoorPairs == 0 && portalPairs == 0 && traps == 0 && switchGatePairs == 0);
    }
};

// 布局结果：成功代表结构、数量和关卡拓扑质量检查通过。
// LayoutUnsolvable 表示当前布局种子无法构造依赖；完整状态可解性仍由工作流调用 B 判定。
struct LayoutResult {
    GenerationStatus status = GenerationStatus::InternalError;
    std::optional<Maze> maze;
    std::string message;
    explicit operator bool() const {
        return status == GenerationStatus::Success;
    }
};

// 两种生成算法的横向比较结果，供比较面板直接使用。
struct GenerationComparison {
    ComparisonMode mode = ComparisonMode::Effect;
    std::uint32_t seed = 42;
    GenerateResult kruskal;
    GenerateResult prim;
    bool identicalWalls = false;
    bool sameDeadEndRatio = false;
};
} // namespace mazelab
