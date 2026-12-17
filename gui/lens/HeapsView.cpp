// HeapsView.cpp - Lens view 7 "Heaps": the proposal's min AND max priority queues on our own heaps.
//   Max-heap (MaxHeap): key = hunger, tiebreak = id -> the hungriest person is on top.
//   Min-heap (MinHeap): key = health, tiebreak = id -> the weakest person is on top.
// Both are built when the view opens from the live values of every living person (the sim's own
// MinHeap, the event scheduler, holds nothing in this world: no system schedules events; the facts
// strip shows its live size). The selected person is pushed last (traced sift-up), then one pop
// (traced sift-down). Shown as the array (i -> 2i+1, 2i+2) and the top three levels as a tree.
// Complexity: push/pop O(log n). Who uses it: LensPane.
#include "lens/LensView.h"
#include "Theme.h"

using namespace Gdiplus;
using namespace tge;

void HeapsView::build(const LensContext& c) {
    trace.clear();
    base_.clear();
    stats_ = DsaStats{};
    mode_ = c.nav.aux;
    if (!c.host || !c.host->ready()) return;
    const DynArray<Human>& hs = c.host->sim().humans();
    HumanId target = -1;
    if (c.personValid() && hs[(size_t)c.nav.person].alive) target = c.nav.person;
    for (size_t i = hs.size(); i-- > 0 && target < 0;) if (hs[i].alive) target = (HumanId)i;
    if (target < 0) return;
    auto itemOf = [&](const Human& h) { return HeapItem{mode_ == 0 ? h.hunger : h.health, h.id, h.id}; };
    pushed_ = itemOf(hs[(size_t)target]);
    if (mode_ == 0) {
        MaxHeap heap(&stats_);
        for (size_t i = 0; i < hs.size(); ++i) if (hs[i].alive && (HumanId)i != target) heap.push(itemOf(hs[i]));
        for (size_t i = 0; i < heap.size(); ++i) base_.push_back(heap.at(i));
        heap.push(pushed_, &trace);
        popped_ = heap.pop(&trace);
    } else {
        MinHeap heap(&stats_);
        for (size_t i = 0; i < hs.size(); ++i) if (hs[i].alive && (HumanId)i != target) heap.push(itemOf(hs[i]));
        for (size_t i = 0; i < heap.size(); ++i) base_.push_back(heap.at(i));
        heap.push(pushed_, &trace);
        popped_ = heap.pop(&trace);
    }
}

