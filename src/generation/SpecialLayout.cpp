#include "generation/SpecialLayout.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <exception>
#include <queue>
#include <random>
#include <tuple>
#include <vector>
namespace mazelab {
namespace {
struct Interrupted {
    GenerationStatus status;
    const char* message;
};
void poll(RunControl* control) {
    if (!control)
        return;
    if (control->cancelled())
        throw Interrupted{GenerationStatus::Cancelled, "Layout cancelled."};
    if (control->timedOut())
        throw Interrupted{GenerationStatus::ResourceLimit, "Layout exceeded the task time budget."};
}
struct Random {
    std::mt19937 engine;
    explicit Random(std::uint32_t seed) : engine(seed) {}
    std::size_t pick(std::size_t n) {
        // Stable mapping on all standard-library implementations; no global RNG.
        const auto bound = static_cast<std::uint32_t>(n);
        const auto threshold = static_cast<std::uint32_t>((std::uint64_t{1} << 32) % bound);
        std::uint32_t value;
        do {
            value = engine();
        } while (value < threshold);
        return value % bound;
    }

};
struct Graph {
    const Maze& maze;
    RunControl* control;
    int count;
    std::vector<std::vector<int>> edges;
    std::vector<int> path, pathIndex, owner, branchParent, branchDepth;
    Graph(const Maze& m, RunControl* c)
        : maze(m), control(c), count(m.slotCount()), edges(count), pathIndex(count, -1),
          owner(count, -1), branchParent(count, -1), branchDepth(count, 0) {
        for (int i = 0; i < count; ++i) {
            poll(control);
            for (auto n : m.openNeighbors(position(i)))
                edges[i].push_back(index(n));
        }
        std::vector<int> parent(count, -1);
        std::queue<int> queue;
        const int start = index(m.start), goal = index(m.goal);
        parent[start] = start;
        queue.push(start);
        while (!queue.empty()) {
            poll(control);
            const int v = queue.front();
            queue.pop();
            for (int n : edges[v])
                if (parent[n] < 0) {
                    parent[n] = v;
                    queue.push(n);
                }
        }
        if (parent[goal] < 0)
            return;
        for (int v = goal;; v = parent[v]) {
            path.push_back(v);
            if (v == start)
                break;
        }
        std::reverse(path.begin(), path.end());
        for (int i = 0; i < static_cast<int>(path.size()); ++i) {
            pathIndex[path[i]] = i;
            owner[path[i]] = i;
            queue.push(path[i]);
        }
        while (!queue.empty()) {
            poll(control);
            const int v = queue.front();
            queue.pop();
            for (int n : edges[v])
                if (owner[n] < 0) {
                    owner[n] = owner[v];
                    branchParent[n] = v;
                    branchDepth[n] = branchDepth[v] + 1;
                    queue.push(n);
                }
        }
    }
    int index(Position p) const {
        return maze.index(p);
    }
    Position position(int i) const {
        return maze.position(i);
    }
    std::vector<int> components(const std::vector<bool>& blocked) const {
        std::vector<int> labels(count, -1);
        int component = 0;
        for (int i = 0; i < count; ++i)
            if (maze.contains(position(i)) && !blocked[i] && labels[i] < 0) {
                std::queue<int> queue;
                queue.push(i);
                labels[i] = component;
                while (!queue.empty()) {
                    poll(control);
                    int v = queue.front();
                    queue.pop();
                    for (int n : edges[v])
                        if (!blocked[n] && labels[n] < 0) {
                            labels[n] = component;
                            queue.push(n);
                        }
                }
                ++component;
            }
        return labels;
    }
    std::vector<bool> reachable(const Maze& view, const std::vector<bool>& blocked) const {
        std::vector<bool> seen(count, false);
        const int start = index(view.start);
        if (blocked[start])
            return seen;
        std::queue<int> queue;
        queue.push(start);
        seen[start] = true;
        while (!queue.empty()) {
            poll(control);
            const int v = queue.front();
            queue.pop();
            for (int entered : edges[v]) {
                if (blocked[entered])
                    continue;
                int after = entered;
                const auto& special = view.cell(position(entered)).special;
                if (special && special->kind == SpecialKind::Portal) {
                    const auto partner = view.portalPartner(position(entered), special->id);
                    if (!partner)
                        continue;
                    after = index(*partner);
                }
                // Other controls are relaxed/open. Actual portal entry/landing
                // semantics are retained, so this is a superset of legal moves.
                if (!blocked[after] && !seen[after]) {
                    seen[after] = true;
                    queue.push(after);
                }
            }
        }
        return seen;
    }
    std::vector<int> distances(int origin, const std::vector<bool>& blocked) const {
        std::vector<int> distance(count, -1);
        std::queue<int> queue;
        queue.push(origin);
        distance[origin] = 0;
        while (!queue.empty()) {
            poll(control);
            int v = queue.front();
            queue.pop();
            for (int n : edges[v])
                if (!blocked[n] && distance[n] < 0) {
                    distance[n] = distance[v] + 1;
                    queue.push(n);
                }
        }
        return distance;
    }
};
// Score only same-floor neighbors for visual spacing. Floor occupancy has its own penalty.
class LayoutSpacing {
    struct Nearby {
        int nearest;
        bool crowded = false;
    };

