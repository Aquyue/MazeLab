
#include "gui/PlaybackController.h"

#include <utility>

PlaybackController::PlaybackController(QObject* parent) : QObject(parent) {

    timer_.setInterval(25);

    connect(&timer_, &QTimer::timeout, this, &PlaybackController::applyOne);
}

void PlaybackController::setEvents(std::vector<mazelab::StepEvent> events) {

    timer_.stop();

    events_ = std::move(events);

    position_ = 0;
    paused_ = false;

    emit progressChanged(position_, events_.size());
}

void PlaybackController::start() {

    if (position_ >= events_.size()) {
        timer_.stop();
        paused_ = false;
        return;
    }

    paused_ = false;
    timer_.start();
}

void PlaybackController::pause() {

    if (timer_.isActive()) {
        timer_.stop();
        paused_ = true;
    }
}

void PlaybackController::resume() {

    if (!paused_ || position_ >= events_.size()) {
        return;
    }

    paused_ = false;
    timer_.start();
}

void PlaybackController::togglePause() {

    if (timer_.isActive()) {
        pause();
    } else if (paused_) {
        resume();
    }
}

void PlaybackController::reset() {

    timer_.stop();

    position_ = 0;
    paused_ = false;

    emit progressChanged(position_, events_.size());
}

void PlaybackController::stepForward() {

    timer_.stop();

    paused_ = position_ < events_.size();

    applyOne();
}

void PlaybackController::applyOne() {

    if (position_ >= events_.size()) {
        timer_.stop();
        paused_ = false;
        return;
    }

    emit eventApplied(events_[position_++]);

    emit progressChanged(position_, events_.size());

    if (position_ >= events_.size()) {
        timer_.stop();
        paused_ = false;
    }
}
