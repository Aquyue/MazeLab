#include "gui/ExplorerBridge.h"
#include "common/MazeIO.h"
#include "search/PathUtils.h"
#include "search/StateTransition.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>

namespace mazelab::explorer {
namespace {
bool writeFile(const QString& path, const QByteArray& bytes) {
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size() && file.commit();
}
QString projectPath() {
    const auto overridePath = qEnvironmentVariable("MAZELAB_UE_PROJECT");
    if (!overridePath.isEmpty())
        return QFileInfo(overridePath).absoluteFilePath();
    QDir dir(QCoreApplication::applicationDirPath());
    do {
        auto file = dir.filePath("unreal/MazeLab3D/MazeLab3D.uproject");
        if (QFileInfo(file).isFile())
            return file;
    } while (dir.cdUp());
    return {};
}
QJsonArray position(Position p) {
    return {p.row, p.col, p.floor};
}
QJsonObject state(const SearchState& s) {
    return {{"id", static_cast<qint64>(stateId(s))}, {"pos", position(s.pos)},
            {"keys", static_cast<qint64>(s.keysMask)},
            {"switches", static_cast<qint64>(s.switchesMask)}};
}
QByteArray encodePlayback(const Playback& playback) {
    const auto& search = playback.search;
    QJsonArray events, states, actions;
    for (const auto& event : playback.events) {
        const char* kind = nullptr;
        switch (event.kind) {
        case StepKind::DiscoverState: kind = "Discover"; break;
        case StepKind::SetParent: kind = "Parent"; break;
        case StepKind::ExpandState: kind = "Expand"; break;
        case StepKind::Backtrack: kind = "Backtrack"; break;
        default: continue;
        }
        const auto& s = std::get<StatePayload>(event.payload);
        auto item = state({s.pos, s.keysMask, s.switchesMask});
        item.insert("kind", kind);
        item.insert("sequence", static_cast<qint64>(event.sequence));
        if (s.parentId)
            item.insert("parent", static_cast<qint64>(*s.parentId));
        events.append(item);
    }
    for (const auto& s : search.statePath)
        states.append(state(s));
    for (const auto& move : search.moves)
        actions.append(QJsonObject{{"from", static_cast<qint64>(stateId(move.from))},
                                   {"entered", position(move.entered)},
                                   {"after", static_cast<qint64>(stateId(move.after))},
                                   {"kind", move.stair ? "Stair" : move.teleported ? "Teleport" : "Walk"},
                                   {"cost", move.cost}});
    return QJsonDocument(QJsonObject{
        {"algorithm", toString(playback.algorithm)}, {"status", toString(search.status)},
        {"message", QString::fromStdString(search.message)}, {"events", events},
        {"states", states}, {"actions", actions}, {"steps", static_cast<qint64>(search.steps)},
        {"cost", static_cast<qint64>(search.totalCost)},
        {"discovered", static_cast<qint64>(search.metrics.discoveredStates)},
        {"expanded", static_cast<qint64>(search.metrics.expandedStates)},
        {"elapsedNs", static_cast<qint64>(search.metrics.elapsedNs)},
        {"traceTruncated", search.metrics.traceTruncated}
    }).toJson(QJsonDocument::Compact);
}
} // namespace

Result exportSession(const Maze& maze, const QString& directory, const Playback* playback) {
    if (!maze.validateStructure())
        return {{}, "Invalid maze. Check the wall and mechanism data."};
    const bool multi = maze.floors() > 1;
    if (multi && !playback)
        return {{}, "The four-floor session requires a search result."};
    if (playback && playback->search.status == SearchStatus::Success &&
        (!PathUtils::validate(maze, playback->search) ||
         playback->search.statePath.front() != StateTransition::initialState(maze)))
        return {{}, "The reference path could not be validated."};
    if (directory.isEmpty() || !QDir().mkpath(directory))
        return {{}, "Cannot create the 3D session folder."};
    QTemporaryDir dir(QDir(directory).absoluteFilePath("maze-XXXXXX"));
    if (!dir.isValid() ||
        !writeFile(dir.filePath("maze.json"), QByteArray::fromStdString(MazeIO::serialize(maze))))
        return {{}, "Could not write maze.json."};
    // Exactly one square per cell. Items and the player are drawn live in UMG.
    constexpr int unit = 24;
    QJsonArray maps;
    for (int floor = 0; floor < maze.floors(); ++floor) {
        QImage image(unit * maze.cols(), unit * maze.rows(), QImage::Format_RGB32);
        image.fill(QColor("#14202e"));
        QPainter map(&image);
        map.setPen(QPen(QColor("#ead8aa"), 3, Qt::SolidLine, Qt::SquareCap));
        for (int r = 0; r < maze.rows(); ++r) {
            for (int c = 0; c < maze.cols(); ++c) {
                const Position p{r, c, floor};
                const int x = unit * c, y = unit * r;
                if (!maze.contains(p))
                    map.fillRect(x, y, unit, unit, QColor("#080d13"));
                if (!maze.canMove(p, Direction::Up))
                    map.drawLine(x, y, x + unit, y);
                if (!maze.canMove(p, Direction::Left))
                    map.drawLine(x, y, x, y + unit);
            }
        }
        map.drawRect(1, 1, image.width() - 3, image.height() - 3);
        map.end();
        const auto name = multi ? QString("map-%1.png").arg(floor) : QString("map.png");
        if (!image.save(dir.filePath(name)))
            return {{}, "Could not write the minimap PNG."};
        maps.append(name);
    }
    QJsonObject manifest{{"version", playback ? 2 : 1}, {"maze", "maze.json"}, {"startMode", "restart"}};
    if (playback) {
        manifest.insert("maps", maps);
        manifest.insert("mode", playback->mode == Mode::Explore ? "Explore" : "AlgorithmView");
        manifest.insert("playback", "playback.json");
        if (!writeFile(dir.filePath("playback.json"), encodePlayback(*playback)))
            return {{}, "Could not write search playback."};
    } else
        manifest.insert("map", "map.png");
    const auto path = dir.filePath("session.json");
    if (!writeFile(path, QJsonDocument(manifest).toJson()))
        return {{}, "Could not finalize the 3D session."};
    dir.setAutoRemove(false);
    return {path, {}};
}

Result launch(const Maze& maze, const Playback* playback) {
    const auto overrideExe = qEnvironmentVariable("MAZELAB_3D_EXE");
    QString executable = overrideExe;
    const auto project = projectPath();
    const auto editor = QDir(qEnvironmentVariable("MAZELAB_UE_ROOT", "F:/UE/UE_5.7"))
                            .filePath("Engine/Binaries/Win64/UnrealEditor.exe");
    const QFileInfo editorModule(QFileInfo(project).absoluteDir().filePath(
        "Binaries/Win64/UnrealEditor-MazeLab3D.dll"));
    if (executable.isEmpty()) {
        QDir root(QCoreApplication::applicationDirPath());
        do {
            for (const auto& relative :
                 {"MazeLab3D/MazeLab3D.exe", "dist/MazeLab3D/Windows/MazeLab3D.exe"}) {
                auto candidate = root.filePath(relative);
                if (QFileInfo(candidate).isFile()) {
                    executable = candidate;
                    break;
                }
            }
            if (!executable.isEmpty())
                break;
        } while (root.cdUp());
        if (playback && !project.isEmpty() && editorModule.isFile() && QFileInfo(editor).isFile()) {
            const QFileInfo packagedModule(QFileInfo(executable).absoluteDir().filePath(
                "MazeLab3D/Binaries/Win64/MazeLab3D.exe"));
            if (!packagedModule.isFile() || packagedModule.lastModified() < editorModule.lastModified())
                executable.clear();
        }
    }
    if (!overrideExe.isEmpty() && !QFileInfo(executable).isFile())
        return {{}, "MAZELAB_3D_EXE does not point to a runnable MazeLab3D.exe."};
    QStringList args;
    if (executable.isEmpty()) {
        executable = editor;
        if (!QFileInfo(executable).isFile())
            return {{}, "Install the 3D runtime or set MAZELAB_UE_ROOT for editor development."};
        if (project.isEmpty() || !QFileInfo(project).isFile())
            return {
                {},
                "Set MAZELAB_UE_PROJECT to MazeLab3D.uproject or install the packaged runtime."};
        if (!editorModule.isFile())
            return {{}, "Build MazeLab3D with tools/build_3d.ps1."};
        args << project << "/Game/Maps/Dungeon?game=/Script/MazeLab3D.MazeDungeonGameMode"
             << "-game";
    }
    const auto sessions = project.isEmpty()
                              ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
                                    "/3D/sessions"
                              : QFileInfo(project).absoluteDir().filePath("Saved/Sessions");
    auto result = exportSession(maze, sessions, playback);
    if (!result)
        return result;
    args << "-MazeSession=" + QDir::toNativeSeparators(result.session) << "-windowed"
         << "-ResX=1280" << "-ResY=800" << "-NoSplash";
    if (!project.isEmpty()) {
        auto folder = QFileInfo(project).absoluteDir();
        if (folder.mkpath("Saved"))
            writeFile(folder.filePath("Saved/LastSession.txt"), result.session.toUtf8());
    }
    QProcess process;
    process.setProgram(executable);
    process.setWorkingDirectory(QFileInfo(executable).absolutePath());
    process.setArguments(args);
    if (!process.startDetached())
        result.error = "Cannot launch the MazeLab 3D runtime.";
    return result;
}
} // namespace mazelab::explorer
