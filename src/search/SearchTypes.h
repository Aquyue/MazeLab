#pragma once
#include "common/Types.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
namespace mazelab {
struct SearchState {
    Position pos;
    std::uint32_t keysMask = 0, switchesMask = 0;
    friend bool operator==(const SearchState& a, const SearchState& b) {
        return a.pos == b.pos && a.keysMask == b.keysMask && a.switchesMask == b.switchesMask;
    }
    friend bool operator!=(const SearchState& a, const SearchState& b) {
        return !(a == b);
    }
};
struct SearchStateHash {
    std::size_t operator()(const SearchState& s) const {
        std::size_t h = std::hash<int>{}(s.pos.row);
        for (auto v : {static_cast<std::uint32_t>(s.pos.col),
                       static_cast<std::uint32_t>(s.pos.floor), s.keysMask, s.switchesMask})
            h ^= std::hash<std::uint32_t>{}(v) + 0x9e3779b9u + (h << 6) + (h >> 2);
        return h;
    }
};
inline std::uint64_t stateId(const SearchState& s) {
    const auto planar =
        ((static_cast<std::uint64_t>(s.keysMask) * 16 + s.switchesMask) * 60 + s.pos.row) * 60 +
        s.pos.col;
    return (static_cast<std::uint64_t>(s.pos.floor) << 20) + planar;
}
struct Move {
    SearchState from;
    Position entered;
    SearchState after;
    int cost = 1;
    bool teleported = false;
    bool stair = false;
};
inline bool operator==(const Move& a, const Move& b) {
    return a.from == b.from && a.entered == b.entered && a.after == b.after && a.cost == b.cost &&
           a.teleported == b.teleported && a.stair == b.stair;
}
enum class SolveAlgorithm { BfsIterative, BfsRecursive, DfsIterative, DfsRecursive, AStar };
enum class SearchStatus { Success, NoPath, InvalidInput, Cancelled, ResourceLimit, InternalError };
inline const char* toString(SolveAlgorithm a) {
    switch (a) {
    case SolveAlgorithm::BfsIterative:
        return "BfsIterative";
    case SolveAlgorithm::BfsRecursive:
        return "BfsRecursive";
    case SolveAlgorithm::DfsIterative:
        return "DfsIterative";
    case SolveAlgorithm::DfsRecursive:
        return "DfsRecursive";
    case SolveAlgorithm::AStar:
        return "AStar";
    }
    return "Unknown";
}
inline const char* toString(SearchStatus s) {
    switch (s) {
    case SearchStatus::Success:
        return "Success";
    case SearchStatus::NoPath:
        return "NoPath";
    case SearchStatus::InvalidInput:
        return "InvalidInput";
    case SearchStatus::Cancelled:
        return "Cancelled";
    case SearchStatus::ResourceLimit:
        return "ResourceLimit";
    case SearchStatus::InternalError:
        return "InternalError";
    }
    return "Unknown";
}
struct SolveConfig {
    SolveAlgorithm algorithm = SolveAlgorithm::BfsIterative;
    std::optional<SearchState> initialState;
};
struct SearchMetrics {
    std::int64_t elapsedNs = 0;
    std::size_t discoveredStates = 0, expandedStates = 0, frontierPeak = 0;
    std::optional<std::size_t> recursionDepthPeak;
    std::size_t estimatedAuxBytes = 0;
    bool traceTruncated = false;
};
struct SearchResult {
    SearchStatus status = SearchStatus::InternalError;
    std::vector<SearchState> statePath;
    std::vector<Move> moves;
    std::vector<Position> coordinates;
    std::size_t steps = 0;
    std::int64_t totalCost = 0;
    SearchMetrics metrics;
    std::string message;
};
struct ValidationResult {
    SearchStatus status = SearchStatus::InternalError;
    std::string message;
    explicit operator bool() const {
        return status == SearchStatus::Success;
    }
};
struct HintResult {
    SearchStatus status = SearchStatus::InternalError;
    std::optional<Move> move;
    std::string message;
};
using ParentMap = std::unordered_map<SearchState, Move, SearchStateHash>;
} // namespace mazelab
