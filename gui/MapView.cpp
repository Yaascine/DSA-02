// MapView.cpp - see MapView.h.
// Terrain bake: Kenney CC0 16x16 tiles (Tiny Town / Tiny Farm) composited into the cached bitmap;
// water and mountain peaks are hand-made 16x16 pixel art in the same palette (the packs ship none).
// Without data/sprites the old procedural tiles and dot people remain as the fallback.
#include "MapView.h"
#include "Assets.h"
#include "Theme.h"
#pragma comment(lib, "msimg32.lib")   // AlphaBlend
#include <atlimage.h>
#include <cmath>
#include <vector>

using namespace tge;
using namespace Gdiplus;

BEGIN_MESSAGE_MAP(CMapView, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_MOUSEWHEEL()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_WM_RBUTTONDOWN()
    ON_WM_RBUTTONUP()
    ON_WM_MOUSEMOVE()
    ON_WM_SIZE()
END_MESSAGE_MAP()

namespace {

const int BAKE = 16;                         // pixels per tile in the cached bitmap
const int ZOOMS[] = {4, 6, 8, 16, 24, 32, 48};
const int ZOOM_COUNT = 7;

uint32_t mix(uint32_t a) {                   // small integer hash (display only, never sim state)
    a ^= a >> 16; a *= 0x7feb352dU; a ^= a >> 15; a *= 0x846ca68bU; a ^= a >> 16;
    return a;
}
uint32_t hash4(int x, int y, int px, int py) {
    return mix((uint32_t)x * 73856093U ^ (uint32_t)y * 19349663U ^ (uint32_t)px * 83492791U ^ (uint32_t)py * 2654435761U);
}

uint32_t argb(COLORREF c) {                  // COLORREF is 0x00BBGGRR; GDI+ wants 0xAARRGGBB
    return 0xFF000000u | ((uint32_t)GetRValue(c) << 16) | ((uint32_t)GetGValue(c) << 8) | (uint32_t)GetBValue(c);
}

uint32_t rgb(int r, int g, int b) {          // 0x00RRGGBB for a 32-bit DIB
    r = r < 0 ? 0 : (r > 255 ? 255 : r);
    g = g < 0 ? 0 : (g > 255 ? 255 : g);
    b = b < 0 ? 0 : (b > 255 ? 255 : b);
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

struct Base { int r, g, b; };
Base baseOf(Terrain t) {
    switch (t) {
        case Terrain::DeepOcean: return {22, 46, 70};
        case Terrain::Ocean:     return {33, 74, 108};
        case Terrain::Lake:      return {44, 98, 140};
        case Terrain::Beach:     return {176, 156, 104};
        case Terrain::Grass:     return {78, 118, 58};
        case Terrain::Forest:    return {58, 98, 48};
        case Terrain::Desert:    return {170, 140, 86};
        case Terrain::Hills:     return {104, 114, 70};
        case Terrain::Mountain:  return {108, 106, 102};
        case Terrain::Snow:      return {206, 214, 220};
    }
    return {255, 0, 255};
}

// ---- fallback procedural tile (no sprites on disk) ----
void paintTile(std::vector<uint32_t>& px, int stride, int x, int y, const Tile& t) {
    const Base b = baseOf(t.terrain);
    const uint32_t th = hash4(x, y, 0, 0);
    for (int py = 0; py < BAKE; ++py)
        for (int pxx = 0; pxx < BAKE; ++pxx) {
            const uint32_t h = hash4(x, y, pxx, py);
            int d = (int)(h % 7) - 3;                                // speckle
            int r = b.r + d * 3, g = b.g + d * 3, bl = b.b + d * 3;
            switch (t.terrain) {
                case Terrain::Grass:
                    if (h % 23 == 0) { r += 18; g += 26; bl += 8; }       // blades
                    break;
                case Terrain::Ocean: case Terrain::DeepOcean: case Terrain::Lake:
                    if ((py + (int)(th % 5)) % 6 == 0 && (pxx + py / 2 + (int)(th % 7)) % 9 < 3) { r += 22; g += 26; bl += 30; }   // waves
                    break;
                case Terrain::Beach: case Terrain::Desert:
                    if (h % 17 == 0) { r -= 22; g -= 22; bl -= 18; }      // pebbles
                    break;
                case Terrain::Forest: {
                    const int cx[2] = {4 + (int)(th % 3), 11 - (int)((th >> 3) % 3)};
                    const int cy[2] = {5 + (int)((th >> 5) % 3), 10 + (int)((th >> 7) % 2)};
                    for (int k = 0; k < 2; ++k) {
                        const int dx = pxx - cx[k], dy = py - cy[k];
                        const int d2 = dx * dx + dy * dy;
                        if (d2 <= 9) { r = 36 + d * 2; g = 82 + d * 3; bl = 38; if (dx < 0 && dy < 0) { g += 18; r += 6; } }
                        else if (d2 <= 13) { r = 24; g = 48; bl = 26; }
                        else if (dx == 0 && dy >= 3 && dy <= 5) { r = 84; g = 60; bl = 38; }
                    }
                    break;
                }
                case Terrain::Hills: {
                    const int dx = pxx - 8, dy = py - 10;
                    if (dx * dx + 2 * dy * dy < 30 && dy <= 0) { r += 14; g += 12; bl += 6; }
                    break;
                }
                case Terrain::Mountain: case Terrain::Snow: {
                    const int top = 3, bottom = 14, half = (py - top) * 6 / (bottom - top);
                    if (py >= top && py <= bottom && pxx >= 8 - half && pxx <= 8 + half) {
                        const bool left = pxx <= 8;
                        const int lift = left ? 22 : -10;
                        r += lift; g += lift; bl += lift;
                        if (t.terrain == Terrain::Mountain && py <= top + 3) { r = 220; g = 224; bl = 228; }   // snow cap
                    }
                    break;
                }
            }
            px[(size_t)(y * BAKE + py) * (size_t)stride + (size_t)(x * BAKE + pxx)] = rgb(r, g, bl);
        }
}

// ---- sprite bake ----
struct Spr { const uint32_t* px = nullptr; int stride = 0; };   // premultiplied ARGB, 16x16

// Composite a 16x16 sprite (premultiplied alpha) over the buffer at tile (x, y).
void blit(std::vector<uint32_t>& px, int stride, int x, int y, const Spr& s) {
    if (!s.px) return;
    for (int row = 0; row < BAKE; ++row) {
        const uint32_t* src = s.px + (size_t)row * s.stride;
        uint32_t* dst = &px[(size_t)(y * BAKE + row) * (size_t)stride + (size_t)x * BAKE];
        for (int c = 0; c < BAKE; ++c) {
            const uint32_t v = src[c];
            const uint32_t a = v >> 24;
            if (a == 255) dst[c] = v & 0xFFFFFF;
            else if (a) {
                const uint32_t d = dst[c], ia = 255 - a;
                const uint32_t r = ((v >> 16) & 255) + (((d >> 16) & 255) * ia) / 255;
                const uint32_t g = ((v >> 8) & 255) + (((d >> 8) & 255) * ia) / 255;
                const uint32_t b = (v & 255) + ((d & 255) * ia) / 255;
                dst[c] = (r << 16) | (g << 8) | b;
            }
        }
    }
}

void fill(std::vector<uint32_t>& px, int stride, int x, int y, uint32_t c) {
    for (int row = 0; row < BAKE; ++row)
        for (int col = 0; col < BAKE; ++col)
            px[(size_t)(y * BAKE + row) * (size_t)stride + (size_t)x * BAKE + col] = c;
}

// Hand-made water in the Kenney palette: flat base + a few light wave dashes (3 variants).
void water(std::vector<uint32_t>& px, int stride, int x, int y, Terrain t, uint32_t th) {
    const Base b = t == Terrain::DeepOcean ? Base{40, 82, 124} : (t == Terrain::Lake ? Base{86, 146, 188} : Base{70, 128, 172});
    const uint32_t base = rgb(b.r, b.g, b.b), lite = rgb(b.r + 34, b.g + 34, b.b + 30);
    fill(px, stride, x, y, base);
    static const int waves[3][5][2] = {
        {{2, 2}, {9, 5}, {4, 8}, {11, 11}, {6, 14}},
        {{6, 1}, {1, 4}, {10, 7}, {3, 10}, {12, 13}},
        {{10, 2}, {3, 5}, {7, 8}, {12, 11}, {1, 14}},
    };
    const int v = (int)(th % 3);
    for (auto& w : waves[v]) {
        const int len = 4 + (int)((th >> 4) % 2);
        for (int k = 0; k < len && w[0] + k < 16; ++k)
            px[(size_t)(y * BAKE + w[1]) * (size_t)stride + (size_t)x * BAKE + w[0] + k] = lite;
    }
}

// Hand-made peak on grass: outlined triangle, lit left face; Snow adds a white cap.
void peak(std::vector<uint32_t>& px, int stride, int x, int y, bool snow) {
    static const char* art[16] = {
        "................",
        "................",
        ".......oo.......",
        "......oiro......",
        ".....oiirro.....",
        ".....oiirro.....",
        "....oiiirrro....",
        "....oiiirrro....",
        "...oiiiirrrro...",
        "...oiiiirrrro...",
        "..oiiiiirrrrro..",
        "..oiiiiirrrrro..",
        ".oiiiiiirrrrrro.",
        ".oiiiiiirrrrrro.",
        "oooooooooooooooo",
        "................",
    };
    static const char* cap[8] = {
        "................",
        "................",
        ".......ss.......",
        "......ssss......",
        ".....osssso.....",
        ".....osssso.....",
        "....oossssoo....",
        "....oisssiro....",
    };
    const uint32_t O = rgb(74, 70, 64), R = rgb(148, 144, 136), I = rgb(176, 172, 164), S = rgb(236, 240, 244);
    for (int row = 0; row < BAKE; ++row)
        for (int col = 0; col < BAKE; ++col) {
            const char c = (snow && row < 8) ? cap[row][col] : art[row][col];
            uint32_t v = 0;
            switch (c) {
                case 'o': v = O; break;
                case 'r': v = R; break;
                case 'i': v = I; break;
                case 's': v = S; break;
                default: continue;
            }
            px[(size_t)(y * BAKE + row) * (size_t)stride + (size_t)x * BAKE + col] = v;
        }
}

bool grassy(Terrain t) {
    return t == Terrain::Grass || t == Terrain::Forest || t == Terrain::Hills;
}

// Beach auto-tiling: the sand tile whose grass edges match the neighbouring land tiles.
int beachTile(const World& w, int x, int y) {
    auto at = [&](int dx, int dy) {
        const int nx = x + dx, ny = y + dy;
        if (nx < 0 || ny < 0 || nx >= w.width() || ny >= w.height()) return false;
        return grassy(w.tile({(int16_t)nx, (int16_t)ny}).terrain);
    };
    const int m = (at(0, -1) ? 1 : 0) | (at(-1, 0) ? 2 : 0) | (at(1, 0) ? 4 : 0) | (at(0, 1) ? 8 : 0);
    switch (m) {
        case 0:
            if (at(-1, -1)) return 39;
            if (at(1, -1)) return 40;
            if (at(1, 1)) return 41;
            if (at(-1, 1)) return 42;
            return 25;
        case 1: return 13;
        case 2: return 24;
        case 4: return 26;
        case 8: return 37;
        case 3: return 12;
        case 5: return 14;
        case 10: return 36;
        case 12: return 38;
    }
    return 25;
}

void paintTileSprites(std::vector<uint32_t>& px, int stride, int x, int y, const Tile& t,
                      const Spr* town, const Spr* farm, const World& w) {
    const uint32_t th = hash4(x, y, 0, 0);
    auto T = [&](int i) { blit(px, stride, x, y, town[i]); };
    auto F = [&](int i) { blit(px, stride, x, y, farm[i]); };
    const int gv = (int)(th % 20);
    auto grassBase = [&]() {
        // Town 0/1/2 are full grass tiles; the farm "grass" tiles are edge fragments, not bases.
        if (th % 13 == 0) T(43);                       // rocky grass
        else if (gv < 14) T(0);
        else if (gv < 17) T(1);
        else T(2);
    };
    switch (t.terrain) {
        case Terrain::DeepOcean: case Terrain::Ocean: case Terrain::Lake:
            water(px, stride, x, y, t.terrain, th);
            return;
        case Terrain::Beach:
            T(beachTile(w, x, y));
            return;
        case Terrain::Desert:
            T(25);
            if (th % 19 == 0) F(55);                   // dry bush
            return;
        case Terrain::Mountain: case Terrain::Snow:
            grassBase();
            peak(px, stride, x, y, t.terrain == Terrain::Snow);
            return;
        case Terrain::Forest: {
            grassBase();
            if (th % 2 == 0) {                         // clearings between trees keep people readable
                const int pick = (int)((th >> 1) % 4);
                int tree = pick < 2 ? 4 : (pick == 2 ? 5 : 27);
                if (th % 17 == 0) tree = th % 2 == 0 ? 3 : 15;   // a few autumn trees
                T(tree);
            }
            if (th % 37 == 0) T(29);                   // mushrooms under the trees
            return;
        }
        case Terrain::Hills:
            grassBase();
            if (th % 3 != 0) F(th % 2 == 0 ? 39 : 56); // round bush / green bush
            return;
        case Terrain::Grass:
            grassBase();
            if (th % 257 == 0) F(120 + (int)((th >> 3) % 3));   // sheep / goat / chicken
            else if (th % 197 == 0) F(66);             // wheat patch
            else if (th % 211 == 0) F(30);             // crops
            else if (th % 83 == 0) T(29);              // mushrooms
            else if (th % 61 == 0) T(17);              // sprout
            return;
    }
}

const wchar_t* actionName(ActionType a) {
    switch (a) {
        case ActionType::Steal: return L"stealing";
        case ActionType::Share: return L"sharing";
        case ActionType::Forage: return L"foraging";
        case ActionType::Drink: return L"drinking";
        case ActionType::Rest: return L"resting";
        case ActionType::Flee: return L"fleeing";
        default: return L"wandering";
    }
}

} // namespace

void CMapView::bake() {
    const World& w = host_->sim().world();
    const int W = w.width() * BAKE, H = w.height() * BAKE;
    std::vector<uint32_t> px((size_t)W * (size_t)H);
    if (assets::haveSprites()) {
        // lock every shipped sprite once; composite per tile (premultiplied alpha over the base)
        BitmapData td[132], fd[132];
        Spr town[132], farm[132];
        const Rect lockRect(0, 0, BAKE, BAKE);
        for (int i = 0; i < 132; ++i) {
            if (Bitmap* b = assets::town(i)) {
                if (b->LockBits(&lockRect, ImageLockModeRead, PixelFormat32bppPARGB, &td[i]) == Ok) {
                    town[i].px = (const uint32_t*)td[i].Scan0;
                    town[i].stride = td[i].Stride / 4;
                }
            }
            if (Bitmap* b = assets::farm(i)) {
                if (b->LockBits(&lockRect, ImageLockModeRead, PixelFormat32bppPARGB, &fd[i]) == Ok) {
                    farm[i].px = (const uint32_t*)fd[i].Scan0;
                    farm[i].stride = fd[i].Stride / 4;
                }
            }
        }
        for (int y = 0; y < w.height(); ++y)
            for (int x = 0; x < w.width(); ++x)
                paintTileSprites(px, W, x, y, w.tile({(int16_t)x, (int16_t)y}), town, farm, w);
        for (int i = 0; i < 132; ++i) {
            if (town[i].px) assets::town(i)->UnlockBits(&td[i]);
            if (farm[i].px) assets::farm(i)->UnlockBits(&fd[i]);
        }
    } else {
        for (int y = 0; y < w.height(); ++y)
            for (int x = 0; x < w.width(); ++x) paintTile(px, W, x, y, w.tile({(int16_t)x, (int16_t)y}));
    }

    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -H;                  // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    CClientDC screen(this);
    if (terrain_.GetSafeHandle()) terrain_.DeleteObject();
    terrain_.CreateCompatibleBitmap(&screen, W, H);
    SetDIBits(screen.GetSafeHdc(), (HBITMAP)terrain_.GetSafeHandle(), 0, H, px.data(), &bi, DIB_RGB_COLORS);
    baked_ = true;
    grassSpots_.clear();                               // home plots: 2x2 grass, away from the shore
    for (int y = 1; y < w.height() - 2; ++y)
        for (int x = 1; x < w.width() - 2; ++x) {
            bool ok = true;
            for (int dy = 0; dy < 2 && ok; ++dy)
                for (int dx = 0; dx < 2 && ok; ++dx)
                    ok = w.tile({(int16_t)(x + dx), (int16_t)(y + dy)}).terrain == Terrain::Grass;
            if (ok) grassSpots_.push_back(TileCoord{(int16_t)x, (int16_t)y});
        }
}

// One home per living couple: the settlement grows as families form. Reads live state only.
int CMapView::homeCount() const {
    if (!host_ || !host_->ready()) return 0;
    const DynArray<Human>& hs = host_->sim().humans();
    int n = 0;
    for (size_t i = 0; i < hs.size(); ++i) {
        const Human& h = hs[i];
        if (!h.alive || h.partner < (HumanId)i || (size_t)h.partner >= hs.size()) continue;
        if (hs[(size_t)h.partner].alive) ++n;
    }
    return n;
}

void CMapView::fitIsland() {
    CRect rc;
    GetClientRect(&rc);
    if (rc.Width() <= 0 || !host_ || !host_->ready()) return;
    const World& w = host_->sim().world();
    const DynArray<Human>& hs = host_->sim().humans();
    // Frame the SETTLEMENT (bounding box of the living + margin), not the whole island: on the
    // 96x96 empire map that keeps people readable; zoom out (4/6) to see the whole world.
    int x0 = w.width(), y0 = w.height(), x1 = -1, y1 = -1, n = 0;
    for (size_t i = 0; i < hs.size(); ++i)
        if (hs[i].alive) {
            if (hs[i].pos.x < x0) x0 = hs[i].pos.x;
            if (hs[i].pos.y < y0) y0 = hs[i].pos.y;
            if (hs[i].pos.x > x1) x1 = hs[i].pos.x;
            if (hs[i].pos.y > y1) y1 = hs[i].pos.y;
            ++n;
        }
    if (!n) { x0 = 0; y0 = 0; x1 = w.width() - 1; y1 = w.height() - 1; }
    x0 -= 6; y0 -= 6; x1 += 7; y1 += 7;
    const int bw = x1 - x0, bh = y1 - y0;
    tile_ = ZOOMS[0];
    for (int i = 0; i < ZOOM_COUNT; ++i)
        if (ZOOMS[i] * bw <= rc.Width() && ZOOMS[i] * bh <= rc.Height()) tile_ = ZOOMS[i];
    ox_ = (x0 + bw / 2.0) * tile_ - rc.Width() / 2.0;
    oy_ = (y0 + bh / 2.0) * tile_ - rc.Height() / 2.0;
    clampOrigin();
    Invalidate(FALSE);
}

void CMapView::setZoom(int px) {
    for (int i = 0; i < ZOOM_COUNT; ++i)
        if (ZOOMS[i] == px) { tile_ = px; clampOrigin(); Invalidate(FALSE); return; }
}

void CMapView::centerOn(tge::HumanId id) {
    if (!host_ || !host_->ready() || id < 0 || (size_t)id >= host_->sim().humans().size()) return;
    CRect rc;
    GetClientRect(&rc);
    const Human& h = host_->sim().humans()[(size_t)id];
    ox_ = (h.pos.x + 0.5) * tile_ - rc.Width() / 2.0;
    oy_ = (h.pos.y + 0.5) * tile_ - rc.Height() / 2.0;
    clampOrigin();
    Invalidate(FALSE);
}

void CMapView::reveal(tge::HumanId id) {
    if (!host_ || !host_->ready() || id < 0 || (size_t)id >= host_->sim().humans().size()) return;
    const Human& h = host_->sim().humans()[(size_t)id];
    if (!h.alive) return;                              // ancestors and the dead are not on the map
    CRect rc;
    GetClientRect(&rc);
    const CPoint p = toScreen(h.pos.x, h.pos.y);
    if (p.x < 0 || p.y < 0 || p.x + tile_ > rc.right || p.y + tile_ > rc.bottom) centerOn(id);
}

void CMapView::clampOrigin() {
    CRect rc;
    GetClientRect(&rc);
    const World& w = host_->sim().world();
    const double mw = (double)w.width() * tile_, mh = (double)w.height() * tile_;
    if (mw <= rc.Width()) ox_ = (mw - rc.Width()) / 2.0;          // centre when smaller than the view
    else { if (ox_ < 0) ox_ = 0; if (ox_ > mw - rc.Width()) ox_ = mw - rc.Width(); }
    if (mh <= rc.Height()) oy_ = (mh - rc.Height()) / 2.0;
    else { if (oy_ < 0) oy_ = 0; if (oy_ > mh - rc.Height()) oy_ = mh - rc.Height(); }
}

CPoint CMapView::toScreen(int tx, int ty) const {
    return CPoint((int)(tx * tile_ - ox_), (int)(ty * tile_ - oy_));
}

namespace {
// A top-down 32 bpp DIB: the pixel format AlphaBlend wants (premultiplied ARGB).
uint32_t* makeDib(CBitmap& out, int w, int h) {
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    if (out.GetSafeHandle()) out.DeleteObject();
    HBITMAP b = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!b) return nullptr;
    out.Attach(b);
    return (uint32_t*)bits;
}
const BLENDFUNCTION OVER = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
} // namespace

// Kingdom colours, one pixel per tile. GDI stretches it over the map in about 1 ms; the same
// picture through GDI+ DrawImage cost over 20 ms on every repaint.
void CMapView::bakeTint() {
    const Politics& p = host_->sim().politics();
    uint32_t* px = makeDib(tint_, p.w, p.h);
    if (!px) return;
    static const int FC[4][3] = {{200, 60, 50}, {60, 110, 200}, {210, 170, 50}, {60, 160, 90}};
    const uint32_t A = 70;
    for (size_t i = 0; i < (size_t)p.w * (size_t)p.h; ++i) {
        const uint8_t o = p.owner[i];
        const int* c = FC[o ? (o - 1) % 4 : 0];
        px[i] = o ? (A << 24) | ((c[0] * A / 255) << 16) | ((c[1] * A / 255) << 8) | (c[2] * A / 255) : 0;
    }
    tintVersion_ = p.version;
    tintStale_ = false;
}

// Each villager sprite with its ground shadow, drawn once per zoom level and then only copied.
void CMapView::bakePeople() {
    int n = 0;
    const assets::Character* chars = assets::characters(n);
    const int s = tile_, h = s + s / 8 + 2;
    uint32_t* px = makeDib(people_, s * n, h);
    if (!px) return;
    Bitmap canvas(s * n, h, s * n * 4, PixelFormat32bppPARGB, (BYTE*)px);
    Graphics g(&canvas);
    g.SetInterpolationMode(InterpolationModeNearestNeighbor);
    SolidBrush shadow{Color(110, 10, 12, 16)};          // separates villagers from the terrain
    for (int i = 0; i < n; ++i) {
        g.FillEllipse(&shadow, RectF(s * (i + 0.1f), s * 0.76f, s * 0.8f, s * 0.3f));
        Bitmap* b = chars[i].pack == 0 ? assets::town(chars[i].idx) : assets::farm(chars[i].idx);
        if (b) g.DrawImage(b, RectF((REAL)(s * i), 0, (REAL)s, (REAL)s));
    }
    static const int parts[2][2] = {{53, 54}, {85, 84}};
    uint32_t* hpx = makeDib(house_, 2 * s, 2 * s);
    if (hpx) {
        Bitmap roof(2 * s, 2 * s, 2 * s * 4, PixelFormat32bppPARGB, (BYTE*)hpx);
        Graphics gh(&roof);
        gh.SetInterpolationMode(InterpolationModeNearestNeighbor);
        for (int y = 0; y < 2; ++y)
            for (int x = 0; x < 2; ++x)
                if (Bitmap* b = assets::town(parts[y][x])) gh.DrawImage(b, RectF((REAL)(x * s), (REAL)(y * s), (REAL)s, (REAL)s));
    }
    peopleTile_ = tile_;
}

// One readable line over the map: the welcome on day 0, or what a God Mode / path pick waits for.
void CMapView::drawBanner(CDC& dc, const CRect& rc) {
    const bool welcome = banner.empty();
    if (welcome && host_->sim().tick() > 0) return;
    const std::wstring head = welcome ? L"Press Run (or Space) to start the world" : banner;
    const std::wstring sub = welcome ? L"Click a villager to see their life.  Press F1 for the quick guide." : L"";
    Graphics g(dc.GetSafeHdc());
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    Font big(L"Segoe UI", welcome ? 17.0f : 14.0f, FontStyleRegular, UnitPixel), note(L"Segoe UI", 13, FontStyleRegular, UnitPixel);
    StringFormat mid;
    mid.SetAlignment(StringAlignmentCenter);
    const REAL maxW = (REAL)rc.Width() - 64;
    RectF a, b;
    g.MeasureString(head.c_str(), -1, &big, RectF(0, 0, maxW, 200), &mid, &a);
    if (!sub.empty()) g.MeasureString(sub.c_str(), -1, &note, RectF(0, 0, maxW, 200), &mid, &b);
    const REAL w = (a.Width > b.Width ? a.Width : b.Width) + 32, h = a.Height + b.Height + 18;
    const RectF box((rc.Width() - w) / 2, 14, w, h);
    SolidBrush bg{Color(235, 28, 31, 36)}, gold{Color(argb(theme::wSel))}, light{Color(argb(theme::wText))};
    Pen edge{Color(argb(theme::wSel)), 1};
    g.FillRectangle(&bg, box);
    g.DrawRectangle(&edge, box);
    g.DrawString(head.c_str(), -1, &big, RectF(box.X, box.Y + 9, w, a.Height), &mid, &gold);
    if (!sub.empty()) g.DrawString(sub.c_str(), -1, &note, RectF(box.X, box.Y + 9 + a.Height, w, b.Height), &mid, &light);
}

void CMapView::render(CDC& dc, const CRect& rc) {
    dc.FillSolidRect(&rc, theme::wBg);
    if (!host_ || !host_->ready()) return;
    if (!baked_) bake();
    const World& w = host_->sim().world();

    // terrain: only the visible tiles, scaled from the 16 px cache
    CDC src;
    src.CreateCompatibleDC(&dc);
    CBitmap* old = src.SelectObject(&terrain_);
    dc.SetStretchBltMode(COLORONCOLOR);
    int x0 = (int)(ox_ / tile_), y0 = (int)(oy_ / tile_);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    int x1 = (int)((ox_ + rc.Width()) / tile_) + 1, y1 = (int)((oy_ + rc.Height()) / tile_) + 1;
    if (x1 > w.width()) x1 = w.width();
    if (y1 > w.height()) y1 = w.height();
    if (x1 > x0 && y1 > y0) {
        const CPoint p = toScreen(x0, y0);
        dc.StretchBlt(p.x, p.y, (x1 - x0) * tile_, (y1 - y0) * tile_, &src,
                      x0 * BAKE, y0 * BAKE, (x1 - x0) * BAKE, (y1 - y0) * BAKE, SRCCOPY);
    }
    src.SelectObject(old);

    // kingdom territory: a cached translucent tint per tile, rebuilt only when territory changes
    if (host_->politicsEnabled()) {
        const Politics& p = host_->sim().politics();
        if (tintStale_ || tintVersion_ != p.version) bakeTint();
        if (tint_.GetSafeHandle() && x1 > x0 && y1 > y0 && x1 <= p.w && y1 <= p.h) {
            CBitmap* ot = src.SelectObject(&tint_);
            const CPoint o = toScreen(x0, y0);
            ::AlphaBlend(dc.GetSafeHdc(), o.x, o.y, (x1 - x0) * tile_, (y1 - y0) * tile_, src.GetSafeHdc(),
                         x0, y0, x1 - x0, y1 - y0, OVER);
            src.SelectObject(ot);
        }
    }

    // fire (Wildfire): burning tiles flicker red/orange; tiles that have burnt out stay charcoal.
    // burnt_ is display memory only (a loaded game starts without it).
    if (burnt_.size() != (size_t)w.width() * (size_t)w.height()) burnt_.assign((size_t)w.width() * (size_t)w.height(), 0);
    const bool flick = (host_->sim().tick() & 1) != 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            const Tile& t = w.tile({(int16_t)x, (int16_t)y});
            unsigned char& seen = burnt_[(size_t)y * (size_t)w.width() + (size_t)x];
            const CPoint p = toScreen(x, y);
            if (t.fire > 0) {
                seen = 1;
                dc.FillSolidRect(p.x, p.y, tile_, tile_, flick ? RGB(196, 52, 28) : RGB(222, 78, 30));
                const int in = tile_ / 4;
                dc.FillSolidRect(p.x + in, p.y + in, tile_ - 2 * in, tile_ - 2 * in, flick ? RGB(250, 176, 52) : RGB(252, 208, 80));
            } else if (seen) {
                dc.FillSolidRect(p.x, p.y, tile_, tile_, RGB(58, 52, 48));
                if (tile_ >= 8) dc.FillSolidRect(p.x + tile_ / 3, p.y + tile_ / 2, tile_ / 6 + 1, tile_ / 6 + 1, RGB(90, 82, 74));
            }
        }

    const DynArray<Human>& hs = host_->sim().humans();
    const bool sprites = assets::haveSprites();
    const int s = sprites ? tile_ : 0;      // sprite = one tile: no overlap crowding at low zoom
    const int r = sprites ? s / 2 : (tile_ >= 16 ? tile_ * 3 / 10 : 3);
    Graphics g(dc.GetSafeHdc());
    g.SetInterpolationMode(InterpolationModeNearestNeighbor);
    int nChar = 0;
    assets::characters(nChar);
    CBitmap* beforePeople = nullptr;
    if (sprites) {
        if (peopleTile_ != tile_) bakePeople();
        beforePeople = src.SelectObject(&people_);
    }
    for (size_t i = 0; i < hs.size(); ++i) {
        const Human& h = hs[i];
        if (!h.alive) continue;
        const CPoint p = toScreen(h.pos.x, h.pos.y);
        const int cx = p.x + tile_ / 2, cy = p.y + tile_ / 2;
        if (cx < -tile_ || cy < -tile_ || cx > rc.right + tile_ || cy > rc.bottom + tile_) continue;
        if (sprites) {
            const int sh = s + s / 8 + 2;
            ::AlphaBlend(dc.GetSafeHdc(), cx - s / 2, cy - s / 2, s, sh, src.GetSafeHdc(), (h.id % nChar) * s, 0, s, sh, OVER);
            if (h.action == ActionType::Steal || h.action == ActionType::Share) {
                const COLORREF badge = h.action == ActionType::Steal ? theme::wBad : theme::wGood;
                CBrush bb(badge);
                CPen bp(PS_SOLID, 1, RGB(10, 10, 12));
                CBrush* ob = dc.SelectObject(&bb);
                CPen* op = dc.SelectObject(&bp);
                dc.Ellipse(cx + s / 2 - 3, cy - s / 2 - 1, cx + s / 2 + 3, cy - s / 2 + 5);
                dc.SelectObject(ob);
                dc.SelectObject(op);
            }
        } else {
            COLORREF fill = theme::wText;
            if (h.action == ActionType::Steal) fill = theme::wBad;
            else if (h.action == ActionType::Share) fill = theme::wGood;
            CPen outline(PS_SOLID, 1, RGB(10, 10, 12));
            CPen* op = dc.SelectObject(&outline);
            CBrush b(fill);
            CBrush* ob = dc.SelectObject(&b);
            dc.Ellipse(cx - r, cy - r, cx + r + 1, cy + r + 1);
            dc.SelectObject(ob);
            dc.SelectObject(op);
        }
    }

    if (beforePeople) src.SelectObject(beforePeople);

    // Homes: one 2x2 Kenney house per living couple, on a deterministic grass plot. Drawn over
    // the villagers so a person under a roof reads as "inside"; rings and tags stay on top.
    if (sprites && !grassSpots_.empty()) {
        CBitmap* beforeHouse = src.SelectObject(&house_);
        for (size_t i = 0; i < hs.size(); ++i) {
            const Human& h = hs[i];
            if (!h.alive || h.partner <= (HumanId)i || (size_t)h.partner >= hs.size()) continue;
            if (!hs[(size_t)h.partner].alive) continue;
            const uint32_t hh = mix((uint32_t)i * 2654435761U ^ (uint32_t)h.partner * 40503U);
            const TileCoord t = grassSpots_[hh % grassSpots_.size()];
            const CPoint p = toScreen(t.x, t.y);
            if (p.x > rc.right || p.y > rc.bottom || p.x + 2 * tile_ < rc.left || p.y + 2 * tile_ < rc.top) continue;
            ::AlphaBlend(dc.GetSafeHdc(), p.x, p.y, 2 * tile_, 2 * tile_, src.GetSafeHdc(), 0, 0, 2 * tile_, 2 * tile_, OVER);
        }
        if (beforeHouse) src.SelectObject(beforeHouse);
    }

    // crowns over living kings, and red X markers on active war fronts
    if (host_->politicsEnabled()) {
        const Politics& p = host_->sim().politics();
        for (size_t f = 0; f < p.factions.size(); ++f) {
            const HumanId k = p.factions[f].king;
            if (k < 0 || (size_t)k >= hs.size() || !hs[(size_t)k].alive) continue;
            const CPoint cp = toScreen(hs[(size_t)k].pos.x, hs[(size_t)k].pos.y);
            const COLORREF gold = RGB(217, 164, 65);
            dc.FillSolidRect(cp.x + tile_ / 2 - 3, cp.y - 4, 6, 3, gold);
            dc.FillSolidRect(cp.x + tile_ / 2 - 3, cp.y - 6, 1, 2, gold);
            dc.FillSolidRect(cp.x + tile_ / 2, cp.y - 6, 1, 2, gold);
            dc.FillSolidRect(cp.x + tile_ / 2 + 2, cp.y - 6, 1, 2, gold);
        }
        CPen wp(PS_SOLID, 2, RGB(200, 60, 50));
        CPen* opw = dc.SelectObject(&wp);
        for (size_t i = 0; i < p.wars.size(); ++i) {
            if (!p.wars[i].active || p.wars[i].front.x < 0) continue;
            const CPoint fp = toScreen(p.wars[i].front.x, p.wars[i].front.y);
            dc.MoveTo(fp.x, fp.y); dc.LineTo(fp.x + tile_, fp.y + tile_);
            dc.MoveTo(fp.x + tile_, fp.y); dc.LineTo(fp.x, fp.y + tile_);
        }
        dc.SelectObject(opw);
    }

    // rings: the selected person (gold) and, with the Family tab open, the living family (faint)
    auto ring = [&](HumanId id, COLORREF c, int width, int extra) {
        if (id < 0 || (size_t)id >= hs.size() || !hs[(size_t)id].alive) return;
        const CPoint p = toScreen(hs[(size_t)id].pos.x, hs[(size_t)id].pos.y);
        const int cx = p.x + tile_ / 2, cy = p.y + tile_ / 2, rr = r + extra;
        CPen pen(PS_SOLID, width, c);
        CPen* op = dc.SelectObject(&pen);
        CGdiObject* ob = dc.SelectStockObject(NULL_BRUSH);
        dc.Ellipse(cx - rr, cy - rr, cx + rr + 1, cy + rr + 1);
        dc.SelectObject(ob);
        dc.SelectObject(op);
    };
    if (familyRings_ && selected_ >= 0 && (size_t)selected_ < hs.size()) {
        const Human& sel = hs[(size_t)selected_];
        const COLORREF faint = RGB(0x8A, 0x70, 0x3A);
        for (int p = 0; p < 2; ++p) ring(sel.parent[p], faint, 1, 3);
        ring(sel.partner, faint, 1, 3);
        const DynArray<HumanId>& kids = host_->family().childrenOf(selected_);
        for (size_t k = 0; k < kids.size(); ++k) ring(kids[k], faint, 1, 3);
    }
    const ULONGLONG now = GetTickCount64();
    if (host_->sim().tick() != lastTick_) {          // a new day: ripple at the newest event
        lastTick_ = host_->sim().tick();
        tickMs_ = now;
        const History& hh = host_->sim().history();
        ripple_ = hh.size() > 0 ? hh.get((EventId)(hh.size() - 1)).where : TileCoord{-1, -1};
    }
    const int pulse = (int)(1.5 * sin((now % 1200) / 1200.0 * 6.28318));
    ring(selected_, theme::wSel, 2, 3 + pulse);
    if (ripple_.x >= 0 && now - tickMs_ < 900) {     // expanding, fading event ripple
        const double t = (now - tickMs_) / 900.0;
        const CPoint rp = toScreen(ripple_.x, ripple_.y);
        const REAL rad = (REAL)(tile_ * (0.6 + 1.6 * t));
        const REAL cx = (REAL)(rp.x + tile_ / 2), cy = (REAL)(rp.y + tile_ / 2);
        Pen rpen(Color((BYTE)(180 * (1 - t)), 91, 143, 185), 2);
        g.DrawEllipse(&rpen, cx - rad, cy - rad, rad * 2, rad * 2);
    }
    if (hover_ >= 0 && (size_t)hover_ < hs.size() && hs[(size_t)hover_].alive) {
        const CPoint hp = toScreen(hs[(size_t)hover_].pos.x, hs[(size_t)hover_].pos.y);
        CPen hpen(PS_SOLID, 1, RGB(217, 164, 65));
        CPen* ohp = dc.SelectObject(&hpen);
        CGdiObject* ohb = dc.SelectStockObject(NULL_BRUSH);
        dc.Rectangle(hp.x, hp.y, hp.x + tile_, hp.y + tile_);
        dc.SelectObject(ohb);
        dc.SelectObject(ohp);
    }

    // name tag over the selected person once the zoom can read it
    if (sprites && tile_ >= 16 && selected_ >= 0 && (size_t)selected_ < hs.size() && hs[(size_t)selected_].alive) {
        const Human& sel = hs[(size_t)selected_];
        const CPoint p = toScreen(sel.pos.x, sel.pos.y);
        const std::wstring name = widen(sel.name) + L" #" + std::to_wstring(sel.id);
        Font f(L"Segoe UI", 12, FontStyleRegular, UnitPixel);
        SizeF sz;
        g.MeasureString(name.c_str(), (int)name.size(), &f, SizeF(4096, 4096), nullptr, &sz);
        const REAL tx = (REAL)(p.x + tile_ / 2) - sz.Width / 2 - 4, ty = (REAL)(p.y - 18);
        SolidBrush bg{Color(230, 20, 22, 26)};
        g.FillRectangle(&bg, tx, ty, sz.Width + 8, sz.Height + 4);
        SolidBrush fg{Color(argb(theme::wSel))};
        g.DrawString(name.c_str(), (int)name.size(), &f, PointF(tx + 4, ty + 2), &fg);
    }

    drawBanner(dc, rc);

    // hover tooltip: who is under the cursor, and what they are doing right now
    if (hover_ >= 0 && (size_t)hover_ < hs.size() && hs[(size_t)hover_].alive && !dragging_) {
        const Human& h = hs[(size_t)hover_];
        const std::wstring tip = widen(h.name) + L" #" + std::to_wstring(h.id) + L" · " + actionName(h.action) +
                                 L"\nhunger " + std::to_wstring(h.hunger) + L" · thirst " + std::to_wstring(h.thirst) +
                                 L" · health " + std::to_wstring(h.health) + (tile_ >= 8 ? L"\nclick for their story" : L"");
        Font f(L"Segoe UI", 12, FontStyleRegular, UnitPixel);
        SizeF sz;
        g.MeasureString(tip.c_str(), (int)tip.size(), &f, SizeF(4096, 4096), nullptr, &sz);
        REAL tx = (REAL)mouse_.x + 14, ty = (REAL)mouse_.y + 16;
        if (tx + sz.Width + 12 > rc.Width() - 4) tx = rc.Width() - sz.Width - 16;
        if (ty + sz.Height + 8 > rc.Height() - 4) ty = mouse_.y - sz.Height - 12;
        SolidBrush bg{Color(235, 28, 31, 36)};
        Pen border{Color(theme::wLine), 1};
        g.FillRectangle(&bg, tx, ty, sz.Width + 12, sz.Height + 8);
        g.DrawRectangle(&border, tx, ty, sz.Width + 12, sz.Height + 8);
        SolidBrush fg{Color(argb(theme::wText))};
        g.DrawString(tip.c_str(), (int)tip.size(), &f, PointF(tx + 6, ty + 4), &fg);
    }
}

