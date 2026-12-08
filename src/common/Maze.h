#pragma once
#include "common/Types.h"
#include <vector>

namespace mazelab {
// Shared A/B model. A owns model changes; see docs/interface_contract.md.
class Maze {
  public:
    explicit Maze(int rows = 20, int cols = 20, int floors = 1);
    int rows() const {
        return rows_;
    }
    int cols() const {
        return cols_;
    }
    int floors() const { return floors_; }
    int slotCount() const { return rows_ * cols_ * floors_; }
    int index(Position p) const { return (p.floor * rows_ + p.row) * cols_ + p.col; }
    Position position(int i) const { return {(i / cols_) % rows_, i % cols_, i / (rows_ * cols_)}; }
    bool inBounds(Position p) const;
    bool contains(Position p) const;
    bool acceptsSpecial(Position p) const;
    const std::vector<StairConnection>& stairs() const { return stairs_; }
    const StairConnection* stairAt(Position p) const;
    std::optional<Position> stairNeighbor(Position p) const;
    void addStair(const StairConnection& stair);
    const Cell& cell(Position p) const;
    void setWalls(Position p, std::uint8_t walls);
    std::optional<Position> portalPartner(Position p, int id) const;
    bool canMove(Position p, Direction d) const;
    void openPassage(Position a, Position b);
    void closePassage(Position a, Position b);
    std::vector<Position> openNeighbors(Position p) const;
    void setSpecial(const SpecialElement& element);
    // 移除指定格的特殊元素，同时维护传送门索引。返回是否真的移除了。
    bool removeSpecial(Position p);
    std::vector<SpecialElement> specials() const;
    StructureValidation validateStructure() const;
    StructureValidation validateBase() const;
    std::string id = "manual";
    std::uint32_t seed = 42;
    std::string generator = "Manual";
    Position start{0, 0};
    Position goal;

  private:
    int rows_, cols_, floors_;
    std::vector<Cell> cells_;
    std::vector<StairConnection> stairs_;
    std::vector<int> stairIndex_;
    Cell& mutableCell(Position p);
    void setPassage(Position a, Position b, bool open);
    std::array<std::vector<Position>, 4> portalIndex_;
};
} // namespace mazelab
