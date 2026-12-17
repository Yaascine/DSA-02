%T The God Experiment
%S A deterministic island society and a live view of the data structures that run it
%S
%S Data Structures and Algorithms: final project report
%S Author: Yasin   ·   Course: ______________________   ·   Instructor: ______________________
%S December 2026
%S
%S C++20 · MFC · Windows · Release build of commit "Phase 5: release + report"
\newpage

# 1. Abstract

The God Experiment is a C++20 program that simulates a small island society day by day and, in the same window, shows the data structures and algorithms that make that society work. The left half of the window is the world: a generated 64 × 64 tile island, 80 people who eat, drink, rest, forage, share, hoard and sometimes steal, and a narrator that writes what happens. The right half is the DSA Lens: nine views that draw the real structures of the running program (hash buckets, AVL nodes, heap arrays, linked-list handles, graph nodes and the frontiers of BFS, Dijkstra and A*) and replay real algorithm runs step by step next to their pseudocode.

All graded structures (dynamic array, linked list, queue, stack, min-heap, max-heap, hash table, AVL tree, directed graph, merge sort and heap sort) and all graded algorithms (BFS, Dijkstra, A*, reverse BFS over the cause graph, BFS over the family tree) are written by hand. The simulation is deterministic: the same seed always gives the same 64-bit state hash, and recording algorithm steps for the Lens never changes that hash. 161 test cases with 5,503,917 assertions check every structure against the C++ standard library over 100,000 random operations each, and check determinism, save/load and the behaviour rules.

# 2. Concept

The proposal asked for four techniques: graphs, trees, hash maps and priority queues. A program can use these internally without anyone seeing them. The idea of this project is to make them visible and checkable during a live demo: the teacher picks any person on the map, and the Lens shows that person's record, linked list of events, family tree, the causes of what they did, and where they sit in the hash table, the AVL tree and the heaps. Every number on the right half is read from the running program at that moment; nothing is an example or a mock-up.

![The split window: the world on the left (dark), the DSA Lens on the right (white and light blue). Home view at day 180 of the demo seed 55: every box is a live structure with its current size.](../docs/screenshots/phase8/home.png){full}

The world is deliberately scarce. Food regrows slowly, so people get hungry, and hunger is the main reason for sharing, hoarding and theft. A typical run of the demo seed (55) for 180 days gives these results (from the headless runner `p3run`):

| Measure (seed 55, 180 days, 80 people) | Value |
|---|---|
| Survivors | 76 of 80 (1 starvation, 3 thirst) |
| Hunger episodes recorded | 112 |
| Thefts / food stolen | 16 / 31 units |
| Shares / food shared | 51 / 108 units |
| Hoarding events | 71 |
| Memories stored (max 24 per person) / grudges | 1,231 / 171 |
| Food ledger: start + regrown − eaten = now | 2,570 + 4,806 − 1,931 = 5,445 (exact) |
| Events in history / cause edges | 406 / 63 |
| State hash at day 180 | 0xc74289c7b4a14ad5 |

The food ledger line is checked every run: food is never created or lost except by regrowth and eating.

# 3. Architecture

## 3.1 Core and GUI

The code is split into two parts with a hard rule between them.

