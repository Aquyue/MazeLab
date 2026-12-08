# Mandatory mechanism layouts

Updated: 2026-12-07. This change preserves the current Explore / Algorithm Lab UI, five solvers, movement rules and JSON schema.

## Construction

`SpecialLayout::place(base, mechanics, layoutSeed, RunControl* = nullptr)` keeps the three-argument source API. When controls are requested it works on a perfect base wall graph, finds the unique start-goal path and chooses ordered interior barrier cells: all key/door stages, then switch/gate stages, with ascending IDs. Every stage requires a side-branch leaf in the interval before its barrier. A linear graph or insufficiently branched path honestly returns `LayoutUnsolvable`.

Path attachment indices and suffix-feasibility DP select a bounded plan in O(number of stages * main-path length), without enumerating barrier combinations or calling a solver for every combination. Degree-two barriers, interior feasible positions and deeper branches are preferences. Higher-degree barriers are supported: removing a gate cell may create additional components beyond the ordinary start/middle/end regions. All components are computed from the actual wall graph.

Keys and switches are sampled from eligible branch leaves. Switches toggle on entry as before; placing them at leaves permits activation followed by a return without a forced second activation. Required detour corridors are reserved from portal endpoints. Portal pairs stay within one component after all critical gate cells are removed; distant endpoints are preferred. Traps are sampled from shuffled free cells and rotated among available regions. Counts, IDs, penalties, walls and endpoints are never silently changed.

One layout seed permits at most 24 topological proposals to fit portal and control requirements. Random sampling uses a local mt19937 and explicit bounded sampling/Fisher-Yates on stable candidate order. Repeated seeds reproduce the same layout. Seeds are not promised to produce pairwise distinct maps when candidate choices are limited.

## Validation boundaries

- `validateLayout` remains a general structure/count check and accepts older maps according to the original model rules.
- `validateProgression` checks the new generation quality: ordered mandatory barriers, branch controls in the preceding component, trigger reachability with future barriers closed, and portal-region isolation. It relaxes other door/gate requirements while retaining actual automatic portal entry/landing. If the goal is unreachable with a target cell blocked even in this relaxed graph, that barrier is necessary in the full state graph.
- `MazeWorkflow` still calls the real `SearchService::validateSolvable` with full key/switch/portal/trap semantics before exposing any final map.
- No new restriction is added to `Maze::validateStructure` or `MazeIO`; older valid maps remain loadable and solvable.

## Failure and budget handling

Bad counts, IDs or insufficient raw cell capacity produce `InvalidInput`. A valid request that cannot fit staged side branches, region-safe portals or other topology requirements produces `LayoutUnsolvable`. Cancel and timeout checks run inside topology traversals, planning and placement, using the existing task budget.

The workflow keeps the same base walls and derives seeds as `base.actualConfig.seed + attempt * 0x85EBCA6Bu`, attempt 0..19. Construction `LayoutUnsolvable` and verified `NoPath` are retryable. Cancellation, resource limits and internal errors are terminal. Final diagnostics separate construction failures from real solver NoPath results. `layoutAttempts` counts layout calls; `layoutSeed` identifies the last attempted call, including its bounded internal proposals. `validationStatus` is empty when no full-state solve ran, otherwise it preserves the last real solver status.

The GUI installs maps only on Success, so a failed generation leaves the previous playable map intact. New messages are English. Small, linear or coincident-endpoint maps can still be used without controls; not every valid dimension can accommodate a mandatory-control puzzle.

## Verification and examples

Run the existing build script from the repository root:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\build_gui.ps1 -Configuration Release
```

There are now ten CTest suites, including the original nine and `test_layout`. The new suite independently seals each critical gate in a validation copy, relaxes other barriers and runs the unchanged solver with actual portals retained. It also audits full-state solutions, genuine return visits, reproducibility, layout variation, four-pair configurations with degree-four cut cells, no-control/portal-only cases, impossible inputs, shared cancellation/timeout and accurate retry diagnostics. The existing GUI suite gains a generation-failure preservation check; its earlier cases remain intact.

Batch coverage: Kruskal and Prim, Custom sizes 10/20/30/60 with input seeds 0..7, plus Easy/Normal/Hard with input seed 42: 70 cases. The measured batch passed 70/70 with zero construction or resource failures. Expected linear/insufficient-branch failures are tested separately. This finite batch does not guarantee success for all seeds or all dimensions.

Detailed CSV and reproducible exported maps are generated under the ignored `build-gui/layout-checks/` directory.

| Generator | Size | Difficulty | Input seed | Observed required entry order in a verified BFS solution |
|---|---|---|---|---|
| Kruskal | 10 x 10 | Custom | 42 | Key 1 (0,2), Door 1 (2,2), Switch 1 (0,5), Gate 1 (5,7) |
| Prim | 10 x 10 | Custom | 42 | Key 1 (0,9), Door 1 (8,4), Switch 1 (9,5), Gate 1 (9,7) |

The exact entry indices, input/map/layout seeds, solution steps/cost and portal/trap visits are included in the generated example text files. They are measured results rather than hardcoded placement rules. After generation, select Algorithm Lab to inspect the real traces; recursive solvers retain their existing safety limits on large state graphs.
