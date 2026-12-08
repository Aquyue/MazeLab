#pragma once
#include "common/Maze.h"
#include "common/StepEvent.h"
#include "search/SearchTypes.h"
#include <QString>

namespace mazelab::explorer {
struct Result {
    QString session;
    QString error;
    explicit operator bool() const {
        return error.isEmpty() && !session.isEmpty();
    }
};
enum class Mode { Explore, AlgorithmView };
struct Playback {
    Mode mode = Mode::Explore;
    SolveAlgorithm algorithm = SolveAlgorithm::BfsIterative;
    SearchResult search;
    std::vector<StepEvent> events;
};
Result exportSession(const Maze& maze, const QString& directory, const Playback* playback = nullptr);
Result launch(const Maze& maze, const Playback* playback = nullptr);
} // namespace mazelab::explorer
