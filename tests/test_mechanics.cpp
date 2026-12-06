#include "TestSupport.h"
#include "Fixtures.h"
using namespace mazelab;
using namespace mazelab::test;
void suite() {
    check("all mechanics fixtures and five searches", [] {
        for (const auto& f : mechanicsFixtures()) {
            CHECK(f.maze.validateStructure());
            auto reference = dijkstra(f.maze);
            CHECK(reference.has_value() == f.reachable);
            if (reference)
                CHECK(reference == f.minCost);
            for (auto a : algorithms) {
                auto v = solve(f.maze, a);
                CHECK(v.status == (f.reachable ? SearchStatus::Success : SearchStatus::NoPath));
                if (!f.reachable)
                    continue;
                CHECK(PathUtils::validate(f.maze, v));
                if (a == SolveAlgorithm::BfsIterative || a == SolveAlgorithm::BfsRecursive)
                    CHECK(v.steps == f.minSteps);
                if (a == SolveAlgorithm::AStar)
                    CHECK(v.totalCost == f.minCost);
            }
        }
    });
    check("keys persist and complete-state search revisits positions", [] {
        auto f = mechanicsFixtures().front();
        auto v = solve(f.maze, SolveAlgorithm::BfsIterative);
        CHECK(v.statePath[1].pos == v.statePath[3].pos);
        CHECK(v.statePath[1].keysMask == 0 && v.statePath[3].keysMask == 1);
        auto key = v.statePath[2];
        CHECK(!StateTransition::tryMove(f.maze, v.statePath[1], Direction::Right));
        auto back = StateTransition::tryMove(f.maze, key, Direction::Up);
        CHECK(back && back->after.keysMask == 1);
        auto again = StateTransition::tryMove(f.maze, back->after, Direction::Down);
        CHECK(again && again->after.keysMask == 1);
        CHECK(v.totalCost == 5);
    });
    check("key pickup sets inventory, unlocks matching door, invalid move preserves state", [] {
        auto f = mechanicsFixtures().front();
        SearchState state{{0, 0}, 0, 0};
        CHECK(!StateTransition::tryMove(f.maze, state, Direction::Up));
        CHECK(state.keysMask == 0);
        auto first = StateTransition::tryMove(f.maze, state, Direction::Right);
        CHECK(first && first->after.keysMask == 0u);
        CHECK(!StateTransition::tryMove(f.maze, first->after, Direction::Right));
        state = first->after;
        auto pickup = StateTransition::tryMove(f.maze, state, Direction::Down);
        CHECK(pickup && pickup->after.keysMask == 1u);
        state = pickup->after;
        auto back = StateTransition::tryMove(f.maze, state, Direction::Up);
        CHECK(back && back->after.keysMask == 1u);
        state = back->after;
        auto throughDoor = StateTransition::tryMove(f.maze, state, Direction::Right);
        CHECK(throughDoor);
        CHECK(throughDoor->after.keysMask == 1u);
        auto restarted = StateTransition::initialState(f.maze);
        CHECK(restarted.keysMask == 0u);
        auto restartStep = StateTransition::tryMove(f.maze, restarted, Direction::Right);
        CHECK(restartStep && restartStep->after.keysMask == 0u);
        CHECK(!StateTransition::tryMove(f.maze, restartStep->after, Direction::Right));
        auto restartKey = StateTransition::tryMove(f.maze, restartStep->after, Direction::Down);
        CHECK(restartKey && restartKey->after.keysMask == 1u);
    });
    check("key ID 0 sets bit 0 and represents one collected key", [] {
        auto f = mechanicsFixtures().front();
        SearchState state{{0, 0}, 0, 0};
        auto first = StateTransition::tryMove(f.maze, state, Direction::Right);
        auto pickup = StateTransition::tryMove(f.maze, first->after, Direction::Down);
        CHECK(pickup && pickup->after.keysMask == 1u);
        unsigned count = 0;
        for (std::uint32_t bits = pickup->after.keysMask; bits; bits >>= 1)
            count += bits & 1u;
        CHECK(count == 1u);
    });
    check("switch toggles only on entry; gate condition applies to entry", [] {
        auto f = mechanicsFixtures()[1];
        SearchState s{{0, 1}, 0, 0};
        auto first = StateTransition::tryMove(f.maze, s, Direction::Down);
        CHECK(first && first->after.switchesMask == 1);
        auto current = first->after;
        CHECK(StateTransition::neighbors(f.maze, current).size() == 1);
        CHECK(current.switchesMask == 1);
        auto back = StateTransition::tryMove(f.maze, current, Direction::Up);
        auto second = StateTransition::tryMove(f.maze, back->after, Direction::Down);
        CHECK(second && second->after.switchesMask == 0);
        CHECK(!StateTransition::tryMove(f.maze, s, Direction::Right));
        auto leave = StateTransition::tryMove(f.maze, SearchState{{0, 2}, 0, 0}, Direction::Right);
        CHECK(leave && leave->after.pos == f.maze.goal);
    });
    check("portal one operation, entry plus landing coordinates; A* zero h", [] {
        auto f = mechanicsFixtures()[2];
        std::vector<StepEvent> events;
        auto v =
            solve(f.maze, SolveAlgorithm::AStar, [&](const StepEvent& e) { events.push_back(e); });
        CHECK(v.steps == 2 && v.totalCost == 2 && v.coordinates.size() == 4);
        CHECK(v.moves[0].entered == Position{0, 1});
        CHECK(v.moves[0].after.pos == Position{0, 4});
        CHECK(v.moves[0].teleported);
        for (const auto& e : events) {
            if (e.kind == StepKind::DiscoverState || e.kind == StepKind::SetParent)
                CHECK(std::get<StatePayload>(e.payload).h == 0);
            if (e.kind == StepKind::HeapPush)
                CHECK(std::get<HeapPayload>(e.payload).state.h == 0);
        }
        auto bad = v;
        bad.coordinates.erase(bad.coordinates.begin() + 1);
        CHECK(!PathUtils::validate(f.maze, bad));
    });
    check("trap shortest steps differs from minimum cost; hint uses current state", [] {
        auto f = mechanicsFixtures()[4];
        auto bfs = solve(f.maze, SolveAlgorithm::BfsIterative);
        auto star = solve(f.maze, SolveAlgorithm::AStar);
        CHECK(bfs.steps == 3 && bfs.totalCost == 23);
        CHECK(star.steps == 5 && star.totalCost == 5);
        RunControl r;
        auto hint = SearchService::hint(f.maze, StateTransition::initialState(f.maze), r);
        CHECK(hint.status == SearchStatus::Success && hint.move->entered == Position{1, 0});
        auto key = mechanicsFixtures()[0];
        r = RunControl{};
        auto hk = SearchService::hint(key.maze, SearchState{{0, 1}, 1, 0}, r);
        CHECK(hk.move && hk.move->entered == Position{0, 2});
        r = RunControl{};
        auto goal = SearchService::hint(key.maze, SearchState{key.maze.goal, 1, 0}, r);
        CHECK(goal.status == SearchStatus::Success && !goal.move);
    });
    check("manual replay and real mechanism events", [] {
        auto f = mechanicsFixtures().back();
        std::array<int, 4> counts{};
        auto v = solve(f.maze, SolveAlgorithm::AStar, [&](const StepEvent& e) {
            if (e.kind == StepKind::CollectKey)
                ++counts[0];
            if (e.kind == StepKind::ToggleSwitch)
                ++counts[1];
            if (e.kind == StepKind::Teleport)
                ++counts[2];
            if (e.kind == StepKind::EnterTrap)
                ++counts[3];
        });
        auto player = StateTransition::initialState(f.maze);
        std::int64_t cost = 0;
        for (const auto& m : v.moves) {
            bool found = false;
            for (auto d : directions)
                if (auto actual = StateTransition::tryMove(f.maze, player, d);
                    actual && *actual == m) {
                    player = actual->after;
                    cost += actual->cost;
                    found = true;
                    break;
                }
            CHECK(found);
        }
        CHECK(player.pos == f.maze.goal && player.keysMask == 1 && player.switchesMask == 1);
        CHECK(cost == v.totalCost);
        for (auto n : counts)
            CHECK(n > 0);
    });
    check("malformed mechanisms and unchanged maze snapshot", [] {
        auto m = line(4);
        m.setSpecial({SpecialKind::Portal, {0, 1}, 0, 4});
        CHECK(solve(m, SolveAlgorithm::AStar).status == SearchStatus::InvalidInput);
        m = line(4);
        m.setSpecial({SpecialKind::Door, {0, 1}, 0, 4});
        CHECK(solve(m, SolveAlgorithm::BfsIterative).status == SearchStatus::InvalidInput);
        m = line(4);
        m.setSpecial({SpecialKind::Trap, {0, 1}, 0, 100});
        CHECK(solve(m, SolveAlgorithm::AStar).status == SearchStatus::InvalidInput);
        auto f = mechanicsFixtures()[0];
        auto before = f.maze.specials();
        solve(f.maze, SolveAlgorithm::BfsIterative);
        CHECK(f.maze.cell({1, 1}).special->kind == before.back().kind);
        CHECK(!StateTransition::tryMove(f.maze, {{0, 0}, 0, 0}, Direction::Up));
    });
    check("200 random cyclic/blocked mechanism maps against independent Dijkstra", [] {
        std::mt19937 rng(20261201);
        for (int test = 0; test < 200; ++test) {
            Maze m(4, 5);
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 5; ++c) {
                    if (c < 4 && rng() % 4)
                        m.openPassage({r, c}, {r, c + 1});
                    if (r < 3 && rng() % 4)
                        m.openPassage({r, c}, {r + 1, c});
                }
            std::vector<Position> positions;
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 5; ++c)
                    if (Position{r, c} != m.start && Position{r, c} != m.goal)
                        positions.push_back({r, c});
            std::shuffle(positions.begin(), positions.end(), rng);
            m.setSpecial({SpecialKind::Key, positions[0], 0, 4});
            m.setSpecial({SpecialKind::Door, positions[1], 0, 4});
            m.setSpecial({SpecialKind::Switch, positions[2], 0, 4});
            m.setSpecial({SpecialKind::Gate, positions[3], 0, 4});
            m.setSpecial({SpecialKind::Trap, positions[4], 0, 1 + static_cast<int>(rng() % 20)});
            if (test % 2) {
                m.setSpecial({SpecialKind::Portal, positions[5], 0, 4});
                m.setSpecial({SpecialKind::Portal, positions[6], 0, 4});
            }
            auto reference = dijkstra(m);
            auto v = solve(m, SolveAlgorithm::AStar);
            CHECK(v.status == (reference ? SearchStatus::Success : SearchStatus::NoPath));
            if (reference) {
                CHECK(v.totalCost == *reference);
                CHECK(PathUtils::validate(m, v));
            }
            auto a = solve(m, SolveAlgorithm::BfsIterative),
                 b = solve(m, SolveAlgorithm::BfsRecursive);
            CHECK(a.status == b.status);
            if (a.status == SearchStatus::Success)
                CHECK(a.steps == b.steps);
        }
    });
}
int main(int argc, char** argv) {
    return runMain(argc, argv, suite);
}
