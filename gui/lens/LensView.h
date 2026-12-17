// LensView.h - the interface every Lens view implements, and the five Phase 3 views.
// A view READS live structures through SimHost's const accessors (never mutates the sim), builds an
// optional trace (TraceSink filled by the real traced algorithm), and draws one diagram with LensDraw.
// Step model: step k in 0..n (n = trace.size()); steps [0, k) have happened, step k-1 is "current".
//            After a rebuild the view shows the end state (k = n); Play restarts from 0.
// Who uses it: LensPane.
#pragma once
#include <string>
#include "SimHost.h"
#include "lens/LensDraw.h"
#include "lens/LensTypes.h"
#include "core/viz/TraceSink.h"
#include "core/dsa/DynArray.h"
#include "core/humans/Family.h"
#include "core/dsa/AvlTree.h"
#include "core/dsa/MinHeap.h"
#include "core/dsa/MaxHeap.h"
#include "core/dsa/DsaStats.h"
#include "core/lab/ComplexityLab.h"
#include "core/navigation/Navigation.h"
#include <vector>

struct LensContext {
    const SimHost* host = nullptr;
    NavEntry nav;
    size_t backDepth = 0, forwardDepth = 0;     // the two navigation Stacks (shown on Home)
    bool personValid() const;
    bool eventValid() const;
};

class LensView {
public:
    tge::TraceSink trace;
    virtual ~LensView() = default;
    virtual View id() const = 0;
    virtual const wchar_t* pseudocode() const { return nullptr; }   // file in data/pseudocode, no ".txt"
    virtual bool wantsHover() const { return false; }                // true: repaint on every mouse move (charts)
    virtual void build(const LensContext&) {}                        // rebuild from live data
    virtual void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) = 0;
    virtual std::wstring facts(const LensContext& c, int step) const = 0;
    virtual bool applies(const LensContext& c) const { return c.host && c.host->ready(); }
    virtual size_t stepCount() const { return trace.size(); }        // animation length
    virtual int lineAt(int step) const {                             // pseudocode line (1-based) or 0
        return (step > 0 && (size_t)step <= trace.size()) ? trace[(size_t)step - 1].line : 0;
    }
};

class HomeView : public LensView {
public:
    View id() const override { return View::Home; }
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
};

class PersonView : public LensView {
public:
    View id() const override { return View::Person; }
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
    bool applies(const LensContext& c) const override { return c.personValid(); }
};

