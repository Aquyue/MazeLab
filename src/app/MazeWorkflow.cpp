#include "app/MazeWorkflow.h"
#include "generation/SpecialLayout.h"
#include "search/SearchService.h"
#include <exception>
namespace mazelab {
namespace {
GenerationStatus generationStatus(SearchStatus status) {
    switch (status) {
    case SearchStatus::Success:
        return GenerationStatus::Success;
    case SearchStatus::Cancelled:
        return GenerationStatus::Cancelled;
    case SearchStatus::ResourceLimit:
        return GenerationStatus::ResourceLimit;
    case SearchStatus::InvalidInput:
        return GenerationStatus::InvalidInput;
    default:
        return GenerationStatus::InternalError;
    }
}
} // namespace
WorkflowResult MazeWorkflow::generate(const WorkflowConfig& config, RunControl& control,
                                      StepSink sink) {
    WorkflowResult result;
    try {
        result.base = GenerationService::generateBase(config.generation, control, std::move(sink));
        result.status = result.base.status;
        result.message = result.base.message;
        if (result.status != GenerationStatus::Success)
            return result;
        if (!result.base.maze) {
            result.status = GenerationStatus::InternalError;
            result.message = "generation returned success without a maze";
            return result;
        }
        const auto& base = *result.base.maze;
        // Every retry starts with the same unmodified base walls.
        const std::size_t attempts = config.mechanics.enabled ? 20 : 1;
        for (std::size_t attempt = 0; attempt < attempts; ++attempt) {
            if (control.cancelled()) {
                result.status = GenerationStatus::Cancelled;
                result.message = "workflow cancelled";
                return result;
            }
            if (control.timedOut()) {
                result.status = GenerationStatus::ResourceLimit;
                result.message = "workflow timeoutMs reached";
                return result;
            }
            auto seed =
                result.base.actualConfig.seed + static_cast<std::uint32_t>(attempt) * 0x85EBCA6Bu;
            std::optional<Maze> candidate;
            if (config.mechanics.enabled) {
                ++result.layoutAttempts;
                result.layoutSeed = seed;
                auto layout = SpecialLayout::place(base, config.mechanics, seed);
                if (layout.status != GenerationStatus::Success) {
                    result.status = layout.status;
                    result.message = layout.message;
                    return result;
                }
                if (!layout.maze) {
                    result.status = GenerationStatus::InternalError;
                    result.message = "layout returned success without a maze";
                    return result;
                }
                candidate = std::move(layout.maze);
            } else
                candidate = base;
            auto valid = SearchService::validateSolvable(*candidate, control);
            result.validationStatus = valid.status;
            if (valid.status == SearchStatus::Success) {
                result.status = GenerationStatus::Success;
                result.maze = std::move(candidate);
                result.message.clear();
                return result;
            }
            if (valid.status != SearchStatus::NoPath) {
                result.status = generationStatus(valid.status);
                result.message = valid.message;
                return result;
            }
            if (!config.mechanics.enabled) {
                result.status = GenerationStatus::InternalError;
                result.message = "generated base unexpectedly has no path";
                return result;
            }
        }
        result.status = GenerationStatus::LayoutUnsolvable;
        result.message = "all 20 mechanism layouts were verified NoPath";
    } catch (const std::exception& e) {
        result.status = GenerationStatus::InternalError;
        result.message = e.what();
        result.maze.reset();
    } catch (...) {
        result.status = GenerationStatus::InternalError;
        result.message = "unknown workflow exception";
        result.maze.reset();
    }
    return result;
}
} // namespace mazelab
