# New Maze generation preview

## Interaction

The page uses the project's existing Pixelify Sans font for `MAZELAB | NEW MAZE`, algorithm names and inspector titles. A compact toolbar shows the real dimensions, difficulty, input seed and comparison mode. Settings opens the original production controls in a small popup: Difficulty, Rows, Columns, Seed, Include Special Elements and Compare Inputs. Edits still apply automatically after the existing 300 ms debounce; validation messages remain visible when needed. Long mode descriptions and Identical Walls information are in tooltips.

Both algorithm panels have the same width and aligned headings, canvases, graphical structures and legends. Clicking a panel or its radio selects the cached map without changing playback or seeds. The selected panel has one thin gold border. Canvas backgrounds and component colors use the existing dark blue-grey and muted gold palette; no textures, artwork or extra fonts are introduced.

Kruskal colors are stable by the real DSU root. The compact structure view shows current Find Root, Path Compression, Union or Edge Rejected activity. Arrows are drawn only when the displayed nodes have that actual parent relation; equal roots are shown as equality. These arrows never represent maze passages. Prim shows the growing region and actual heap frontier. The local heap tree draws array indices 0, 1 and 2, with actual edge IDs and weights, plus the changed indices or popped entry. Push / Pop / Swap frames are explicitly labelled adjusting. Heap events highlight their actual observed edge in the maze, including newly pushed frontier edges.

Details is collapsed by default and opens a separate modeless inspector without changing either canvas size. It retains input and actual seeds, candidate index/count, base distance, current edge, root IDs, generation metrics, **every** DSU parent link or heap array entry, and the real event position. It does not truncate arrays to the first visible nodes. The inspector scrolls and updates from the current replay frame. Heavy full-array formatting is performed only while the inspector is open.

The unified bottom toolbar provides icon buttons for Play / Pause, Step, Reset and Skip, real progress plus seek, synchronization mode and speed, then Cancel / Use. Buttons size to their content; groups wrap on narrower windows. Speed's tooltip states that playback speed does not measure algorithm speed. The page and structure diagrams use a compact layout at smaller sizes to prevent overlap.

Accepted Edges advances each side to the next OpenPassage boundary, including preceding find, union, rejection and heap operations. The faster side waits at the boundary. A logical Step animates those micro-events and pauses. Event by Event consumes one real event per side; the event counts are not equivalent computation work. Changing synchronization resets presentation on the same batch. Reset never creates a new seed.

The preview remains Base Maze Generation. With Special Elements enabled, Use applies the existing mechanism layout and full-state validation to the selected cached base. Failure preserves the installed map and reports the existing detailed reason.

## Reproducibility and ownership

A blank seed is resolved exactly once when a valid preview request is established, written into the Seed field, and stored in immutable GenerationPreview::input. Random explicitly changes the request. Difficulty, size, seed and input mode edits immediately invalidate adoption, clear the previous preview, cancel the running task, and debounce a replacement. Radio selection and the Special Elements option do not change the base inputs.

Only one generation worker can be active per dialog. Each batch has a revision; stale completions cannot publish. The algorithms run sequentially, each with an independently started RunControl and identical RunLimits, sharing only the cancellation flag. No algorithm's time budget is restarted during candidate selection or trace recording. Defaults remain 5 seconds, 200000 considered states and 1000000 trace events per algorithm. Closing or cancelling stops the debounce and cancels the worker.

Each side calls GenerationService::generateBase with the actual requested difficulty. The pre-existing ten-candidate selection and seed derivation stay intact; GenerationService::compare, which forces Custom, is not used. GenerateResult retains candidateCount, selectedCandidateIndex, actualConfig and metrics.

MainWindow passes the chosen GenerateResult to MazeWorkflow::finishBase. That entry validates the base, then reuses exactly the same existing layout and full-state validation code as MazeWorkflow::generate. It never calls a generator, and never passes actualConfig.seed back through generationSeed. The layout budget is a separate post-processing task, with the existing maximum 20 attempts on the same wall graph and existing layout seed derivation. The original generate API remains compatible.

## Replay invariants and limitations

GenerationReplayState and GenerationTimeline are independent of the search ReplayState and PlaybackController. Walls change only on OpenPassage, never twice for AcceptEdge and OpenPassage. DSU parent links are internal data and never carved as corridors. Prim heap swaps use the observed array indices and entry identities; HeapPop removes the recorded final slot after the generator's actual swap-with-last. The displayed edge endpoints use stable row-major IDs and the event's directed target, without rerunning the algorithm.

