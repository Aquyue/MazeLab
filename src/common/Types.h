#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <tuple>

namespace mazelab {
struct Position {
    int row = 0, col = 0, floor = 0;
    friend bool operator==(Position a, Position b) {
        return a.row == b.row && a.col == b.col && a.floor == b.floor;
    }
    friend bool operator!=(Position a, Position b) {
        return !(a == b);
    }
    friend bool operator<(Position a, Position b) {
        return std::tie(a.floor, a.row, a.col) < std::tie(b.floor, b.row, b.col);
    }
};
enum class Direction : std::uint8_t { Up = 1, Right = 2, Down = 4, Left = 8 };
inline constexpr std::array<Direction, 4> directions{Direction::Up, Direction::Right,
                                                     Direction::Down, Direction::Left};
inline Position adjacent(Position p, Direction d) {
    switch (d) {
    case Direction::Up:
        --p.row;
        break;
    case Direction::Right:
        ++p.col;
        break;
    case Direction::Down:
        ++p.row;
        break;
    case Direction::Left:
        --p.col;
        break;
    }
    return p;
}
inline Direction opposite(Direction d) {
    switch (d) {
    case Direction::Up:
        return Direction::Down;
    case Direction::Right:
        return Direction::Left;
    case Direction::Down:
        return Direction::Up;
    case Direction::Left:
        return Direction::Right;
    }
    return Direction::Up;
}
enum class SpecialKind { Key, Door, Portal, Trap, Switch, Gate };
struct StairConnection {
    Position lower, upper;

    // A two-cell footprint on each floor. The two opposite corners are shaft space.
    Position lowerShaft() const { return {upper.row, upper.col, lower.floor}; }
    Position upperShaft() const { return {lower.row, lower.col, upper.floor}; }
    bool occupies(Position p) const {
        return p == lower || p == upper || p == lowerShaft() || p == upperShaft();
    }
    Direction ascent() const {
        for (auto d : directions)
            if (adjacent(lower, d) == lowerShaft())
                return d;
        return Direction::Up;
    }
};
struct SpecialElement {
    SpecialKind kind = SpecialKind::Key;
    Position at;
    int id = 0;
    int penalty = 4;
};
struct Cell {
    std::uint8_t walls = 15;
    std::optional<SpecialElement> special;
};
struct StructureValidation {
    bool valid = false;
    std::string message;
    explicit operator bool() const {
        return valid;
    }
};
} // namespace mazelab
