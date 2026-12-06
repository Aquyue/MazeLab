
#pragma once

#include "common/StepEvent.h"

#include <QObject>
#include <QTimer>
#include <vector>
#include <cstddef>

class PlaybackController final : public QObject {
    Q_OBJECT

  public:
    explicit PlaybackController(QObject* parent = nullptr);

    void setEvents(std::vector<mazelab::StepEvent> events);

    void start();
    void pause();
    void resume();
    void togglePause();

    void reset();
    void stepForward();

    std::size_t position() const {
        return position_;
    }
    std::size_t size() const {
        return events_.size();
    }

    bool isPaused() const {
        return paused_;
    }

  signals:
    void eventApplied(const mazelab::StepEvent& event);
    void progressChanged(std::size_t current, std::size_t total);

  private:
    void applyOne();

    QTimer timer_;

    std::vector<mazelab::StepEvent> events_;

    std::size_t position_ = 0;

    bool paused_ = false;
};
