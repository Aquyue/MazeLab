#include "gui/DungeonFloorGenerator.h"

#include "common/Maze.h"

#include <QPainter>
#include <algorithm>
#include <cstdint>

namespace {
std::uint32_t mix(std::uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
}

QImage DungeonFloorGenerator::generate(const mazelab::Maze& maze, int scale) {
    scale = std::max(1, scale);
    constexpr int tile = 16;
    const int width = maze.cols() * tile;
    const int height = maze.rows() * tile;
    QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
    image.fill(QColor(73, 83, 104));
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing, false);

    const auto seed = maze.seed ^ 0xD06E0A5u;
    for (int y = 0; y < height; y += tile) {
        for (int x = 0; x < width; x += tile) {
            const int row = y / tile, col = x / tile;
            const auto h = mix(seed ^ (static_cast<std::uint32_t>(row) * 0x9e3779b9U)
                                    ^ (static_cast<std::uint32_t>(col) * 0x85ebca6bU));
            const int delta = static_cast<int>(h % 9) - 4;
            const QColor base(118 + delta, 129 + delta, 153 + delta);
            p.fillRect(x, y, tile, tile, base);
            // Staggered ashlar joints continue across cell boundaries.
            p.setPen(QColor(77, 88, 111));
            p.drawLine(x, y, x + tile - 1, y);
            p.drawLine(x, y, x, y + tile - 1);
            p.setPen(QColor(143 + delta, 153 + delta, 174 + delta));
            p.drawPoint(x + 1, y + 1);
            const bool shifted = (row & 1) != 0;
            const int joint = shifted ? 8 : 0;
            p.setPen(QColor(88, 99, 121));
            p.drawLine(x + joint, y + 8, x + joint, y + 15);
            p.setPen(QColor(105, 116, 139));
            // Small chipped facets, keyed by maze seed and tile position.
            if ((h & 7U) == 0) {
                p.drawLine(x + 4, y + 5, x + 6, y + 5);
                p.drawPoint(x + 4, y + 6);
            } else if ((h & 7U) == 1) {
                p.drawPoint(x + 11, y + 11); p.drawPoint(x + 12, y + 10);
            }
            p.setPen(QColor(96, 108, 132));
            if ((h & 15U) == 2) {
                p.drawPoint(x + 6, y + 10);
                p.drawLine(x + 7, y + 11, x + 9, y + 11);
                p.drawPoint(x + 10, y + 12);
            }
            p.setPen(QColor(151 + delta, 160 + delta, 180 + delta));
            p.drawLine(x + (h % 5) + 3, y + 3, x + (h % 5) + 5, y + 3);
        }
    }
    p.end();
    if (scale > 1)
        return image.scaled(image.width() * scale, image.height() * scale,
                            Qt::IgnoreAspectRatio, Qt::FastTransformation);
    return image;
}
