#include "TestSupport.h"
#include "common/MazeIO.h"
#include "generation/GenerationService.h"
#include "generation/GenerationTypes.h"
#include "generation/KruskalGenerator.h"
#include "generation/PrimGenerator.h"
#include "generation/SpecialLayout.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace mazelab;

namespace {

std::vector<std::uint8_t> wallsOf(const Maze& maze) {
    std::vector<std::uint8_t> walls;
    walls.reserve(static_cast<std::size_t>(maze.rows()) * static_cast<std::size_t>(maze.cols()));
    for (int r = 0; r < maze.rows(); ++r)
        for (int c = 0; c < maze.cols(); ++c)
            walls.push_back(maze.cell(Position{r, c}).walls);
    return walls;
}

bool sameWalls(const Maze& a, const Maze& b) {
    return a.rows() == b.rows() && a.cols() == b.cols() && wallsOf(a) == wallsOf(b);
}

GenerateConfig configFor(int rows, int cols, std::uint32_t seed,
                         GenerateAlgorithm algorithm = GenerateAlgorithm::Kruskal) {
    GenerateConfig config;
    config.rows = rows;
    config.cols = cols;
    config.seed = seed;
    config.algorithm = algorithm;
    config.difficulty = Difficulty::Custom;
    return config;
}

} // namespace

