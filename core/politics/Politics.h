// Politics.h - the civilization layer: kingdoms, kings, science, relations, wars, territory.
// Purpose: a gated ISystem (empire scenario only). When disabled it draws NO rng and changes NO
//          state, so the pinned 64x64 demo hash stays byte-identical (Wildfire precedent).
//          Territory = one UnionFind set per contiguous owned region; conquest merges sets.
// Complexity: onTick O(tiles + factions^2 + wars); founding O(tiles) BFS.
// Who uses it: Simulation (owns the state), SimHost (registers the system), gui/lens Empires/Wars,
//              gui/MapView (territory tint, crowns, fronts), tests/unit/PoliticsTest.
// Idea from: FINISH_PLAN.md section 8 (hand-written DSA: UnionFind is the new graded structure).
#pragma once
#include <string>
#include "core/common/Types.h"
#include "core/common/Rng.h"
#include "core/common/Fnv.h"
#include "core/dsa/DynArray.h"
#include "core/dsa/RingBuffer.h"
#include "core/dsa/UnionFind.h"
#include "core/sim/ISystem.h"
#include "core/sim/SimContext.h"
#include "core/world/World.h"
#include "core/humans/Human.h"
#include "core/history/History.h"

namespace tge {

struct Faction {
    int id = 0;
    std::string name;
    HumanId king = -1;
    int treasury = 0, research = 0, tech = 0;   // tech = bitmask of Tech
    bool alive = true;
    int weariness = 0;
};
struct War {
    int a = 0, b = 0;
    Tick start = 0;
    TileCoord front{-1, -1};
    int lastA = 0, lastB = 0;
    bool active = true;
};
struct PolOp {          // replay log for the Lens Empires view (real union-find / crown / tech ops)
    uint8_t kind = 0;   // 0 union, 1 find, 2 coronation, 3 discovery, 4 declare, 5 battle, 6 conquest, 7 peace
    int a = 0, b = 0, c = 0;
    Tick tick = 0;
};
enum Tech { Agriculture = 1, Masonry = 2, Writing = 4, Bronze = 8, Law = 16 };

class Politics : public ISystem {
public:
    bool enabled = false;
    int w = 0, h = 0;
    DynArray<Faction> factions;
    DynArray<uint8_t> owner;        // tile -> faction id + 1 (0 = unclaimed)
    DynArray<int> home;             // human id -> home faction (villagers roam; citizenship doesn't)
    DynArray<int> rel;              // factions x factions relation (-100..100), row-major
    DynArray<War> wars;
    UnionFind regions;              // over land tiles: one set per contiguous owned region
    uint32_t version = 0;           // bumped on any territory change (GUI tint cache key)
    RingBuffer<PolOp> ops{256};

    void found(World& world, DynArray<Human>& humans, History& hist, Rng& rng);
    void onTick(SimContext& ctx) override;
    void makePeace(War& war);       // ends it; both kingdoms start again rested and neutral
    void declareWar(int a, int b, History& hist, Tick tick);
    void hashInto(Fnv& f) const;
    int population(const DynArray<Human>& humans, int f) const;
    int territory(int f) const;
    int relation(int a, int b) const { return rel[(size_t)a * factions.size() + (size_t)b]; }
    void setRelation(int a, int b, int v);
    int activeWars() const;
    int techs() const;
    void rebuildRegions();
};

} // namespace tge
