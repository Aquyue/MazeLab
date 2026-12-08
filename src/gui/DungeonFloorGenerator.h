#pragma once

#include <QImage>
#include <cstdint>

namespace mazelab { class Maze; }

class DungeonFloorGenerator {
  public:
    static QImage generate(const mazelab::Maze& maze, int pixelScale);
};