void CMapView::OnPaint() {
    CPaintDC pdc(this);
    CRect rc;
    GetClientRect(&rc);
    CDC mem;
    mem.CreateCompatibleDC(&pdc);
    CBitmap bmp;
    bmp.CreateCompatibleBitmap(&pdc, rc.Width(), rc.Height());
    CBitmap* old = mem.SelectObject(&bmp);
    render(mem, rc);
    pdc.BitBlt(0, 0, rc.Width(), rc.Height(), &mem, 0, 0, SRCCOPY);
    mem.SelectObject(old);
}

BOOL CMapView::OnMouseWheel(UINT, short delta, CPoint pt) {
    ScreenToClient(&pt);
    int idx = 0;
    for (int i = 0; i < ZOOM_COUNT; ++i) if (ZOOMS[i] == tile_) idx = i;
    const int next = idx + (delta > 0 ? 1 : -1);
    if (next < 0 || next >= ZOOM_COUNT) return TRUE;
    // keep the map point under the cursor fixed
    const double mx = (ox_ + pt.x) / tile_, my = (oy_ + pt.y) / tile_;
    tile_ = ZOOMS[next];
    ox_ = mx * tile_ - pt.x;
    oy_ = my * tile_ - pt.y;
    clampOrigin();
    Invalidate(FALSE);
    return TRUE;
}

