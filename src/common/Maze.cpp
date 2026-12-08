#include "common/Maze.h"
#include <algorithm>
#include <map>
#include <queue>
#include <set>
#include <stdexcept>

namespace mazelab {
Maze::Maze(int rows, int cols, int floors)
    : goal{rows - 1, cols - 1, floors - 1}, rows_(rows), cols_(cols), floors_(floors) {
    const int limit = floors == 1 ? 60 : 30;
    if ((floors != 1 && floors != 4) || rows < 1 || rows > limit || cols < 1 || cols > limit)
        throw std::invalid_argument("invalid maze dimensions or floor count");
    cells_.resize(slotCount());
    stairIndex_.resize(slotCount(), -1);
}
bool Maze::inBounds(Position p) const {
    return p.row >= 0 && p.row < rows_ && p.col >= 0 && p.col < cols_ &&
           p.floor >= 0 && p.floor < floors_;
}
const StairConnection* Maze::stairAt(Position p) const {
    const int slot = inBounds(p) ? stairIndex_[index(p)] : -1;
    return slot < 0 ? nullptr : &stairs_[slot];
}
bool Maze::contains(Position p) const {
    if (!inBounds(p))
        return false;
    const auto* stair = stairAt(p);
    return !stair || p == stair->lower || p == stair->upper;
}
bool Maze::acceptsSpecial(Position p) const {
    return inBounds(p) && !stairAt(p) && p != start && p != goal;
}
std::optional<Position> Maze::stairNeighbor(Position p) const {
    if (const auto* stair = stairAt(p)) {
        if (p == stair->lower)
            return stair->upper;
        if (p == stair->upper)
            return stair->lower;
    }
    return std::nullopt;
}
void Maze::addStair(const StairConnection& stair) {
    const Position a = stair.lowerShaft(), b = stair.upperShaft();
    if (stair.upper.floor != stair.lower.floor + 1 ||
        adjacent(stair.lower, stair.ascent()) != a)
        throw std::invalid_argument("invalid two-cell stair alignment");
    for (auto p : {stair.lower, stair.upper, a, b})
        if (!inBounds(p) || stairAt(p) || cell(p).special)
            throw std::invalid_argument("overlapping or invalid stair footprint");
    if (a == start || a == goal || b == start || b == goal ||
        cell(a).walls != 15 || cell(b).walls != 15)
        throw std::invalid_argument("stair shaft must be reserved from the wall graph");
    for (auto p : {stair.lower, stair.upper}) {
        bool hasApproach = false;
        for (auto d : directions)
            hasApproach |= canMove(p, d);
        if (!hasApproach)
            throw std::invalid_argument("stair landing has no approach");
    }
    const int stairSlot = static_cast<int>(stairs_.size());
    stairs_.push_back(stair);
    for (auto p : {stair.lower, stair.upper, a, b})
        stairIndex_[index(p)] = stairSlot;
}
Cell& Maze::mutableCell(Position p) {
    if (!inBounds(p))
        throw std::out_of_range("cell outside maze");
    return cells_[index(p)];
}
const Cell& Maze::cell(Position p) const {
    if (!inBounds(p))
        throw std::out_of_range("cell outside maze");
    return cells_[index(p)];
}
void Maze::setWalls(Position p, std::uint8_t walls) {
    mutableCell(p).walls = walls;
}
std::optional<Position> Maze::portalPartner(Position p, int portalId) const {
    if (portalId < 0 || portalId > 3)
        return std::nullopt;
    const auto& entries = portalIndex_[portalId];
    if (entries.size() != 2)
        return std::nullopt;
    if (entries[0] == p)
        return entries[1];
    if (entries[1] == p)
        return entries[0];
    return std::nullopt;
}
bool Maze::canMove(Position p, Direction d) const {
    auto q = adjacent(p, d);
    if (q == p || !contains(p) || !contains(q))
        return false;
    return !(cell(p).walls & static_cast<unsigned>(d)) &&
           !(cell(q).walls & static_cast<unsigned>(opposite(d)));
}
void Maze::openPassage(Position a, Position b) {
    setPassage(a, b, true);
}
void Maze::closePassage(Position a, Position b) {
    setPassage(a, b, false);
}
void Maze::setPassage(Position a, Position b, bool open) {
    if (!contains(a) || !contains(b))
        throw std::out_of_range("passage outside maze");
    for (auto d : directions)
        if (adjacent(a, d) == b) {
            const auto setWall = [&](Position p, Direction side) {
                const auto bit = static_cast<std::uint8_t>(side);
                auto& walls = mutableCell(p).walls;
                walls = open ? static_cast<std::uint8_t>(walls & ~bit)
                             : static_cast<std::uint8_t>(walls | bit);
            };
            setWall(a, d);
            setWall(b, opposite(d));
            return;
        }
    throw std::invalid_argument("passage endpoints must be adjacent");
}
std::vector<Position> Maze::openNeighbors(Position p) const {
    std::vector<Position> result;
    for (auto d : directions)
        if (canMove(p, d))
            result.push_back(adjacent(p, d));
    if (const auto next = stairNeighbor(p))
        result.push_back(*next);
    return result;
}
void Maze::setSpecial(const SpecialElement& e) {
    if (stairAt(e.at))
        throw std::invalid_argument("special overlaps a stair");
    if (cell(e.at).special)
        throw std::invalid_argument("duplicate special cell");
    mutableCell(e.at).special = e;
    if (e.kind == SpecialKind::Portal && e.id >= 0 && e.id < 4)
        portalIndex_[e.id].push_back(e.at);
}
bool Maze::removeSpecial(Position p) {
    if (!contains(p))
        return false;
    Cell& target = mutableCell(p);
    if (!target.special)
        return false;
    if (target.special->kind == SpecialKind::Portal) {
        const int portalId = target.special->id;
        if (portalId >= 0 && portalId < 4) {
            auto& entries = portalIndex_[static_cast<std::size_t>(portalId)];
            entries.erase(std::remove(entries.begin(), entries.end(), p), entries.end());
        }
    }
    target.special.reset();
    return true;
}
std::vector<SpecialElement> Maze::specials() const {
    std::vector<SpecialElement> result;
    for (const auto& c : cells_)
        if (c.special)
            result.push_back(*c.special);
    return result;
}
StructureValidation Maze::validateStructure() const {
    if (id.empty() || !contains(start) || !contains(goal))
        return {false, "invalid id/start/goal"};
    if (start.floor != 0 || goal.floor != floors_ - 1)
        return {false, "start and goal must be on the first and last floors"};
    if (floors_ > 1) {
        std::array<bool, 3> connected{};
        for (const auto& stair : stairs_) {
            connected[stair.lower.floor] = true;
            for (auto p : {stair.lowerShaft(), stair.upperShaft()})
                if (cell(p).walls != 15)
                    return {false, "stair shaft contains an open passage"};
            for (auto p : {stair.lower, stair.upper})
                if (openNeighbors(p).size() < 2)
                    return {false, "stair landing has no approach"};
        }
        if (std::find(connected.begin(), connected.end(), false) != connected.end())
            return {false, "adjacent floors lack a stair connection"};
    }
    if (generator != "Manual" && generator != "Kruskal" && generator != "Prim")
        return {false, "invalid generator"};
    std::set<int> keys, switches;
    std::map<int, int> portals;
    for (int i = 0; i < slotCount(); ++i) {
            const Position p = position(i);
            const auto& item = cell(p);
            if (item.walls > 15)
                return {false, "wall bits outside 0..15"};
            for (auto d : directions) {
                auto q = adjacent(p, d);
                bool w = (item.walls & static_cast<unsigned>(d)) != 0;
                if (!inBounds(q)) {
                    if (!w)
                        return {false, "open exterior wall"};
                } else if (w != ((cell(q).walls & static_cast<unsigned>(opposite(d))) != 0))
                    return {false, "asymmetric walls"};
            }
            if (!item.special)
                continue;
            const auto& e = *item.special;
            if (e.at != p || !acceptsSpecial(p))
                return {false, "invalid special location"};
            if (e.kind != SpecialKind::Trap && (e.id < 0 || e.id > 3))
                return {false, "mechanism id must be 0..3"};
            switch (e.kind) {
            case SpecialKind::Key:
                keys.insert(e.id);
                break;
            case SpecialKind::Switch:
                switches.insert(e.id);
                break;
            case SpecialKind::Portal:
                ++portals[e.id];
                break;
            case SpecialKind::Trap:
                if (e.penalty < 1 || e.penalty > 99)
                    return {false, "trap penalty must be 1..99"};
                break;
            case SpecialKind::Door:
            case SpecialKind::Gate:
                break;
            default:
                return {false, "invalid special kind"};
            }
        }
    for (auto pair : portals)
        if (pair.second != 2)
            return {false, "portal must have exactly two endpoints"};
    for (const auto& c : cells_)
        if (c.special) {
            const auto& e = *c.special;
            if (e.kind == SpecialKind::Door && !keys.count(e.id))
                return {false, "door has no matching key"};
            if (e.kind == SpecialKind::Gate && !switches.count(e.id))
                return {false, "gate has no matching switch"};
        }
    return {true, {}};
}
StructureValidation Maze::validateBase() const {
    auto structure = validateStructure();
    if (!structure)
        return structure;
    std::vector<bool> seen(cells_.size());
    std::queue<Position> q;
    q.push(start);
    seen[index(start)] = true;
    std::size_t visited = 0, edges = 0;
    while (!q.empty()) {
        auto p = q.front();
        q.pop();
        ++visited;
        for (auto n : openNeighbors(p)) {
            ++edges;
            auto slot = index(n);
            if (!seen[slot]) {
                seen[slot] = true;
                q.push(n);
            }
        }
    }
    const auto vertices = cells_.size() - 2 * stairs_.size();
    if (visited != vertices || edges != 2 * (vertices - 1))
        return {false, "base is not a perfect maze"};
    return {true, {}};
}
} // namespace mazelab
