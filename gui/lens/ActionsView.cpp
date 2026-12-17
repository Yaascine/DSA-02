// ActionsView.cpp - Lens view "Actions": the selected person's ActionLog, a RingBuffer of the last 16
// decisions (one per day, written by HumanSystem in the decide phase), drawn as a ring of 16 slots with
// the orange `head` (oldest) and `next` (where the next write goes) pointers.
// Animation: a replay through the REAL RingBuffer::push. A copy ring gets the same number of earlier
// writes untraced (so its slot layout equals the live ring's), then the logged entries are pushed
// again, traced: write -> (full? head moves past the overwritten slot). Step the world one day and
// the live ring shows the new write and the moved pointers. data/pseudocode/ring.txt.
// The ActionLog is diagnostics: not saved, not hashed (after a load it starts empty).
// Complexity: build O(writes) (a few hundred pushes); draw O(16). Who uses it: LensPane.
#include "lens/LensView.h"
#include "Theme.h"
#include "core/dsa/RingBuffer.h"
#include "core/humans/HumanQueries.h"
#include <cmath>

using namespace Gdiplus;
using namespace tge;

namespace {
const RingBuffer<ActionLogEntry>* logOf(const LensContext& c) {
    if (!c.personValid()) return nullptr;
    return c.host->humanSystem().actionLog(c.nav.person);
}
} // namespace

void ActionsView::build(const LensContext& c) {
    trace.clear();
    const RingBuffer<ActionLogEntry>* log = logOf(c);
    if (!log || log->empty()) return;
    RingBuffer<int> replay(log->capacity());
    const unsigned long long earlier = log->writes() - log->size();
    for (unsigned long long k = 0; k < earlier; ++k) replay.push(-1);         // older, overwritten writes
    for (size_t i = 0; i < log->size(); ++i) replay.push((int)i, &trace);     // the logged ones, traced
}