void CMapView::zoomBy(int steps) {
    CRect rc;
    GetClientRect(&rc);
    CPoint mid = rc.CenterPoint();
    ClientToScreen(&mid);                              // OnMouseWheel takes screen coordinates
    OnMouseWheel(0, steps > 0 ? 120 : -120, mid);
}

void CMapView::OnLButtonDown(UINT, CPoint pt) {
    SetFocus();
    SetCapture();
    dragging_ = true;
    moved_ = false;
    dragFrom_ = pt;
    dragOx_ = ox_;
    dragOy_ = oy_;
}

void CMapView::OnLButtonUp(UINT, CPoint pt) {
    if (!dragging_) return;
    ReleaseCapture();
    dragging_ = false;
    if (moved_) return;
    if (pickTiles) {
        const int tx = (int)((ox_ + pt.x) / tile_), ty = (int)((oy_ + pt.y) / tile_);
        if (host_->sim().world().contains(TileCoord{(decltype(TileCoord::x))tx, (decltype(TileCoord::y))ty}))
            GetParent()->SendMessage(WM_APP_TILE, (WPARAM)tx, (LPARAM)ty);
        return;
    }
    GetParent()->SendMessage(WM_APP_SELECT, (WPARAM)pick(pt), 0);
}

void CMapView::OnRButtonDown(UINT f, CPoint pt) { OnLButtonDown(f, pt); moved_ = true; }
void CMapView::OnRButtonUp(UINT, CPoint) { if (dragging_) { ReleaseCapture(); dragging_ = false; } }

