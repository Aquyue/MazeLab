#pragma once
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
namespace mazelab {
struct RunLimits {
    std::size_t maxExpandedStates = 200000;
    std::size_t maxRecursionDepth = 512;
    std::uint64_t timeoutMs = 5000;
    std::size_t maxTraceEvents = 1000000;
};
struct RunControl {
    RunLimits limits;
    std::shared_ptr<std::atomic_bool> cancelFlag = std::make_shared<std::atomic_bool>(false);
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
    static std::string nextTaskId() {
        static std::atomic<std::uint64_t> counter{0};
        return "task-" + std::to_string(counter.fetch_add(1, std::memory_order_relaxed));
    }
    std::string taskId = nextTaskId();
    void cancel() const {
        if (cancelFlag)
            cancelFlag->store(true, std::memory_order_relaxed);
    }
    bool cancelled() const {
        return cancelFlag && cancelFlag->load(std::memory_order_relaxed);
    }
    bool timedOut() const {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now() - started)
                           .count();
        return elapsed >= 0 && static_cast<std::uint64_t>(elapsed) >= limits.timeoutMs;
    }
};
} // namespace mazelab
