#pragma once
#include "gui/ReplayState.h"
#include <QObject>
#include <QTimer>
class PlaybackController final : public QObject {
    Q_OBJECT
  public:
    explicit PlaybackController(QObject* parent = nullptr);
    void setEvents(std::vector<mazelab::StepEvent> events);
    void start();
    void pause();
    void resume() {
        start();
    }
    void togglePause() {
        if (isPlaying())
            pause();
        else
            start();
    }
    void reset() {
        seek(0);
    }
    void stepForward();
    void seek(std::size_t position);
    void setSpeed(double speed);
    std::size_t position() const {
        return position_;
    }
    std::size_t size() const {
        return events_.size();
    }
    bool isPaused() const {
        return !timer_.isActive() && position_ < size();
    }
    bool isPlaying() const {
        return timer_.isActive();
    }
    enum class FrameCause { Refresh, Advance, Seek };
    FrameCause frameCause() const {
        return cause_;
    }
    const ReplayState& state() const {
        return state_;
    }
  signals:
    void frameChanged();
    void progressChanged(std::size_t current, std::size_t total);

  private:
    void tick();
    void publish(FrameCause cause = FrameCause::Refresh);
    QTimer timer_;
    std::vector<mazelab::StepEvent> events_;
    ReplayState state_;
    std::size_t position_ = 0;
    double speed_ = 1.0, budget_ = 0.0, holdMs_ = 0;
    FrameCause cause_ = FrameCause::Refresh;
};