void CMapView::OnMouseMove(UINT, CPoint pt) {
    if (!dragging_) {
        const HumanId h = pick(pt);
        if (h == hover_) return;                     // repaint on enter / leave only
        mouse_ = pt;
        hover_ = h;
        Invalidate(FALSE);
        return;
    }
    const int dx = pt.x - dragFrom_.x, dy = pt.y - dragFrom_.y;
    if (!moved_ && dx * dx + dy * dy < 16) return;   // a click, not a drag
    moved_ = true;
    ox_ = dragOx_ - dx;
    oy_ = dragOy_ - dy;
    clampOrigin();
    Invalidate(FALSE);
}

void CMapView::OnSize(UINT type, int cx, int cy) {
    CWnd::OnSize(type, cx, cy);
    if (host_ && host_->ready() && cx > 0) clampOrigin();
}

HumanId CMapView::pick(CPoint p) const {
    const DynArray<Human>& hs = host_->sim().humans();
    const double fx = (ox_ + p.x) / tile_, fy = (oy_ + p.y) / tile_;
    HumanId best = -1;
    double bestD = 1.0;                           // within one tile
    for (size_t i = 0; i < hs.size(); ++i) {
        const Human& h = hs[i];
        if (!h.alive) continue;
        const double dx = h.pos.x + 0.5 - fx, dy = h.pos.y + 0.5 - fy;
        const double d = dx * dx + dy * dy;
        if (d < bestD) { bestD = d; best = h.id; }
    }
    return best;
}

