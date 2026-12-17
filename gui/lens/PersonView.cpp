// PersonView.cpp - Lens view 1 "Person": the Human record as one large node (identity, needs as thin
// bars, traits, skills, inventory, action), linked chips (parents, partner, children, last 3 events:
// all clickable), and the "Why?" table from the real Explanation the utility AI filled this tick.
// Complexity: O(children + 3) per frame. Who uses it: LensPane.
#include "lens/LensView.h"
#include <algorithm>
#include "Theme.h"
#include "core/humans/HumanQueries.h"
#include "core/history/EventType.h"

using namespace Gdiplus;
using namespace tge;

namespace {
std::wstring signedNum(int v) { return (v >= 0 ? L"+" : L"") + std::to_wstring(v); }
} // namespace

void PersonView::draw(LensDraw& d, const RectF& area, const LensContext& c, int) {
    if (!c.personValid()) { d.emptyState(area, L"Pause the world and click a person."); return; }
    const SimHost& host = *c.host;
    const DynArray<Human>& hs = host.sim().humans();
    const Human& h = hs[(size_t)c.nav.person];
    // The card fills the height: ten lines share the room under the title, from 18 up to 36 units each.
    const float lh = (std::max)(d.px(18), (std::min)(d.px(36), (area.Height - d.px(60)) / 10));

    // ---- the record node (left) ----
    const RectF rec(area.X, area.Y, area.Width * 0.52f, (std::min)(area.Height - 2, lh * 10 + d.px(60)));
    d.node(rec, L"", h.alive ? NodeStyle::Normal : NodeStyle::Empty, d.body.get());
    float x = rec.X + d.px(12), y = rec.Y + d.px(8);
    const float w = rec.Width - d.px(24);
    d.text(L"Human #" + std::to_wstring(h.id) + L" · " + widen(h.name), RectF(x, y, w, d.px(22)),
           d.title.get(), theme::lText);
    y += d.px(24);
    std::wstring line1 = L"age " + std::to_wstring(h.ageDays / 365) + L" y · ";
    line1 += h.alive ? (L"at (" + std::to_wstring(h.pos.x) + L"," + std::to_wstring(h.pos.y) + L") · doing " +
                        widen(actionName(h.action)))
                     : L"dead";
    d.text(line1, RectF(x, y, w, lh), d.note.get(), theme::lDim);
    y += lh + d.px(4);
    const struct { const wchar_t* n; int v; } needs[] = {
        {L"hunger", h.hunger}, {L"thirst", h.thirst}, {L"energy", h.energy}, {L"health", h.health}, {L"stress", h.stress}};
    for (const auto& n : needs) {
        d.text(n.n, RectF(x, y, d.px(56), lh), d.note.get(), theme::lDim);
        d.bar(RectF(x + d.px(60), y + lh * 0.39f, w - d.px(100), lh * 0.22f), n.v);
        d.text(std::to_wstring(n.v), RectF(x + w - d.px(34), y, d.px(34), lh), d.monoSmall.get(), theme::lText,
               StringAlignmentFar);
        y += lh;
    }
    y += d.px(4);
    auto row = [&](const wchar_t* label, const std::wstring& v) {
        d.text(label, RectF(x, y, d.px(64), lh), d.note.get(), theme::lDim);
        d.text(v, RectF(x + d.px(64), y, w - d.px(64), lh), d.note.get(), theme::lText);
        y += lh;
    };
    row(L"traits", L"greed " + std::to_wstring(h.greed) + L"  empathy " + std::to_wstring(h.empathy) +
                   L"  honesty " + std::to_wstring(h.honesty));
    row(L"", L"aggression " + std::to_wstring(h.aggression) + L"  laziness " + std::to_wstring(h.laziness));
    row(L"skills", L"foraging " + std::to_wstring(h.foraging) + L"  fighting " + std::to_wstring(h.fighting));
    row(L"inventory", L"food " + std::to_wstring(h.inv.food) + L"  water " + std::to_wstring(h.inv.water) +
                      L"  wood " + std::to_wstring(h.inv.wood) + L"  stone " + std::to_wstring(h.inv.stone));

    // ---- right column: the real "Why?" scoring table (Phase 12 simplify: family/event chips
    //      live in the Family and Events tabs; duplicating them here was clutter) ----
    const float cx = rec.X + rec.Width + d.px(24), cw = area.X + area.Width - cx;
    const Explanation& why = h.lastWhy;
    if (!h.alive) {
        d.text(host.obituary(h.id), RectF(cx, area.Y, cw, area.Height), d.note.get(),
               theme::lText, StringAlignmentNear, StringAlignmentNear);
        return;
    }
    float ty = area.Y;
    d.text(L"Why " + widen(actionName(why.chosen)) + L"?  score " + std::to_wstring(why.chosenScore),
           RectF(cx, ty, cw, d.px(20)), d.bold.get(), theme::lText);
    ty += d.px(22);
    d.text(L"= Σ weight × curve(value) / Σ|weight|", RectF(cx, ty, cw, lh), d.note.get(), theme::lDim);
    ty += lh;
    const float c1 = cx, c2 = cx + cw * 0.44f, c3 = cx + cw * 0.62f, c4 = cx + cw * 0.80f;
    d.text(L"consideration", RectF(c1, ty, c2 - c1, lh), d.note.get(), theme::lDim);
    d.text(L"value", RectF(c2, ty, c3 - c2, lh), d.note.get(), theme::lDim);
    d.text(L"weight", RectF(c3, ty, c4 - c3, lh), d.note.get(), theme::lDim);
    d.text(L"contrib", RectF(c4, ty, cx + cw - c4, lh), d.note.get(), theme::lDim);
    ty += lh;
    d.rule(cx, ty, cw);
    const float bottomY = area.Y + area.Height - lh;
    for (int i = 0; i < why.lineCount && ty + lh <= bottomY; ++i) {
        const Explanation::Line& l = why.lines[i];
        d.text(widen(l.what), RectF(c1, ty, c2 - c1, lh), d.note.get(), theme::lText);
        d.text(std::to_wstring(l.value), RectF(c2, ty, c3 - c2, lh), d.monoSmall.get(), theme::lText);
        d.text(signedNum(l.weight), RectF(c3, ty, c4 - c3, lh), d.monoSmall.get(), theme::lText);
        d.text(signedNum(l.contribution), RectF(c4, ty, cx + cw - c4, lh), d.monoSmall.get(), theme::lText);
        ty += lh;
    }
    if (why.lineCount == 0)
        d.text(L"No decision yet: step the world one day.", RectF(c1, ty, cw, lh), d.note.get(), theme::lDim);
    std::wstring ru = L"runner-up: ";
    bool any = false;
    for (int i = 0; i < 2; ++i) {
        if (why.runnerUpScore[i] < 0) continue;
        if (any) ru += L"  ·  ";
        ru += widen(actionName(why.runnerUp[i])) + L" " + std::to_wstring(why.runnerUpScore[i]);
        any = true;
    }
    if (any) d.text(ru, RectF(cx, bottomY, cw, lh), d.note.get(), theme::lDim);
}

std::wstring PersonView::facts(const LensContext& c, int) const {
    if (!c.personValid()) return L"";
    return L"Human record · struct in DynArray<Human> · index " + std::to_wstring(c.nav.person) +
           L" = id · O(1) lookup · Why? = this tick's Explanation";
}
