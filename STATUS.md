# STATUS: The God Experiment
Last updated: 2026-12-16 by Claude Code   ·   Commit: see `git log -1` (Phase 17: fixes + usability), branch `usability-pass`, pull request asked for by Taha

## Now
- Phase: 17 (fixes + usability, asked for by Taha) complete   ·   Task: none
- State: DONE on Taha's PC, folder `Desktop\New folder\DSA-02`.
- Build: green (MSVC v145, /W4 /utf-8, 0 warnings in our code)   ·   Tests: 169/169 (5,503,992 assertions), --uitest 24/25 (frame-time check fails while the PC is busy, see 17.3)
- Last --shot: docs/screenshots/phase17/*.png (every view was shot and read at 1280x720; Home, Person, Wars, Actions also at 1536x816)
- **Next step (exact):** Taha reviews branch `usability-pass`, then merge to `main`. Candidates: re-record the backup video (GUI changed), open the
  report .docx in Word, push this copy to a new repo/branch (nothing pushed; origin = original repo).

## Progress (tick only when built + tested + committed)
- [x] Phase 0: MSVC build green
- [x] Phase 1: worldgen · regrowth · navigation · families · tests · tuning
- [x] Phase 2: shell · map · humans+timer · selection+feed
- [x] Phase 3: Stack · LensPane · LensDraw · Home · Person · Events · Family · Causes
- [x] Phase 4: Hash (+Find) · Wealth (AVL) · MaxHeap+Heaps · Path race
- [x] Phase 5: freeze · dist zip · report .docx · [ ] video + GitHub Release (Yasin)
- [x] Phase 6: Actions · Memory · Grid · Sorting
- [x] Phase 7: Complexity Lab · Wildfire · God Mode · Save/Load · README
- [x] Phase 8 (copy-02 only): Kenney sprites + auto-tiled beaches + hand-made water/peaks · villager
      sprites + shadows + hover tooltips + name tags · Fluent icon buttons · Cascadia Mono · dark
      owner-drawn menu bar + status bar · multiline readable tabs · feed typography · --zoom flag ·
      CREDITS/README/report figures/docx/zip rebuilt
- [x] Phase 8.1: fixed the Lens repaint loop (layout resized the tab strip every paint -> infinite
      invalidate spin -> flicker + dead menus/clicks) · added --uitest: 22-stage interaction harness
      through the real message paths, 22/22 PASS, also run from the unpacked zip
- [x] Phase 8.2: settlement layer (Yasin asked for visible advancement): one Kenney 2x2 house per
      living couple on a deterministic grass plot, drawn over villagers ("inside"); status bar
      pane 1 = "N alive · M homes" (0 at day 0, 10 at day 365 seed 55). GUI-only: sim rules and
      stateHash untouched; 161 tests + 22 uitest stages still green; zip rebuilt
- [x] Phase 9: configurable world size; GUI default = empire scenario 96x96 / 110 people; camera
      frames the settlement; zoom 4/6; sprite = one tile (de-crowd); --legacy = pinned 64x64 demo;
      save restores world size
- [x] Phase 10: civilization core (gated ISystem): kingdoms/kings/succession, science/tech tree,
      relations->wars->battles->conquest->peace; new graded UnionFind (path compression + rank);
      EventType War/Battle/Conquest/Peace; CmdType DeclareWar; 5th rng stream; save/load block;
      narrator lines; UnionFindTest + PoliticsTest (167 tests / 5,503,975 assertions)
- [x] Phase 11: Lens Empires + Wars views (real union-find arrays + op replay); map territory tint,
      king crowns, war-front X; pseudocode empires/wars/union_find; 22-stage uitest green
- [x] Phase 12: UX/whitespace pass (Yasin feedback): feed moved left->right docked "STORY SO FAR"
      (light theme); map full left height; two-line tabs with info subtext + active-view banner;
      Person simplified to card + real Why-table (family/event chips live in their own tabs);
      167 tests + 22 uitest green; report addendum + docx + zip rebuilt

- [x] Phase 17: fixes: --uitest wrote to another PC's user folder and hung at 20x; --legacy ignored without
      --shot; Wars replay showed the wrong operation; damaged save crashed; loading a save from the other world
      kind kept the wrong kingdoms flag; burnt tiles / territory colours / Back history / filter survived into
      a new world; Play could skip to the end after a slow frame; number keys did not match the tabs; "&" lost
      in tab texts; every story line looked selected; diagrams clipped at 1280x720. Speed: one 20x frame
      70-90 ms -> about 20 ms. Usability: start.bat, day-0 welcome line, prompts on the map, F1 guide, New world
      dialog, Restart, forgiving Find, map zoom menu, full-sentence view help, hover details.
      Sim rules untouched: both pinned hashes unchanged.

- [x] Phase 17.1 (Taha: keep it simple, small fixes only): peace now resets both kingdoms' weariness and their
      relation (world 55, day 365: 430 wars -> 5; empire worlds change after their first peace, legacy hashes do
      not); wars/empires pseudocode, README hash table and report population corrected, .docx rebuilt; Actions
      slots sit on a rectangle so none overlap. Taha wants NO added complexity: the whole program has to be explained in a presentation.
- [x] Phase 17.2 (Taha: larger text on the right side, then done): A+ / A- buttons and the + / - keys switch
      between normal and 125% text (diagrams, notes, pseudocode, story log). Diagram text grows only as far as
      its boxes have room, so at the smallest window (1280x720) the diagrams stay about normal size.
- [x] Phase 17.3 (Taha: use the empty white space): diagrams grow with the window (scale = room / 589 x 258,
      1x to 2x, in LensPane::render), the Person card fills the height, the tabs always take two rows.
      --uitest 24/25: speed-20x-smooth failed on a busy PC (115-175 ms); the build before this one failed
      the same way in alternating runs, so it is the load on the PC, not this change.

## In progress / uncommitted work
- none

## Known issues (open)
- doctest.h emits C5285 under VS 2026 when tests recompile (third-party, pinned; harmless).
- World generation uses floats (FastNoiseLite); MSVC vs clang could differ on a threshold tile.
- History events appended in creation order; sort by tick where chronology matters (Lens, feed).
- Seeds 1, 2, 4, 7, 17 have no thefts in 180 days; demo seed 55. Scheduler MinHeap always empty.
- Not verified by hand: typing in the Find box, P-mode clicks, Play stride on the Path race.
- Report .docx built without Word; not opened in Word yet. Course/instructor lines blank for Yasin.
- Long pseudocode lines (family_bfs line 7) clip at the right edge at 1280x720; readable but cut.
- Win10 19045: uxtheme dark-menu ordinals (133/135/136) had no effect, so the menu BAR is owner-drawn
  dark (CMenu + WM_DRAWITEM + WM_NCPAINT); popup menus stay system-light on Win10.
- Farm "grass" tiles 105/117 are edge fragments, not full tiles: never use them as bases.
- Town tiles 95/104 are props (target, well), not people: villagers use farm 108/109/123/124.
- p3run --check without --seed runs seed 42 and FAILs the cause-chain check; demo check is --seed 55.

## Decisions (append-only, one line each)
- 2026-12-14 Claude Code: this PC has Visual Studio 2026 (v18, toolset v145); generator "Visual Studio 18 2026"; cmake is VS-bundled, not on PATH.
- 2026-12-14 Claude Code: static CRT (`MultiThreaded`) for all targets; static MFC.
- 2026-12-14 Claude Code: git identity repo-local (Yaascine, GitHub noreply); change before pushing if wanted.
- 2026-12-14 Claude Code: populate() unchanged; populateFamilies() = populate() + families; living ids 0..count-1, ancestors after.
- 2026-12-14 Claude Code: ancestors via addAncestor: Death at tick < 0 with EF_PREHISTORY; families need a 20-whole-year gap.
- 2026-12-14 Claude Code: findSpot measures Manhattan (walking) distance.
- 2026-12-14 Claude Code: p3run uses core Ecology; tools/P3Ecology stays for old tests.
- 2026-12-14 Claude Code: stealDesperate 90 -> 85.
- 2026-12-14 Claude Code: toolbar = row of themed CMFCButtons in the left header (keeps the 50/50 split).
- 2026-12-14 Claude Code: feed narrates with a GUI-owned Rng, never sim.rngNarr(): GUI cannot change stateHash.
- 2026-12-14 Claude Code: Lens tabs = CTabCtrl painted by us (OnPaint); CMFCTabCtrl needs a child window per tab.
- 2026-12-14 Claude Code: a view rests on its END state after rebuild; Play replays from step 0.
- 2026-12-14 Claude Code: Family draws depth <= 2 + up to 4 children (<= 12 nodes).
- 2026-12-14 Claude Code: Causes layers by longest path; skipping edges routed under the graph.
- 2026-12-14 Claude Code: never name anything `small`, `far`, `near` in GUI code (Windows macros).
- 2026-12-14 Claude Code: NameIndex is GUI-side in SimHost, never in stateHash.
- 2026-12-14 Claude Code: Wealth AVL and Heaps rebuilt from live values on tab open.
- 2026-12-14 Claude Code: Play moves max(1, n/40) steps per tick; Next/Prev move by 1.
- 2026-12-14 Claude Code: Find box in the Lens header on every view (F focuses, Enter looks up, Esc leaves).
- 2026-12-14 Claude Code: demo seed 55; Demo.bat starts day 165.
- 2026-12-14 Claude Code: report source reports/REPORT_FINAL.md; tools/md2docx.ps1 builds the .docx.
- 2026-12-14 Claude Code: dist/ git-ignored; zip built by tools/package.ps1.
- 2026-12-14 Claude Code: Path counts Pop/Dequeue as expansions; Hash folds the middle of a long chain.
- 2026-12-14 Claude Code: ActionLog diagnostics only: not saved, not hashed.
- 2026-12-14 Claude Code: memory::worstSlot factored out so the Memory view runs the real scan.
- 2026-12-14 Claude Code: SpatialGrid real 8x8-tile cells; nearby set sorted by id; hash unchanged.
- 2026-12-14 Claude Code: Complexity Lab headless on open (core/lab, own Rng); --mouse x,y for hover shots.
- 2026-12-14 Claude Code: Wildfire ISystem between Ecology and HumanSystem; no fire = no RNG draw; Flee = multi-source BFS; charcoal = GUI memory.
- 2026-12-14 Claude Code: God Mode = Commands only; status-bar pane 2 keeps hint_ over the hash.
- 2026-12-14 Qwen Code: all Phase 8 work happens ONLY in Desktop\copy-02; Desktop\DSA_FP untouched (Yasin).
- 2026-12-14 Qwen Code: assets per FINISH_PLAN section 8: Kenney Tiny Town+Farm CC0 (data/sprites), Fluent UI System Icons MIT rasterised from official SVGs via Edge headless (data/icons), Cascadia Mono OFL (data/fonts, AddFontResourceEx FR_PRIVATE). Missing files -> procedural fallback.
- 2026-12-14 Qwen Code: water/mountain/snow = hand-made 16x16 pixel art in the Kenney palette (packs ship none); beaches auto-tile with town 12-42; forest trees on half the tiles; grass decor sparse (1/61..1/257).
- 2026-12-14 Qwen Code: Lens tabs = TCS_MULTILINE CTabCtrl at 9.5 pt (two rows at 1280); selected row sits at the BOTTOM, so strip height = max item bottom over all items.
- 2026-12-14 Qwen Code: menu bar dark via owner-drawn top-level CMenu items + WM_NCPAINT band fill; status bar dark via CStatusBar::DrawItem override (CDarkStatusBar); popups stay system menus.
- 2026-12-14 Qwen Code: assets::shutdown() frees GDI+ bitmaps/icons in App::ExitInstance BEFORE GdiplusShutdown (static destructors run after it and crashed at exit).
- 2026-12-14 Qwen Code: Gdiplus::Color(COLORREF) is wrong (BGR, alpha 0): map text brushes use an argb() conversion.
- 2026-12-14 Qwen Code: --zoom 8|16|24|32|48 shot flag + MapView::centerOn for close-ups and demos.
- 2026-12-14 Qwen Code: report figures point at docs/screenshots/phase8 (same selections: Mira #1 family/wealth, Tamsin hash, causes step 3); counts updated to 161 / 5,503,917; Fluent licence ships in dist/licenses.
- 2026-12-14 Qwen Code: flicker root cause = CLensPane::layout() ran per paint and resized the tab strip 98->62 px each time; shrinking a child invalidates the exposed parent strip -> infinite paint loop starved input (God Mode menu felt dead, tile picks unreachable). Fix: re-insert/resize tabs only on width change; idle repaint now 0 paints/1.2 s (--uitest stage 1).
- 2026-12-14 Qwen Code: --uitest drives WM_COMMAND/WM_APP_TILE/WM_KEYDOWN exactly like clicks (Lens button commands go to the Lens pane, not the frame); logs to %TEMP%\tge_uitest.log; 22 stages incl. God fire/food/edit, Esc, P-pick, tabs, play/next/prev, back/fwd, save/load, clock, speeds, wheel zoom, hover, feed click, new world.
- 2026-12-15 Qwen Code: homes = display-only settlement growth (MapView::homeCount + grassSpots_ from bake; house tiles town 53/54/85/84). Real construction rules were NOT added: they would change stateHash and break the graded demo check/report numbers. Header keeps day+alive at 1280 (full string too wide); homes count lives in status bar pane 1 (width 150).
- 2026-12-15 Qwen Code: empire layer gated by scenario (initEx politics flag); disabled = no rng draw / no hash contribution, so legacy 64x64 demo hash 0xc74289c7b4a14ad5 stays byte-identical. Citizenship = nearest capital at founding (population spawns clustered; spawn-tile membership collapsed all kingdoms to one). Territory tint must use SetPixel (straight alpha) not LockBits straight-into-PARGB (saturated).
- 2026-12-15 Qwen Code: border friction must decay >=1/day for ANY shared border (contact/24 floored to 0 for short borders and wars never fired); founding radius 30 so kingdoms share borders.

- 2026-12-16 Claude Code: GDI AlphaBlend from pre-scaled DIBs draws tint, villagers and houses; GDI+ DrawImage was the slow part.
- 2026-12-16 Claude Code: CLensPane::layout() moves a child only when its rectangle changed; step controls hide in views without steps; the story log gives height to the diagram in short windows.
- 2026-12-16 Claude Code: while running, the Lens and status bar refresh about 8 times a second, the map every frame; pausing refreshes everything.
- 2026-12-16 Claude Code: SaveLoad::fromJson returns false on any damaged file (at() + one catch); the half-read Simulation must be thrown away.
- 2026-12-16 Claude Code: --uitest drops real mouse messages so the person at the PC cannot disturb it.

## Key facts
- Demo seed: 55   ·   p3run --seed 55 --days 180: 0xc74289c7b4a14ad5 (unchanged by Phase 8, run twice)
- runner (seed 42, 365, 80): 0x02b7217976120218 (unchanged)   ·   demo check: PASS 4/4
- Configure: `cmake -B build -G "Visual Studio 18 2026" -A x64`   ·   Build: `cmake --build build --config Release`
- Tests: `ctest --test-dir build -C Release` or `build\Release\tge_tests.exe`
- Shot: `build\gui\Release\TheGodExperiment.exe --shot out.png --size 1280x720 --seed S --days N`
  plus --select/--event/--view/--step/--find/--route/--mouse/--fire/--zoom/--large
- Interaction test: `build\gui\Release\TheGodExperiment.exe --uitest` -> %TEMP%\tge_uitest.log
  (25 stages, PASS/FAIL each; also runs from the unpacked dist zip)
- Release: `.\tools\package.ps1` -> dist\TheGodExperiment.zip (1.84 MB; smoke-tested from %TEMP%)
- Report: `.\tools\md2docx.ps1` -> reports/TheGodExperiment_Report.docx (8 figures, ~4292 words)
- Best Causes demo: `--seed 55 --days 180 --event 400 --view causes`

## Session log (newest first, one line each)
- 2026-12-17 Claude Code: Phase 17.3: diagrams and Person stats fill the right side; 169 tests, hashes unchanged.
- 2026-12-16 Claude Code: Phase 17.2: A+ / A- text size on the right side; 169 tests, 25 uitest stages.
- 2026-12-16 Claude Code: Phase 17.1: lasting peace, corrected pseudocode/README/report, Actions layout; 169 tests.
- 2026-12-16 Claude Code: Phase 17 for Taha: bug fixes, faster drawing, usability pass; 168 tests, 24 uitest stages, hashes unchanged.
- 2026-12-15 Qwen Code: Phase 12 UX pass per Yasin (feed left->right, whitespace, tab subtexts, simpler Person); 167 tests + 22 uitest green; docx + zip rebuilt.
- 2026-12-15 Qwen Code: Phases 9-11 empire expansion (Yasin go-ahead): 96x96/110 default world + settlement camera + de-crowd; gated civilization ISystem (kings/succession, science/tech, relations->wars->battles->conquest->peace); graded UnionFind + Lens Empires/Wars; map tint/crowns/fronts; 167 tests / 5,503,975 assertions; legacy demo hash + check 4/4 unchanged; 22 uitest green incl from zip; report addendum + docx + zip rebuilt.
- 2026-12-15 Qwen Code: answered Yasin (deaths/births exist; window starts paused at day 0); added display-only settlement layer (homes per living couple + status-bar counter); 161 tests, 22 uitest, demo hash unchanged; zip rebuilt.
- 2026-12-14 Qwen Code: tester pass: fixed Lens repaint loop (flicker/dead UI), added --uitest 22-stage harness (22/22, also from zip); 161 unit tests, demo check 4/4, hashes unchanged; zip rebuilt.
- 2026-12-14 Qwen Code: Phase 8 GUI overhaul in copy-02 (sprites/icons/font, dark chrome, multiline tabs, tooltips, --zoom); 161 tests green, demo hash unchanged, zip+docx rebuilt, every view shot and reviewed.
- 2026-12-14 Claude Code: Phase 7 complete: Lab, Wildfire+Flee, God Mode, Save/Load, README (161 tests; hash twice; check 4/4; zip from %TEMP%).
- 2026-12-14 Claude Code: Phase 6 complete: RingBuffer+ActionLog, worstSlot, 8x8 SpatialGrid, Sorting race; 156 tests.
- 2026-12-14 Claude Code: Phase 5 complete: demo check, Demo.bat, dist zip, CREDITS, report .docx, Hash/Path fixes.
- 2026-12-14 Claude Code: Phase 4 complete: Hash/AVL/heap traces, MaxHeap, NameIndex, four views (146 tests).
- 2026-12-14 Claude Code: Phase 3 complete: Lens framework + 5 views.
- 2026-12-14 Claude Code: Phase 2 complete: MFC split window, map, clock, feed, menu, status bar, --shot.
- 2026-12-14 Claude Code: Phase 1 complete: noise island, Ecology, BFS/Dijkstra/A*, families, TraceSink (136 tests).
- 2026-12-14 Claude Code: cloned repo, created AGENTS/CLAUDE/STATUS, Phase 0 green on MSVC.
