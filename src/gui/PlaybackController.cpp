#include "gui/PlaybackController.h"
#include <algorithm>
#include <cmath>
PlaybackController::PlaybackController(QObject* parent) : QObject(parent) {
    timer_.setInterval(25);
    connect(&timer_, &QTimer::timeout, this, &PlaybackController::tick);
}
void PlaybackController::publish(FrameCause cause) {
    cause_ = cause;
    emit progressChanged(position_, size());
    emit frameChanged();
}
void PlaybackController::setEvents(std::vector<mazelab::StepEvent> events) {
    timer_.stop();
    events_ = std::move(events);
    position_ = 0;
    state_ = {};
    budget_ = 0;
    holdMs_ = 0;
    publish(FrameCause::Seek);
}
void PlaybackController::start() {
    if (position_ < size())
        timer_.start();
    publish();
}
void PlaybackController::pause() {
    timer_.stop();
    publish();
}
void PlaybackController::setSpeed(double speed) {
    speed_ = std::clamp(speed, 0.25, 32.0);
}
void PlaybackController::seek(std::size_t target) {
    timer_.stop();
    budget_ = 0;
    holdMs_ = 0;
    target = std::min(target, size());
    if (target < position_) {
        state_ = {};
        position_ = 0;
    }
    while (position_ < target)
        state_.apply(events_[position_++]);
    publish(FrameCause::Seek);
}
void PlaybackController::stepForward() {
    timer_.stop();
    if (position_ >= size()) {
        publish();
        return;
    }
    state_.apply(events_[position_++]);
    holdMs_ = 0;
    publish(FrameCause::Advance);
}
void PlaybackController::tick() {
    if (holdMs_ > 0) {
        holdMs_ -= 25 * speed_;
        return;
    }
    budget_ += speed_;
    const auto count = static_cast<std::size_t>(budget_);
    budget_ -= static_cast<double>(count);
    if (count == 0)
        return;
    for (std::size_t i = 0; i < count && position_ < size(); ++i) {
        state_.apply(events_[position_++]);
        if (state_.transition) {
            const auto& t = *state_.transition;
            if (t.extraCost > 0)
                holdMs_ = 700;
            else if (t.entered != t.after)
                holdMs_ = 450;
            else if (t.fromState && t.afterState &&
                     (t.fromState->keysMask != t.afterState->keysMask ||
                      t.fromState->switchesMask != t.afterState->switchesMask))
                holdMs_ = 300;
            if (holdMs_ > 0)
                break;
        }
    }
    if (position_ == size())
        timer_.stop();
    publish(FrameCause::Advance);
}
