#include "gui/ExplorerBridge.h"
#include "app/MazeWorkflow.h"
#include "search/SearchService.h"
#include "common/MazeIO.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <iostream>
#include <stdexcept>
using namespace mazelab;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(#x);                                                          \
    } while (false)
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir temp;
    CHECK(temp.isValid());
    const auto dest = argc > 1 ? app.arguments().at(1) : temp.filePath(QStringLiteral("探索 test"));
    auto verify = [&](const Maze& maze) {
        auto result = explorer::exportSession(maze, dest);
        CHECK(result);
        QFile file(result.session);
        CHECK(file.open(QIODevice::ReadOnly));
        auto json = QJsonDocument::fromJson(file.readAll()).object();
        CHECK(json["startMode"] == "restart" && json["version"] == 1);
        auto dir = QFileInfo(file).absoluteDir();
        auto copy = MazeIO::load(dir.filePath(json["maze"].toString()));
        CHECK(copy && MazeIO::serialize(*copy.maze) == MazeIO::serialize(maze));
        QImage map(dir.filePath(json["map"].toString()));
        CHECK(map.size() == QSize(maze.cols() * 24, maze.rows() * 24));
        for (int r = 0; r < maze.rows(); ++r)
            for (int c = 0; c < maze.cols(); ++c) {
                CHECK((map.pixelColor(c * 24, r * 24 + 12).red() < 100) ==
                      maze.canMove({r, c}, Direction::Left));
                CHECK((map.pixelColor(c * 24 + 12, r * 24).red() < 100) ==
                      maze.canMove({r, c}, Direction::Up));
            }
        std::cout << result.session.toStdString() << '\n';
        return result.session;
    };
    auto demo = MazeIO::load(QStringLiteral(MAZELAB_SOURCE_DIR "/data/demo_mechanics.maze.json"));
    CHECK(demo);
    auto first = verify(*demo.maze);
    Maze line(1, 10);
    for (int i = 1; i < 10; ++i)
        line.openPassage({0, i - 1}, {0, i});
    line.setSpecial({SpecialKind::Key, {0, 1}});
    line.setSpecial({SpecialKind::Door, {0, 2}});
    line.setSpecial({SpecialKind::Switch, {0, 3}});
    line.setSpecial({SpecialKind::Gate, {0, 4}});
    line.setSpecial({SpecialKind::Trap, {0, 5}, 0, 4});
    line.setSpecial({SpecialKind::Portal, {0, 6}});
    line.setSpecial({SpecialKind::Portal, {0, 8}});
    auto mechanical = verify(line);
    CHECK(mechanical != first && QFileInfo::exists(first));
    QFile mechanicExpected(QFileInfo(mechanical).absoluteDir().filePath("expected.txt"));
    CHECK(mechanicExpected.open(QIODevice::WriteOnly));
    mechanicExpected.write("RRRLRRLRRRRR\n11 15\n");
    int caseIndex = 0;
    for (auto algorithm :
         {GenerateAlgorithm::Kruskal, GenerateAlgorithm::Prim, GenerateAlgorithm::Kruskal}) {
        WorkflowConfig config;
        config.generation.algorithm = algorithm;
        config.generation.seed = algorithm == GenerateAlgorithm::Kruskal ? 42u : 1234u;
        config.mechanics.enabled = caseIndex++ < 2;
        if (!config.mechanics.enabled) {
            config.generation.rows = 12;
            config.generation.cols = 18;
        }
        RunControl run;
        auto generated = MazeWorkflow::generate(config, run);
        CHECK(generated.maze && generated.status == GenerationStatus::Success);
        auto path = verify(*generated.maze);
        auto solution = SearchService::solve(*generated.maze, {}, run);
        CHECK(solution.status == SearchStatus::Success);
        QByteArray route;
        for (const auto& step : solution.moves) {
            const auto from = step.from.pos;
            const auto to = step.entered;
            route += to.row < from.row   ? 'U'
                     : to.row > from.row ? 'D'
                     : to.col > from.col ? 'R'
                                         : 'L';
        }
        QFile expected(QFileInfo(path).absoluteDir().filePath("expected.txt"));
        CHECK(expected.open(QIODevice::WriteOnly));
        expected.write(route + "\n" + QByteArray::number(qint64(solution.steps)) + " " +
                       QByteArray::number(qint64(solution.totalCost)) + "\n");
    }
    line.removeSpecial({0, 1});
    CHECK(!explorer::exportSession(line, dest));
    qputenv("MAZELAB_3D_EXE", temp.filePath("missing.exe").toUtf8());
    CHECK(!explorer::launch(*demo.maze));
    const bool maxCase = app.arguments().contains("--max-four-floor");
    for (int scenario = 0; scenario < (maxCase ? 4 : 3); ++scenario) {
        WorkflowConfig config;
        const int size = scenario == 3 ? 30 : 12;
        config.generation.rows = config.generation.cols = size;
        config.generation.seed = scenario == 0 ? 42 : 20;
        config.generation.algorithm = scenario == 0 ? GenerateAlgorithm::Kruskal : GenerateAlgorithm::Prim;
        config.mechanics.enabled = scenario > 0;
        RunControl run;
        auto generated = MazeWorkflow::generateFourFloors(config, run);
        CHECK(generated.maze && generated.status == GenerationStatus::Success);
        explorer::Playback playback;
        playback.algorithm = SolveAlgorithm::AStar;
        playback.mode = scenario >= 2 ? explorer::Mode::AlgorithmView : explorer::Mode::Explore;
        run = RunControl{};
        playback.search = SearchService::solve(*generated.maze, {playback.algorithm, {}}, run,
            [&](const StepEvent& event) { playback.events.push_back(event); });
        CHECK(playback.search.status == SearchStatus::Success);
        const auto result = explorer::exportSession(*generated.maze, dest, &playback);
        CHECK(result);
        QFile file(result.session);
        CHECK(file.open(QIODevice::ReadOnly));
        const auto manifest = QJsonDocument::fromJson(file.readAll()).object();
        CHECK(manifest["version"] == 2 &&
              manifest["mode"] == (scenario >= 2 ? "AlgorithmView" : "Explore"));
        const auto dir = QFileInfo(file).absoluteDir();
        const auto maps = manifest["maps"].toArray();
        CHECK(maps.size() == 4);
        for (const auto& map : maps)
            CHECK(QImage(dir.filePath(map.toString())).size() == QSize(24 * size, 24 * size));
        QFile search(dir.filePath(manifest["playback"].toString()));
        CHECK(search.open(QIODevice::ReadOnly));
        const auto replay = QJsonDocument::fromJson(search.readAll()).object();
        CHECK(replay["actions"].toArray().size() == qsizetype(playback.search.steps));
        CHECK(replay["states"].toArray().size() == qsizetype(playback.search.steps + 1));
        CHECK(!replay["events"].toArray().isEmpty());
        if (app.arguments().contains("--four-floor") || maxCase)
            std::cout << result.session.toStdString() << '\n';
    }
}
