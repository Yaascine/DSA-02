# The God Experiment — DSA-02

A deterministic village simulation with a live "DSA Lens": a tiny society of villagers who forage,
trade, share, steal, hoard, court, flee fires and fight wars, rendered as a pixel-art world on the
left, while the right pane draws the **real hand-written data structures** behind whatever you
click — animated step by step with the executing pseudocode line highlighted.

Built as a C++20 / MFC course project. Every structure is hand-written (no `std::map`,
`std::priority_queue`, `std::stack`, … for the graded parts); the simulation is fully deterministic
(single thread, own RNG streams, integer state), so the same seed always reproduces the same world
and the same state hash.

![Home](docs/screenshots/phase17/home.png)

## Start it

Double-click `start.bat`. It builds the program the first time and opens it after that. Then press **Run**.
Press **F1** inside the program for a one-page guide.

## What you can do

- **Run / pause / step** the world (Space, Right-arrow), at 1x / 5x / 20x.
- **Click a villager** on the map → their record, needs, traits and the real "Why?" utility-scoring
  table that produced today's action.
- **Read the story log** (bottom right): a cumulative ledger of every action class since day 0
  (Theft / Trade / Hoard / Death / Hunger / War / Battle). Click a chip to filter to that class;
  click a line to open its **cause chain** (who did it and why).
- **Explore the Lens tabs**: Home (system map), Person, Events, Family, Causes, Hash, Actions,
  Memory, Empires, Wars, Lab. The five pure-algorithm demos (Wealth AVL, Heaps, Path race, Grid,
  Sorting) live under **View → Algorithms** and the Home map links.
- **Play any algorithm** step by step (`|< < Play > >|`), with pseudocode (`C` toggles).
- **God Mode**: start a wildfire, add food, edit a person — all via commands, never direct mutation.
- **New world** (Ctrl+N): type a world number (seed) or press "Surprise me". Ctrl+R restarts this one.
- **Find a person** (F): any upper or lower case, the start of a name, or a number such as `#40`.
- **Larger text** on the right side: `A+` (or the `+` key), and `A-` for the normal size.
- **Save / load** the world (Ctrl+S / Ctrl+O), including the event history and civilization state.

## Build & run (Windows)

Requires Visual Studio 2026 (MSVC v145) with MFC, and CMake (VS-bundled is fine).

```bat
cmake -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
build\gui\Release\TheGodExperiment.exe
```

Run the tests:

```bat
build\Release\tge_tests.exe          :: 169 cases / 5,503,992 assertions
```

Headless scenario / determinism checks:

```bat
build\Release\p3run.exe --seed 55 --days 180 --check   :: demo scenario, PASS 4/4
build\Release\p3run.exe --seed 55 --days 180           :: prints stateHash 0xc74289c7b4a14ad5
```

Screenshot any view without opening a window:

```bat
TheGodExperiment.exe --shot out.png --size 1280x720 --seed 55 --days 180 [--select ID] [--view NAME] [--zoom 8|16|24|32|48] [--large]
```

`--legacy` runs the pinned 64×64 demo world (politics off); the default is the 96×96 empire
scenario (200 people, kingdoms / kings / science / wars).

## The hand-written DSA on display

| Structure | Where |
|---|---|
| Dynamic array, linked list, ring buffer, stack, queue | core/dsa; event logs, action logs, nav |
| Min-heap / max-heap | scheduler; "hungriest first" |
| AVL tree | wealth ordering |
| Hash table (separate chaining) | name index |
| BFS / Dijkstra / A* | path race on the tile map |
| Reverse BFS on cause graph | "why did this happen" |
| Family DAG traversal | family tree |
| Spatial hash grid | neighbour lookup |
| Merge sort | sorting race |
| Union-find (path compression + rank) | kingdom territory |

## Determinism & tests

Single-threaded, integer sim state, own RNG streams, tie-breakers on every ordering. Tracing on/off
produces identical results and the same state hash. 169 unit tests plus a 25-stage GUI interaction
suite (`--uitest`) that drives the real message paths.

## Credits & licence

Code: course project. Third-party assets: Kenney Tiny Town / Tiny Farm (CC0), Fluent UI System
Icons (MIT), Cascadia Mono (SIL OFL), FastNoiseLite / nlohmann-json / doctest (MIT). See
[CREDITS.md](CREDITS.md).
