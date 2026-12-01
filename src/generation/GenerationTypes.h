#pragma once
#include "common/Maze.h"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
namespace mazelab {
// Data-only dependency seed; real generation services remain A's responsibility.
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
    return a == GenerateAlgorithm::Kruskal ? "Kruskal" : "Prim";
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
};
} // namespace mazelab
