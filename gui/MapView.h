// MapView.h - the dark pixel-art island: terrain, people, selection; zoom, pan, click to select.
// Terrain: baked ONCE into a 32-bit bitmap at 16 px per tile (procedural pixel art: a base colour per
//          terrain, per-pixel speckle from hash(x, y, px, py), trees on forest, peaks on mountains), then
//          scaled with StretchBlt + COLORONCOLOR (crisp pixels) and culled to the visible part.
// Zoom: tile size 8/16/24/32/48 px, mouse wheel zooms around the cursor; drag (left or right) pans.
// Click: the nearest living person within one tile -> WM_APP_SELECT to the parent (auto-pause there).
// Double buffer: everything is drawn into a memory DC; OnEraseBkgnd returns TRUE (no flicker).
// Who uses it: WorldPane.
#pragma once
#include <vector>
#include <string>
#include <afxwin.h>
#include "SimHost.h"

const UINT WM_APP_SELECT = WM_APP + 1;   // wParam = HumanId (-1 = none); lParam = 0 map, 1 feed, 2 lens
const UINT WM_APP_TILE = WM_APP + 2;     // path mode: wParam = tile x, lParam = tile y

class CMapView : public CWnd {
    SimHost* host_ = nullptr;
    CBitmap terrain_;              // 16 px per tile
    bool baked_ = false;
    std::vector<unsigned char> burnt_;  // display only: tiles seen burning (charcoal once out). Not sim state.
    std::vector<tge::TileCoord> grassSpots_;   // 2x2 all-grass plots for homes (display only)
    CBitmap tint_;                 // kingdom territory tint, 1 px per tile, premultiplied alpha
    bool tintStale_ = true;        // a new or loaded world: its version number may equal the old one
    CBitmap people_;               // every villager sprite + shadow at the current zoom, side by side
    CBitmap house_;                // the 2x2-tile house at the current zoom
    int peopleTile_ = 0;           // the zoom people_ was drawn for
    void bakeTint();
    void bakePeople();
    void drawBanner(CDC& dc, const CRect& rc);
    uint32_t tintVersion_ = 0;
    int tile_ = 8;                 // current tile size in screen pixels
    double ox_ = 0, oy_ = 0;       // map pixel (at current zoom) shown at the view's top-left
    bool dragging_ = false, moved_ = false;
    CPoint dragFrom_;
    double dragOx_ = 0, dragOy_ = 0;
    tge::HumanId selected_ = -1;
    tge::HumanId hover_ = -1;      // person under the cursor (tooltip); display only
    CPoint mouse_{-1, -1};
    tge::Tick lastTick_ = -1;      // GUI-clock animation anchors (never sim state)
    ULONGLONG tickMs_ = 0;
    tge::TileCoord ripple_{-1, -1};
    bool familyRings_ = false;     // faint rings on the selected person's family (Family tab open)

    void bake();
    void clampOrigin();
    tge::HumanId pick(CPoint p) const;

public:
    void attach(SimHost* host) { host_ = host; }
    void rebake() { baked_ = false; tintStale_ = true; burnt_.clear(); hover_ = -1; Invalidate(FALSE); }
    void setSelected(tge::HumanId id) { selected_ = id; Invalidate(FALSE); }
    std::wstring banner;                  // one line over the map: what to do now (empty on day 0 = welcome)
    void zoomBy(int steps);               // View menu: -1 out, +1 in, around the middle of the map
    bool pickTiles = false;               // path mode (P): a click reports a tile, not a person
    void setFamilyRings(bool on) { familyRings_ = on; Invalidate(FALSE); }
    void fitIsland();
    void setZoom(int px);                  // --zoom: tile size in screen pixels (8/16/24/32/48)
    void reveal(tge::HumanId id);          // centre only if that person is outside the view
    void centerOn(tge::HumanId id);        // centre the view on a person (shots at high zoom)
    int tileSize() const { return tile_; }         // --uitest probes
    tge::HumanId hoverId() const { return hover_; }
    CPoint toScreen(int tx, int ty) const;
    int homeCount() const;         // living couples = homes built (display only, reads live state)
    void render(CDC& dc, const CRect& rc);

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC*) { return TRUE; }
    afx_msg BOOL OnMouseWheel(UINT flags, short delta, CPoint pt);
    afx_msg void OnLButtonDown(UINT flags, CPoint pt);
    afx_msg void OnLButtonUp(UINT flags, CPoint pt);
    afx_msg void OnRButtonDown(UINT flags, CPoint pt);
    afx_msg void OnRButtonUp(UINT flags, CPoint pt);
    afx_msg void OnMouseMove(UINT flags, CPoint pt);
    afx_msg void OnSize(UINT type, int cx, int cy);
    DECLARE_MESSAGE_MAP()
};
