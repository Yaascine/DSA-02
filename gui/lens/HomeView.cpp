// HomeView.cpp - Lens view 0 "Home": the live system map. One box per data structure in the running
// program, every number read from it right now; arrows = "who uses what". Boxes with a view are
// clickable. Counters tick while the world runs. The proposal's four techniques are all here:
// graphs (cause graph, pathfinding), trees (family DAG, AVL), hash maps (name index), heaps (min, max).
// The AVL and the max-heap are rebuilt from live values for this screen (O(n log n), n ~ 80).
// Action logs: one RingBuffer per human (HumanSystem::actionLog), total writes summed here.
// Complexity: O(n log n) per frame. Who uses it: LensPane.
#include "lens/LensView.h"
#include "Theme.h"
#include "core/history/History.h"

using namespace Gdiplus;
using namespace tge;

namespace {
std::wstring num(size_t v) {                         // 12345 -> "12,345"
    std::wstring s = std::to_wstring(v), out;
    int n = 0;
    for (size_t i = s.size(); i-- > 0;) {
        out.insert(out.begin(), s[i]);
        if (++n % 3 == 0 && i > 0) out.insert(out.begin(), L',');
    }
    return out;
}
} // namespace

void HomeView::draw(LensDraw& d, const RectF& area, const LensContext& c, int) {
    if (!c.host || !c.host->ready()) { d.emptyState(area, L"The world is starting."); return; }
    const Simulation& sim = c.host->sim();
    const History& h = sim.history();
    const DynArray<Human>& hs = sim.humans();
    size_t listNodes = 0;
    for (size_t i = 0; i < hs.size(); ++i) listNodes += h.eventsFor((HumanId)i).size();
    size_t parentLinks = 0;
    for (size_t i = 0; i < c.host->family().size(); ++i) parentLinks += c.host->family().childrenOf((HumanId)i).size();
    AvlTree<int64_t, HumanId> wealth;
    MaxHeap hungry;
    for (size_t i = 0; i < hs.size(); ++i) {
        if (!hs[i].alive) continue;
        wealth.insert(((int64_t)hs[i].wealth << 32) | (uint32_t)hs[i].id, hs[i].id);
        hungry.push(HeapItem{hs[i].hunger, hs[i].id, hs[i].id});
    }
    const HashTable<HumanId>& names = c.host->names().table();
    wchar_t load[16];
    swprintf_s(load, L"%.2f", (double)names.size() / (double)names.bucketCount());

    const float top = area.Y + d.px(4);
    const float colW = area.Width / 3, bw = colW - d.px(28);
    const float rowH = (area.Height - d.px(4)) / 4;
    const float bh = rowH - d.px(12) < d.px(44) ? rowH - d.px(12) : d.px(44);   // small window: thinner boxes, never touching
    auto box = [&](int col, int row) {
        return RectF(area.X + col * colW + d.px(14), top + row * rowH + (rowH - bh) / 2, bw, bh);
    };
    const RectF world = box(0, 0), humans = box(1, 0), events = box(2, 0);
    const RectF sched = box(0, 1), family = box(1, 1), causes = box(2, 1);
    const RectF hash = box(0, 2), avl = box(1, 2), heap = box(2, 2);
    const RectF path = box(0, 3), actions = box(1, 3), nav = box(2, 3);

    auto to = [&](View v) { return NavEntry{v, c.nav.person, c.nav.event}; };
    const NavEntry tPerson = to(View::Person), tEvents = to(View::Events), tFamily = to(View::Family),
                   tCauses = to(View::Causes), tHash = to(View::Hash), tWealth = to(View::Wealth),
                   tHeaps = to(View::Heaps), tPath = to(View::Path), tActions = to(View::Actions);
    const NodeStyle N = NodeStyle::Normal;
    const Font* f = d.note.get();
    d.node(world, L"World · grid " + std::to_wstring(sim.world().width()) + L"×" +
                  std::to_wstring(sim.world().height()) + L"\nDynArray of tiles", N, f);
    d.node(humans, L"Humans · DynArray × " + num(hs.size()) + L"\n" + num((size_t)c.host->alive()) + L" alive",
           N, f, &tPerson, L"Open Person");
    d.node(events, L"Event logs · LinkedList × " + num(hs.size()) + L"\n" + num(listNodes) + L" nodes", N, f,
           &tEvents, L"Open the selected person's linked list");
    d.node(sched, L"Scheduler · MinHeap\n" + num(sim.scheduler().size()) + L" waiting", N, f, &tHeaps,
           L"Open Heaps (min and max)");
    d.node(family, L"Family tree · DAG\n" + num(parentLinks) + L" parent links", N, f, &tFamily,
           L"Open the family tree (BFS)");
    d.node(causes, L"Cause graph · Graph\n" + num(h.causeGraph().nodeSlots()) + L" V / " +
                   num(h.causeGraph().edgeCount()) + L" E", N, f, &tCauses, L"Open the cause graph (reverse BFS)");
    d.node(hash, L"Name index · HashTable\n" + std::to_wstring(names.bucketCount()) + L" buckets · load " + load,
           N, f, &tHash, L"Open Hash (Find a person)");
    d.node(avl, L"Wealth · AVL tree\nn " + num(wealth.size()) + L" · height " + std::to_wstring(wealth.treeHeight()),
           N, f, &tWealth, L"Open Wealth (AVL search, top 5)");
    std::wstring top1 = hungry.empty() ? L"empty" : widen(hs[(size_t)hungry.peek().payload].name) + L" (" +
                                                       std::to_wstring(hungry.peek().key) + L")";
    d.node(heap, L"Hungriest · MaxHeap\ntop = " + top1, N, f, &tHeaps, L"Open Heaps");
    d.node(path, L"Paths · BFS, Dijkstra, A*\nQueue + MinHeap", N, f, &tPath, L"Open the path race");
    size_t logs = 0;
    unsigned long long writes = 0;
    for (size_t i = 0; i < hs.size(); ++i)
        if (const RingBuffer<ActionLogEntry>* lg = c.host->humanSystem().actionLog((HumanId)i))
            if (!lg->empty()) { ++logs; writes += lg->writes(); }   // ancestors never decide: their rings stay empty
    d.node(actions, L"Actions · RingBuffer × " + num(logs) + L"\n16 slots each · " + num((size_t)writes) + L" writes",
           N, f, &tActions, L"Open Actions (the selected person's ring)");
    d.node(nav, L"Lens navigation · Stack × 2\nback " + std::to_wstring(c.backDepth) + L" · fwd " +
                std::to_wstring(c.forwardDepth), NodeStyle::Current, f);

    auto right = [](const RectF& r) { return PointF(r.X + r.Width, r.Y + r.Height / 2); };
    auto left = [](const RectF& r) { return PointF(r.X, r.Y + r.Height / 2); };
    auto bottom = [](const RectF& r) { return PointF(r.X + r.Width / 2, r.Y + r.Height); };
    auto topOf = [](const RectF& r) { return PointF(r.X + r.Width / 2, r.Y); };
    d.arrow(right(world), left(humans));             // humans stand on tiles
    d.arrow(right(humans), left(events));            // each person owns an event list
    d.arrow(bottom(events), topOf(causes));          // every event is a graph node
    d.arrow(bottom(humans), topOf(family));          // parent links -> family DAG
    d.arrow(topOf(sched), bottom(world));            // timed world events
    d.arrow(bottom(family), topOf(avl));             // people ranked by wealth
    d.arrow(right(avl), left(heap));                 // people ordered by hunger
    if (rowH - bh > d.px(36)) d.pointer(L"you are here", topOf(nav), true);   // needs room above the box
}

std::wstring HomeView::facts(const LensContext& c, int) const {
    if (!c.host || !c.host->ready()) return L"";
    const Simulation& sim = c.host->sim();
    wchar_t b[24];
    swprintf_s(b, L"0x%016llx", (unsigned long long)sim.stateHash());
    return L"Simulation · day " + std::to_wstring(sim.tick()) + L" · " + std::to_wstring(sim.history().size()) +
           L" events · stateHash " + b;
}