// The selected person's event log: History::eventsFor(id), a real LinkedList<EventId> (pool + handles).
class EventsView : public LensView {
    tge::DynArray<int32_t> handles_;            // node handles head -> tail, read from the real list
    tge::DynArray<tge::EventId> events_;
    tge::DynArray<int32_t> prev_, next_;        // the real prev/next handles of each node
public:
    View id() const override { return View::Events; }
    const wchar_t* pseudocode() const override { return L"events_walk"; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
    bool applies(const LensContext& c) const override { return c.personValid(); }
};

// Ancestors via Family::ancestorsBfs (traced, real queue order) + children from the children index.
class FamilyView : public LensView {
    tge::DynArray<tge::Relative> anc_;
    int maxQueue_ = 0;
public:
    static constexpr int MAX_DEPTH = 2;         // parents + grandparents: <= 7 tree nodes + children
    View id() const override { return View::Family; }
    const wchar_t* pseudocode() const override { return L"family_bfs"; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
    bool applies(const LensContext& c) const override { return c.personValid(); }
};

// Reverse BFS on the cause graph via History::traceRoots (traced), layered left -> right.
class CausesView : public LensView {
    tge::DynArray<tge::EventId> roots_;
    tge::DynArray<tge::EventId> nodes_;         // every event the BFS enqueued, BFS order
    tge::DynArray<int> dist_;                   // BFS distance from the target (parallel to nodes_)
    int maxQueue_ = 0;
public:
    View id() const override { return View::Causes; }
    const wchar_t* pseudocode() const override { return L"cause_bfs"; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
    bool applies(const LensContext& c) const override { return c.eventValid() || c.personValid(); }   // a person: opens their latest event
};

// Shared text helpers (UTF-8 core strings -> UI).
std::wstring personLabel(const SimHost& h, tge::HumanId id);           // "Edda #23"
std::wstring eventShort(const SimHost& h, tge::EventId id);            // "Day 40 · Hunger"
std::wstring dayText(tge::Tick t);                                     // "Day 40" / "12 y before"

// Find a person by name: NameIndex = our HashTable, chaining. Bucket window + chains + the probe.
class HashView : public LensView {
    std::wstring query_;                         // Find box text ("" = the selected person's name)
    std::wstring key_;                           // the name actually looked up
    tge::HumanId found_ = -1;
public:
    View id() const override { return View::Hash; }
    const wchar_t* pseudocode() const override { return L"hash_get"; }
    void setQuery(const std::wstring& q) { query_ = q; }
    const std::wstring& query() const { return query_; }
    tge::HumanId found() const { return found_; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
};

// Wealth ranking: an AvlTree<(wealth << 32 | id), HumanId> built on open from the living, searched
// for the selected person (traced findTraced); top 5 by reverse in-order.
class WealthView : public LensView {
    tge::AvlTree<int64_t, tge::HumanId> tree_;
    tge::DsaStats stats_;
    size_t inserts_ = 0;
    tge::DynArray<tge::HumanId> top_;
public:
    View id() const override { return View::Wealth; }
    const wchar_t* pseudocode() const override { return L"avl_find"; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
};

// Priority queues: MaxHeap (hunger, id) = hungriest first, MinHeap (health, id) = weakest first.
// Built on open from live values; the selected person is pushed (traced sift-up), then one pop
// (traced sift-down). The array is replayed from the trace, so every frame shows the real state.
class HeapsView : public LensView {
    std::vector<tge::HeapItem> base_;            // the heap array before the traced push
    tge::HeapItem pushed_{};
    tge::HeapItem popped_{};
    int mode_ = 0;
    tge::DsaStats stats_;
public:
    View id() const override { return View::Heaps; }
    const wchar_t* pseudocode() const override { return L"heap"; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
};

// The path race: BFS (Queue) vs Dijkstra (MinHeap) vs A* (MinHeap + Manhattan) on the real map,
// three traces replayed side by side. `trace` is the A* trace (its pseudocode is shown).
class PathView : public LensView {
    tge::TraceSink tBfs_, tDij_;
    tge::nav::PathResult rBfs_, rDij_, rAst_;
    tge::TileCoord from_{-1, -1}, to_{-1, -1};
    tge::TileCoord pickFrom_{-1, -1}, pickTo_{-1, -1};   // chosen with P + two map clicks
public:
    View id() const override { return View::Path; }
    const wchar_t* pseudocode() const override { return L"astar"; }
    void setTiles(tge::TileCoord a, tge::TileCoord b) { pickFrom_ = a; pickTo_ = b; }
    size_t stepCount() const override;
    int lineAt(int step) const override;
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
    bool applies(const LensContext& c) const override { return c.personValid() || pickFrom_.x >= 0; }
};

// The selected person's ActionLog: a RingBuffer of the last 16 decisions, drawn as a ring of slots
// with head / next pointers. Play replays the last writes in the order they happened.
class ActionsView : public LensView {
public:
    View id() const override { return View::Actions; }
    const wchar_t* pseudocode() const override { return L"ring"; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
    bool applies(const LensContext& c) const override { return c.personValid(); }
};

// The selected person's 24 memory slots (a fixed array in Human) with keep-score bars; Play runs the
// real eviction scan memory::worstSlot (traced) and marks the slot the next memory would replace.
class MemoryView : public LensView {
public:
    View id() const override { return View::Memory; }
    const wchar_t* pseudocode() const override { return L"memory_evict"; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
    bool applies(const LensContext& c) const override { return c.personValid(); }
};

// The live SpatialGrid over the whole map; Play runs the selected person's real nearby(pos, lookRadius)
// query (traced) cell by cell; the humans found are listed (clickable).
class GridView : public LensView {
public:
    View id() const override { return View::Grid; }
    const wchar_t* pseudocode() const override { return L"grid"; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
    bool applies(const LensContext& c) const override { return c.personValid(); }
private:
    std::vector<tge::HumanId> found_;
};

// Merge sort vs heap sort on the living population's wealth, both traced, replayed side by side.
class SortView : public LensView {
public:
    struct Item { int wealth = 0; tge::HumanId id = -1; };
    View id() const override { return View::Sorting; }
    const wchar_t* pseudocode() const override { return L"sortrace"; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
    size_t stepCount() const override;
    int lineAt(int step) const override;
private:
    std::vector<Item> init_, doneMerge_, doneHeap_;
    tge::TraceSink tHeap_;
    tge::DsaStats statsMerge_, statsHeap_;
};

// Complexity Lab: two line charts of counters measured on open by tge::lab::run (headless).
class LabView : public LensView {
public:
    View id() const override { return View::Lab; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
    bool wantsHover() const override { return true; }
private:
    tge::lab::Result res_;
    bool built_ = false;
};