void ActionsView::draw(LensDraw& d, const RectF& area, const LensContext& c, int step) {
    if (!c.personValid()) { d.emptyState(area, L"Pause the world and click a person."); return; }
    const RingBuffer<ActionLogEntry>* log = logOf(c);
    if (!log || log->empty()) {
        d.emptyState(area, personLabel(*c.host, c.nav.person) + L" has made no decision since the world started or loaded.");
        return;
    }
    const size_t cap = log->capacity();
    const bool resting = (size_t)step >= trace.size();

    // Replay state: which slots have been written again so far, and the slot being written now.
    std::vector<int> shown(cap, -1);                  // slot -> index into the log (i-th oldest), -1 = not yet
    int currentSlot = -1, writesDone = 0;
    bool evictedNow = false;
    for (int k = 0; k < step && (size_t)k < trace.size(); ++k) {
        const TraceStep& t = trace[(size_t)k];
        if (t.kind == TraceKind::Write) { shown[(size_t)t.a] = writesDone++; currentSlot = t.a; evictedNow = t.b != 0; }
    }
    if (resting) {
        for (size_t i = 0; i < log->size(); ++i) shown[(log->head() + i) % cap] = (int)i;
        currentSlot = -1;
    }

    d.text(L"Last " + std::to_wstring(log->size()) + L" decisions of " + personLabel(*c.host, c.nav.person) +
           L" (one per day) in a ring of " + std::to_wstring(cap) + L" slots",
           RectF(area.X, area.Y, area.Width, d.px(20)), d.note.get(), theme::lDim);

    const float nodeW = d.px(68), nodeH = d.px(34);
    const float cx = area.X + area.Width / 2, cy = area.Y + d.px(22) + (area.Height - d.px(22)) / 2;
    float rx = area.Width / 2 - nodeW / 2 - d.px(60);         // room for a pointer label beside a side slot
    float ry = (area.Height - d.px(22)) / 2 - nodeH / 2 - d.px(24);
    if (rx > d.px(230)) rx = d.px(230);
    Pen ring(Color(theme::lRule), d.px(2));
    d.g.DrawRectangle(&ring, cx - rx, cy - ry, 2 * rx, 2 * ry);
    // Slot k clockwise from the top: five along the top, three down each side, five along the bottom.
    // (On an ellipse the slots near the sides overlapped.)
    static const float SX[16] = {0, .36f, .72f, 1, 1, 1, .72f, .36f, 0, -.36f, -.72f, -1, -1, -1, -.72f, -.36f};
    static const float SY[16] = {-1, -1, -1, -.45f, 0, .45f, 1, 1, 1, 1, 1, .45f, 0, -.45f, -1, -1};

    const size_t head = log->head(), next = log->nextWrite();
    const size_t replayNext = (head + (size_t)writesDone) % cap;      // where the replay writes next
    for (size_t k = 0; k < cap; ++k) {
        const float x = cx + rx * SX[k % 16], y = cy + ry * SY[k % 16];
        const RectF r(x - nodeW / 2, y - nodeH / 2, nodeW, nodeH);
        const int idx = shown[k];
        if (idx < 0) {
            const bool older = log->slotUsed(k);          // holds an entry the replay has not reached yet
            d.node(r, L"[" + std::to_wstring(k) + L"]" + (older ? L"\nolder" : L""), NodeStyle::Empty, d.monoSmall.get());
        } else {
            const ActionLogEntry& e = log->at((size_t)idx);
            NodeStyle s = (int)k == currentSlot ? NodeStyle::Current : NodeStyle::Normal;
            const NavEntry to{View::Person, c.nav.person, -1};
            d.node(r, L"[" + std::to_wstring(k) + L"] d" + std::to_wstring(e.day) + L"\n" + widen(actionName(e.action)),
                   s, d.note.get(), &to,
                   L"slot " + std::to_wstring(k) + L" · day " + std::to_wstring(e.day) + L" · " +
                       widen(actionName(e.action)) + L" (score " + std::to_wstring(e.score) + L")" +
                       (e.changed ? L" · changed that day" : L""));
        }
    }
    // Pointer labels after all nodes, placed OUTSIDE the ring along the slot's direction, so they never
    // sit on a neighbouring slot.
    auto pointAt = [&](size_t k, const std::wstring& label) {
        const float sx = SX[k % 16], sy = SY[k % 16];
        const bool side = sx == 1 || sx == -1;                        // side slots point sideways, rows up or down
        const float ux = side ? sx : 0, uy = side ? 0 : sy;
        const PointF edge(cx + rx * sx + ux * nodeW / 2, cy + ry * sy + uy * nodeH / 2);
        const PointF lab(edge.X + ux * d.px(30), edge.Y + uy * d.px(18));
        d.arrow(PointF(lab.X - ux * d.px(8), lab.Y - uy * d.px(6)), PointF(edge.X + ux * d.px(2), edge.Y + uy * d.px(2)),
                true, false, theme::lPointer);
        const float lw = side ? d.px(58) : d.px(100);
        const float lx = ux > 0.3f ? lab.X - d.px(4) : (ux < -0.3f ? lab.X - lw + d.px(4) : lab.X - lw / 2);
        d.text(label, RectF(lx, lab.Y - d.px(16), lw, d.px(32)), d.monoSmall.get(), theme::lPointer,
               ux > 0.3f ? StringAlignmentNear : (ux < -0.3f ? StringAlignmentFar : StringAlignmentCenter));
    };
    if (resting) {
        if (head == next) pointAt(head, SX[head % 16] == 1 || SX[head % 16] == -1 ? L"head =\nnext" : L"head = next");
        else { pointAt(head, L"head"); pointAt(next, L"next"); }
    } else if (writesDone < (int)log->size()) {
        pointAt(replayNext, L"next");
    }

    // Centre: the two indices and what the last step did.
    std::wstring mid = L"capacity " + std::to_wstring(cap) + L" · size " + std::to_wstring(log->size()) +
                       L"\nhead " + std::to_wstring(head) + L" · next " + std::to_wstring(next) +
                       L"\nwrites so far " + std::to_wstring(log->writes());
    if (!resting && currentSlot >= 0)
        mid = L"write " + std::to_wstring(writesDone) + L" of " + std::to_wstring(log->size()) + L" → slot " +
              std::to_wstring(currentSlot) + (evictedNow ? L"\nfull: overwrote the oldest,\nhead moved on" : L"\nnot full yet: count + 1");
    d.text(mid, RectF(cx - rx + nodeW / 2, cy - d.px(36), 2 * rx - nodeW, d.px(72)), d.mono.get(), theme::lText,
           StringAlignmentCenter);
    if (resting)
        d.text(L"Press Step to add one more day.",
               RectF(area.X, area.Y + area.Height - d.px(18), area.Width, d.px(18)), d.note.get(), theme::lDim);
}

std::wstring ActionsView::facts(const LensContext& c, int) const {
    const RingBuffer<ActionLogEntry>* log = logOf(c);
    if (!log) return L"";
    return L"RingBuffer<ActionLogEntry> · " + std::to_wstring(log->capacity()) + L" slots · head " +
           std::to_wstring(log->head()) + L" · count " + std::to_wstring(log->size()) +
           L" · push O(1) · not saved or hashed";
}