int main(int argc, char** argv) {
    return test::runMain(argc, argv, [] {
        test::check("生成：1x1 / 1xN / Nx1 都满足 Perfect Maze", [] {
            for (const auto& shape : {std::pair<int, int>{1, 1}, {1, 6}, {6, 1}}) {
                for (GenerateAlgorithm algorithm :
                     {GenerateAlgorithm::Kruskal, GenerateAlgorithm::Prim}) {
                    RunControl control;
                    const GenerateResult result = GenerationService::generateBase(
                        configFor(shape.first, shape.second, 1U, algorithm), control);
                    CHECK(result.status == GenerationStatus::Success);
                    CHECK(result.maze.has_value());
                    CHECK(result.maze->validateBase());
                    CHECK(result.metrics.acceptedEdges + 1 == result.metrics.vertices);
                }
            }
        });

        test::check("生成：多尺寸多种子连通无环且恰好 V-1 条通道", [] {
            for (int size : {5, 10, 20}) {
                for (std::uint32_t seed : {1U, 42U, 20261201U}) {
                    for (GenerateAlgorithm algorithm :
                         {GenerateAlgorithm::Kruskal, GenerateAlgorithm::Prim}) {
                        RunControl control;
                        const GenerateResult result = GenerationService::generateBase(
                            configFor(size, size + 2, seed, algorithm), control);
                        CHECK(result.status == GenerationStatus::Success);
                        CHECK(result.maze->validateBase());
                        CHECK(result.maze->rows() == size);
                        CHECK(result.maze->cols() == size + 2);
                        CHECK(result.metrics.acceptedEdges + 1 == result.metrics.vertices);
                        CHECK(result.metrics.deadEndRatio > 0.0);
                        CHECK(result.metrics.baseDistance > 0);
                    }
                }
            }
        });

        test::check("生成：同种子同算法结果完全复现", [] {
            RunControl a, b;
            const auto first = GenerationService::generateBase(configFor(10, 10, 777U), a);
            const auto second = GenerationService::generateBase(configFor(10, 10, 777U), b);
            CHECK(first.status == GenerationStatus::Success);
            CHECK(second.status == GenerationStatus::Success);
            CHECK(sameWalls(*first.maze, *second.maze));
            CHECK(first.maze->id == second.maze->id);
        });

        test::check("生成：不同种子产生不同形态", [] {
            RunControl control;
            const auto base = GenerationService::generateBase(configFor(10, 10, 5U), control);
            CHECK(base.status == GenerationStatus::Success);
            bool differs = false;
            for (std::uint32_t seed : {6U, 7U, 8U}) {
                const auto other =
                    GenerationService::generateBase(configFor(10, 10, seed), control);
                if (!sameWalls(*base.maze, *other.maze))
                    differs = true;
            }
            CHECK(differs);
        });

        test::check("比较：SharedWeights 下两算法输出同一棵生成树", [] {
            GenerateConfig config = configFor(8, 8, 123U);
            config.comparisonMode = ComparisonMode::SharedWeights;
            RunControl control;
            const GenerationComparison comparison = GenerationService::compare(config, control);
            CHECK(comparison.kruskal.status == GenerationStatus::Success);
            CHECK(comparison.prim.status == GenerationStatus::Success);
            CHECK(comparison.identicalWalls);
            CHECK(comparison.sameDeadEndRatio);
        });

        test::check("比较：Effect 模式下形态可以不同，但都必须合法", [] {
            bool anyDifference = false;
            for (std::uint32_t seed : {11U, 12U, 13U}) {
                GenerateConfig config = configFor(10, 10, seed);
                config.comparisonMode = ComparisonMode::Effect;
                RunControl control;
                const GenerationComparison comparison = GenerationService::compare(config, control);
                CHECK(comparison.kruskal.status == GenerationStatus::Success);
                CHECK(comparison.prim.status == GenerationStatus::Success);
                CHECK(comparison.kruskal.maze->validateBase());
                CHECK(comparison.prim.maze->validateBase());
                if (!comparison.identicalWalls)
                    anyDifference = true;
            }
            CHECK(anyDifference);
        });

        test::check("JSON：序列化后载入得到等价模型", [] {
            RunControl control;
            const auto result = GenerationService::generateBase(configFor(10, 10, 42U), control);
            CHECK(result.status == GenerationStatus::Success);
            const std::string text = MazeIO::serialize(*result.maze);
            const LoadResult loaded = MazeIO::parse(text, "roundtrip");
            CHECK(loaded.success);
            CHECK(loaded.maze.has_value());
            CHECK(loaded.maze->id == result.maze->id);
            CHECK(loaded.maze->seed == result.maze->seed);
            CHECK(loaded.maze->generator == result.maze->generator);
            CHECK(loaded.maze->start == result.maze->start);
            CHECK(loaded.maze->goal == result.maze->goal);
            CHECK(sameWalls(*loaded.maze, *result.maze));
            CHECK(MazeIO::serialize(*loaded.maze) == text);
        });

        test::check("JSON：带机制的迷宫往返后特殊元素不变", [] {
            RunControl control;
            const auto base = GenerationService::generateBase(configFor(10, 10, 11U), control);
            MechanicsConfig mechanics;
            mechanics.enabled = true;
            mechanics.keyDoorPairs = 1;
            mechanics.portalPairs = 1;
            mechanics.traps = 1;
            mechanics.switchGatePairs = 1;
            mechanics.trapPenalty = 5;
            const LayoutResult layout = SpecialLayout::place(*base.maze, mechanics, 99U);
            CHECK(layout.status == GenerationStatus::Success);
            const std::string text = MazeIO::serialize(*layout.maze);
            const LoadResult loaded = MazeIO::parse(text, "roundtrip-mechanics");
            CHECK(loaded.success);
            CHECK(loaded.maze->specials().size() == layout.maze->specials().size());
            CHECK(MazeIO::serialize(*loaded.maze) == text);
        });

        test::check("JSON：坏文件必须报错，不能静默修复", [] {
            const std::string good = R"({"schemaVersion":1,"id":"t","rows":1,"cols":2,)"
                                     R"("seed":42,"generator":"Kruskal","start":[0,0],)"
                                     R"("goal":[0,1],"walls":[[13,7]],"specials":[]})";
            CHECK(MazeIO::parse(good).success);

            const std::string badVersion = R"({"schemaVersion":2,"id":"t","rows":1,"cols":2,)"
                                           R"("seed":42,"generator":"Kruskal","start":[0,0],)"
                                           R"("goal":[0,1],"walls":[[13,7]],"specials":[]})";
            CHECK(MazeIO::parse(badVersion).errorCode == "SchemaError");

            const std::string missingId = R"({"schemaVersion":1,"rows":1,"cols":2,"seed":42,)"
                                          R"("generator":"Kruskal","start":[0,0],"goal":[0,1],)"
                                          R"("walls":[[13,7]],"specials":[]})";
            const LoadResult noId = MazeIO::parse(missingId);
            CHECK(!noId.success);
            CHECK(noId.errorCode == "SchemaError");

            const std::string badWall = R"({"schemaVersion":1,"id":"t","rows":1,"cols":2,)"
                                        R"("seed":42,"generator":"Kruskal","start":[0,0],)"
                                        R"("goal":[0,1],"walls":[[16,7]],"specials":[]})";
            CHECK(!MazeIO::parse(badWall).success);

            const std::string asymmetric = R"({"schemaVersion":1,"id":"t","rows":1,"cols":2,)"
                                           R"("seed":42,"generator":"Kruskal","start":[0,0],)"
                                           R"("goal":[0,1],"walls":[[15,7]],"specials":[]})";
            CHECK(!MazeIO::parse(asymmetric).success);

            const std::string lonePortal =
                R"({"schemaVersion":1,"id":"t","rows":1,"cols":3,"seed":42,)"
                R"("generator":"Manual","start":[0,0],"goal":[0,2],)"
                R"("walls":[[13,5,7]],"specials":[{"kind":"portal","at":[0,1],"id":0}]})";
            const LoadResult portal = MazeIO::parse(lonePortal);
            CHECK(!portal.success);
            CHECK(!portal.message.empty());

            const std::string truncated = R"({"schemaVersion":1,"id":"t")";
            CHECK(MazeIO::parse(truncated).errorCode == "ParseError");

            CHECK(MazeIO::load(std::filesystem::path("no-such-file.maze.json")).errorCode ==
                  "NotFound");
        });

        test::check("布局：钥匙/门、传送门、陷阱、开关各就位且结构合法", [] {
            RunControl control;
            const auto base = GenerationService::generateBase(configFor(10, 10, 21U), control);
            CHECK(base.status == GenerationStatus::Success);
            MechanicsConfig mechanics;
            mechanics.enabled = true;
            mechanics.keyDoorPairs = 1;
            mechanics.portalPairs = 1;
            mechanics.traps = 1;
            mechanics.switchGatePairs = 1;
            const LayoutResult layout = SpecialLayout::place(*base.maze, mechanics, 5U);
            CHECK(layout.status == GenerationStatus::Success);
            CHECK(layout.maze.has_value());
            CHECK(layout.maze->specials().size() == 7);
            CHECK(SpecialLayout::validateLayout(*layout.maze, mechanics));
            for (const SpecialElement& element : layout.maze->specials()) {
                CHECK(element.at != layout.maze->start);
                CHECK(element.at != layout.maze->goal);
            }
        });

        test::check("布局：数量超出限制或格子不够返回明确错误", [] {
            RunControl control;
            const auto base = GenerationService::generateBase(configFor(10, 10, 21U), control);
            CHECK(base.status == GenerationStatus::Success);

            MechanicsConfig tooManyIds;
            tooManyIds.enabled = true;
            tooManyIds.keyDoorPairs = 5;
            const LayoutResult ids = SpecialLayout::place(*base.maze, tooManyIds, 1U);
            CHECK(ids.status == GenerationStatus::InvalidInput);

            MechanicsConfig negative;
            negative.enabled = true;
            negative.traps = -1;
            CHECK(SpecialLayout::place(*base.maze, negative, 1U).status ==
                  GenerationStatus::InvalidInput);

            MechanicsConfig crowded;
            crowded.enabled = true;
            crowded.keyDoorPairs = 4;
            crowded.switchGatePairs = 4;
            crowded.portalPairs = 4;
            crowded.traps = 90;
            const LayoutResult small = SpecialLayout::place(*base.maze, crowded, 1U);
            CHECK(small.status == GenerationStatus::InvalidInput);
            CHECK(!small.message.empty());
        });

        test::check("参数：非法尺寸/越界报错，起终点重合合法", [] {
            RunControl control;

            GenerateConfig zeroRows = configFor(0, 5, 1U);
            CHECK(GenerationService::generateBase(zeroRows, control).status ==
                  GenerationStatus::InvalidInput);

            GenerateConfig huge = configFor(61, 61, 1U);
            CHECK(GenerationService::generateBase(huge, control).status ==
                  GenerationStatus::InvalidInput);

            GenerateConfig outside = configFor(5, 5, 1U);
            outside.start = Position{9, 9};
            CHECK(GenerationService::generateBase(outside, control).status ==
                  GenerationStatus::InvalidInput);

            GenerateConfig same = configFor(5, 5, 1U);
            same.goal = Position{0, 0};
            CHECK(GenerationService::generateBase(same, control).status ==
                  GenerationStatus::Success);
        });

        test::check("取消：预先取消的任务返回 Cancelled 且不产出迷宫", [] {
            RunControl control;
            control.cancel();
            const GenerateResult result =
                GenerationService::generateBase(configFor(10, 10, 3U), control);
            CHECK(result.status == GenerationStatus::Cancelled);
            CHECK(!result.maze.has_value());
        });

        test::check("事件：RunStarted/RunFinished 各一次，序号从 0 连续", [] {
            std::vector<StepEvent> log;
            RunControl control;
            const GenerateResult result = GenerationService::generateBase(
                configFor(8, 8, 4U), control,
                [&log](const StepEvent& event) { log.push_back(event); });
            CHECK(result.status == GenerationStatus::Success);
            CHECK(!log.empty());
            CHECK(log.front().kind == StepKind::RunStarted);
            CHECK(log.back().kind == StepKind::RunFinished);
            for (std::size_t i = 0; i < log.size(); ++i) {
                CHECK(log[i].sequence == i);
                CHECK(log[i].taskId == control.taskId);
                CHECK(log[i].algorithm == std::string("Kruskal"));
            }
            bool sawAccept = false;
            for (const StepEvent& event : log)
                if (event.kind == StepKind::AcceptEdge)
                    sawAccept = true;
            CHECK(sawAccept);
        });

        test::check("事件：配额为 0 时只保留生命周期事件", [] {
            std::vector<StepEvent> log;
            RunControl control;
            control.limits.maxTraceEvents = 0;
            const GenerateResult result = GenerationService::generateBase(
                configFor(6, 6, 9U), control,
                [&log](const StepEvent& event) { log.push_back(event); });
            CHECK(result.status == GenerationStatus::Success);
            CHECK(log.size() == 2);
            CHECK(log.front().kind == StepKind::RunStarted);
            CHECK(log.back().kind == StepKind::RunFinished);
        });

        test::check("难度预设：尺寸随难度变化，自定义不改尺寸", [] {
            CHECK(GenerationService::difficultyPreset(Difficulty::Easy, 1U).rows == 10);
            CHECK(GenerationService::difficultyPreset(Difficulty::Normal, 1U).rows == 20);
            CHECK(GenerationService::difficultyPreset(Difficulty::Hard, 1U).rows == 30);
            CHECK(GenerationService::difficultyPreset(Difficulty::Custom, 1U).rows == 20);

            RunControl control;
            GenerateConfig easy = GenerationService::difficultyPreset(Difficulty::Easy, 100U);
            const GenerateResult result = GenerationService::generateBase(easy, control);
            CHECK(result.status == GenerationStatus::Success);
            CHECK(result.maze->rows() == 10);
            CHECK(result.metrics.deadEndRatio >= 0.0);
        });

        test::check("生成器直接调用：接口入口与统计字段一致", [] {
            RunControl control;
            EventEmitter events(control.taskId, "Prim", {}, control.limits.maxTraceEvents);
            PrimGenerator prim;
            const GenerateResult result =
                prim.generate(configFor(9, 9, 8U, GenerateAlgorithm::Prim), control, events);
            CHECK(result.status == GenerationStatus::Success);
            CHECK(result.metrics.heapPushCount > 0);
            CHECK(result.metrics.heapPopCount > 0);
            CHECK(result.metrics.candidateEdges > 0);
            CHECK(result.metrics.elapsedNs >= 0);

            KruskalGenerator kruskal;
            EventEmitter events2(control.taskId, "Kruskal", {}, 10);
            const GenerateResult k = kruskal.generate(configFor(9, 9, 8U), control, events2);
            CHECK(k.status == GenerationStatus::Success);
            CHECK(k.metrics.findCount > 0);
            CHECK(k.metrics.uniteCount > 0);
        });
    });
}
