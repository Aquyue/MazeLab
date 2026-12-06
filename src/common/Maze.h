#pragma once
#include "common/Types.h"
#include <vector>

namespace mazelab {
// Shared A/B model. A owns model changes; see docs/interface_contract.md.
class Maze {
  public:
    explicit Maze(int rows = 20, int cols = 20);
    int rows() const {
        return rows_;
    }
    int cols() const {
        return cols_;
    }
    bool contains(Position p) const;
    const Cell& cell(Position p) const;
    void setWalls(Position p, std::uint8_t walls);
    std::optional<Position> portalPartner(Position p, int id) const;
    bool canMove(Position p, Direction d) const;
    void openPassage(Position a, Position b);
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
    int rows_, cols_;
    std::vector<Cell> cells_;
    Cell& mutableCell(Position p);
    std::array<std::vector<Position>, 4> portalIndex_;
};
} // namespace mazelab
