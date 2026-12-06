#include "common/Maze.h"
#include <algorithm>
#include <map>
#include <queue>
#include <set>
#include <stdexcept>

namespace mazelab {
Maze::Maze(int rows, int cols) : goal{rows - 1, cols - 1}, rows_(rows), cols_(cols) {
    if (rows < 1 || rows > 60 || cols < 1 || cols > 60)
        throw std::invalid_argument("maze dimensions must be 1..60");
    cells_.resize(static_cast<std::size_t>(rows) * cols);
}
bool Maze::contains(Position p) const {
    return p.row >= 0 && p.row < rows_ && p.col >= 0 && p.col < cols_;
}
Cell& Maze::mutableCell(Position p) {
    if (!contains(p))
        throw std::out_of_range("cell outside maze");
    return cells_[p.row * cols_ + p.col];
}
const Cell& Maze::cell(Position p) const {
    if (!contains(p))
        throw std::out_of_range("cell outside maze");
    return cells_[p.row * cols_ + p.col];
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
    if (!contains(a) || !contains(b))
        throw std::out_of_range("passage outside maze");
    for (auto d : directions)
        if (adjacent(a, d) == b) {
            mutableCell(a).walls &= static_cast<std::uint8_t>(~static_cast<unsigned>(d));
            mutableCell(b).walls &= static_cast<std::uint8_t>(~static_cast<unsigned>(opposite(d)));
            return;
        }
    throw std::invalid_argument("passage endpoints must be adjacent");
}
std::vector<Position> Maze::openNeighbors(Position p) const {
    std::vector<Position> result;
    for (auto d : directions)
        if (canMove(p, d))
            result.push_back(adjacent(p, d));
    return result;
}
void Maze::setSpecial(const SpecialElement& e) {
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
    if (generator != "Manual" && generator != "Kruskal" && generator != "Prim")
        return {false, "invalid generator"};
    std::set<int> keys, switches;
    std::map<int, int> portals;
    for (int r = 0; r < rows_; ++r)
        for (int c = 0; c < cols_; ++c) {
            Position p{r, c};
            const auto& item = cell(p);
            if (item.walls > 15)
                return {false, "wall bits outside 0..15"};
            for (auto d : directions) {
                auto q = adjacent(p, d);
                bool w = (item.walls & static_cast<unsigned>(d)) != 0;
                if (!contains(q)) {
                    if (!w)
                        return {false, "open exterior wall"};
                } else if (w != ((cell(q).walls & static_cast<unsigned>(opposite(d))) != 0))
                    return {false, "asymmetric walls"};
            }
            if (!item.special)
                continue;
            const auto& e = *item.special;
            if (e.at != p || p == start || p == goal)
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
    seen[start.row * cols_ + start.col] = true;
    std::size_t visited = 0, edges = 0;
    while (!q.empty()) {
        auto p = q.front();
        q.pop();
        ++visited;
        for (auto n : openNeighbors(p)) {
            ++edges;
            auto index = n.row * cols_ + n.col;
            if (!seen[index]) {
                seen[index] = true;
                q.push(n);
            }
        }
    }
    if (visited != cells_.size() || edges / 2 != cells_.size() - 1)
        return {false, "base is not a perfect maze"};
    return {true, {}};
}
} // namespace mazelab
