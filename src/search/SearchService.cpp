#include "search/SearchService.h"
#include "search/BfsSolver.h"
#include "search/DfsSolver.h"
#include "search/AStarSolver.h"
namespace mazelab {
SearchResult SearchService::solve(const Maze& m, const SolveConfig& c, RunControl& r, StepSink s) {
    switch (c.algorithm) {
    case SolveAlgorithm::BfsIterative:
    case SolveAlgorithm::BfsRecursive:
        return BfsSolver{}.solve(m, c, r, std::move(s));
    case SolveAlgorithm::DfsIterative:
    case SolveAlgorithm::DfsRecursive:
        return DfsSolver{}.solve(m, c, r, std::move(s));
    case SolveAlgorithm::AStar:
        return AStarSolver{}.solve(m, c, r, std::move(s));
    }
    SearchResult result;
    result.status = SearchStatus::InvalidInput;
    result.message = "unknown solve algorithm";
    return result;
}
ValidationResult SearchService::validateSolvable(const Maze& m, RunControl& r) {
    auto result = solve(m, SolveConfig{}, r);
    return {result.status, result.message};
}
HintResult SearchService::hint(const Maze& m, const SearchState& current, RunControl& r) {
    SolveConfig c;
    c.initialState = current;
    for (const auto& e : m.specials())
        if (e.kind == SpecialKind::Trap) {
            c.algorithm = SolveAlgorithm::AStar;
            break;
        }
    auto result = solve(m, c, r);
    return {result.status,
            result.moves.empty() ? std::nullopt : std::optional<Move>{result.moves.front()},
            result.message};
}
} // namespace mazelab