  public:
    explicit LayoutSpacing(const Maze& base)
        : base(base), occupied(base.slotCount(), false), target(std::clamp(std::min(base.rows(), base.cols()) / 5, 1, 6)) {}

    int score(Position p) const {
        const auto near = nearby(p);
        int endpointDistance = target;
        for (auto endpoint : {base.start, base.goal})
            if (endpoint.floor == p.floor)
                endpointDistance = std::min(endpointDistance, planarDistance(p, endpoint));
        return 35 * std::min(near.nearest, target) / target + 15 * endpointDistance / target
               - 40 * std::max(0, target - near.nearest) - 100 * near.crowded
               - (base.floors() > 1 ? 24 * floors[p.floor] : 0);
    }

    void add(Position p) {
        const auto near = nearby(p);
        crowded += near.crowded;
        adjacent += near.nearest == 1;
        shortfall += std::max(0, target - near.nearest);
        floorPairs += floors[p.floor]++;
        positions.push_back(p);
        occupied[base.index(p)] = true;
    }

    auto rank() const {
        return std::make_tuple(crowded, adjacent, floorPairs, shortfall);
    }

  private:
    static int planarDistance(Position a, Position b) {
        return std::abs(a.row - b.row) + std::abs(a.col - b.col);
    }

    Nearby nearby(Position p) const {
        Nearby result{std::max(2, target)};
        // At most 48 other cells fit inside the surrounding 7x7 square.
        std::array<Position, 48> neighbors{};
        std::size_t count = 0;
        auto visit = [&](Position q) {
            if (q.floor != p.floor || q == p)
                return;
            result.nearest = std::min(result.nearest, planarDistance(p, q));
            if (std::abs(p.row - q.row) >= 4 || std::abs(p.col - q.col) >= 4)
                return;
            for (std::size_t i = 0; i < count && !result.crowded; ++i) {
                const auto r = neighbors[i];
                result.crowded = std::max({p.row, q.row, r.row}) - std::min({p.row, q.row, r.row}) < 4
                              && std::max({p.col, q.col, r.col}) - std::min({p.col, q.col, r.col}) < 4;
            }
            neighbors[count++] = q;
        };
        if (positions.size() <= 32) {
            for (auto q : positions)
                visit(q);
        } else {
            const int radius = std::max(3, target - 1);
            for (int row = std::max(0, p.row - radius);
                 row <= std::min(base.rows() - 1, p.row + radius); ++row)
                for (int col = std::max(0, p.col - radius);
                     col <= std::min(base.cols() - 1, p.col + radius); ++col) {
                    const Position q{row, col, p.floor};
                    if (occupied[base.index(q)])
                        visit(q);
                }
        }
        return result;
    }

