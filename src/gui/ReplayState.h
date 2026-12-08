#pragma once
#include "common/StepEvent.h"
#include <deque>
#include <map>
#include <set>
#include <vector>

// GUI projection of the actual trace. No solver or maze mutation lives here.
struct ReplayState {
    std::map<std::uint64_t, mazelab::StatePayload> discovered;
    std::set<mazelab::Position> expandedCells;
    std::deque<mazelab::StatePayload> queue;
    std::vector<mazelab::StatePayload> stack;
    std::vector<mazelab::HeapPayload> heap;
    std::vector<mazelab::Position> path;
    std::optional<mazelab::StatePayload> current;
    std::optional<mazelab::MechanismPayload> transition;
    bool finalPath = false;
    bool missingContext = false;
    std::optional<mazelab::StatePayload> viewedState() const {
        return transition && transition->afterState ? transition->afterState : current;
    }
    std::size_t expanded = 0;
    bool finished = false, truncated = false;
    std::string status;
    void apply(const mazelab::StepEvent&);
    std::size_t frontierSize() const {
        return queue.size() + stack.size() + heap.size();
    }
    std::set<mazelab::Position> frontierCells() const;
};
