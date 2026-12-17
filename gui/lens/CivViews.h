// CivViews.h - the civilization Lens views (empire scenario only).
// EmpiresView: kingdom cards (king/pop/territory/treasury/tech) + the REAL UnionFind parent/rank
//              arrays over owned tiles; Play replays the recorded union/crown/tech ops.
// WarsView:    active wars (front tile, last strengths) + the battle/conquest/peace op log.
// Both read live state through SimHost const accessors; neither mutates the sim.
// Who uses it: LensPane. Pseudocode: data/pseudocode/empires.txt, wars.txt, union_find.txt.
#pragma once
#include "lens/LensView.h"

class EmpiresView : public LensView {
public:
    View id() const override { return View::Empires; }
    const wchar_t* pseudocode() const override { return L"empires"; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
    bool applies(const LensContext& c) const override;
};

class WarsView : public LensView {
    std::vector<size_t> opIndex_;      // trace step k -> index of that war op in Politics::ops
public:
    View id() const override { return View::Wars; }
    const wchar_t* pseudocode() const override { return L"wars"; }
    void build(const LensContext& c) override;
    void draw(LensDraw& d, const Gdiplus::RectF& area, const LensContext& c, int step) override;
    std::wstring facts(const LensContext& c, int step) const override;
    bool applies(const LensContext& c) const override;
};
