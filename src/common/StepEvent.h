#pragma once
#include "common/Types.h"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <variant>
namespace mazelab {
enum class StepKind {
    ConsiderEdge,
    AcceptEdge,
    RejectEdge,
    OpenPassage,
    FindStart,
    ParentChange,
    UnionDone,
    HeapPush,
    HeapSwap,
    HeapPop,
    DiscoverState,
    ExpandState,
    SetParent,
    Backtrack,
    QueuePush,
    QueuePop,
    StackPush,
    StackPop,
    PathStep,
    CollectKey,
    ToggleSwitch,
    Teleport,
    EnterTrap,
    RunStarted,
    RunFinished
};
struct StatePayload {
    std::uint64_t stateId = 0;
    Position pos;
    std::uint32_t keysMask = 0, switchesMask = 0;
    std::optional<std::uint64_t> parentId;
    std::int64_t g = 0, h = 0;
    std::string structureId;
};
struct HeapPayload {
    std::string heapId;
    std::uint64_t entryId = 0, otherEntryId = 0;
    std::size_t index = 0, otherIndex = 0;
    StatePayload state;
    std::int64_t priority = 0;
};
struct MechanismPayload {
    Position from, entered, after;
    std::size_t actionIndex = 0;
    int mechanismId = 0, extraCost = 0;
    std::uint32_t beforeMask = 0, afterMask = 0;
    // Complete context for display only; absent in legacy traces.
    std::optional<StatePayload> fromState, afterState;
};
struct RunPayload {
    int rows = 0, cols = 0;
    Position start, goal;
    std::string status, message;
    std::size_t discoveredStates = 0, expandedStates = 0, frontierPeak = 0;
    bool traceTruncated = false;
};
struct EdgePayload {
    Position from, to;
    std::size_t edgeId = 0;
    std::int64_t weight = 0;
    std::string reason;
};
struct UnionPayload {
    std::size_t element = 0, oldParent = 0, newParent = 0, root = 0, setSize = 0;
};
using StepPayload = std::variant<StatePayload, HeapPayload, MechanismPayload, RunPayload,
                                 EdgePayload, UnionPayload>;
struct StepEvent {
    std::string taskId;
    std::uint64_t sequence = 0;
    std::string algorithm;
    StepKind kind = StepKind::RunStarted;
    StepPayload payload = RunPayload{};
};
using StepSink = std::function<void(const StepEvent&)>;
} // namespace mazelab
