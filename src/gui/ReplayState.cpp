#include "gui/ReplayState.h"
#include <algorithm>
using namespace mazelab;
void ReplayState::apply(const StepEvent& e) {
    transition.reset();
    if (const auto* s = std::get_if<StatePayload>(&e.payload)) {
        switch (e.kind) {
        case StepKind::DiscoverState:
            discovered[s->stateId] = *s;
            if (!current)
                current = *s;
            break;
        case StepKind::SetParent:
            discovered[s->stateId] = *s;
            if (!current)
                current = *s;
            break;
        case StepKind::ExpandState:
            ++expanded;
            expandedCells.insert(s->pos);
            current = *s;
            break;
        case StepKind::QueuePush:
            queue.push_back(*s);
            break;
        case StepKind::QueuePop:
            if (!queue.empty())
                queue.pop_front();
            current = *s;
            break;
        case StepKind::StackPush:
            stack.push_back(*s);
            current = *s;
            break;
        case StepKind::StackPop:
            if (!stack.empty())
                stack.pop_back();
            if (!stack.empty())
                current = stack.back();
            break;
        default:
            break;
        }
    } else if (const auto* h = std::get_if<HeapPayload>(&e.payload)) {
        if (e.kind == StepKind::HeapPush) {
            if (h->index == heap.size())
                heap.push_back(*h);
        } else if (e.kind == StepKind::HeapSwap) {
            if (h->index < heap.size() && h->otherIndex < heap.size())
                std::swap(heap[h->index], heap[h->otherIndex]);
        } else if (e.kind == StepKind::HeapPop) {
            if (h->index < heap.size())
                heap.erase(heap.begin() + h->index);
            // A popped obsolete entry is not an expanded search state.
            auto found = discovered.find(h->state.stateId);
            if (found == discovered.end() || found->second.g == h->state.g)
                current = h->state;
        }
    } else if (const auto* m = std::get_if<MechanismPayload>(&e.payload)) {
        if (m->fromState && m->afterState)
            transition = *m;
        else
            missingContext = true;
        if (e.kind == StepKind::PathStep) {
            finalPath = true;
            if (m->afterState)
                current = *m->afterState;
            if (path.empty())
                path.push_back(m->from);
            path.push_back(m->entered);
            if (m->after != m->entered)
                path.push_back(m->after);
        }
    } else if (const auto* r = std::get_if<RunPayload>(&e.payload)) {
        if (e.kind == StepKind::RunFinished) {
            finished = true;
            status = r->status;
            truncated = r->traceTruncated;
            // A zero-move successful run has no PathStep event.
            if (status == "Success" && r->start == r->goal && path.empty())
                path.push_back(r->start);
        }
    }
}
std::set<Position> ReplayState::frontierCells() const {
    std::set<Position> cells;
    for (const auto& s : queue)
        cells.insert(s.pos);
    for (const auto& s : stack)
        cells.insert(s.pos);
    for (const auto& h : heap)
        cells.insert(h.state.pos);
    return cells;
}
