// Politics.cpp - see Politics.h. Gated civilization layer: kingdoms/kings/science/wars/territory.
#include "core/politics/Politics.h"
#include "core/common/Constants.h"
#include <vector>

namespace tge {

namespace {
const char* KINGDOMS[] = {"Aldoria", "Brannock", "Cyrn", "Dunmar"};
const int TECH_AT[5] = {100, 250, 450, 700, 1000};   // Agriculture, Masonry, Writing, Bronze, Law
const int TECH_BIT[5] = {Agriculture, Masonry, Writing, Bronze, Law};

bool land(const World& w, TileCoord c) {
    if (!w.contains(c)) return false;
    const Terrain t = w.tile(c).terrain;
    return t != Terrain::DeepOcean && t != Terrain::Ocean && t != Terrain::Lake;
}
int cheb(TileCoord a, TileCoord b) {
    const int dx = a.x > b.x ? a.x - b.x : b.x - a.x;
    const int dy = a.y > b.y ? a.y - b.y : b.y - a.y;
    return dx > dy ? dx : dy;
}
} // namespace

int Politics::population(const DynArray<Human>& humans, int f) const {
    int n = 0;
    for (size_t i = 0; i < humans.size(); ++i)
        if (humans[i].alive && home[i] == f) ++n;
    return n;
}
int Politics::territory(int f) const {
    int n = 0;
    for (size_t i = 0; i < owner.size(); ++i) if (owner[i] == (uint8_t)(f + 1)) ++n;
    return n;
}
void Politics::setRelation(int a, int b, int v) {
    if (v < -100) v = -100; if (v > 100) v = 100;
    rel[(size_t)a * factions.size() + (size_t)b] = v;
    rel[(size_t)b * factions.size() + (size_t)a] = v;
}
int Politics::activeWars() const {
    int n = 0;
    for (size_t i = 0; i < wars.size(); ++i) if (wars[i].active) ++n;
    return n;
}
int Politics::techs() const {
    int n = 0;
    for (size_t f = 0; f < factions.size(); ++f)
        for (int t = 0; t < 5; ++t) if (factions[f].tech & TECH_BIT[t]) ++n;
    return n;
}
void Politics::rebuildRegions() {
    regions.reset(w * h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = (size_t)y * w + x;
            if (!owner[i]) continue;
            if (x + 1 < w && owner[i + 1] == owner[i]) regions.unite((int)i, (int)i + 1);
            if (y + 1 < h && owner[i + w] == owner[i]) regions.unite((int)i, (int)i + w);
        }
}

void Politics::found(World& world, DynArray<Human>& humans, History& hist, Rng& rng) {
    w = world.width(); h = world.height();
    owner.clear(); owner.resize((size_t)w * h);
    factions.clear(); wars.clear(); rel.clear();
    const int F = 4;
    for (int f = 0; f < F; ++f) {
        Faction fa; fa.id = f; fa.name = KINGDOMS[f]; fa.alive = true;
        factions.push_back(std::move(fa));
    }
    rel.resize((size_t)F * F);
    for (size_t i = 0; i < rel.size(); ++i) rel[i] = 20;
    // capitals: quadrant centres snapped to the nearest land tile (deterministic spiral)
    TileCoord cap[4];
    for (int f = 0; f < F; ++f) {
        const int cx = (f % 2 == 0 ? w / 4 : 3 * w / 4), cy = (f < 2 ? h / 4 : 3 * h / 4);
        TileCoord best{(int16_t)cx, (int16_t)cy};
        for (int r = 0; r < 24; ++r) {
            bool got = false;
            for (int dy = -r; dy <= r && !got; ++dy)
                for (int dx = -r; dx <= r && !got; ++dx) {
                    const TileCoord c{(int16_t)(cx + dx), (int16_t)(cy + dy)};
                    if (land(world, c)) { best = c; got = true; }
                }
            if (got) break;
        }
        cap[f] = best;
    }
    // multi-source BFS over land, radius 30 so neighbouring kingdoms share a border (friction -> war)
    std::vector<int> dist((size_t)w * h, -1);
    std::vector<TileCoord> q;
    for (int f = 0; f < F; ++f) {
        const size_t i = (size_t)cap[f].y * w + cap[f].x;
        owner[i] = (uint8_t)(f + 1); dist[i] = 0; q.push_back(cap[f]);
    }
    for (size_t head = 0; head < q.size(); ++head) {
        const TileCoord c = q[head];
        const size_t i = (size_t)c.y * w + c.x;
        if (dist[i] >= 30) continue;
        const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
        for (int d = 0; d < 4; ++d) {
            const TileCoord n{(int16_t)(c.x + dx[d]), (int16_t)(c.y + dy[d])};
            if (!land(world, n)) continue;
            const size_t j = (size_t)n.y * w + n.x;
            if (dist[j] >= 0) continue;
            dist[j] = dist[i] + 1; owner[j] = owner[i]; q.push_back(n);
        }
    }
    // Citizenship = nearest capital (the population spawns clustered in one village, so
    // spawn-tile membership would put everyone in a single kingdom). Ties: lower faction id.
    home.clear(); home.resize(humans.size());
    for (size_t i = 0; i < humans.size(); ++i) {
        int best = 0, bestD = 1 << 30;
        for (int f = 0; f < F; ++f) {
            const int dx = humans[i].pos.x - cap[f].x, dy = humans[i].pos.y - cap[f].y;
            const int d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
            if (d < bestD) { bestD = d; best = f; }
        }
        home[i] = best;
    }
    for (int f = 0; f < F; ++f) {
        HumanId king = -1, bestAge = -1;
        for (size_t i = 0; i < humans.size(); ++i)
            if (humans[i].alive && home[i] == f)
                if (humans[i].ageDays > bestAge) { bestAge = humans[i].ageDays; king = (HumanId)i; }
        factions[(size_t)f].king = king;
        hist.record(EventType::SettlementFounded, 0, {king}, cap[f], f, {}, EF_VERIFIED);
        hist.record(EventType::LeaderElected, 0, {king}, cap[f], f, {}, EF_VERIFIED);
        ops.push(PolOp{2, f, king, 0, 0});
    }
    rebuildRegions();
    ++version;
    (void)rng;   // founding is fully deterministic from the map; rng reserved for battles
}

// Peace is a fresh start: without it the kingdoms, still tired and hostile, declared war again the
// next day and signed peace the same evening, every day.
void Politics::makePeace(War& war) {
    war.active = false;
    factions[(size_t)war.a].weariness = 0;
    factions[(size_t)war.b].weariness = 0;
    setRelation(war.a, war.b, 0);
}

void Politics::declareWar(int a, int b, History& hist, Tick tick) {
    if (a == b || a < 0 || b < 0 || (size_t)a >= factions.size() || (size_t)b >= factions.size()) return;
    for (size_t i = 0; i < wars.size(); ++i)
        if (wars[i].active && ((wars[i].a == a && wars[i].b == b) || (wars[i].a == b && wars[i].b == a))) return;
    War wr; wr.a = a; wr.b = b; wr.start = tick; wr.active = true;
    wars.push_back(wr);
    hist.record(EventType::War, tick, {factions[(size_t)a].king, factions[(size_t)b].king}, {0, 0}, a * 10 + b, {}, EF_VERIFIED);
    ops.push(PolOp{4, a, b, 0, tick});
}

void Politics::onTick(SimContext& ctx) {
    if (!enabled || !ctx.politics) return;
    Politics& p = *ctx.politics;
    Rng& rng = *ctx.politicsRng;
    DynArray<Human>& humans = *ctx.humans;
    History& hist = *ctx.history;
    World& world = *ctx.worldObj;
    const int F = (int)p.factions.size();
    if (!F) return;

    // kings, science, treasury
    for (int f = 0; f < F; ++f) {
        Faction& fa = p.factions[(size_t)f];
        if (!fa.alive) continue;
        const int pop = p.population(humans, f);
        if (pop == 0) { fa.alive = false; p.ops.push(PolOp{7, f, -1, 0, ctx.tick}); continue; }
        const bool kingOk = fa.king >= 0 && (size_t)fa.king < humans.size() && humans[(size_t)fa.king].alive &&
                            p.home[(size_t)fa.king] == f;
        if (!kingOk) {
            HumanId next = -1, bestAge = -1;
            for (size_t i = 0; i < humans.size(); ++i) {           // eldest living child first
                const Human& hu = humans[i];
                if (!hu.alive) continue;
                if (hu.parent[0] != fa.king && hu.parent[1] != fa.king) continue;
                if (hu.ageDays > bestAge) { bestAge = hu.ageDays; next = (HumanId)i; }
            }
            if (next < 0) {                                        // else oldest member
                bestAge = -1;
                for (size_t i = 0; i < humans.size(); ++i)
                    if (humans[i].alive && p.home[i] == f)
                        if (humans[i].ageDays > bestAge) { bestAge = humans[i].ageDays; next = (HumanId)i; }
            }
            fa.king = next;
            hist.record(EventType::LeaderElected, ctx.tick, {next}, {0, 0}, f, {}, EF_VERIFIED);
            p.ops.push(PolOp{2, f, next, 0, ctx.tick});
        }
        fa.research += pop / 8 + (fa.tech & Writing ? 2 : 0);
        for (int t = 0; t < 5; ++t)
            if (!(fa.tech & TECH_BIT[t]) && fa.research >= TECH_AT[t]) {
                fa.tech |= TECH_BIT[t];
                hist.record(EventType::Discovered, ctx.tick, {fa.king}, {0, 0}, TECH_BIT[t], {}, EF_VERIFIED);
                p.ops.push(PolOp{3, f, TECH_BIT[t], fa.research, ctx.tick});
            }
        int myWars = 0;
        for (size_t i = 0; i < p.wars.size(); ++i)
            if (p.wars[i].active && (p.wars[i].a == f || p.wars[i].b == f)) ++myWars;
        fa.treasury += pop / 4 + (fa.tech & Masonry ? 2 : 0) - 2 * myWars;
        if (fa.treasury < 0) fa.treasury = 0;
        fa.weariness += myWars ? (fa.tech & Law ? 2 : 1) : 0;
    }

    // Agriculture: owned grass regrows a little extra every 4th day
    if (ctx.tick % 4 == 0)
        for (int y = 0; y < p.h; ++y)
            for (int x = 0; x < p.w; ++x) {
                const size_t i = (size_t)y * p.w + x;
                if (p.owner[i] && world.tile({(int16_t)x, (int16_t)y}).terrain == Terrain::Grass)
                    world.addResource({(int16_t)x, (int16_t)y}, Resource::Food, 1);
            }

    // border friction -> relations
    DynArray<int> contact; contact.resize((size_t)F * F);
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const size_t i = (size_t)y * p.w + x;
            const int a = p.owner[i] - 1;
            if (a < 0) continue;
            if (x + 1 < p.w) { const int b = p.owner[i + 1] - 1; if (b >= 0 && b != a) { ++contact[(size_t)a * F + b]; ++contact[(size_t)b * F + a]; } }
            if (y + 1 < p.h) { const int b = p.owner[i + p.w] - 1; if (b >= 0 && b != a) { ++contact[(size_t)a * F + b]; ++contact[(size_t)b * F + a]; } }
        }
    for (int a = 0; a < F; ++a)
        for (int b = a + 1; b < F; ++b) {
            const int c = contact[(size_t)a * F + b];
            // any shared border breeds friction (>=1/day); isolation breeds goodwill
            const int r = p.relation(a, b) + (c == 0 ? 1 : -(1 + c / 64));
            p.setRelation(a, b, r);
        }

