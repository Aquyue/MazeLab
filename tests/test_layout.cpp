#include "TestSupport.h"
#include "app/MazeWorkflow.h"
#include "generation/SpecialLayout.h"
#include "common/MazeIO.h"
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <thread>
using namespace mazelab;
using namespace mazelab::test;
namespace {
MechanicsConfig mechanics() {
    MechanicsConfig c;
    c.enabled = true;
    return c;
}
Maze comb(int columns = 35) {
    Maze m(3, columns);
    m.start = {1, 0};
    m.goal = {1, columns - 1};
    for (int c = 0; c < columns; ++c) {
        if (c + 1 < columns)
            m.openPassage({1, c}, {1, c + 1});
        m.openPassage({1, c}, {0, c});
        m.openPassage({1, c}, {2, c});
    }
    CHECK(m.validateBase());
    return m;
}
std::vector<std::uint8_t> walls(const Maze& m) {
    std::vector<std::uint8_t> out;
    for (int r = 0; r < m.rows(); ++r)
        for (int c = 0; c < m.cols(); ++c)
            out.push_back(m.cell({r, c}).walls);
    return out;
}
bool barrier(const SpecialElement& e) {
    return e.kind == SpecialKind::Door || e.kind == SpecialKind::Gate;
}
// Independent wall-only flood fill, used to audit every component, including
// extra branches attached directly to a removed degree-3/4 gate cell.
std::map<Position, int> regions(const Maze& m) {
    std::map<Position, int> result;
    int number = 0;
    for (int r = 0; r < m.rows(); ++r)
        for (int c = 0; c < m.cols(); ++c) {
            Position p{r, c};
            if (result.count(p) || (m.cell(p).special && barrier(*m.cell(p).special)))
                continue;
            std::queue<Position> q;
            q.push(p);
            result[p] = number;
            while (!q.empty()) {
                auto v = q.front();
                q.pop();
                for (auto n : m.openNeighbors(v))
                    if (!result.count(n) && !(m.cell(n).special && barrier(*m.cell(n).special))) {
                        result[n] = number;
                        q.push(n);
                    }
            }
            ++number;
        }
    return result;
}
Maze isolatedGate(Maze m, Position target) {
    // Relax all other barriers while retaining real portals and all pairs.
    for (const auto& e : m.specials())
        if (barrier(e) && e.at != target)
            m.removeSpecial(e.at);
    for (auto d : directions) {
        auto n = adjacent(target, d);
        if (!m.contains(n))
            continue;
        m.setWalls(n,
                   static_cast<std::uint8_t>(m.cell(n).walls | static_cast<unsigned>(opposite(d))));
    }
    m.setWalls(target, 15);
    CHECK(m.validateStructure());
    return m;
}
SearchResult checkedSolve(const Maze& m, SolveAlgorithm algorithm = SolveAlgorithm::BfsIterative) {
    RunControl run;
    run.limits.timeoutMs = 15000;
    SolveConfig c;
    c.algorithm = algorithm;
    auto result = SearchService::solve(m, c, run);
    CHECK(result.status == SearchStatus::Success);
    CHECK(PathUtils::validate(m, result));
    return result;
}
void audit(const Maze& base, const Maze& placed, const MechanicsConfig& config,
           bool counterfactual = true) {
    CHECK(walls(base) == walls(placed));
    CHECK(base.start == placed.start && base.goal == placed.goal);
    CHECK(placed.validateBase());
    CHECK(SpecialLayout::validateLayout(placed, config));
    CHECK(SpecialLayout::validateProgression(placed));
    const auto partition = regions(placed);
    std::map<int, int> portalRegion;
    std::set<int> trapRegions;
    for (const auto& e : placed.specials()) {
        CHECK(e.at != placed.start && e.at != placed.goal);
        if (e.kind == SpecialKind::Portal) {
            if (portalRegion.count(e.id))
                CHECK(portalRegion[e.id] == partition.at(e.at));
            else
                portalRegion[e.id] = partition.at(e.at);
        }
        if (e.kind == SpecialKind::Trap)
            trapRegions.insert(partition.at(e.at));
        if (barrier(e) && counterfactual) {
            auto blocked = isolatedGate(placed, e.at);
            RunControl run;
            run.limits.timeoutMs = 15000;
            const auto result = SearchService::solve(blocked, {}, run);
            CHECK(result.status == SearchStatus::NoPath);
        }
    }
    const auto solution = checkedSolve(placed);
    if (config.keyDoorPairs && config.switchGatePairs) {
        auto firstEntry = [&](SpecialKind kind, int id) {
            Position at{-1, -1};
            for (auto e : placed.specials())
                if (e.kind == kind && e.id == id)
                    at = e.at;
            for (std::size_t i = 0; i < solution.moves.size(); ++i)
                if (solution.moves[i].entered == at)
                    return i;
            return solution.moves.size();
        };
        const auto key = firstEntry(SpecialKind::Key, 0), door = firstEntry(SpecialKind::Door, 0),
                   toggle = firstEntry(SpecialKind::Switch, 0),
                   gate = firstEntry(SpecialKind::Gate, 0);
        CHECK(key < door && door < toggle && toggle < gate && gate < solution.moves.size());
        bool keyReturn = false, switchReturn = false;
        std::map<Position, std::vector<SearchState>> history;
        for (const auto& state : solution.statePath) {
            for (const auto& before : history[state.pos]) {
                keyReturn |= before.keysMask != state.keysMask;
                switchReturn |= before.switchesMask != state.switchesMask;
            }
            history[state.pos].push_back(state);
        }
        CHECK(keyReturn && switchReturn);
    }
}
WorkflowConfig requested(int size, GenerateAlgorithm algorithm, std::uint32_t seed,
                         Difficulty difficulty = Difficulty::Custom) {
    WorkflowConfig c;
    c.generation = GenerationService::difficultyPreset(difficulty, seed);
    c.generation.rows = c.generation.cols = size;
    c.generation.algorithm = algorithm;
    c.mechanics = mechanics();
    return c;
}
std::filesystem::path reportDirectory() {
    auto p = std::filesystem::u8path(MAZELAB_LAYOUT_CAPTURE_DIR);
    std::filesystem::create_directories(p);
    return p;
}
void saveExample(const WorkflowConfig& config, const WorkflowResult& result) {
    const auto directory = reportDirectory();
    const auto name = std::string(toString(config.generation.algorithm)) + "_10_Custom_seed42";
    CHECK(MazeIO::save(*result.maze, directory / (name + ".maze.json")));
    std::ofstream out(directory / (name + ".txt"));
    out << "Algorithm: " << toString(config.generation.algorithm)
        << "\nDimensions: 10 x 10\nDifficulty: Custom\nInput seed: 42\nMap seed: "
        << result.maze->seed << "\nLayout seed: " << *result.layoutSeed
        << "\nLayout attempts: " << result.layoutAttempts << "\n";
    const auto path = checkedSolve(*result.maze);
    out << "Solution steps: " << path.steps << "\nTotal cost: " << path.totalCost
        << "\nMechanism entry order:\n";
    for (std::size_t i = 0; i < path.moves.size(); ++i) {
        const auto& item = result.maze->cell(path.moves[i].entered).special;
        if (!item)
            continue;
        const char* kind = item->kind == SpecialKind::Key      ? "Key"
                           : item->kind == SpecialKind::Door   ? "Door"
                           : item->kind == SpecialKind::Switch ? "Switch"
                           : item->kind == SpecialKind::Gate   ? "Gate"
                           : item->kind == SpecialKind::Portal ? "Portal"
                                                               : "Trap";
        out << "Move " << i + 1 << ": " << kind << " " << item->id + 1 << " at (" << item->at.row
            << ", " << item->at.col << ")\n";
    }
}
} // namespace
int main(int argc, char** argv) {
    return runMain(argc, argv, [] {
        check(
            "staged controls remain mandatory with portals, and all five solvers replay them", [] {
                for (auto algorithm : {GenerateAlgorithm::Kruskal, GenerateAlgorithm::Prim}) {
                    const auto c = requested(10, algorithm, 42);
                    RunControl run;
                    auto result = MazeWorkflow::generate(c, run);
                    CHECK(result.status == GenerationStatus::Success && result.maze);
                    audit(*result.base.maze, *result.maze, c.mechanics);
                    CHECK(result.layoutSeed ==
                          result.base.actualConfig.seed +
                              static_cast<std::uint32_t>(result.layoutAttempts - 1) * 0x85EBCA6Bu);
                    for (auto solver : algorithms)
                        checkedSolve(*result.maze, solver);
                    const auto text = MazeIO::serialize(*result.maze);
                    const auto roundtrip = MazeIO::parse(text);
                    CHECK(roundtrip && roundtrip.maze);
                    CHECK(MazeIO::serialize(*roundtrip.maze) == text);
                    saveExample(c, result);
                }
            });
        check("multiple pairs and degree-four barrier components are supported without changing "
              "walls",
              [] {
                  const auto base = comb();
                  auto c = mechanics();
                  c.keyDoorPairs = 4;
                  c.switchGatePairs = 4;
                  c.portalPairs = 4;
                  c.traps = 6;
                  auto result = SpecialLayout::place(base, c, 12345);
                  CHECK(result && result.maze);
                  audit(base, *result.maze, c);
                  const auto partition = regions(*result.maze);
                  std::set<int> traps;
                  for (auto e : result.maze->specials())
                      if (e.kind == SpecialKind::Trap)
                          traps.insert(partition.at(e.at));
                  CHECK(traps.size() >= 2);
              });
        check("same input reproduces while feasible layout seeds vary actual controls and barriers",
              [] {
                  const auto base = comb(20);
                  const auto c = mechanics();
                  std::set<std::string> layouts, controlsFound;
                  for (std::uint32_t seed = 0; seed < 24; ++seed) {
                      auto a = SpecialLayout::place(base, c, seed),
                           b = SpecialLayout::place(base, c, seed);
                      CHECK(a && b && a.maze && b.maze);
                      CHECK(MazeIO::serialize(*a.maze) == MazeIO::serialize(*b.maze));
                      layouts.insert(MazeIO::serialize(*a.maze));
                      std::string coordinates;
                      for (auto e : a.maze->specials())
                          if (barrier(e) || e.kind == SpecialKind::Key ||
                              e.kind == SpecialKind::Switch)
                              coordinates += std::to_string(static_cast<int>(e.kind)) + ":" +
                                             std::to_string(e.at.row) + "," +
                                             std::to_string(e.at.col) + ";";
                      controlsFound.insert(coordinates);
                  }
                  CHECK(layouts.size() > 1 && controlsFound.size() > 1);
              });
        check("quality checks detect a cross-region portal bypass and a key behind its own door",
              [] {
                  const auto base = comb(20);
                  auto result = SpecialLayout::place(base, mechanics(), 123);
                  CHECK(result && result.maze);
                  auto invalid = *result.maze;
                  auto partition = regions(invalid);
                  for (auto e : invalid.specials())
                      if (e.kind == SpecialKind::Portal)
                          invalid.removeSpecial(e.at);
                  auto freeIn = [&](int region) {
                      for (int r = 0; r < invalid.rows(); ++r)
                          for (int c = 0; c < invalid.cols(); ++c) {
                              Position p{r, c};
                              if (p != invalid.start && p != invalid.goal && partition.count(p) &&
                                  partition.at(p) == region && !invalid.cell(p).special)
                                  return p;
                          }
                      throw std::runtime_error("missing test portal cell");
                  };
                  const auto a = freeIn(partition.at(invalid.start)),
                             b = freeIn(partition.at(invalid.goal));
                  invalid.setSpecial({SpecialKind::Portal, a, 0});
                  invalid.setSpecial({SpecialKind::Portal, b, 0});
                  CHECK(invalid.validateStructure());
                  CHECK(!SpecialLayout::validateProgression(invalid));
                  for (auto e : invalid.specials())
                      if (barrier(e)) {
                          auto blocked = isolatedGate(invalid, e.at);
                          RunControl run;
                          CHECK(SearchService::solve(blocked, {}, run).status ==
                                SearchStatus::Success);
                      }
                  invalid = *result.maze;
                  partition = regions(invalid);
                  Position key{-1, -1};
                  for (auto e : invalid.specials())
                      if (e.kind == SpecialKind::Key)
                          key = e.at;
                  invalid.removeSpecial(key);
                  const auto behind = freeIn(partition.at(invalid.goal));
                  invalid.setSpecial({SpecialKind::Key, behind, 0});
                  CHECK(invalid.validateStructure());
                  CHECK(!SpecialLayout::validateProgression(invalid));
                  RunControl run;
                  CHECK(SearchService::solve(invalid, {}, run).status == SearchStatus::NoPath);
              });
        check("zero types, portal-only, no mechanisms and impossible linear/small layouts keep "
              "honest statuses",
              [] {
                  auto zero = mechanics();
                  zero.keyDoorPairs = zero.switchGatePairs = zero.portalPairs = zero.traps = 0;
                  const auto base = comb(10);
                  auto empty = SpecialLayout::place(base, zero, 1);
                  CHECK(empty && empty.maze && empty.maze->specials().empty());
                  auto portal = zero;
                  portal.portalPairs = 1;
                  auto alone = SpecialLayout::place(line(4), portal, 1);
                  CHECK(alone && alone.maze);
                  checkedSolve(*alone.maze);
                  auto invalid = mechanics();
                  invalid.keyDoorPairs = 5;
                  CHECK(SpecialLayout::place(base, invalid, 1).status ==
                        GenerationStatus::InvalidInput);
                  invalid = mechanics();
                  invalid.traps = -1;
                  CHECK(SpecialLayout::place(base, invalid, 1).status ==
                        GenerationStatus::InvalidInput);
                  CHECK(SpecialLayout::place(line(3), mechanics(), 1).status ==
                        GenerationStatus::InvalidInput);
                  CHECK(SpecialLayout::place(line(30), mechanics(), 1).status ==
                        GenerationStatus::LayoutUnsolvable);
                  Maze vertical(30, 1);
                  for (int r = 0; r < 29; ++r)
                      vertical.openPassage({r, 0}, {r + 1, 0});
                  CHECK(SpecialLayout::place(vertical, mechanics(), 1).status ==
                        GenerationStatus::LayoutUnsolvable);
                  auto same = base;
                  same.goal = same.start;
                  CHECK(SpecialLayout::place(same, mechanics(), 1).status ==
                        GenerationStatus::LayoutUnsolvable);
                  WorkflowConfig c;
                  c.generation.rows = 1;
                  c.generation.cols = 30;
                  c.generation.difficulty = Difficulty::Custom;
                  c.mechanics = mechanics();
                  RunControl run;
                  const auto failed = MazeWorkflow::generate(c, run);
                  CHECK(failed.status == GenerationStatus::LayoutUnsolvable && !failed.maze &&
                        failed.layoutAttempts == 20 && !failed.validationStatus);
                  CHECK(failed.message.find("construction failures: 20") != std::string::npos);
                  CHECK(failed.message.find("verified NoPath: 0") != std::string::npos);
                  c.mechanics.enabled = false;
                  run = RunControl{};
                  CHECK(MazeWorkflow::generate(c, run).status == GenerationStatus::Success);
                  auto legacy = MazeIO::load(std::filesystem::path(MAZELAB_SOURCE_DIR) /
                                             "data/demo_mechanics.maze.json");
                  CHECK(legacy && legacy.maze);
                  checkedSolve(*legacy.maze);
              });
        check(
            "shared cancellation and timeout budgets reach layout and full-state verification", [] {
                const auto base = comb();
                auto c = mechanics();
                RunControl run;
                run.cancel();
                CHECK(SpecialLayout::place(base, c, 1, &run).status == GenerationStatus::Cancelled);
                run = RunControl{};
                run.limits.timeoutMs = 0;
                CHECK(SpecialLayout::place(base, c, 1, &run).status ==
                      GenerationStatus::ResourceLimit);
                CHECK(SpecialLayout::validateProgression(base, &run).status ==
                      GenerationStatus::ResourceLimit);
                for (bool timeout : {false, true}) {
                    auto config = requested(10, GenerateAlgorithm::Kruskal, 42);
                    run = RunControl{};
                    auto result = MazeWorkflow::generate(config, run, [&](const StepEvent& e) {
                        if (e.kind == StepKind::RunFinished) {
                            if (timeout)
                                run.limits.timeoutMs = 0;
                            else
                                run.cancel();
                        }
                    });
                    CHECK(result.status == (timeout ? GenerationStatus::ResourceLimit
                                                    : GenerationStatus::Cancelled));
                    CHECK(!result.maze && result.layoutAttempts == 0 && !result.validationStatus);
                }
                auto config = requested(10, GenerateAlgorithm::Kruskal, 42);
                run = RunControl{};
                const auto limited = MazeWorkflow::generate(config, run, [&](const StepEvent& e) {
                    if (e.kind == StepKind::RunFinished)
                        run.limits.maxExpandedStates = 0;
                });
                CHECK(limited.status == GenerationStatus::ResourceLimit && !limited.maze &&
                      limited.validationStatus == SearchStatus::ResourceLimit &&
                      limited.layoutAttempts == 1);
            });
        check("batch audit across generators, sizes, presets and seeds records every failure", [] {
            std::ofstream csv(reportDirectory() / "batch.csv");
            csv << "algorithm,size,difficulty,input_seed,status,layout_attempts,layout_seed,steps,"
                   "cost,reason\n";
            std::size_t count = 0, success = 0, layoutFailure = 0, resourceFailure = 0;
            for (auto algorithm : {GenerateAlgorithm::Kruskal, GenerateAlgorithm::Prim}) {
                for (int size : {10, 20, 30, 60})
                    for (std::uint32_t seed = 0; seed < 8; ++seed) {
                        auto c = requested(size, algorithm, seed);
                        RunControl run;
                        const auto result = MazeWorkflow::generate(c, run);
                        ++count;
                        csv << toString(algorithm) << ',' << size << ",Custom," << seed << ','
                            << toString(result.status) << ',' << result.layoutAttempts << ',';
                        if (result.layoutSeed)
                            csv << *result.layoutSeed;
                        csv << ',';
                        if (result.status == GenerationStatus::Success) {
                            ++success;
                            CHECK(result.maze);
                            audit(*result.base.maze, *result.maze, c.mechanics);
                            const auto path = checkedSolve(*result.maze, SolveAlgorithm::AStar);
                            csv << path.steps << ',' << path.totalCost << ',';
                        } else {
                            CHECK(!result.maze);
                            if (result.status == GenerationStatus::LayoutUnsolvable)
                                ++layoutFailure;
                            else if (result.status == GenerationStatus::ResourceLimit)
                                ++resourceFailure;
                            else
                                CHECK(false);
                            csv << ",,\"" << result.message << '"';
                        }
                        csv << '\n';
                    }
                for (auto difficulty : {Difficulty::Easy, Difficulty::Normal, Difficulty::Hard}) {
                    auto c = requested(difficulty == Difficulty::Easy   ? 10
                                       : difficulty == Difficulty::Hard ? 30
                                                                        : 20,
                                       algorithm, 42, difficulty);
                    RunControl run;
                    auto result = MazeWorkflow::generate(c, run);
                    ++count;
                    CHECK(result.status == GenerationStatus::Success && result.maze);
                    ++success;
                    audit(*result.base.maze, *result.maze, c.mechanics);
                    csv << toString(algorithm) << ',' << c.generation.rows << ','
                        << static_cast<int>(difficulty) << ",42,Success," << result.layoutAttempts
                        << ',' << *result.layoutSeed << ",,,\n";
                }
            }
            std::cout << "LAYOUT BATCH total=" << count << " success=" << success
                      << " construction_failure=" << layoutFailure
                      << " resource_failure=" << resourceFailure << '\n';
            CHECK(success >= count * 9 / 10);
        });
    });
}