void HeapsView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (!c.host || !c.host->ready() || base_.empty()) { d.emptyState(area, L"Nobody is alive."); return; }
    const SimHost& host = *c.host;
    const bool resting = (size_t)step >= trace.size();
    const wchar_t* keyName = mode_ == 0 ? L"hunger" : L"health";

    // Replay the real array up to `step`.
    std::vector<HeapItem> arr = base_;
    int ca = -1, cb = -1;
    bool didPush = false, didPop = false;
    for (int k = 0; k < step && (size_t)k < trace.size(); ++k) {
        const TraceStep& t = trace[(size_t)k];
        ca = t.a; cb = t.b;
        if (t.kind == TraceKind::Push) { arr.push_back(pushed_); didPush = true; cb = -1; }
        if (t.kind == TraceKind::SiftUp || t.kind == TraceKind::SiftDown) std::swap(arr[(size_t)t.a], arr[(size_t)t.b]);
        if (t.kind == TraceKind::Pop) {
            didPop = true;
            arr[0] = arr.back();
            arr.pop_back();
            cb = -1;
        }
    }
    if (resting) { ca = -1; cb = -1; }

    // Toggle chips (clickable: switch heap).
    const float chipW = d.px(196), chipH = d.px(26);
    NavEntry toMax{View::Heaps, c.nav.person, c.nav.event, 0}, toMin{View::Heaps, c.nav.person, c.nav.event, 1};
    d.node(RectF(area.X, area.Y, chipW, chipH), L"Max-heap · hungriest first",
           mode_ == 0 ? NodeStyle::Current : NodeStyle::Normal, d.note.get(), &toMax, L"MaxHeap keyed (hunger, id)");
    d.node(RectF(area.X + chipW + d.px(8), area.Y, chipW, chipH), L"Min-heap · weakest first",
           mode_ == 1 ? NodeStyle::Current : NodeStyle::Normal, d.note.get(), &toMin, L"MinHeap keyed (health, id)");

    auto who = [&](const HeapItem& it) { return widen(host.sim().humans()[(size_t)it.payload].name); };
    auto styleAt = [&](int i) {
        if (i == ca) return NodeStyle::Current;
        if (i == cb) return NodeStyle::Visited;
        return NodeStyle::Normal;
    };

    // The array: a window of 10 cells around the current index.
    const int n = (int)arr.size(), cells = 10;
    int focus = ca >= 0 ? ca : 0;
    int first = focus - cells / 2;
    if (first + cells > n) first = n - cells;
    if (first < 0) first = 0;
    const float ay = area.Y + chipH + d.px(30);
    const float cw = (area.Width - d.px(24)) / cells;
    d.text(L"array (" + std::to_wstring(n) + L" items)" + (first > 0 ? L"  … " + std::to_wstring(first) + L" before" : L"") +
               (first + cells < n ? L"  … " + std::to_wstring(n - first - cells) + L" after" : L""),
           RectF(area.X, ay - d.px(22), area.Width * 0.6f, d.px(18)), d.note.get(), theme::lDim);
    d.text(L"children of i: 2i+1, 2i+2 \u00B7 parent: (i\u22121)/2", RectF(area.X, ay - d.px(22), area.Width, d.px(18)),
           d.note.get(), theme::lDim, StringAlignmentFar);
    for (int i = first; i < first + cells && i < n; ++i) {
        const RectF r(area.X + (i - first) * cw, ay, cw - d.px(4), d.px(36));
        NavEntry to{View::Person, arr[(size_t)i].payload, -1};
        d.node(r, L"[" + std::to_wstring(i) + L"] " + std::to_wstring(arr[(size_t)i].key) + L"\n" + who(arr[(size_t)i]),
               styleAt(i), d.note.get(), &to, L"Open " + personLabel(host, arr[(size_t)i].payload));
    }

    // The tree: levels 0..2 (indices 0..6).
    const float ty = ay + d.px(36) + d.px(32), nodeW = d.px(112), nodeH = d.px(32), levelH = nodeH + d.px(18);
    auto pos = [&](int i) {
        int level = 0;
        while ((1 << (level + 1)) - 1 <= i) ++level;
        const int first = (1 << level) - 1, count = 1 << level;
        const float slotW = area.Width / count;
        return RectF(area.X + (i - first) * slotW + (slotW - nodeW) / 2, ty + level * levelH, nodeW, nodeH);
    };
    for (int i = 1; i < n && i < 7; ++i) {
        const RectF p = pos((i - 1) / 2), r = pos(i);
        d.arrow(PointF(p.X + p.Width / 2, p.Y + p.Height), PointF(r.X + r.Width / 2, r.Y), false);
    }
    for (int i = 0; i < n && i < 7; ++i) {
        NavEntry to{View::Person, arr[(size_t)i].payload, -1};
        d.node(pos(i), L"[" + std::to_wstring(i) + L"] " + keyName + L" " + std::to_wstring(arr[(size_t)i].key) + L"\n" +
                           who(arr[(size_t)i]),
               styleAt(i), d.note.get(), &to, L"Open " + personLabel(host, arr[(size_t)i].payload));
    }
    const RectF top = pos(0);
    d.pointer(L"top", PointF(top.X + top.Width / 2, top.Y), true);

    std::wstring status = L"push " + who(pushed_) + L" (" + keyName + L" " + std::to_wstring(pushed_.key) + L")";
    status += didPush ? L" ✓" : L"";
    status += L"   ·   pop → " + (didPop ? who(popped_) + L" (" + keyName + L" " + std::to_wstring(popped_.key) + L")"
                                               : std::wstring(L"?"));
    SolidBrush paper{Color(theme::lBg)};                 // in a short window the lowest row would show through the text
    d.g.FillRectangle(&paper, area.X, area.Y + area.Height - d.px(20), area.Width, d.px(20));
    d.text(status, RectF(area.X, area.Y + area.Height - d.px(20), area.Width, d.px(20)), d.note.get(), theme::lText);
}

std::wstring HeapsView::facts(const LensContext& c, int step) const {
    if (!c.host || !c.host->ready()) return L"";
    int compares = 0, swaps = 0;
    for (int k = 0; k < step && (size_t)k < trace.size(); ++k) {
        if (trace[(size_t)k].kind == TraceKind::Compare) ++compares;
        if (trace[(size_t)k].kind == TraceKind::SiftUp || trace[(size_t)k].kind == TraceKind::SiftDown) ++swaps;
    }
    return std::wstring(mode_ == 0 ? L"MaxHeap<(hunger,id)>" : L"MinHeap<(health,id)>") + L" · built on open · n " +
           std::to_wstring(base_.size() + 1) + L" · O(log n) · compares " + std::to_wstring(compares) +
           L" swaps " + std::to_wstring(swaps) + L" · scheduler MinHeap " +
           std::to_wstring(c.host->sim().scheduler().size());
}
