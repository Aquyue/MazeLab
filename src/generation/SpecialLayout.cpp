#include "generation/SpecialLayout.h"
#include "generation/MazeGenerator.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <queue>
#include <string>
#include <utility>
#include <vector>

namespace mazelab {
namespace {

constexpr int kMaxPairs = 4;

std::vector<int> distancesFrom(const Maze& maze, Position origin) {
    std::vector<int> distance(
        static_cast<std::size_t>(maze.rows()) * static_cast<std::size_t>(maze.cols()), -1);
    if (!maze.contains(origin))
        return distance;
    std::queue<Position> queue;
    queue.push(origin);
    distance[cellIndex(origin, maze.cols())] = 0;
    while (!queue.empty()) {
        const Position here = queue.front();
        queue.pop();
        const int current = distance[cellIndex(here, maze.cols())];
        for (const Position next : maze.openNeighbors(here)) {
            const std::size_t index = cellIndex(next, maze.cols());
            if (distance[index] >= 0)
                continue;
            distance[index] = current + 1;
            queue.push(next);
        }
    }
    return distance;
}

std::vector<std::size_t> shuffled(const std::vector<std::size_t>& source, std::uint64_t salt) {
    std::vector<std::size_t> result = source;
    std::mt19937 rng(static_cast<std::uint32_t>(salt));
    std::shuffle(result.begin(), result.end(), rng);
    return result;
}

bool validateCounts(const MechanicsConfig& config, int rows, int cols, int reserved,
                    std::string& error) {
    if (config.keyDoorPairs < 0 || config.portalPairs < 0 || config.traps < 0 ||
        config.switchGatePairs < 0) {
        error = "机制数量不能为负";
        return false;
    }
    if (config.keyDoorPairs > kMaxPairs || config.switchGatePairs > kMaxPairs ||
        config.portalPairs > kMaxPairs) {
        error = "每类机制最多 4 对（id 只能是 0..3）";
        return false;
    }
    if (config.trapPenalty < 1 || config.trapPenalty > 99) {
        error = "trapPenalty 必须位于 1..99";
        return false;
    }
    const long long required = 2LL * config.keyDoorPairs + 2LL * config.portalPairs + config.traps +
                               2LL * config.switchGatePairs;
    const long long available = static_cast<long long>(rows) * cols - reserved;
    if (required > available) {
        error = "可用格数不足以放置配置的机制数量";
        return false;
    }
    return true;
}

struct Candidate {
    Position at;
    std::size_t index = 0;
    int distance = -1;
};

} // namespace

LayoutResult SpecialLayout::place(const Maze& baseMaze, const MechanicsConfig& config,
                                  std::uint32_t seed) {
    LayoutResult result;
    const auto baseValidation = baseMaze.validateStructure();
    if (!baseValidation) {
        result.status = GenerationStatus::InvalidInput;
        result.message = baseValidation.message;
        return result;
    }
    Maze maze = baseMaze;
    if (!config.enabled) {
        result.status = GenerationStatus::Success;
        result.maze = std::move(maze);
        return result;
    }
    std::string error;
    if (!validateCounts(config, baseMaze.rows(), baseMaze.cols(),
                        baseMaze.start == baseMaze.goal ? 1 : 2, error)) {
        result.status = GenerationStatus::InvalidInput;
        result.message = error;
        return result;
    }
    if (!baseMaze.specials().empty()) {
        result.status = GenerationStatus::InvalidInput;
        result.message = "layout requires a base without specials";
        return result;
    }
    if (config.empty()) {
        result.status = GenerationStatus::Success;
        result.maze = std::move(maze);
        return result;
    }

    const std::vector<int> distance = distancesFrom(baseMaze, baseMaze.start);

    std::vector<Candidate> near;
    for (int r = 0; r < baseMaze.rows(); ++r)
        for (int c = 0; c < baseMaze.cols(); ++c) {
            const Position at{r, c};
            if (at == baseMaze.start || at == baseMaze.goal)
                continue;
            if (baseMaze.cell(at).special)
                continue;
            Candidate candidate;
            candidate.at = at;
            candidate.index = cellIndex(at, baseMaze.cols());
            candidate.distance = distance[candidate.index];
            if (candidate.distance < 0)
                continue;
            near.push_back(candidate);
        }
    if (near.size() < static_cast<std::size_t>(2 * config.keyDoorPairs + 2 * config.portalPairs +
                                               config.traps + 2 * config.switchGatePairs)) {
        result.status = GenerationStatus::InvalidInput;
        result.message = "可从起点到达的空闲格不足，无法放置全部机制";
        return result;
    }

    std::sort(near.begin(), near.end(), [](const Candidate& a, const Candidate& b) {
        return a.distance != b.distance ? a.distance < b.distance : a.index < b.index;
    });
    std::vector<std::size_t> order(near.size());
    for (std::size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    order = shuffled(order, splitmix64(static_cast<std::uint64_t>(seed) * 31ULL + 17ULL));
    std::stable_sort(order.begin(), order.end(), [&near](std::size_t a, std::size_t b) {
        return near[a].distance < near[b].distance;
    });

    const std::size_t total = order.size();
    std::size_t head = 0;
    std::ptrdiff_t tail = static_cast<std::ptrdiff_t>(total) - 1;
    bool exhausted = false;

    auto takeNear = [&]() -> std::optional<Position> {
        while (head < total) {
            const Position at = near[order[head]].at;
            ++head;
            if (!maze.cell(at).special && at != maze.start && at != maze.goal)
                return at;
        }
        exhausted = true;
        return std::nullopt;
    };
    auto takeFar = [&]() -> std::optional<Position> {
        while (tail >= 0 && static_cast<std::size_t>(tail) >= head) {
            const Position at = near[order[static_cast<std::size_t>(tail)]].at;
            --tail;
            if (!maze.cell(at).special && at != maze.start && at != maze.goal)
                return at;
        }
        exhausted = true;
        return std::nullopt;
    };

    auto place = [&maze, &exhausted](const SpecialElement& element) {
        try {
            maze.setSpecial(element);
            return true;
        } catch (const std::exception&) {
            exhausted = true;
            return false;
        }
    };

    for (int i = 0; i < config.keyDoorPairs && !exhausted; ++i) {
        const auto keyAt = takeNear();
        const auto doorAt = takeFar();
        if (!keyAt || !doorAt)
            break;
        SpecialElement key;
        key.kind = SpecialKind::Key;
        key.at = *keyAt;
        key.id = i;
        SpecialElement door;
        door.kind = SpecialKind::Door;
        door.at = *doorAt;
        door.id = i;
        if (!place(key) || !place(door))
            break;
    }

    for (int i = 0; i < config.switchGatePairs && !exhausted; ++i) {
        const auto switchAt = takeNear();
        const auto gateAt = takeFar();
        if (!switchAt || !gateAt)
            break;
        SpecialElement toggle;
        toggle.kind = SpecialKind::Switch;
        toggle.at = *switchAt;
        toggle.id = i;
        SpecialElement gate;
        gate.kind = SpecialKind::Gate;
        gate.at = *gateAt;
        gate.id = i;
        if (!place(toggle) || !place(gate))
            break;
    }

    for (int i = 0; i < config.portalPairs && !exhausted; ++i) {
        const auto first = takeNear();
        const auto second = takeFar();
        if (!first || !second)
            break;
        SpecialElement entry;
        entry.kind = SpecialKind::Portal;
        entry.at = *first;
        entry.id = i;
        SpecialElement exit;
        exit.kind = SpecialKind::Portal;
        exit.at = *second;
        exit.id = i;
        if (!place(entry) || !place(exit))
            break;
    }

    for (int i = 0; i < config.traps && !exhausted; ++i) {
        const auto trapAt = takeFar();
        if (!trapAt)
            break;
        SpecialElement trap;
        trap.kind = SpecialKind::Trap;
        trap.at = *trapAt;
        trap.penalty = config.trapPenalty;
        if (!place(trap))
            break;
    }

    if (exhausted) {
        result.status = GenerationStatus::InvalidInput;
        result.message = "放置机制时可用格不足，布局未完成";
        return result;
    }

    const StructureValidation layoutValidation = maze.validateStructure();
    if (!layoutValidation) {
        result.status = GenerationStatus::InvalidInput;
        result.message = "布局结构校验失败：" + layoutValidation.message;
        return result;
    }
    const StructureValidation countCheck = validateLayout(maze, config);
    if (!countCheck) {
        result.status = GenerationStatus::InvalidInput;
        result.message = countCheck.message;
        return result;
    }

    result.status = GenerationStatus::Success;
    result.maze = std::move(maze);
    return result;
}

StructureValidation SpecialLayout::validateLayout(const Maze& maze, const MechanicsConfig& config) {
    MechanicsConfig expected = config;
    if (!expected.enabled)
        expected.keyDoorPairs = expected.portalPairs = expected.traps = expected.switchGatePairs =
            0;
    const StructureValidation structure = maze.validateStructure();
    if (!structure)
        return structure;

    int keys = 0, doors = 0, portals = 0, traps = 0, switches = 0, gates = 0;
    for (const SpecialElement& element : maze.specials()) {
        switch (element.kind) {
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
    }
    if (keys != expected.keyDoorPairs || doors != expected.keyDoorPairs)
        return {false, "钥匙或门数量与配置不一致"};
    if (switches != expected.switchGatePairs || gates != expected.switchGatePairs)
        return {false, "开关或机关门数量与配置不一致"};
    if (portals != expected.portalPairs * 2)
        return {false, "传送门端点数与配置不一致"};
    if (traps != expected.traps)
        return {false, "陷阱数量与配置不一致"};
    return {true, {}};
}

} // namespace mazelab
