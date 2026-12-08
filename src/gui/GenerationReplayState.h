#pragma once
#include "common/StepEvent.h"
#include "generation/GenerationTypes.h"
#include <array>
#include <memory>
#include <vector>
namespace mazelab {
struct GenerationTrack {
    GenerateResult result;
    std::vector<StepEvent> events;
};
struct GenerationPreview {
    GenerateConfig input;
    std::array<GenerationTrack, 2> tracks;
};
// A display-only reconstruction. No solver state, RNG, or algorithm decisions live here.
struct GenerationReplayState {
    std::optional<Maze> maze;
    std::vector<std::size_t> parents;
    std::vector<bool> visited;
    std::vector<EdgePayload> edgeLookup;
    std::vector<HeapPayload> heap;
    std::optional<HeapPayload> popped;
    std::optional<EdgePayload> edge;
    std::optional<UnionPayload> lastUnion;
    std::size_t accepted = 0, components = 0, rootA = 0, rootB = 0;
    bool prim = false, finished = false, incomplete = false, rejected = false;
    std::string action = "Ready";
    void reset(const GenerateConfig&);
    void apply(const StepEvent&);
    std::size_t root(std::size_t) const;
    EdgePayload heapEdge(const HeapPayload&) const;
};
// Both playback and seeking consume prefixes of the SAME recorded event arrays.
class GenerationTimeline {
  public:
    void load(std::shared_ptr<const GenerationPreview>);
    void reset();
    void seek(std::size_t position, bool eventsMode);
    void beginStep(bool eventsMode);
    bool tick(); // consume at most one actual event per side; true while step is pending
    bool pending() const;
    bool ended() const;
    std::size_t maximum(bool eventsMode) const;
    std::size_t progress(bool eventsMode) const;
    const GenerationPreview* preview() const {
        return preview_.get();
    }
    std::array<GenerationReplayState, 2> states;
    std::array<std::size_t, 2> positions{}, targets{};

  private:
    std::shared_ptr<const GenerationPreview> preview_;
    std::array<std::vector<std::size_t>, 2> milestones_;
    void consumeTo(std::size_t side, std::size_t target);
};
bool sameBaseWalls(const Maze&, const Maze&);
} // namespace mazelab
