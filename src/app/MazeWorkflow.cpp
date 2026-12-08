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
    return finishBase(GenerationService::generateBase(config.generation, control, std::move(sink)),
                      config.mechanics, control);
}
WorkflowResult MazeWorkflow::generateFourFloors(const WorkflowConfig& config, RunControl& control) {
    return finishBase(GenerationService::generateFourFloors(config.generation, control),
                      config.mechanics, control);
}
WorkflowResult MazeWorkflow::finishBase(GenerateResult generated, const MechanicsConfig& mechanics,
                                        RunControl& control) {
    WorkflowResult result;
    try {
        result.base = std::move(generated);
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
        const auto structure = base.validateBase();
        if (!structure || !base.specials().empty()) {
            result.status = GenerationStatus::InvalidInput;
            result.message = "Expected a valid base maze without special elements";
            return result;
        }
        // Every retry starts with the same unmodified base walls.
        const std::size_t attempts = mechanics.enabled ? 20 : 1;
        std::size_t constructionFailures = 0, noPathFailures = 0;
        std::string lastFailure;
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
            auto validate = [&](const Maze& candidate) -> ProgressionValidation {
                auto checked = SearchService::validateSolvable(candidate, control);
                result.validationStatus = checked.status;
                if (checked.status == SearchStatus::NoPath) {
                    ++noPathFailures;
                    lastFailure = checked.message;
                    return {GenerationStatus::LayoutUnsolvable, checked.message};
                }
                return {generationStatus(checked.status), checked.message};
            };
            if (!mechanics.enabled) {
                const auto checked = validate(base);
                result.status = checked.status == GenerationStatus::LayoutUnsolvable
                                    ? GenerationStatus::InternalError : checked.status;
                result.message = checked.message;
                if (checked)
                    result.maze = base;
                return result;
            }
            ++result.layoutAttempts;
            result.layoutSeed = seed;
            const auto priorNoPath = noPathFailures;
            auto layout = SpecialLayout::place(base, mechanics, seed, &control, validate);
            if (layout.status == GenerationStatus::LayoutUnsolvable) {
                if (noPathFailures == priorNoPath) {
                    ++constructionFailures;
                    lastFailure = layout.message;
                }
                continue;
            }
            result.status = layout.status;
            result.message = std::move(layout.message);
            result.maze = std::move(layout.maze);
            return result;
        }
        result.status = GenerationStatus::LayoutUnsolvable;
        result.message =
            "Unable to build a valid mechanism layout after " +
            std::to_string(result.layoutAttempts) +
            " attempts (construction failures: " + std::to_string(constructionFailures) +
            ", verified NoPath: " + std::to_string(noPathFailures) +
            "). Last reason: " + lastFailure;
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
