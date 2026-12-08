#include "gui/GenerationReplayState.h"
#include <algorithm>
#include <numeric>
namespace mazelab {
bool sameBaseWalls(const Maze& a, const Maze& b) {
    if (a.rows() != b.rows() || a.cols() != b.cols() || a.start != b.start || a.goal != b.goal)
        return false;
    for (int r = 0; r < a.rows(); ++r)
        for (int c = 0; c < a.cols(); ++c)
            if (a.cell({r, c}).walls != b.cell({r, c}).walls)
                return false;
    return true;
}
void GenerationReplayState::reset(const GenerateConfig& c) {
    *this = {};
    prim = c.algorithm == GenerateAlgorithm::Prim;
    maze.emplace(c.rows, c.cols);
    maze->start = c.start;
    maze->goal = c.goal.value_or(Position{c.rows - 1, c.cols - 1});
    components = static_cast<std::size_t>(c.rows) * c.cols;
    parents.resize(components);
    std::iota(parents.begin(), parents.end(), 0);
    visited.assign(components, false);
    if (prim)
        visited[static_cast<std::size_t>(c.start.row) * c.cols + c.start.col] = true;
    // Stable row-major IDs are the generation contract. Geometry only, no random weights.
    for (int r = 0; r < c.rows; ++r)
        for (int col = 0; col < c.cols; ++col) {
            if (col + 1 < c.cols)
                edgeLookup.push_back({{r, col}, {r, col + 1}, edgeLookup.size()});
            if (r + 1 < c.rows)
                edgeLookup.push_back({{r, col}, {r + 1, col}, edgeLookup.size()});
        }
}
std::size_t GenerationReplayState::root(std::size_t i) const {
    for (std::size_t n = 0; i < parents.size() && n < parents.size(); ++n) {
        if (parents[i] == i)
            return i;
        i = parents[i];
    }
    return i;
}
EdgePayload GenerationReplayState::heapEdge(const HeapPayload& h) const {
    if (h.entryId >= edgeLookup.size())
        return {};
    auto e = edgeLookup[static_cast<std::size_t>(h.entryId)];
    if (e.from == h.state.pos)
        std::swap(e.from, e.to);
    e.weight = h.priority;
    return e;
}
void GenerationReplayState::apply(const StepEvent& e) {
    rejected = false;
    if (auto p = std::get_if<EdgePayload>(&e.payload)) {
        edge = *p;
        if (e.kind == StepKind::ConsiderEdge) {
            rootA = root(static_cast<std::size_t>(p->from.row) * maze->cols() + p->from.col);
            rootB = root(static_cast<std::size_t>(p->to.row) * maze->cols() + p->to.col);
            action = "Considering edge";
        } else if (e.kind == StepKind::AcceptEdge)
            action = prim ? "Connect new cell" : "Merge components";
        else if (e.kind == StepKind::OpenPassage) {
            maze->openPassage(p->from, p->to);
            ++accepted;
            visited[static_cast<std::size_t>(p->to.row) * maze->cols() + p->to.col] = true;
            action = prim ? "Open passage / connect cell" : "Open passage / merged";
        } else if (e.kind == StepKind::RejectEdge) {
            rejected = true;
            action = prim ? "Skipped: already connected" : "Rejected: cycle";
        }
    } else if (auto p = std::get_if<UnionPayload>(&e.payload)) {
        if (e.kind == StepKind::ParentChange && p->element < parents.size()) {
            lastUnion = *p;
            parents[p->element] = p->newParent;
            action = "DSU parent update (internal)";
        } else if (e.kind == StepKind::UnionDone) {
            lastUnion = *p;
            if (components)
                --components;
            action = "Merge components";
        } else if (e.kind == StepKind::FindStart)
            action = "Find component root";
    } else if (auto p = std::get_if<HeapPayload>(&e.payload)) {
        if (e.kind == StepKind::HeapPush) {
            if (p->index != heap.size()) {
                incomplete = true;
                return;
            }
            heap.push_back(*p);
            action = "Heap push / adjusting";
        } else if (e.kind == StepKind::HeapSwap) {
            if (p->index >= heap.size() || p->otherIndex >= heap.size() ||
                heap[p->index].entryId != p->entryId ||
                heap[p->otherIndex].entryId != p->otherEntryId) {
                incomplete = true;
                return;
            }
            std::swap(heap[p->index], heap[p->otherIndex]);
            action = "Heap swap / adjusting";
        } else if (e.kind == StepKind::HeapPop) {
            if (heap.empty() || p->index != heap.size() - 1 || heap.back().entryId != p->entryId) {
                incomplete = true;
                return;
            }
            heap.pop_back();
            popped = *p;
            edge = heapEdge(*p);
            action = "Pop minimum edge / adjusting";
        }
    } else if (auto p = std::get_if<RunPayload>(&e.payload)) {
        if (e.kind == StepKind::RunFinished) {
            finished = true;
            incomplete = incomplete || p->traceTruncated;
            action = incomplete               ? "Trace incomplete"
                     : p->status == "Success" ? "Generation complete"
                                              : p->status;
        }
    }
}
void GenerationTimeline::load(std::shared_ptr<const GenerationPreview> p) {
    preview_ = std::move(p);
    for (std::size_t s = 0; s < 2; ++s) {
        milestones_[s].clear();
        if (!preview_)
            continue;
        const auto& events = preview_->tracks[s].events;
        for (std::size_t i = 0; i < events.size(); ++i)
            if (events[i].kind == StepKind::OpenPassage)
                milestones_[s].push_back(i + 1);
        if (!milestones_[s].empty() && !preview_->tracks[s].result.traceTruncated)
            milestones_[s].back() = events.size(); // include RunFinished at final boundary
    }
    reset();
}
void GenerationTimeline::reset() {
    positions = {};
    targets = {};
    for (std::size_t s = 0; s < 2; ++s) {
        if (!preview_) {
            states[s] = {};
            continue;
        }
        auto c = preview_->input;
        c.algorithm = s ? GenerateAlgorithm::Prim : GenerateAlgorithm::Kruskal;
        states[s].reset(c);
    }
}
bool GenerationTimeline::pending() const {
    return positions != targets;
}
bool GenerationTimeline::ended() const {
    return !preview_ || (positions[0] == preview_->tracks[0].events.size() &&
                         positions[1] == preview_->tracks[1].events.size());
}
void GenerationTimeline::beginStep(bool eventMode) {
    if (!preview_ || pending())
        return;
    for (std::size_t s = 0; s < 2; ++s) {
        const auto size = preview_->tracks[s].events.size();
        if (eventMode)
            targets[s] = std::min(positions[s] + 1, size);
        else {
            auto next =
                std::upper_bound(milestones_[s].begin(), milestones_[s].end(), positions[s]);
            targets[s] = next == milestones_[s].end() ? size : *next;
        }
    }
}
bool GenerationTimeline::tick() {
    if (!preview_)
        return false;
    for (std::size_t s = 0; s < 2; ++s)
        if (positions[s] < targets[s])
            states[s].apply(preview_->tracks[s].events[positions[s]++]);
    return pending();
}
void GenerationTimeline::consumeTo(std::size_t s, std::size_t target) {
    while (positions[s] < target)
        states[s].apply(preview_->tracks[s].events[positions[s]++]);
    targets[s] = positions[s];
}
void GenerationTimeline::seek(std::size_t n, bool eventMode) {
    reset();
    if (!preview_)
        return;
    for (std::size_t s = 0; s < 2; ++s) {
        std::size_t target = 0;
        if (eventMode)
            target = std::min(n, preview_->tracks[s].events.size());
        else if (n)
            target = n >= milestones_[s].size() ? preview_->tracks[s].events.size()
                                                : milestones_[s][n - 1];
        consumeTo(s, target);
    }
}
std::size_t GenerationTimeline::maximum(bool eventsMode) const {
    if (!preview_)
        return 0;
    return eventsMode
               ? std::max(preview_->tracks[0].events.size(), preview_->tracks[1].events.size())
               : static_cast<std::size_t>(preview_->input.rows) * preview_->input.cols - 1;
}
std::size_t GenerationTimeline::progress(bool eventsMode) const {
    if (eventsMode)
        return ended() ? maximum(true) : std::max(positions[0], positions[1]);
    return std::min(states[0].accepted, states[1].accepted);
}
} // namespace mazelab