    const Maze& base;
    std::vector<bool> occupied;
    int target;
    std::vector<Position> positions;
    std::array<int, 4> floors{};
    int crowded = 0, adjacent = 0, floorPairs = 0, shortfall = 0;
};

template <class Score>
int choosePosition(const std::vector<int>& candidates, Random& random, Score score,
                   std::size_t sampleLimit = 0) {
    const auto count = sampleLimit == 0 ? candidates.size()
                                        : std::min(sampleLimit, candidates.size());
    const auto offset = random.pick(candidates.size());
    int selected = -1, best = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto index = count == candidates.size()
                               ? (i + offset) % candidates.size()
                               : random.pick(candidates.size());
        const int candidate = candidates[index];
        const int value = score(candidate) + static_cast<int>(random.pick(31));
        if (selected < 0 || value > best) {
            selected = candidate;
            best = value;
        }
    }
    return selected;
}

bool validCounts(const MechanicsConfig& c, int available, std::string& error) {
    if (c.keyDoorPairs < 0 || c.switchGatePairs < 0 || c.portalPairs < 0 || c.traps < 0) {
        error = "Mechanism counts must not be negative.";
        return false;
    }
    if (c.keyDoorPairs > 4 || c.switchGatePairs > 4 || c.portalPairs > 4) {
        error = "Each paired mechanism supports at most four pairs (IDs 0..3).";
        return false;
    }
    if (c.trapPenalty < 1 || c.trapPenalty > 99) {
        error = "Trap penalty must be in 1..99.";
        return false;
    }
    const long long required = 2LL * (c.keyDoorPairs + c.switchGatePairs + c.portalPairs) + c.traps;
    if (required > available) {
        error = "Not enough non-endpoint cells for the requested mechanism counts.";
        return false;
    }
    return true;
}
struct Control {
    SpecialKind barrier, trigger;
    int id;
};
std::vector<Control> controls(const MechanicsConfig& c) {
    std::vector<Control> result;
    for (int i = 0; i < c.keyDoorPairs; ++i)
        result.push_back({SpecialKind::Door, SpecialKind::Key, i});
    for (int i = 0; i < c.switchGatePairs; ++i)
        result.push_back({SpecialKind::Gate, SpecialKind::Switch, i});
    return result;
}
std::vector<int> chooseBarriers(const Graph& g, int stages, Random& random,
                                LayoutSpacing& spacing) {
    const int length = static_cast<int>(g.path.size()) - 1;
    if (length < 1)
        return {};
    std::vector<bool> hasBranch(length + 1, false);
    for (int i = 0; i < g.count; ++i)
        if (g.pathIndex[i] < 0 && g.owner[i] >= 0 && g.edges[i].size() == 1 &&
            g.maze.acceptsSpecial(g.position(i)))
            hasBranch[g.owner[i]] = true;
    std::vector<int> nextBranch(length + 1, -1);
    int next = -1;
    for (int previous = length - 1; previous >= -1; --previous) {
        if (previous + 1 < length && hasBranch[previous + 1])
            next = previous + 1;
        nextBranch[previous + 1] = next;
    }
    // DP over the ordered main path: each stage needs an off-path trigger
    // strictly between the previous and next barriers. O(stages * path length).
    std::vector<std::vector<bool>> possible(stages + 1, std::vector<bool>(length + 1, false));
    std::fill(possible[0].begin(), possible[0].end(), true);
    for (int remaining = 1; remaining <= stages; ++remaining) {
        std::vector<bool> suffix(length + 1, false);
        for (int b = length - 1; b >= 0; --b)
            suffix[b] = suffix[b + 1] ||
                        (g.maze.acceptsSpecial(g.position(g.path[b])) &&
                         possible[remaining - 1][b + 1]);
        for (int p = -1; p < length; ++p) {
            poll(g.control);
            const int trigger = nextBranch[p + 1];
            const int first = std::max(p + 2, trigger + 1);
            possible[remaining][p + 1] = trigger >= 0 && first < length && suffix[first];
        }
    }
    if (!possible[stages][0])
        return {};
    std::vector<int> selected;
    int previous = -1;
    for (int remaining = stages; remaining > 0; --remaining) {
        std::vector<int> candidates;
        const int first = std::max(previous + 2, nextBranch[previous + 1] + 1);
        for (int b = first; b < length; ++b)
            if (g.maze.acceptsSpecial(g.position(g.path[b])) &&
                possible[remaining - 1][b + 1]) {
                candidates.push_back(b);
            }
        const int stage = stages - remaining;
        // Spaced progress targets are preferences. The DP retains all legal cuts.
        const int target = length * (stage + 1) / (stages + 1);
        const int chosen = choosePosition(candidates, random, [&](int cut) {
            const auto vertex = g.path[cut];
            return spacing.score(g.position(vertex))
                   - 135 * std::abs(cut - target) / length
                   + (g.edges[vertex].size() == 2 ? 12 : 0);
        });
        spacing.add(g.position(g.path[chosen]));
        selected.push_back(chosen);
        previous = chosen;
    }
    return selected;
}
ProgressionValidation progression(const Maze& maze, RunControl* control) {
    poll(control);
    const auto structure = maze.validateStructure();
    if (!structure)
        return {GenerationStatus::InvalidInput, structure.message};
    Graph g(maze, control);
    if (g.path.empty())
        return {GenerationStatus::LayoutUnsolvable, "The base start and goal are disconnected."};
    std::vector<SpecialElement> barriers;
    for (const auto& e : maze.specials())
        if (e.kind == SpecialKind::Door || e.kind == SpecialKind::Gate)
            barriers.push_back(e);
    if (!barriers.empty() && !maze.validateBase())
        return {GenerationStatus::LayoutUnsolvable,
                "Mandatory staged controls require a perfect base wall graph."};
    std::sort(barriers.begin(), barriers.end(), [&](const auto& a, const auto& b) {
        return g.pathIndex[g.index(a.at)] < g.pathIndex[g.index(b.at)];
    });
    std::vector<bool> blocked(g.count, false);
    for (const auto& e : barriers) {
        if (g.pathIndex[g.index(e.at)] < 1)
            return {GenerationStatus::LayoutUnsolvable,
                    "A critical barrier is outside the main path."};
        blocked[g.index(e.at)] = true;
    }
    const auto labels = g.components(blocked);
    int previous = -1;
    std::pair<int, int> last{-1, -1};
    for (std::size_t stage = 0; stage < barriers.size(); ++stage) {
        poll(control);
        const auto& barrier = barriers[stage];
        const int cut = g.pathIndex[g.index(barrier.at)];
        const auto order = std::make_pair(barrier.kind == SpecialKind::Door ? 0 : 1, barrier.id);
        if (order <= last || cut <= previous + 1)
            return {GenerationStatus::LayoutUnsolvable,
                    "Critical barriers do not form an ordered, separated progression."};
        last = order;
        const auto triggerKind =
            barrier.kind == SpecialKind::Door ? SpecialKind::Key : SpecialKind::Switch;
        std::vector<int> triggers;
        for (const auto& e : maze.specials())
            if (e.kind == triggerKind && e.id == barrier.id)
                triggers.push_back(g.index(e.at));
        if (triggers.size() != 1)
            return {GenerationStatus::LayoutUnsolvable,
                    "Each staged barrier needs exactly one matching trigger."};
        const int trigger = triggers.front(), region = labels[g.path[previous + 1]];
        if (labels[trigger] != region || g.pathIndex[trigger] >= 0 || g.edges[trigger].size() != 1)
            return {GenerationStatus::LayoutUnsolvable,
                    "A trigger must be on a reachable side-branch end before its barrier."};
        for (int v = trigger; g.pathIndex[v] < 0; v = g.branchParent[v]) {
            const auto& e = maze.cell(g.position(v)).special;
            if (e && e->kind == SpecialKind::Portal)
                return {GenerationStatus::LayoutUnsolvable,
                        "A portal intercepts a required trigger detour."};
        }
        std::vector<bool> future(g.count, false);
        for (std::size_t j = stage; j < barriers.size(); ++j)
            future[g.index(barriers[j].at)] = true;
        if (!g.reachable(maze, future)[trigger])
            return {GenerationStatus::LayoutUnsolvable,
                    "A trigger is unreachable before its barrier."};
        std::vector<bool> onlyThis(g.count, false);
        onlyThis[g.index(barrier.at)] = true;
        if (g.reachable(maze, onlyThis)[g.index(maze.goal)])
            return {GenerationStatus::LayoutUnsolvable,
                    "A critical barrier can be bypassed, including through portals."};
        previous = cut;
    }
    for (const auto& e : maze.specials())
        if (e.kind == SpecialKind::Portal) {
            const auto other = maze.portalPartner(e.at, e.id);
            if (!other || labels[g.index(e.at)] != labels[g.index(*other)])
                return {GenerationStatus::LayoutUnsolvable,
                        "Portal endpoints cross a critical-barrier region boundary."};
        }
    return {GenerationStatus::Success, {}};
}
} // namespace
LayoutResult SpecialLayout::place(const Maze& base, const MechanicsConfig& c, std::uint32_t seed,
                                  RunControl* control, const SolverValidation& validate) {
    try {
        poll(control);
        const auto structure = base.validateStructure();
        if (!structure)
            return {GenerationStatus::InvalidInput, std::nullopt, structure.message};
        if (!c.enabled)
            return {GenerationStatus::Success, base, {}};
        std::string error;
        int available = 0;
        for (int i = 0; i < base.slotCount(); ++i)
            available += base.acceptsSpecial(base.position(i));
        if (!validCounts(c, available, error))
            return {GenerationStatus::InvalidInput, std::nullopt, error};
        if (!base.specials().empty())
            return {GenerationStatus::InvalidInput, std::nullopt,
                    "Layout requires a base without existing special elements."};
        if (c.empty()) {
            if (validate) {
                const auto checked = validate(base);
                if (!checked)
                    return {checked.status, std::nullopt, checked.message};
            }
            return {GenerationStatus::Success, base, {}};
        }
        const auto tasks = controls(c);
        if (!tasks.empty() && !base.validateBase())
            return {GenerationStatus::LayoutUnsolvable, std::nullopt,
                    "Mandatory staged controls require a perfect base wall graph."};
        Graph g(base, control);
        if (g.path.empty())
            return {GenerationStatus::LayoutUnsolvable, std::nullopt,
                    "The base start and goal are disconnected."};
        Random random(seed);
        constexpr int proposalCount = 24, batchSize = 10;
        struct Candidate {
            std::tuple<int, int, int, int> rank;
            Maze maze;
        };
        std::vector<Candidate> candidates;
        auto bestValid = [&]() -> std::optional<LayoutResult> {
            std::stable_sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) {
                return a.rank < b.rank;
            });
            for (auto& candidate : candidates) {
                poll(control);
                const auto counts = validateLayout(candidate.maze, c);
                if (!counts)
                    return LayoutResult{GenerationStatus::InternalError, std::nullopt, counts.message};
                const auto quality = progression(candidate.maze, control);
                if (!quality)
                    continue;
                if (validate) {
                    const auto playable = validate(candidate.maze);
                    if (playable.status == GenerationStatus::LayoutUnsolvable)
                        continue;
                    if (!playable)
                        return LayoutResult{playable.status, std::nullopt, playable.message};
                }
                return LayoutResult{GenerationStatus::Success, std::move(candidate.maze), {}};
            }
            candidates.clear();
            return std::nullopt;
        };
        for (int proposal = 0; proposal < proposalCount; ++proposal) {
            poll(control);
            LayoutSpacing spacing(base);
            const auto cuts = chooseBarriers(g, static_cast<int>(tasks.size()), random, spacing);
            if (cuts.size() != tasks.size())
                return {GenerationStatus::LayoutUnsolvable, std::nullopt,
                        "The main path has too few separated side branches for all requested "
                        "controls."};
            Maze maze = base;
            std::vector<bool> blocked(g.count, false), protectedCells(g.count, false);
            for (std::size_t i = 0; i < tasks.size(); ++i) {
                const int v = g.path[cuts[i]];
                blocked[v] = true;
                maze.setSpecial({tasks[i].barrier, g.position(v), tasks[i].id});
            }
            const auto labels = g.components(blocked);
            int previous = -1;
            bool rejected = false;
            for (std::size_t stage = 0; stage < tasks.size(); ++stage) {
                poll(control);
                std::vector<int> triggers;
                for (int v = 0; v < g.count; ++v)
                    if (g.pathIndex[v] < 0 && g.owner[v] > previous && g.owner[v] < cuts[stage] &&
                        g.edges[v].size() == 1 && base.acceptsSpecial(g.position(v)))
                        triggers.push_back(v);
                if (triggers.empty()) {
                    rejected = true;
                    break;
                }
                const auto barrier = g.position(g.path[cuts[stage]]);
                const int trigger = choosePosition(triggers, random, [&](int v) {
                    const auto p = g.position(v);
                    const int detour = cuts[stage] - g.owner[v] + g.branchDepth[v];
                    return spacing.score(p) + 4 * std::min(g.branchDepth[v], 5)
                           + std::min(detour, 20) + (p.floor != barrier.floor ? 12 : 0);
                });
                spacing.add(g.position(trigger));
                maze.setSpecial({tasks[stage].trigger, g.position(trigger), tasks[stage].id});
                for (int v = trigger;; v = g.branchParent[v]) {
                    protectedCells[v] = true;
                    if (g.pathIndex[v] >= 0)
                        break;
                }
                previous = cuts[stage];
            }
            if (rejected)
                continue;
            for (int id = 0; id < c.portalPairs; ++id) {
                std::vector<std::vector<int>> groups(g.count);
                for (int v = 0; v < g.count; ++v)
                    if (labels[v] >= 0 && !protectedCells[v] && base.acceptsSpecial(g.position(v)) &&
                        !maze.cell(g.position(v)).special)
                        groups[labels[v]].push_back(v);
                std::vector<int> eligible, spanning;
                for (int k = 0; k < g.count; ++k)
                    if (groups[k].size() >= 2) {
                        eligible.push_back(k);
                        if (g.position(groups[k].front()).floor != g.position(groups[k].back()).floor)
                            spanning.push_back(k);
                    }
                if (eligible.empty()) {
                    rejected = true;
                    break;
                }
                if (!spanning.empty() && id % 2 == 0)
                    eligible = std::move(spanning);
                std::vector<int> firstEndpoints;
                for (int region : eligible)
                    firstEndpoints.insert(firstEndpoints.end(), groups[region].begin(), groups[region].end());
                const int first = choosePosition(firstEndpoints, random,
                                                 [&](int v) { return spacing.score(g.position(v)); }, 96);
                const auto firstPosition = g.position(first);
                spacing.add(firstPosition);
                const auto distance = g.distances(first, blocked);
                std::vector<int> second, far, otherFloor;
                for (int v : groups[labels[first]])
                    if (v != first) {
                        second.push_back(v);
                        if (distance[v] >= 3)
                            far.push_back(v);
                        if (g.position(v).floor != firstPosition.floor)
                            otherFloor.push_back(v);
                    }
                if (!otherFloor.empty() && id % 2 == 0)
                    second = std::move(otherFloor);
                else if (!far.empty())
                    second = std::move(far);
                const int last = choosePosition(second, random, [&](int v) {
                    return spacing.score(g.position(v)) + 2 * std::min(distance[v], 20);
                });
                spacing.add(g.position(last));
                maze.setSpecial({SpecialKind::Portal, firstPosition, id});
                maze.setSpecial({SpecialKind::Portal, g.position(last), id});
            }
            if (rejected)
                continue;
            std::vector<std::vector<int>> free(g.count);
            for (int v = 0; v < g.count; ++v)
                if (labels[v] >= 0 && base.acceptsSpecial(g.position(v)) &&
                    !maze.cell(g.position(v)).special)
                    free[labels[v]].push_back(v);
            std::vector<int> regionOrder;
            for (int k = 0; k < g.count; ++k)
                if (!free[k].empty())
                    regionOrder.push_back(k);
            // Rotate among available regions, then prefer sparse cells in the chosen region.
            std::size_t nextRegion = regionOrder.empty() ? 0 : random.pick(regionOrder.size());
            for (int i = 0; i < c.traps; ++i) {
                poll(control);
                if (regionOrder.empty()) {
                    rejected = true;
                    break;
                }
                auto& pool = free[regionOrder[nextRegion]];
                const int v = choosePosition(pool, random,
                                             [&](int v) { return spacing.score(g.position(v)); }, 48);
                spacing.add(g.position(v));
                maze.setSpecial({SpecialKind::Trap, g.position(v), 0, c.trapPenalty});
                *std::find(pool.begin(), pool.end(), v) = pool.back();
                pool.pop_back();
                if (pool.empty())
                    regionOrder.erase(regionOrder.begin() + nextRegion);
                else
                    ++nextRegion;
                if (nextRegion == regionOrder.size())
                    nextRegion = 0;
            }
            if (rejected)
                continue;
            candidates.push_back({spacing.rank(), std::move(maze)});
            if (candidates.size() == batchSize)
                if (auto best = bestValid())
                    return std::move(*best);
        }
        if (auto best = bestValid())
            return std::move(*best);
        return {GenerationStatus::LayoutUnsolvable, std::nullopt,
                "No staged layout could fit the requested portals and controls within 24 bounded "
                "proposals."};
    } catch (const Interrupted& e) {
        return {e.status, std::nullopt, e.message};
    } catch (const std::exception& e) {
        return {GenerationStatus::InternalError, std::nullopt, e.what()};
    } catch (...) {
        return {GenerationStatus::InternalError, std::nullopt,
                "Unexpected layout construction error."};
    }
}
ProgressionValidation SpecialLayout::validateProgression(const Maze& maze, RunControl* control) {
    try {
        return progression(maze, control);
    } catch (const Interrupted& e) {
        return {e.status, e.message};
    } catch (const std::exception& e) {
        return {GenerationStatus::InternalError, e.what()};
    } catch (...) {
        return {GenerationStatus::InternalError, "Unexpected progression validation error."};
    }
}
StructureValidation SpecialLayout::validateLayout(const Maze& maze, const MechanicsConfig& c) {
    MechanicsConfig expected = c;
    if (!expected.enabled)
        expected.keyDoorPairs = expected.switchGatePairs = expected.portalPairs = expected.traps =
            0;
    const auto structure = maze.validateStructure();
    if (!structure)
        return structure;
    int keys = 0, doors = 0, portals = 0, traps = 0, switches = 0, gates = 0;
    for (const auto& e : maze.specials())
        switch (e.kind) {
        case SpecialKind::Key:
            ++keys;
            break;
        case SpecialKind::Door:
            ++doors;
            break;
        case SpecialKind::Portal:
            ++portals;
            break;
        case SpecialKind::Trap:
            ++traps;
            break;
        case SpecialKind::Switch:
            ++switches;
            break;
        case SpecialKind::Gate:
            ++gates;
            break;
        }
    if (keys != expected.keyDoorPairs || doors != expected.keyDoorPairs)
        return {false, "Key/door counts do not match the configuration."};
    if (switches != expected.switchGatePairs || gates != expected.switchGatePairs)
        return {false, "Switch/gate counts do not match the configuration."};
    if (portals != 2 * expected.portalPairs)
        return {false, "Portal endpoint count does not match the configuration."};
    if (traps != expected.traps)
        return {false, "Trap count does not match the configuration."};
    return {true, {}};
}
} // namespace mazelab