    // declarations
    for (int a = 0; a < F; ++a)
        for (int b = a + 1; b < F; ++b)
            if (p.factions[(size_t)a].alive && p.factions[(size_t)b].alive &&
                p.population(humans, a) >= 8 && p.population(humans, b) >= 8 &&
                p.relation(a, b) < -60 && ctx.tick >= 40)
                p.declareWar(a, b, hist, ctx.tick);

    // battles, conquest, peace
    for (size_t wi = 0; wi < p.wars.size(); ++wi) {
        War& wr = p.wars[wi];
        if (!wr.active) continue;
        const int a = wr.a, b = wr.b;
        TileCoord front{-1, -1};
        for (int y = 0; y < p.h && front.x < 0; ++y)
            for (int x = 0; x < p.w && front.x < 0; ++x) {
                const size_t i = (size_t)y * p.w + x;
                if (p.owner[i] != (uint8_t)(a + 1)) continue;
                if (x + 1 < p.w && p.owner[i + 1] == (uint8_t)(b + 1)) front = {(int16_t)x, (int16_t)y};
                else if (y + 1 < p.h && p.owner[i + p.w] == (uint8_t)(b + 1)) front = {(int16_t)x, (int16_t)y};
            }
        if (front.x < 0) { p.makePeace(wr); hist.record(EventType::Peace, ctx.tick, {p.factions[(size_t)a].king, p.factions[(size_t)b].king}, {0, 0}, 0, {}, EF_VERIFIED); p.ops.push(PolOp{7, a, b, 0, ctx.tick}); continue; }
        wr.front = front;
        const int popA = p.population(humans, a), popB = p.population(humans, b);
        const int sA = popA * 10 + (p.factions[(size_t)a].tech & Bronze ? popA * 2 : 0) + rng.range(0, 30);
        const int sB = popB * 10 + (p.factions[(size_t)b].tech & Bronze ? popB * 2 : 0) + rng.range(0, 30);
        wr.lastA = sA; wr.lastB = sB;
        const EventId battle = hist.record(EventType::Battle, ctx.tick, {p.factions[(size_t)a].king, p.factions[(size_t)b].king}, front, sA - sB, {}, EF_VERIFIED);
        p.ops.push(PolOp{5, a, b, sA - sB, ctx.tick});
        const int loser = sA < sB ? a : b, winner = sA < sB ? b : a;
        int killed = 0;
        for (size_t i = 0; i < humans.size() && killed < 2; ++i) {
            Human& hu = humans[i];
            if (!hu.alive || p.home[i] != loser) continue;
            if (cheb(hu.pos, front) > 3) continue;
            hu.alive = false; hu.health = 0;
            hist.record(EventType::Death, ctx.tick, {hu.id}, hu.pos, 8, {battle}, EF_VERIFIED);
            ++killed;
        }
        // conquer the front tile + up to two loser neighbours
        const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
        int flipped = 0;
        const size_t fi = (size_t)front.y * p.w + front.x;
        p.owner[fi] = (uint8_t)(winner + 1); ++flipped;
        for (int d = 0; d < 4 && flipped < 3; ++d) {
            const TileCoord n{(int16_t)(front.x + dx[d]), (int16_t)(front.y + dy[d])};
            if (n.x < 0 || n.y < 0 || n.x >= p.w || n.y >= p.h) continue;
            const size_t j = (size_t)n.y * p.w + n.x;
            if (p.owner[j] == (uint8_t)(loser + 1)) { p.owner[j] = (uint8_t)(winner + 1); ++flipped; p.ops.push(PolOp{0, (int)fi, (int)j, winner, ctx.tick}); }
        }
        ++p.version; p.rebuildRegions();
        if (p.territory(loser) == 0) {
            for (size_t i = 0; i < p.owner.size(); ++i)
                if (p.owner[i] == (uint8_t)(loser + 1)) p.owner[i] = (uint8_t)(winner + 1);
            p.factions[(size_t)loser].alive = false;
            for (size_t i = 0; i < p.home.size(); ++i) if (p.home[i] == loser) p.home[i] = winner;
            wr.active = false;
            hist.record(EventType::Conquest, ctx.tick, {p.factions[(size_t)winner].king, p.factions[(size_t)loser].king}, front, loser, {battle}, EF_VERIFIED);
            p.ops.push(PolOp{6, winner, loser, 0, ctx.tick});
            ++p.version; p.rebuildRegions();
        } else if (p.factions[(size_t)a].weariness > 120 || p.factions[(size_t)b].weariness > 120 || p.relation(a, b) > -20) {
            p.makePeace(wr);
            hist.record(EventType::Peace, ctx.tick, {p.factions[(size_t)a].king, p.factions[(size_t)b].king}, front, 0, {battle}, EF_VERIFIED);
            p.ops.push(PolOp{7, a, b, 0, ctx.tick});
        }
    }
}

