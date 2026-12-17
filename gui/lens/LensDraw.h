// LensDraw.h - the ONLY place that draws Lens nodes, edges, pointer labels and null boxes, and the
//          shared hit-test registry: every node drawn with a target registers its rectangle, so every
//          diagram is clickable the same way (hover = 2.5 px stroke + hand cursor + tooltip).
// Style (FINISH_PLAN.md 3.3): rounded rect r=4, 1.5 px lStroke, lNode at 50% alpha; current = solid
//          lCurrent + white text; visited = lVisited; empty/null/dead = dashed lEmpty; pointer labels
//          (head, tail, root, top, you are here) are the ONLY orange.
// Layout helpers: list rows that wrap, binary tree by in-order x / depth y, layered left->right.
// Who uses it: the view classes and LensPane.
#pragma once
#include <afxwin.h>
#include <objidl.h>
#include <gdiplus.h>
#include <memory>
#include <string>
#include <vector>
#include "lens/LensTypes.h"

enum class NodeStyle { Normal, Current, Visited, Empty };

struct HitTarget {
    Gdiplus::RectF r;
    NavEntry nav;
    std::wstring tip;
};

class LensDraw {
public:
    Gdiplus::Graphics& g;
    float zoom;                                  // text size: 1.0, up to 1.25 for large text (A+)
    Gdiplus::PointF mouse;                       // for hover (from the canvas)
    std::vector<HitTarget>& hits;                // filled while drawing
    int hovered = -1;

    std::unique_ptr<Gdiplus::Font> body, bold, title, mono, monoSmall, note;

    LensDraw(Gdiplus::Graphics& gr, float z, Gdiplus::PointF m, std::vector<HitTarget>& h);

    float px(float v) const { return v * zoom; }
    Gdiplus::SizeF measure(const std::wstring& s, const Gdiplus::Font* f) const;

    // A node: rounded rect + centred text (lines separated by '\n'). Registers a hit target if `nav`.
    void node(const Gdiplus::RectF& r, const std::wstring& text, NodeStyle s, const Gdiplus::Font* f,
              const NavEntry* nav = nullptr, const std::wstring& tip = L"");
    // Straight arrow a -> b (head 6 px); dashed for "maybe" links.
    void arrow(Gdiplus::PointF a, Gdiplus::PointF b, bool head = true, bool dashed = false, unsigned argb = 0);
    // One right-angle bend: a -> (a.x, mid) -> (b.x, mid) -> b, arrow at b.
    void elbow(Gdiplus::PointF a, Gdiplus::PointF b, float midY, bool head = true);
    // Any right-angle route (2..8 points), arrow at the last point.
    void polyline(const Gdiplus::PointF* pts, int n, bool head = true);
    // Orange pointer label above (up=true) or below an anchor point, with a short arrow to it.
    void pointer(const std::wstring& label, Gdiplus::PointF at, bool above = true);
    // A dashed "null" box.
    void nullBox(const Gdiplus::RectF& r);
    void text(const std::wstring& s, const Gdiplus::RectF& r, const Gdiplus::Font* f, unsigned argb,
              Gdiplus::StringAlignment h = Gdiplus::StringAlignmentNear,
              Gdiplus::StringAlignment v = Gdiplus::StringAlignmentCenter);
    // A thin horizontal bar 0..100 (needs, keep-scores).
    void bar(const Gdiplus::RectF& r, int value);
    void rule(float x, float y, float w);        // 1 px lRule separator
    void emptyState(const Gdiplus::RectF& area, const std::wstring& sentence);
};