Seek reconstructs the exact event prefix. Truncated traces stay explicitly incomplete; Skip to End may display the separately validated final walls, while the structure inspector remains labelled as an incomplete snapshot. No missing events are synthesized. Large maps naturally have dense cells and long traces: use Speed, Seek or Skip to End. 1 x 1 has zero accepted edges and still consumes lifecycle events correctly. A failed side shows its own status and no old map; a successful side remains adoptable.

No algorithm strategies or processing orders, movement semantics, search playback, inventory, overall game artwork or launch scripts were changed. Compare now shares the New Maze implementation and cannot diverge into a second replay engine. The retained legacy .ui file is no longer the active Compare implementation.

## Verification

The added test_generation_replay suite checks both algorithms against final walls, DSU groups against independent graph traversal, heap pops against a separate ordered set, visited cells, all four difficulty modes, both seed modes, prefix seeking, 1/2/60 cell-side sizes, truncated traces, cancellation, resource limits, and exact cached-base adoption with and without mechanisms. It also checks that impossible staged layouts still fail after 20 attempts.

The extended production test_gui suite exercises actual New Maze controls, blank seed freezing, selection without regeneration, parameter invalidation, rejected invalid seeds, coalesced requests, play/pause/step/seek/reset, trace limits, equal map dimensions, screenshots, and MainWindow adoption with and without mechanisms. Existing search, feedback, file, restart and mode tests remain in place.

Build and run from the repository root:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\build_gui.ps1 -Configuration Release
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\tools\run_gui.ps1 -Configuration Release
```

Reproducible demonstration: Custom, 10 rows, 10 columns, input seed 42, Different Seeds. Inspect either algorithm, enable Special Elements and Use. Both fixed base results support the existing key-door then switch-gate progression in regression tests. Choose Same Weights to compare different operation orders on identical final base walls.

Validation completed in Release: all 12 CTest suites pass. The production GUI suite also passes on the native Windows platform at QT_SCALE_FACTOR=1 and 1.5. It exercises 1280 x 720 and 1920 x 1080 main windows, 1200 x 660 and 1600 x 920 generation dialogs, exact selected-wall adoption, request invalidation and cancellation at worker startup. Native captures are in `build-gui/gui-checks/windows-1` and `windows-1.5`; logs are in `build-gui/generation-checks`. These local artifacts are ignored by Git.

## UI redesign files and checks

- `src/gui/NewMazeDialog.*`: brand header, bound configuration summary, Settings popup and page-scoped styling; the existing async generation and cached-base adoption are preserved.
- `src/gui/GenerationPreviewWidget.*`: symmetric panels, enlarged borderless maze canvases, local diagrams, complete Details inspectors, legends and unified controls.
- `src/gui/GenerationStructureView.*`: QPainter DSU and heap diagrams driven by existing snapshots and the current recorded event.
- `src/gui/GenerationFlowLayout.*`: content-sized toolbar groups with wrapping and a right-aligned action group.
- `src/gui/GameTheme.*`: exposes the already-loaded project pixel font family; Explore and Algorithm Lab styles are unchanged.
- `CMakeLists.txt`, `tests/test_gui.cpp`: component registration and production UI checks for initial, middle and completed states, exact graph labels, complete arrays, real Settings edits, selection, icons, font identity and non-overlapping controls / diagram areas.

Exact logical viewport sizes 760 x 540, 1280 x 720 and 1920 x 1080 are checked offscreen. Native Windows checks use the actual window rectangle because Windows applies its own minimum window metrics and may constrain oversized windows to the attached monitor. Native captures and logs for `QT_SCALE_FACTOR=1` and `1.5` are kept under `build-gui/gui-checks/generation-ui-windows-*` and `build-gui/generation-ui-checks`, respectively. Final snapshots include the Settings popup and both Details inspectors separately.

UI redesign verification: Release build succeeds and all 12 CTest suites pass. Native production GUI checks pass with `QT_SCALE_FACTOR=1` and `1.5`. Font identity, complete inspectors, real DSU compression/union/rejection frames, true heap root/child identities, unchanged selected-map adoption, settings validation and responsive control bounds are exercised. Screenshots were inspected for initial, middle, completed, narrow-window, Settings and Details states. Source hashes confirm that all 109 pre-existing files outside the UI edit scope, including the generators, replay timeline, workflow, special layout, Explore, search and feedback, are unchanged from the task baseline.