- **core/** (5,978 lines, 63 files) is pure C++20. It holds the data structures, the simulation, history, navigation, the people and persistence. It never includes a Windows or MFC header, so it also builds on macOS and Linux.
- **gui/** (3,799 lines) is the MFC front end: the frame window with menu, status bar and toolbar buttons, the map, the narrator feed, and the Lens pane with its tab control, buttons, Find box and custom-drawn diagrams (GDI+).
- **tests/** (3,414 lines) uses doctest.

The GUI never changes simulation state. It reads a `Snapshot` and const accessors, and anything that should change the world (a God-Mode action) is pushed as a `Command` into the simulation's command queue. The Lens builds its own helper structures (the name index, the wealth AVL tree, the heaps shown in the Heaps view) from read-only data; these are not part of the simulation and are not in the state hash.

## 3.2 Tick order

One call to `Simulation::step()` is one day, always in this order:

1. apply the queued commands (our `Queue<Command>`);
2. pop the scheduled events that are due (our `MinHeap`, ordered by (tick, sequence));
3. run the registered systems in a fixed order: Ecology (food regrowth) first, then HumanSystem (needs, decisions, actions, social rules);
4. publish the Snapshot;
5. advance the tick.

Inside HumanSystem every person first decides, then all intents are sorted with our merge sort (55,599 comparisons and 70,099 moves over the 180-day run) and executed in that order. A random-looking but fixed tiebreaker makes sure no person always acts first.

## 3.3 TraceSink: how the Lens animates real runs

Every algorithm shown in the Lens has an optional `TraceSink*` parameter. When a sink is passed, the algorithm appends one `TraceStep` (kind, pseudocode line, and up to three integers) at each interesting moment: visit, enqueue, compare, push, sift, expand, path node. The Lens replays these steps and highlights the matching line of pseudocode. It never re-implements the algorithm, so what is drawn is what the code did.

The sink only records. With `nullptr` every write is skipped and the code path is otherwise the same. Tests run A*, BFS, Dijkstra, the family BFS, the cause-graph BFS, heap push/pop, hash lookup and AVL search with and without a sink and require identical results, and the stateHash is checked to be the same with tracing on and off. This is why the Lens cannot change the simulation.

# 4. Proposal techniques: where they live

| Technique | Where it is used | Lens view |
|---|---|---|
| Graph | Cause graph of events (`Graph`, adjacency lists with in-edges); tile graph of the island for BFS/Dijkstra/A*; family relations (a DAG of parent links) | Causes, Path, Family |
| Tree | AVL tree keyed by (wealth, id); the family tree of one person drawn from the DAG | Wealth, Family |
| Hash map | `NameIndex`: name → person, a `HashTable<HumanId>` with separate chaining | Hash |
| Priority queue | Min-heap: event scheduler and the Dijkstra/A* frontier; max-heap: hungriest person first | Heaps, Path |

## 4.1 Graphs

**Cause graph.** Every event (hunger, theft, share, death...) is a node. A rule adds an edge only when it passes a cause explicitly: a theft by a starving person cites that person's Hunger event, a death by starvation cites the hunger episode, a theft driven by a grudge cites the memory's event. No edge is ever inferred from timing (a test checks this). "Why did this happen?" is a reverse BFS from the event over the in-edges until it reaches events with no causes (the roots).

![Causes view, step 3 of 10: reverse BFS from Theft #400 (Fenn, day 173). It reaches Theft #398 (Ada, day 172) and the two Hunger roots #171 and #204. The queue and visited set are drawn under the graph.](../docs/screenshots/phase8/causes_step.png){lens}

In the demo world this chain is Hunger #204 (Ada, day 20) → Theft #398 (Ada steals, day 172) → Theft #400 (Fenn steals back, day 173), with Fenn's own Hunger #171 as a second root. The BFS visited 4 events with a queue of at most 2.

**Tile graph.** Each passable tile is a node with up to four neighbours; entering a tile costs 1 (grass, beach) to 5 (mountain); deep ocean cannot be entered. People walk on A* paths. Section 5 compares the three search algorithms on this graph.

**Family graph.** Every person has two parent links, so ancestry is a directed acyclic graph, not a tree (two siblings share both parents). Each run creates 72 ancestors before day 0 (dead before the experiment started) so that the 80 living people have parents and grandparents: 152 records and 174 parent links in total.

## 4.2 Trees

**AVL tree.** The Wealth view builds an `AvlTree<int64_t, HumanId>` from the living people with the composite key (wealth << 32) | id, so equal wealth stays ordered by id and every key is unique. At day 180 it holds 76 people after 76 inserts and 51 rotations, with height 7. A plain binary search tree fed in sorted order would have height 76; a test inserts keys in ascending order and checks the AVL height stays logarithmic. The view animates `findTraced` for the selected person (left/right decisions and the found node) and lists the top 5 by reverse in-order traversal.

![Wealth view: the AVL search path to Mira #1 (one level below the root, 4 trace steps), each node with its height and balance factor, the skipped subtrees in grey, and the five richest people from a reverse in-order walk.](../docs/screenshots/phase8/wealth_mira.png){lens}

**Family tree.** `Family::ancestorsBfs` walks parent links breadth-first up to depth 2 and the Family view draws the result as a tree for one person, with dead ancestors in dashed boxes.

![Family view: BFS over the parent links of Mira #1 found 6 ancestors (queue at most 4). Her maternal grandparents Aldric #80 and Berta #81 died 27 and 24 years before the experiment.](../docs/screenshots/phase8/family_mira.png){lens}

## 4.3 Hash maps

`HashTable<V>` uses separate chaining with index links (no pointers): a bucket array of head indices and a dense entry array holding key, value and next. The bucket count m is a power of two, so the bucket is `hash & (m − 1)`; the table doubles at load factor 0.75 and halves below 0.25. Iteration walks the dense entry array, so it is the same in every run.

`NameIndex` hashes each name with 32-bit FNV-1a and stores name → person. At day 180 it has m = 256 buckets, n = 152 names, load 0.59, after 5 resizes. A lookup verifies the real name of each entry in the chain, so two names with the same 32-bit hash cannot be confused.

![Hash view after pressing F and typing "Tamsin": hash("Tamsin") = 0x3053F167, 0x3053F167 & 255 = bucket 103. The chain in that bucket holds six people; the lookup compared five entries and found Tamsin #57 (two entries in the middle of the chain are folded so the hit stays visible).](../docs/screenshots/phase8/hash_tamsin.png){lens}

A name that does not exist ("Quillon") goes to bucket 121, which is empty, and the lookup ends after 4 steps with a miss.

## 4.4 Priority queues

`MinHeap` and `MaxHeap` are array-based binary heaps (children of i at 2i + 1 and 2i + 2, parent at (i − 1) / 2). Each item has a key and a sequence number, and equal keys are broken by the smaller sequence number. Without this tiebreaker two runs could pop equal items in a different order, which is a classic determinism bug.

- The **scheduler** is a min-heap ordered by (tick, sequence). The current world schedules nothing ahead, so the Home view honestly shows "0 waiting".
- **Dijkstra and A*** use a min-heap frontier with lazy deletion (a popped entry whose key no longer matches the best known cost is skipped).
- The **Heaps view** builds a max-heap of the living keyed by hunger (hungriest first) and a min-heap keyed by health (weakest first), then animates pushing the selected person and popping the top.

![Heaps view: the max-heap ("hungriest first") as an array and as a tree, rebuilt from live hunger values when the tab opens; the root is the hungriest villager (Lena, hunger 100). Equal hunger breaks by id, so the order is deterministic. The toggle switches to the min-heap event scheduler.](../docs/screenshots/phase8/heaps.png){lens}

# 5. Data structures

| Structure | Used for | Why this one | Main operations and cost | Test |
|---|---|---|---|---|
| DynArray | humans, tiles, events, every pool | contiguous, index = id | push O(1) amortised (capacity doubles), index O(1) | vs std::vector, 100k ops; object lifetimes |
| LinkedList (index pool) | each person's event log | O(1) append, stable handles that survive save/load | pushBack O(1), remove(handle) O(1), walk O(k) | vs std::list, 100k ops |
| Queue (ring buffer) | command queue, all BFS frontiers | FIFO without moving elements | push O(1) amortised, pop O(1) | vs std::queue, 100k ops; wrap-around |
| Stack | Lens Back / Forward | LIFO, two stacks give browser history | push O(1) amortised, pop O(1) | vs std::stack, 100k ops |
| MinHeap | scheduler, Dijkstra / A* frontier | smallest (key, seq) first | push, pop O(log n), peek O(1) | vs std::priority_queue, 100k ops; ties |
| MaxHeap | hungriest first | largest key first | push, pop O(log n) | vs std::priority_queue, 100k ops |
| HashTable | NameIndex | O(1) average lookup, deterministic iteration | get, put, erase O(1) average, O(n) worst | vs std::unordered_map, 100k ops; same order twice; grow and shrink |
| AvlTree | wealth ranking, Gini | ordered, height ≤ 1.44 log2 n | insert, erase, find O(log n); in-order O(n) | vs std::map, 100k ops; sorted inserts |
| Graph | cause graph | adjacency lists with in-edges for reverse BFS | addEdge O(1), BFS O(V + E) | vs a set model, 100k ops; removeNode |
| mergeSort / heapSort | intent order, canonical id order | stable (merge) / in place (heap) | O(n log n) | vs std::sort on 100k ints; stability |

All structures count their own operations (inserts, probes, collisions, rotations, comparisons, swaps) in `DsaStats`; the Lens facts line under each view shows these real counters.

# 6. Algorithms

## 6.1 BFS, Dijkstra and A* on the island

BFS finds the path with the fewest steps and ignores terrain cost. Dijkstra finds the cheapest path for non-negative costs. A* is Dijkstra plus a heuristic h(n): it orders the frontier by g + h. Our h is the Manhattan distance times the cheapest tile cost (1), which never overestimates, so A* returns the same cost as Dijkstra while expanding fewer tiles. Ties on f are broken by the smaller h, then by the heap's sequence number (the tile index).

The Path view runs all three on the real island for the same start and goal. Two measured races:

| Route | Algorithm | Tiles expanded | Path cost | Frontier pushes | Max frontier |
|---|---|---|---|---|---|
| (20,40) → (44,22), day 180 | BFS | 1,647 | 87 | 1,673 | 56 |
| | Dijkstra | 1,490 | 45 | 1,568 | 107 |
| | A* | 280 | 45 | 504 | 217 |
| (37,26) → (26,37), day 150 | BFS | 919 | 30 | n/a | n/a |
| | Dijkstra | 620 | 23 | n/a | n/a |
| | A* | 23 | 23 | n/a | n/a |

On the long route A* expands 5.3 times fewer tiles than Dijkstra for the same cost 45; BFS's path is the shortest in steps but costs 87 because it crosses hills and forest. A test runs Dijkstra and A* on 1,000 random pairs and requires equal costs and that A* never expands more tiles.

![Path view, finished race: explored tiles (light blue), frontier and the final path (dark blue) for BFS, Dijkstra and A*, with the counters under each grid.](../docs/screenshots/phase8/path.png){lens}

## 6.2 Reverse BFS on the cause graph and family BFS

`History::traceRoots(e)` starts a queue at event e, follows in-edges (causes), marks each event once, and collects events without causes as roots, returned in ascending id order. Cost O(V + E) of the visited part. `Family::ancestorsBfs(p, depth)` is the same pattern over parent links with a depth limit; it returns each ancestor with its depth and the child it was reached through.

## 6.3 Hash lookup, AVL rotations and heap sifts

Lookup: compute h, take b = h & (m − 1), walk the chain comparing keys (Hash view, Figure 5). AVL insert: descend as in a BST, then on the way up update heights and, where the balance factor reaches ±2, apply a single (LL, RR) or double (LR, RL) rotation; 51 rotations kept 76 inserts at height 7. Heap push appends and sifts up while the item beats its parent; pop moves the last item to the root and sifts down to the better child.

## 6.4 Decisions: the utility formula

Each person scores every feasible action from "considerations": an input 0..100 passed through a response curve (linear, quadratic, inverse, threshold) and multiplied by a weight; considerations against an action have negative weights. The score is normalised to 0..100 with integers only:

```
raw   = sum( weight_i * curve_i(input_i) )
score = (raw + 100 * Wneg) / (Wpos + Wneg)      Wpos, Wneg = sums of |weights|
```

Example from the Person view (Fenn #40, day 180): Forage has unmet hunger 84 × 8 = +560, food nearby 100 × 2 = +200, laziness 46 × −2 = −92; raw = 668, Wpos = 10, Wneg = 2, score = (668 + 200) / 12 = 72. Runner-ups: Rest 64, Drink 49. A person keeps the current action until it ends, becomes impossible, another action wins by a margin, or a need becomes urgent. The first theft of the demo run (Tamsin, day 124) scored 67 against Forage 66: "starving" contributed +1,200 and "people watching" −200.

![Person view: the human record (an entry in DynArray<Human>, index = id), parents and partner as handles, the last three events, and the "Why?" table with the real inputs, weights and contributions of the last decision.](../docs/screenshots/phase8/person.png){lens}

## 6.5 Memory and eviction

Each person has 24 memory slots. Only significant events are stored. Recency is 100 · decay^age from a precomputed integer table (100 now, about 74 after 10 days, 40 after 30). When all slots are full, the memory with the lowest keep-score (a weighted mix of recency and salience, after the Generative Agents retrieval score) is evicted, O(24). Opinion of a person is the clamped sum of valence × salience × recency × confidence over the memories about that person; a theft victim's opinion of the thief starts at about −64 and fades.

# 7. Determinism

- **Random numbers.** One generator, xoshiro256** seeded by splitmix64, ported and checked against the reference C code for 1,000 draws and several seeds. Four independent streams: world, population, events and narration. The narrator only draws from its own stream, so changing a joke cannot change history (tested). No `rand()`, no `random_device`, no clock in the simulation.
- **Integers and tiebreakers.** Simulation state is integer. Every ordering has a tiebreaker (heaps by sequence, intents by a fixed key, roots by id). Hash tables are never iterated in bucket order.
- **State hash.** FNV-1a over the tick, the seed, the four RNG states, every tile, every person in id order, the scheduler, the history and the counters. Two runs of seed 55 for 180 days both print 0xc74289c7b4a14ad5; the GUI's status bar shows the same value at day 180. The reference run (seed 42, 365 days) gives 0x02b7217976120218.
- **Save/load.** 200 continuous days equal 100 days + save + load + 100 days, also with commands and with families and memories.
- **Tracing.** Tracing on and off gives the same results and the same hash (section 3.3).

The core also builds with clang on macOS. The world generator uses floating-point noise (FastNoiseLite); the same compiler always gives the same island (tested), but MSVC and clang could in principle round a threshold tile differently. The cross-compiler hash comparison was done for the earlier engine and has not been repeated for the final version (see Limitations).

# 8. Testing

The test suite has 161 test cases and 5,503,917 assertions and runs in about 3.5 seconds. Three kinds of tests:

1. **Randomised comparison with the standard library.** Each hand-written structure performs 100,000 random operations side by side with its std counterpart (vector, list, queue, stack, priority_queue, unordered_map, map, sort) and must agree after every operation. The graph is compared with a set-of-edges model. The standard library appears only in tests, as the reference.
2. **Rule tests.** Small worlds built for one rule: a starving thief steals and the event cites the hunger; an honest person steals only when starving; three watchers talk a borderline thief out of it; two thieves and one victim conserve food; deaths are checked at the end of the day.
3. **Whole-run tests.** Same seed gives the same hash, different seeds give different ones, save/load in the middle gives the same future, food is conserved, nobody stands on an impassable tile, tracing never changes a result.

```
[doctest] test cases:     167 |     167 passed | 0 failed | 0 skipped
[doctest] assertions: 5503975 | 5503975 passed | 0 failed |
[doctest] Status: SUCCESS!
100% tests passed, 0 tests failed out of 1
```

Before the code freeze, `p3run --check` confirmed that the demo seed contains everything the live demo needs: a theft with a recorded reason (Theft #343, day 124), a cause chain of 3 events (Theft #400, day 173; 5 by day 280), a living person with a three-level family tree including a dead ancestor (Mira #1), and a death with an obituary (Hana #59, day 60).

# 9. Build and release

The program builds with Visual Studio 2026 (toolset v145) through CMake, C++20, warning level 4. MFC and the C runtime are linked statically, so the 3.1 MB executable needs only DLLs that are part of Windows (checked with dumpbin: gdiplus, user32, gdi32, kernel32 and other system libraries). `tools/package.ps1` builds the release folder with the executable, the data folder, credits, licences and `Demo.bat`, which opens the demo world already at day 165, and zips it (1.4 MB). The zip was unpacked into an unrelated folder and started from there at 1280 × 720.

# 10. Limitations

- The heaps and the AVL tree shown in the Lens are rebuilt from live values when their view opens; the simulation itself does not use a max-heap, and its scheduler min-heap is empty because no world event is scheduled ahead in the current version.
- The "history index" is a per-person linked list of event ids, not a hash map; the only hash map in use is the name index, which lives in the GUI host and is not part of the simulated state.
- The world is small (80 people, 64 × 64 tiles), so the O(log n) structures are not under real pressure; the benefit is shown by counters (rotations, expansions), not by timing.
- Floating-point world generation means the island is only guaranteed identical for the same compiler; the final version's hash has not been compared between MSVC and clang.
- People's behaviour comes from hand-tuned weights, chosen so that a 180-day run contains hunger, sharing and theft. These results come from our model's own rules; they say nothing about real societies.
- The program was tested on one Windows 10 PC; a clean-machine test in Windows Sandbox was not possible on Windows 10 Home, so the release was checked by running the unpacked zip from an unrelated folder and by listing its DLL dependencies.

# 11. References

- Jordan Peck and contributors, FastNoiseLite (MIT). Island elevation and moisture noise.
- Red Blob Games (Amit Patel): "Making maps with noise functions", "Introduction to A*" and "Implementation of A*". Ideas for island shaping, the frontier / came_from / cost_so_far structure and tie-breaking.
- VisuAlgo (visualgo.net) and USFCA Data Structure Visualizations (David Galles). Ideas for one change per step and the highlighted pseudocode line.
- E. Reingold and J. Tilford, "Tidier Drawings of Trees", IEEE TSE, 1981. Layout of the family tree and the AVL tree.
- K. Sugiyama, S. Tagawa and M. Toda, "Methods for Visual Understanding of Hierarchical System Structures", 1981. Longest-path layering of the cause graph.
- J. S. Park et al., "Generative Agents: Interactive Simulacra of Human Behavior", arXiv 2304.03442, 2023. Recency + importance memory score (integer version, no language model).
- D. Mark, "Infinite Axis Utility System"; and Game AI Pro chapters by D. Graham and M. Lewis. Considerations and response curves.
- D. Blackman and S. Vigna, xoshiro256** and splitmix64 (public domain). Random number generator.
- N. Lohmann, nlohmann/json (MIT). Save files and data. V. Kirilov, doctest (MIT). Tests.
- Kenney, Tiny Town + Tiny Farm (CC0). Map terrain, props and villager sprites. Microsoft, Fluent UI System Icons (MIT). Toolbar and Lens icons. Microsoft, Cascadia Mono (SIL OFL 1.1). Monospace font for numbers and pseudocode.
- Microsoft MFC and GDI+. Window, controls and drawing.

# Appendix A. Test output

Release x64, Visual Studio 2026, tests/unit (doctest 2.4.12):

```
[doctest] doctest version is "2.4.12"
[doctest] run with "--help" for options
===============================================================================
[doctest] test cases:     167 |     167 passed | 0 failed | 0 skipped
[doctest] assertions: 5503975 | 5503975 passed | 0 failed |
[doctest] Status: SUCCESS!

100% tests passed, 0 tests failed out of 1
Total Test time (real) =   3.51 sec
```

Demo check (`p3run --seed 55 --days 180 --check`):

```
stateHash: 0xc74289c7b4a14ad5
-- demo check (FINISH_PLAN.md 5.1), seed 55, 180 days --
  [PASS] theft with a recorded why: Theft #343 on day 124 by Tamsin
  [PASS] cause chain of >= 3 events: Theft #400 on day 173 (longest 3)
  [PASS] 3-level family tree with a dead ancestor: Mira #1 (6 ancestors)
  [PASS] a death with an obituary: Hana #59 on day 60
  demo check: PASS (4/4)
```

## Phase 9-11 addendum (2026-12-15): the empire scenario

- Bigger world: the GUI default is now a 96x96 island with 200 people (was 64x64 / 80). The camera frames the settlement instead of the whole island; zoom steps 4 and 6 were added; villager sprites are exactly one tile so low zoom no longer crowds. `--legacy` reproduces the pinned 64x64 demo byte-for-byte.
- Civilization layer (a gated ISystem, empire scenario only; when off it draws no RNG and changes no state): four kingdoms with kings and succession (eldest living child, else oldest member), a science/tech tree (Agriculture, Masonry, Writing, Bronze, Law) with real effects, relations that decay from border friction into declared wars, battles (strength = pop*10 + Bronze bonus + rng), casualties, conquest (territory flips to the winner) and peace by war-weariness.
- New graded structure: UnionFind (path compression + union by rank) over owned tiles; one set per contiguous kingdom region, conquest = unite. The Lens "Empires" view replays the REAL parent/rank arrays and the union/coronation/discovery ops; the Lens "Wars" view shows fronts, last strengths and the battle/conquest/peace log.
- Map overlays: translucent kingdom territory tint (rebuilt only when territory changes), gold crowns over living kings, red X markers on active war fronts; status bar reads "N alive · M homes".
- Determinism preserved: legacy demo stateHash 0xc74289c7b4a14ad5 unchanged, demo check PASS 4/4; 167 unit tests / 5,503,975 assertions including UnionFindTest and PoliticsTest (founding, science/wars/succession, run-to-run determinism, save/load roundtrip continuation); the 22-stage --uitest interaction suite passes, also from the unpacked release zip.
- Figures: docs/screenshots/phase9/empire_home.png, empires.png, wars.png (day 300, seed 55).

## Phase 12 addendum (2026-12-15): UX / whitespace pass

- The narrator feed moved from under the map (left) to a docked "STORY SO FAR" panel at the bottom of the Lens pane (right), light-themed, with the hint "click a line to see why it happened". The map now uses the full left pane height.
- Every tab carries a one-line info subtext (what the view is for) and the active view shows a plain-language banner under the tab strip, so a first-time user can orient without reading code.
- Person view simplified to two columns: the record card (needs/traits/skills/inventory) and the real "Why?" utility-scoring table with runner-up. Family and event chips were removed here because the Family and Events tabs already show them (less duplication, less clutter).
- Whitespace is now intentional: header / tabs+banner / diagram / pseudocode / step controls / facts / story log, each with consistent margins; no large empty regions.
- Figures: docs/screenshots/phase12/person.png, home.png (day 180, seed 55, empire world).
