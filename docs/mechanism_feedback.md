# Mechanism feedback and replay

Implemented 2026-12-07. The requested algorithm-specific visual redesign is excluded: existing BFS/DFS/A* visualization styles and score display remain in place.

## Stable state and effects

`MechanismFeedback` maps real moves or rejected directions to display data without mutating the maze. Keys animate only on a newly acquired mask bit. Matching doors flash and Inventory gains a pixel key icon. Switches toggle both ways; gates interpolate their opening while passability already follows the real mask. Blocked-door feedback requires an open wall passage and a missing key. Repeated blocked input does not restart a live shake. Trap text uses actual extra cost (`Move.cost - 1`); portal endpoints use `entered` and `after`.

`MazeView` owns one non-blocking timer and at most one active effect. New feedback replaces old feedback. Animation callbacks never change inventory, costs, masks or position. Hint computation does not produce interaction effects.

## Trace context

`MechanismPayload` adds optional `fromState` and `afterState` snapshots. `SearchInternals` records them for genuine candidate transitions and final `PathStep` events, with the final path's actual prefix cost. Search order, heuristic and result computation are unchanged.

`ReplayState.current` is the algorithm focus. A mechanism event exposes the complete candidate `afterState` through `viewedState()`, labelled `Transition Preview`. Masks are never accumulated across branches. The next event restores the current focus unless it advances to another state. Final path events carry their own complete state. Legacy events lacking context are marked incomplete and never used to invent masks.

## Controls

Normal playback holds recorded mechanism events briefly for readability (300 ms keys/switches, 450 ms portals, 700 ms traps, scaled by playback speed), without reordering events. Pause freezes effects; Step presents a deterministic keyframe. Seek restores the same stable event prefix and clears transient effects instead of replaying earlier animations. Map changes, restart, reset, task cancellation and mode switches clear old feedback. A paused switch effect displays an intermediate gate keyframe; seek displays the settled gate state.

## Verification and examples

All original ten suites are retained and `test_feedback` is added. Core checks cover matching IDs, repeated collection, toggles, walls vs locks, actual trap cost, real trace transitions, complete masks, validated final paths and identical results/non-timing counters with and without trace collection. GUI checks use actual keyboard movement against GameController, all five solver traces, seeking, cleanup, hint isolation and real New Maze generation.

Generate Kruskal or Prim with **10 x 10 / Custom / input seed 42 / special elements enabled**. Their verified BFS solutions encounter the key, door, switch, gate, trap and portal. Layout details are in [layout_progression.md](layout_progression.md). In Algorithm Lab, Run then Pause/Step or seek to inspect `Current State`, `Transition Preview` and `Final Path`.

Native GUI screenshots: `build-gui/gui-checks/feedback-windows/`, including key-inventory, locked-door, switch-gate-opening, switch-gate-closing, trap-cost, portal-entry-exit, lab-key-transition, and Kruskal42/Prim42 examples. The small 3 x 8 fixture is a legal hand-built interaction test map, not a generated mandatory-layout puzzle.

Build and run:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\build_gui.ps1 -Configuration Release
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\run_gui.ps1 -Configuration Release
```

At high speed, effects can be shortened by the next displayed state. Missing or truncated traces retain explicit incomplete status.

Measured verification: Release build succeeded; CTest passed 11/11 suites. The Windows native GUI test also passed, including both generated seed-42 examples, manual interactions, five-algorithm state replay, both window sizes, and task cancellation. No new C++ compiler warnings were emitted in the final build. The existing deployment script reports optional Qt deployment warnings about DX12 compiler DLLs and VCINSTALLDIR; the native Qt Widgets executable was verified successfully.
