// MemoryView.cpp - Lens view "Memory": the selected person's bounded memory, a FIXED array of 24 slots
// inside the Human record (Human::memory[], memoryCount used). Each used slot shows the event, the other
// person, like/dislike and its keep-score bar: keep = (recency(age) * wR + salience * wS) / (wR + wS).
// Animation: the REAL eviction scan memory::worstSlot (traced), the same function remember() calls when
// all slots are full: slot 0 is the first "lowest", every other slot is compared, the lowest is the slot
// the next significant memory would replace. data/pseudocode/memory_evict.txt.
// Complexity: build and draw O(24). Who uses it: LensPane.
// Idea from: Generative Agents (Park et al. 2023): recency + importance retrieval score, integer version.
#include "lens/LensView.h"
#include "Theme.h"
#include "core/humans/Memory.h"
#include "core/history/EventType.h"

using namespace Gdiplus;
using namespace tge;

void MemoryView::build(const LensContext& c) {
    trace.clear();
    if (!c.personValid()) return;
    const HumanSystem& hs = c.host->humanSystem();
    memory::worstSlot(c.host->sim().humans()[(size_t)c.nav.person], c.host->sim().tick(), hs.recency(),
                      hs.tuning().human, &trace);
}

void MemoryView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (!c.personValid()) { d.emptyState(area, L"Pause the world and click a person."); return; }
    const Human& h = c.host->sim().humans()[(size_t)c.nav.person];
    const HumanSystem& sys = c.host->humanSystem();
    const HumanTuning& T = sys.tuning().human;
    const Tick now = c.host->sim().tick();
    const History& hist = c.host->sim().history();
    if (h.memoryCount == 0) { d.emptyState(area, personLabel(*c.host, h.id) + L" remembers nothing significant yet."); return; }
    const bool resting = (size_t)step >= trace.size();

    // Replay: scanned slots, the slot being compared now, the lowest so far.
    std::vector<bool> scanned(MEMORY_SLOTS, false);
    int current = -1, lowest = -1, lowestScore = 0;
    for (int k = 0; k < step && (size_t)k < trace.size(); ++k) {
        const TraceStep& t = trace[(size_t)k];
        if (t.kind == TraceKind::Visit) { scanned[(size_t)t.a] = true; current = t.a; lowest = t.a; lowestScore = t.b; }
        if (t.kind == TraceKind::Compare) {
            scanned[(size_t)t.a] = true; current = t.a;
            if (t.c) { lowest = t.a; lowestScore = t.b; }
        }
        if (t.kind == TraceKind::Hit) { current = -1; lowest = t.a; lowestScore = t.b; }
    }
    if (resting && !trace.empty()) { lowest = trace[trace.size() - 1].a; lowestScore = trace[trace.size() - 1].b; current = -1; }
    const bool full = h.memoryCount >= MEMORY_SLOTS;

    std::wstring head = L"Memories of " + personLabel(*c.host, h.id) + L": " + std::to_wstring(h.memoryCount) + L" / " +
                        std::to_wstring(MEMORY_SLOTS) + L" slots used · keep = (recency × " +
                        std::to_wstring(T.memWeightRecency) + L" + salience × " + std::to_wstring(T.memWeightSalience) +
                        L") / " + std::to_wstring(T.memWeightRecency + T.memWeightSalience);
    d.text(head, RectF(area.X, area.Y, area.Width, d.px(18)), d.note.get(), theme::lDim);
    std::wstring sub;
    if (lowest < 0) sub = L"";
    else if (resting)
        sub = std::wstring(full ? L"All 24 used: " : L"Once all 24 are used: ") + L"the next significant memory replaces \u25B6 slot [" +
              std::to_wstring(lowest) + L"] (lowest keep " + std::to_wstring(lowestScore) + L"), if it is worth more.";
    else
        sub = L"Scanning for the lowest keep-score: \u25B6 slot [" + std::to_wstring(lowest) + L"] (" + std::to_wstring(lowestScore) +
              L") so far" + (current >= 0 ? L", now comparing slot [" + std::to_wstring(current) + L"]" : L"") + L".";
    d.text(sub, RectF(area.X, area.Y + d.px(18), area.Width, d.px(18)), d.note.get(), theme::lPointer);

    const float top = area.Y + d.px(42);
    const int rows = MEMORY_SLOTS / 2;
    const float rowH = (area.Height - d.px(44)) / rows;
    const float colW = (area.Width - d.px(16)) / 2;
    for (int i = 0; i < MEMORY_SLOTS; ++i) {
        const int col = i / rows, row = i % rows;
        const float x = area.X + col * (colW + d.px(16)), y = top + row * rowH;
        const float h1 = rowH - d.px(3);
        const RectF slot(x, y, d.px(36), h1);
        if (i >= h.memoryCount) {
            d.node(slot, L"[" + std::to_wstring(i) + L"]", NodeStyle::Empty, d.monoSmall.get());
            d.text(L"empty", RectF(x + d.px(42), y, d.px(120), h1), d.note.get(), theme::lDim);
            continue;
        }
        const Memory& m = h.memory[i];
        NodeStyle s = NodeStyle::Normal;
        if (i == current || (resting && i == lowest)) s = NodeStyle::Current;
        else if (!resting && scanned[(size_t)i]) s = NodeStyle::Visited;
        const NavEntry toCause{View::Causes, h.id, m.event};
        const int keep = memory::keepScore(m, now, sys.recency(), T);
        const int rec = sys.recency().at(now - m.tick);
        std::wstring what = L"?";
        if (m.event >= 0 && (size_t)m.event < hist.size()) what = widen(eventTypeName(hist.get(m.event).type));
        d.node(slot, L"[" + std::to_wstring(i) + L"]", s, d.monoSmall.get(), &toCause,
               L"event #" + std::to_wstring(m.event) + L" · day " + std::to_wstring(m.tick) + L" · salience " +
                   std::to_wstring(m.salience) + L" · recency " + std::to_wstring(rec) + L" · valence " +
                   std::to_wstring(m.valence) + L" · click: its causes");
        const std::wstring who = m.other >= 0 ? personLabel(*c.host, m.other) : L"";
        const std::wstring feel = m.valence < 0 ? L" −" : (m.valence > 0 ? L" +" : L"");
        const bool isLowest = i == lowest;
        d.text((isLowest ? L"\u25B6 " : L"") + (L"d" + std::to_wstring(m.tick) + L" " + what + (who.empty() ? L"" : L" \u00B7 " + who) + feel),
               RectF(x + d.px(42), y, colW - d.px(42) - d.px(78), h1), d.note.get(), isLowest ? theme::lPointer : theme::lText);
        d.bar(RectF(x + colW - d.px(74), y + h1 / 2 - d.px(3), d.px(40), d.px(6)), keep);
        d.text(std::to_wstring(keep), RectF(x + colW - d.px(30), y, d.px(30), h1), d.monoSmall.get(), theme::lText,
               StringAlignmentFar);
    }
}

std::wstring MemoryView::facts(const LensContext& c, int) const {
    if (!c.personValid()) return L"";
    const Human& h = c.host->sim().humans()[(size_t)c.nav.person];
    std::wstring f = L"Human::memory[24] · used " + std::to_wstring(h.memoryCount) +
                     L" · scan O(24) · saved, hashed";
    if (!trace.empty()) f += L" · lowest slot " + std::to_wstring(trace[trace.size() - 1].a);
    return f;
}
