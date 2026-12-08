#include "TestSupport.h"
#include "gui/MechanismFeedback.h"
#include "gui/ReplayState.h"
#include "common/MazeIO.h"
using namespace mazelab;
using namespace mazelab::test;
int main(int argc, char** argv) {
    return runMain(argc, argv, [] {
        check("real move feedback respects IDs, repeated keys, toggle and extra cost", [] {
            Maze maze(2, 6);
            maze.start = {0, 0};
            maze.goal = {0, 5};
            for (int c = 0; c < 5; ++c)
                maze.openPassage({0, c}, {0, c + 1});
            maze.setSpecial({SpecialKind::Key, {0, 1}, 2});
            maze.setSpecial({SpecialKind::Door, {0, 2}, 2});
            maze.setSpecial({SpecialKind::Switch, {0, 3}, 1});
            maze.setSpecial({SpecialKind::Gate, {0, 4}, 1});
            maze.setSpecial({SpecialKind::Trap, {1, 2}, 0, 7});
            maze.openPassage({0, 2}, {1, 2});
            auto state = StateTransition::initialState(maze);
            auto move = StateTransition::tryMove(maze, state, Direction::Right);
            CHECK(move);
            auto key = feedbackForMove(maze, *move);
            CHECK(key && key->id == 2);
            CHECK(key->related == std::vector<Position>({{0, 2}}));
            auto repeat = *move;
            repeat.from.keysMask = repeat.after.keysMask;
            CHECK(!feedbackForMove(maze, repeat));
            auto locked = feedbackForBlockedMove(maze, {{0, 1}, 0, 0}, Direction::Right);
            CHECK(locked && locked->text == "Requires Key 3");
            CHECK(!feedbackForBlockedMove(maze, {{0, 1}, 4, 0}, Direction::Right));
            CHECK(!feedbackForBlockedMove(maze, {{0, 0}, 0, 0}, Direction::Up));
            auto on = StateTransition::tryMove(maze, {{0, 2}, 4, 0}, Direction::Right);
            CHECK(on);
            CHECK(feedbackForMove(maze, *on)->on);
            auto off = StateTransition::tryMove(maze, {{0, 2}, 4, 2}, Direction::Right);
            CHECK(off);
            CHECK(!feedbackForMove(maze, *off)->on);
            auto trap = StateTransition::tryMove(maze, {{0, 2}, 4, 0}, Direction::Down);
            CHECK(trap);
            CHECK(trap->cost == 8 && feedbackForMove(maze, *trap)->text == "+7 Cost");
        });
        check("real trace transitions preserve whole branch states and validated final moves", [] {
            auto loaded = MazeIO::load(std::filesystem::path(MAZELAB_SOURCE_DIR) /
                                       "data/demo_mechanics.maze.json");
            CHECK(loaded && loaded.maze);
            for (auto algorithm : algorithms) {
                SolveConfig config;
                config.algorithm = algorithm;
                RunControl control;
                std::vector<StepEvent> events;
                auto result =
                    SearchService::solve(*loaded.maze, config, control,
                                         [&](const StepEvent& e) { events.push_back(e); });
                RunControl bareControl;
                auto bare = SearchService::solve(*loaded.maze, config, bareControl);
                CHECK(result.status == SearchStatus::Success && result.moves == bare.moves);
                CHECK(result.metrics.discoveredStates == bare.metrics.discoveredStates);
                CHECK(result.metrics.expandedStates == bare.metrics.expandedStates);
                CHECK(result.metrics.frontierPeak == bare.metrics.frontierPeak);
                CHECK(PathUtils::validate(*loaded.maze, result));
                ReplayState replay;
                std::size_t pathIndex = 0, transitions = 0;
                for (const auto& e : events) {
                    auto oldCurrent = replay.current;
                    replay.apply(e);
                    if (const auto* p = std::get_if<MechanismPayload>(&e.payload)) {
                        CHECK(p->fromState && p->afterState);
                        const auto& a = *p->fromState;
                        const auto& b = *p->afterState;
                        SearchState from{a.pos, a.keysMask, a.switchesMask};
                        bool matched = false;
                        for (const auto& move : StateTransition::neighbors(*loaded.maze, from))
                            if (move.entered == p->entered &&
                                move.after == SearchState{b.pos, b.keysMask, b.switchesMask})
                                matched = true;
                        CHECK(matched && replay.viewedState()->stateId == b.stateId);
                        if (e.kind != StepKind::PathStep) {
                            CHECK(!oldCurrent || replay.current->stateId == oldCurrent->stateId);
                            ++transitions;
                        } else {
                            const auto& expected = result.moves.at(pathIndex++);
                            CHECK(expected.from == from);
                            CHECK(expected.after ==
                                  SearchState({b.pos, b.keysMask, b.switchesMask}));
                        }
                    } else if (replay.current)
                        CHECK(replay.viewedState()->stateId == replay.current->stateId);
                }
                CHECK(transitions > 0 && pathIndex == result.moves.size() &&
                      !replay.missingContext);
                CHECK(replay.current->keysMask == result.statePath.back().keysMask);
                CHECK(replay.current->switchesMask == result.statePath.back().switchesMask);
            }
        });
        check("legacy missing context stays explicit and never invents acquired keys", [] {
            ReplayState replay;
            StatePayload s;
            s.pos = {0, 0};
            s.stateId = 1;
            replay.apply({"t", 0, "BfsIterative", StepKind::ExpandState, s});
            MechanismPayload m;
            m.beforeMask = 0;
            m.afterMask = 1;
            replay.apply({"t", 1, "BfsIterative", StepKind::CollectKey, m});
            CHECK(replay.missingContext && !replay.transition);
            CHECK(replay.viewedState()->keysMask == 0);
        });
    });
}