void Politics::hashInto(Fnv& f) const {
    f.add32(enabled ? 1u : 0u);
    if (!enabled) return;
    f.add32((uint32_t)factions.size());
    for (size_t i = 0; i < factions.size(); ++i) {
        const Faction& fa = factions[i];
        f.add32((uint32_t)fa.id); f.add32((uint32_t)fa.king);
        f.add32((uint32_t)fa.treasury); f.add32((uint32_t)fa.research);
        f.add32((uint32_t)fa.tech); f.add32(fa.alive ? 1u : 0u); f.add32((uint32_t)fa.weariness);
        for (char c : fa.name) f.add32((uint32_t)(unsigned char)c);
    }
    for (size_t i = 0; i < owner.size(); ++i) f.add32(owner[i]);
    for (size_t i = 0; i < home.size(); ++i) f.add32((uint32_t)home[i]);
    for (size_t i = 0; i < rel.size(); ++i) f.add32((uint32_t)rel[i]);
    f.add32((uint32_t)wars.size());
    for (size_t i = 0; i < wars.size(); ++i) {
        const War& wr = wars[i];
        f.add32((uint32_t)wr.a); f.add32((uint32_t)wr.b); f.add64((uint64_t)wr.start);
        f.add32((uint32_t)wr.front.x); f.add32((uint32_t)wr.front.y);
        f.add32((uint32_t)wr.lastA); f.add32((uint32_t)wr.lastB); f.add32(wr.active ? 1u : 0u);
    }
    f.add32(version);
}

} // namespace tge
