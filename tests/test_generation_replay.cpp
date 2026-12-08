#include "TestSupport.h"
#include "gui/GenerationReplayState.h"
#include "app/MazeWorkflow.h"
#include "generation/MazeGenerator.h"
#include "search/PathUtils.h"
#include <set>
using namespace mazelab;
using namespace mazelab::test;
std::shared_ptr<GenerationPreview> makePreview(GenerateConfig c, RunLimits limits = {}) {
    auto p = std::make_shared<GenerationPreview>();
    p->input = c;
    for (int s = 0; s < 2; ++s) {
        c.algorithm = s ? GenerateAlgorithm::Prim : GenerateAlgorithm::Kruskal;
        RunControl control;
        control.limits = limits;
        p->tracks[s].result = GenerationService::generateBase(
            c, control, [&](const StepEvent& e) { p->tracks[s].events.push_back(e); });
    }
    return p;
}
int main(int argc, char** argv) {
    return runMain(argc, argv, [] {
        check(
            "real generation events: wall parity, independent DSU connectivity and heap pop minima",
            [] {
                GenerateConfig c;
                c.rows = 12;
                c.cols = 16;
                c.seed = 7654;
                c.difficulty = Difficulty::Custom;
                auto p = makePreview(c);
                GenerationTimeline timeline;
                timeline.load(p);
                for (int s = 0; s < 2; ++s) {
                    CHECK(p->tracks[s].result.status == GenerationStatus::Success);
                    GenerationReplayState state;
                    auto cfg = c;
                    cfg.algorithm = s ? GenerateAlgorithm::Prim : GenerateAlgorithm::Kruskal;
                    state.reset(cfg);
                    std::set<std::pair<std::int64_t, std::uint64_t>> oracle;
                    std::size_t rejects = 0, pops = 0, merges = 0, opened = 0;
                    for (const auto& e : p->tracks[s].events) {
                        if (auto h = std::get_if<HeapPayload>(&e.payload)) {
                            if (e.kind == StepKind::HeapPush)
                                CHECK(oracle.insert({h->priority, h->entryId}).second);
                            if (e.kind == StepKind::HeapPop) {
                                CHECK(!oracle.empty());
                                CHECK(oracle.begin()->first == h->priority);
                                CHECK(oracle.begin()->second == h->entryId);
                                oracle.erase(oracle.begin());
                                ++pops;
                            }
                        }
                        if (e.kind == StepKind::UnionDone)
                            ++merges;
                        if (e.kind == StepKind::RejectEdge)
                            ++rejects;
                        if (e.kind == StepKind::OpenPassage)
                            ++opened;
                        state.apply(e);
                        CHECK(!state.incomplete);
                        CHECK(state.accepted == opened);
                        if (s) {
                            CHECK(state.heap.size() == oracle.size());
                            for (const auto& h : state.heap)
                                CHECK(oracle.count({h.priority, h.entryId}));
                        }
                        if (!s && e.kind == StepKind::OpenPassage) {
                            // Independent traversal of opened maze passages must match DSU
                            // membership.
                            std::vector<bool> seen(c.rows * c.cols, false);
                            std::size_t groups = 0;
                            for (int id = 0; id < c.rows * c.cols; ++id)
                                if (!seen[id]) {
                                    ++groups;
                                    std::vector<Position> todo{{id / c.cols, id % c.cols}};
                                    seen[id] = true;
                                    for (std::size_t q = 0; q < todo.size(); ++q)
                                        for (auto n : state.maze->openNeighbors(todo[q])) {
                                            auto v = n.row * c.cols + n.col;
                                            if (!seen[v]) {
                                                seen[v] = true;
                                                todo.push_back(n);
                                            }
                                        }
                                    for (auto v : todo)
                                        CHECK(state.root(v.row * c.cols + v.col) == state.root(id));
                                }
                            CHECK(groups == state.components);
                        }
                    }
                    CHECK(sameBaseWalls(*state.maze, *p->tracks[s].result.maze));
                    CHECK(state.finished);
                    CHECK(state.accepted == static_cast<std::size_t>(c.rows * c.cols - 1));
                    if (s) {
                        CHECK(pops == p->tracks[s].result.metrics.heapPopCount);
                        CHECK(std::count(state.visited.begin(), state.visited.end(), true) ==
                              c.rows * c.cols);
                    } else {
                        CHECK(merges == state.accepted);
                        CHECK(state.components == 1);
                        CHECK(rejects > 0);
                    }
                }
                while (!timeline.ended()) {
                    timeline.beginStep(false);
                    while (timeline.tick()) {
                    }
                    CHECK(timeline.states[0].accepted == timeline.states[1].accepted);
                }
                CHECK(timeline.progress(true) == timeline.maximum(true));
                for (bool events : {false, true})
                    for (auto n :
                         {std::size_t(0), timeline.maximum(events) / 3, timeline.maximum(events)}) {
                        timeline.seek(n, events);
                        const auto positions = timeline.positions;
                        for (int s = 0; s < 2; ++s) {
                            GenerationReplayState expected;
                            auto cfg = c;
                            cfg.algorithm =
                                s ? GenerateAlgorithm::Prim : GenerateAlgorithm::Kruskal;
                            expected.reset(cfg);
                            for (std::size_t i = 0; i < positions[s]; ++i)
                                expected.apply(p->tracks[s].events[i]);
                            CHECK(sameBaseWalls(*expected.maze, *timeline.states[s].maze));
                            CHECK(expected.parents == timeline.states[s].parents);
                            CHECK(expected.heap.size() == timeline.states[s].heap.size());
                            for (std::size_t i = 0; i < expected.heap.size(); ++i)
                                CHECK(expected.heap[i].entryId ==
                                      timeline.states[s].heap[i].entryId);
                        }
                    }
            });
        check(
            "all difficulty modes preserve candidate choice and actual derived seeds; cached "
            "adoption",
            [] {
                for (auto difficulty :
                     {Difficulty::Easy, Difficulty::Normal, Difficulty::Hard, Difficulty::Custom})
                    for (auto mode : {ComparisonMode::SharedWeights, ComparisonMode::Effect}) {
                        GenerateConfig c;
                        c.rows = 10;
                        c.cols = 10;
                        c.seed = 42;
                        c.difficulty = difficulty;
                        c.comparisonMode = mode;
                        auto p = makePreview(c);
                        if (mode == ComparisonMode::SharedWeights)
                            CHECK(sameBaseWalls(*p->tracks[0].result.maze,
                                                *p->tracks[1].result.maze));
                        for (int s = 0; s < 2; ++s) {
                            c.algorithm = s ? GenerateAlgorithm::Prim : GenerateAlgorithm::Kruskal;
                            RunControl oracle;
                            const auto reference = GenerationService::generateBase(c, oracle);
                            const auto& actual = p->tracks[s].result;
                            CHECK(actual.candidateCount ==
                                  (difficulty == Difficulty::Custom ? 1 : 10));
                            CHECK(actual.selectedCandidateIndex ==
                                  reference.selectedCandidateIndex);
                            CHECK(actual.actualConfig.difficulty == difficulty);
                            auto chosen = c;
                            chosen.seed +=
                                static_cast<std::uint32_t>(actual.selectedCandidateIndex) *
                                0x9E3779B9u;
                            CHECK(actual.actualConfig.seed == generationSeed(chosen));
                            CHECK(sameBaseWalls(*actual.maze, *reference.maze));
                            GenerationTimeline t;
                            t.load(p);
                            t.seek(t.maximum(true), true);
                            CHECK(sameBaseWalls(*t.states[s].maze, *actual.maze));
                            RunControl finish;
                            auto result = MazeWorkflow::finishBase(actual, {}, finish);
                            CHECK(result.status == GenerationStatus::Success);
                            CHECK(result.validationStatus == SearchStatus::Success);
                            CHECK(sameBaseWalls(*actual.maze, *result.maze));
                            CHECK(result.base.selectedCandidateIndex ==
                                  actual.selectedCandidateIndex);
                        }
                    }
                GenerateConfig c;
                c.rows = c.cols = 10;
                c.difficulty = Difficulty::Custom;
                c.seed = 42;
                auto p = makePreview(c);
                for (int s = 0; s < 2; ++s) {
                    RunControl control;
                    MechanicsConfig mechanics;
                    mechanics.enabled = true;
                    const auto result =
                        MazeWorkflow::finishBase(p->tracks[s].result, mechanics, control);
                    CHECK(result.status == GenerationStatus::Success);
                    CHECK(result.validationStatus == SearchStatus::Success);
                    CHECK(result.layoutAttempts >= 1 && result.layoutAttempts <= 20);
                    CHECK(*result.layoutSeed ==
                          p->tracks[s].result.actualConfig.seed +
                              static_cast<std::uint32_t>(result.layoutAttempts - 1) * 0x85EBCA6Bu);
                    CHECK(sameBaseWalls(*result.maze, *p->tracks[s].result.maze));
                    CHECK(result.maze->specials().size() == 8);
                }
            });
        check("one cell, large maps, partial traces, resource limits and workflow propagation", [] {
            GenerateConfig c;
            c.difficulty = Difficulty::Custom;
            for (int n : {1, 2, 60}) {
                c.rows = c.cols = n;
                auto p = makePreview(c);
                GenerationTimeline t;
                t.load(p);
                t.seek(t.maximum(true), true);
                for (int s = 0; s < 2; ++s) {
                    CHECK(p->tracks[s].result.status == GenerationStatus::Success);
                    CHECK(sameBaseWalls(*t.states[s].maze, *p->tracks[s].result.maze));
                }
            }
            c.rows = c.cols = 10;
            RunLimits limits;
            limits.maxTraceEvents = 8;
            auto p = makePreview(c, limits);
            GenerationTimeline t;
            t.load(p);
            t.seek(t.maximum(true), true);
            for (int s = 0; s < 2; ++s) {
                CHECK(p->tracks[s].result.status == GenerationStatus::Success);
                CHECK(t.states[s].incomplete);
                CHECK(t.states[s].accepted < 99);
                CHECK(!sameBaseWalls(*t.states[s].maze, *p->tracks[s].result.maze));
            }
            limits = {};
            limits.timeoutMs = 0;
            p = makePreview(c, limits);
            for (const auto& track : p->tracks)
                CHECK(track.result.status == GenerationStatus::ResourceLimit);
            limits = {};
            limits.maxExpandedStates = 0;
            p = makePreview(c, limits);
            for (const auto& track : p->tracks)
                CHECK(track.result.status == GenerationStatus::ResourceLimit);
            auto good = makePreview(c);
            RunControl cancelled;
            cancelled.cancel();
            CHECK(MazeWorkflow::finishBase(good->tracks[0].result, {}, cancelled).status ==
                  GenerationStatus::Cancelled);
            RunControl timeout;
            timeout.limits.timeoutMs = 0;
            CHECK(MazeWorkflow::finishBase(good->tracks[0].result, {}, timeout).status ==
                  GenerationStatus::ResourceLimit);
            GenerateResult invalid;
            invalid.status = GenerationStatus::Success;
            RunControl run;
            CHECK(MazeWorkflow::finishBase(invalid, {}, run).status ==
                  GenerationStatus::InternalError);
            c.rows = 1;
            c.cols = 30;
            good = makePreview(c);
            MechanicsConfig mechanics;
            mechanics.enabled = true;
            const auto failed = MazeWorkflow::finishBase(good->tracks[0].result, mechanics, run);
            CHECK(failed.status == GenerationStatus::LayoutUnsolvable &&
                  failed.layoutAttempts == 20);
            CHECK(!failed.maze);
        });
    });
}
