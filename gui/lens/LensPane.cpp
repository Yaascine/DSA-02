// LensPane.cpp - see LensPane.h.
#include "lens/LensPane.h"
#include "lens/CivViews.h"
#include "WorldPane.h"   // IDC_FEED
#include "Assets.h"
#include "Theme.h"
#include "MapView.h"     // WM_APP_SELECT
#include <algorithm>
#include <cstdio>
#include <cwctype>

using namespace Gdiplus;
using namespace tge;

namespace {
const UINT_PTR ANIM_TIMER = 1;
const double SPEEDS[3] = {0.5, 1.0, 2.0};
const wchar_t* SPEED_TEXT[3] = {L"0.5x", L"1x", L"2x"};

} // namespace

// ---------------------------------------------------------------- tabs (custom-painted CTabCtrl)
BEGIN_MESSAGE_MAP(CLensTabs, CTabCtrl)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
END_MESSAGE_MAP()

void CLensTabs::OnPaint() {
    CPaintDC dc(this);
    CRect rc;
    GetClientRect(&rc);
    dc.FillSolidRect(rc, theme::lBgRef);
    CFont* old = dc.SelectObject(GetFont());                 // the font the tabs were measured in (layout picks it)
    dc.SetBkMode(TRANSPARENT);
    const int sel = GetCurSel();
    for (int i = 0; i < GetItemCount(); ++i) {
        CRect r;
        GetItemRect(i, &r);
        wchar_t text[64] = {};
        TCITEM item = {};
        item.mask = TCIF_TEXT;
        item.pszText = text;
        item.cchTextMax = 63;
        GetItem(i, &item);
        if (i == sel) {
            dc.FillSolidRect(CRect(r.left + 2, r.top + 3, r.right - 2, r.bottom - 1), RGB(0xC6, 0xE2, 0xF7));
            dc.FillSolidRect(CRect(r.left + 2, r.bottom - 3, r.right - 2, r.bottom - 1), theme::lStrokeRef);
        }
        int nt; const View* ct = curatedTabs(nt);
        const View vv = i < nt ? ct[i] : View::Home;
        const bool d = dim[(int)vv];
        dc.SetTextColor(d ? RGB(0xB8, 0xC7, 0xD6) : theme::lTextRef);
        CRect lr(r.left + 2, r.top + 3, r.right - 2, r.top + 21);
        dc.DrawText(text, &lr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        CFont* of2 = dc.SelectObject(&infoFont_);                  // info subtext: what this tab is for
        dc.SetTextColor(i == sel ? theme::lCurrentRef : (d ? RGB(0xC9, 0xD4, 0xDF) : RGB(0x6B, 0x7C, 0x8F)));
        CRect ir(r.left + 2, r.top + 21, r.right - 2, r.bottom - 3);
        dc.DrawText(tabInfo(vv), &ir, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);   // "&" is text here
        dc.SelectObject(of2);
    }
    dc.FillSolidRect(CRect(rc.left, rc.bottom - 1, rc.right, rc.bottom), theme::lRuleRef);
    dc.SelectObject(old);
}

// ---------------------------------------------------------------- pane
BEGIN_MESSAGE_MAP(CLensPane, CWnd)
    ON_WM_PAINT()
    ON_WM_ERASEBKGND()
    ON_WM_SIZE()
    ON_WM_TIMER()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONDOWN()
    ON_WM_SETCURSOR()
    ON_WM_XBUTTONDOWN()
    ON_NOTIFY(TCN_SELCHANGE, IDC_LENS_TABS, &CLensPane::OnTabChange)
    ON_MESSAGE(WM_APP_SELECT, &CLensPane::OnAppSelect)
    ON_BN_CLICKED(IDC_LBACK, &CLensPane::OnBack)
    ON_BN_CLICKED(IDC_LFWD, &CLensPane::OnForward)
    ON_BN_CLICKED(IDC_LFIRST, &CLensPane::OnFirst)
    ON_BN_CLICKED(IDC_LPREV, &CLensPane::OnPrev)
    ON_BN_CLICKED(IDC_LPLAY, &CLensPane::OnPlay)
    ON_BN_CLICKED(IDC_LNEXT, &CLensPane::OnNext)
    ON_BN_CLICKED(IDC_LLAST, &CLensPane::OnLast)
    ON_BN_CLICKED(IDC_LSPEED, &CLensPane::OnSpeed)
    ON_BN_CLICKED(IDC_LSMALLER, &CLensPane::OnSmaller)
    ON_BN_CLICKED(IDC_LLARGER, &CLensPane::OnLarger)
    ON_CONTROL_RANGE(BN_CLICKED, IDC_LDIG0, IDC_LDIG7, &CLensPane::OnDigest)
END_MESSAGE_MAP()

BOOL CLensPane::create(CWnd* parent, SimHost* host) {
    host_ = host;
    views_[(int)View::Home] = std::make_unique<HomeView>();
    views_[(int)View::Person] = std::make_unique<PersonView>();
    views_[(int)View::Events] = std::make_unique<EventsView>();
    views_[(int)View::Family] = std::make_unique<FamilyView>();
    views_[(int)View::Causes] = std::make_unique<CausesView>();
    views_[(int)View::Hash] = std::make_unique<HashView>();
    views_[(int)View::Wealth] = std::make_unique<WealthView>();
    views_[(int)View::Heaps] = std::make_unique<HeapsView>();
    views_[(int)View::Path] = std::make_unique<PathView>();
    views_[(int)View::Actions] = std::make_unique<ActionsView>();
    views_[(int)View::Memory] = std::make_unique<MemoryView>();
    views_[(int)View::Grid] = std::make_unique<GridView>();
    views_[(int)View::Sorting] = std::make_unique<SortView>();
    views_[(int)View::Lab] = std::make_unique<LabView>();
    views_[(int)View::Empires] = std::make_unique<EmpiresView>();
    views_[(int)View::Wars] = std::make_unique<WarsView>();
    if (!CWnd::Create(AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursor(nullptr, IDC_ARROW)), L"Lens",
                      WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, CRect(0, 0, 10, 10), parent, 2))
        return FALSE;
    font_.CreatePointFont(100, L"Segoe UI Symbol");
    tabs_.Create(WS_CHILD | WS_VISIBLE | TCS_FOCUSNEVER | TCS_MULTILINE, CRect(0, 0, 10, 10), this, IDC_LENS_TABS);
    tabFont_.CreatePointFont(100, L"Segoe UI");
    tabs_.infoFont_.CreatePointFont(80, L"Segoe UI");
    tabs_.SetFont(&tabFont_);                                  // tab widths are measured in the painted font
    tabs_.SetPadding(CSize(10, 3));
    { int nt; const View* ct = curatedTabs(nt);
      for (int i = 0; i < nt; ++i) tabs_.InsertItem(i, tabLabel(ct[i])); }
    tabs_.SetItemSize(CSize(0, theme::tabsH));               // one row high; multiline wraps to two
    find_.CreateEx(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, CRect(0, 0, 10, 10), this, IDC_LFIND);
    findFont_.CreatePointFont(95, L"Segoe UI");
    find_.SetFont(&findFont_);
    find_.SetCueBanner(L"Find a person\u2026 (Enter)");
    feed_.Create(WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_OWNERDATA | LVS_NOCOLUMNHEADER | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                 CRect(0, 0, 10, 10), this, IDC_FEED);
    feed_.attach(host_);
    for (int i = 0; i < 8; ++i) {
        digest_[i].Create(L"", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, CRect(0, 0, 10, 10), this, IDC_LDIG0 + i);
        styleButton(digest_[i]);
    }
    struct B { CMFCButton* b; const wchar_t* text; UINT id; const wchar_t* tip; const wchar_t* img; const wchar_t* dis; };
    const B bs[] = {
        {&back_, L"", IDC_LBACK, L"Back (Alt+Left)", L"arrow_left_4A90C8_16", L"arrow_left_B8C7D6_16"},
        {&fwd_, L"", IDC_LFWD, L"Forward (Alt+Right)", L"arrow_right_4A90C8_16", L"arrow_right_B8C7D6_16"},
        {&first_, L"", IDC_LFIRST, L"First step", L"previous_4A90C8_16", L"previous_B8C7D6_16"},
        {&prev_, L"", IDC_LPREV, L"Previous step (Left)", L"chevron_left_4A90C8_16", L"chevron_left_B8C7D6_16"},
        {&play_, L"Play", IDC_LPLAY, L"Play the algorithm (Space)", L"play_4A90C8_16", nullptr},
        {&next_, L"", IDC_LNEXT, L"Next step (Right)", L"chevron_right_4A90C8_16", L"chevron_right_B8C7D6_16"},
        {&last_, L"", IDC_LLAST, L"Last step", L"next_4A90C8_16", L"next_B8C7D6_16"},
        {&speed_, L"1x", IDC_LSPEED, L"Animation speed", nullptr, nullptr},
        {&smaller_, L"A-", IDC_LSMALLER, L"Normal text (-)", nullptr, nullptr},
        {&larger_, L"A+", IDC_LLARGER, L"Larger text (+)", nullptr, nullptr}};
    for (const B& b : bs) {
        b.b->Create(b.text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, CRect(0, 0, 10, 10), this, b.id);
        b.b->SetFont(&font_);
        b.b->SetTooltip(b.tip);
        styleButton(*b.b);
        if (b.img) b.b->SetImage(assets::icon(b.img), FALSE, nullptr, assets::icon(b.dis), TRUE);
    }
    setLargeText(false);
    // pseudocode is loaded on first paint: the data folder is known only once the world exists
    SetTimer(ANIM_TIMER, 30, nullptr);
    lastMs_ = GetTickCount64();
    syncControls();
    return TRUE;
}

void CLensPane::styleButton(CMFCButton& b) {
    b.m_nFlatStyle = CMFCButton::BUTTONSTYLE_FLAT;
    b.m_bDrawFocus = FALSE;
    b.SetFaceColor(theme::lBgRef, TRUE);
    b.SetTextColor(theme::lTextRef);
    b.SetTextHotColor(theme::lCurrentRef);
}

// One number, zoom_, sizes the text of every diagram, the notes and the story log: normal or 125%.
// The tabs and buttons keep their size, so the diagram keeps its room.
void CLensPane::setLargeText(bool large) {
    zoom_ = large ? 1.25f : 1.0f;
    digFont_.DeleteObject();
    digFont_.CreatePointFont((int)(80 * zoom_), L"Segoe UI");
    for (CMFCButton& b : digest_) b.SetFont(&digFont_);
    feed_.setTextSize(zoom_);
    smaller_.EnableWindow(large);
    larger_.EnableWindow(!large);
    layout();
    Invalidate(FALSE);
}

void CLensPane::loadCode() {
    codeLoaded_ = true;
    if (!host_) return;
    for (int i = 0; i < (int)View::COUNT; ++i) {
        code_[i].clear();
        if (!views_[i] || !views_[i]->pseudocode()) continue;
        const std::wstring path = host_->dataDir() + L"\\pseudocode\\" + views_[i]->pseudocode() + L".txt";
        FILE* f = nullptr;
        if (_wfopen_s(&f, path.c_str(), L"rb") != 0 || !f) continue;
        std::string all;
        char buf[512];
        size_t got;
        while ((got = fread(buf, 1, sizeof(buf), f)) > 0) all.append(buf, got);
        fclose(f);
        size_t start = 0;
        while (start < all.size()) {
            size_t end = all.find('\n', start);
            if (end == std::string::npos) end = all.size();
            std::string line = all.substr(start, end - start);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            code_[i].push_back(widen(line));
            start = end + 1;
        }
    }
}

LensContext CLensPane::context() const {
    LensContext c;
    c.host = host_;
    c.nav = cur_;
    c.backDepth = backStack_.size();
    c.forwardDepth = fwdStack_.size();
    return c;
}

void CLensPane::rebuild(bool force) {
    if (!host_ || !host_->ready()) return;
    const Tick t = host_->sim().tick();
    const bool navChanged = cur_ != builtNav_;
    if (!force && !navChanged && t == builtTick_) return;
    LensView& v = view();
    const bool wasEnd = (size_t)step_ >= v.stepCount();
    v.build(context());
    const int n = (int)v.stepCount();
    if (navChanged || wasEnd) step_ = n;
    if (step_ > n) step_ = n;
    if (navChanged) playing_ = false;
    builtTick_ = t;
    builtNav_ = cur_;
    syncControls();
}

void CLensPane::syncControls() {
    if (!tabs_.GetSafeHwnd()) return;
    const LensContext c = context();
    for (int i = 0; i < (int)View::COUNT; ++i) tabs_.dim[i] = !views_[i]->applies(c);
    tabs_.SetCurSel(curatedIndex(cur_.view));
    tabs_.Invalidate(FALSE);
    back_.EnableWindow(!backStack_.empty());
    fwd_.EnableWindow(!fwdStack_.empty());
    const bool anim = !(views_[(int)cur_.view]->stepCount() == 0);
    for (CMFCButton* b : {&first_, &prev_, &play_, &next_, &last_, &speed_}) b->EnableWindow(anim);
    play_.SetWindowText(playing_ ? L"Pause" : L"Play");
    play_.SetImage(assets::icon(playing_ ? L"pause_4A90C8_16" : L"play_4A90C8_16"), FALSE, nullptr, nullptr, TRUE);
    speed_.SetWindowText(SPEED_TEXT[speedIdx_]);
}

EventId CLensPane::defaultEvent(HumanId person) const {
    if (!host_ || !host_->ready() || person < 0 || (size_t)person >= host_->sim().humans().size()) return -1;
    const History& h = host_->sim().history();
    const LinkedList<EventId>& log = h.eventsFor(person);
    for (int32_t hd = log.tail(); hd != LinkedList<EventId>::NONE; hd = log.prev(hd))
        if (h.get(log.value(hd)).causes.size() > 0) return log.value(hd);
    return log.empty() ? -1 : log.back();
}

void CLensPane::navigate(const NavEntry& e, bool tellFrame) {
    if (e == cur_) return;
    const HumanId before = cur_.person;
    backStack_.push(cur_);
    fwdStack_.clear();
    cur_ = e;
    rebuild(false);
    syncControls();
    Invalidate(FALSE);
    if (tellFrame && cur_.person != before) GetParent()->PostMessage(WM_APP_SELECT, (WPARAM)cur_.person, 2);
}

void CLensPane::goBack() {
    if (backStack_.empty()) return;
    const HumanId before = cur_.person;
    fwdStack_.push(cur_);
    cur_ = backStack_.pop();
    rebuild(false);
    syncControls();
    Invalidate(FALSE);
    if (cur_.person != before) GetParent()->PostMessage(WM_APP_SELECT, (WPARAM)cur_.person, 2);
}

void CLensPane::goForward() {
    if (fwdStack_.empty()) return;
    const HumanId before = cur_.person;
    backStack_.push(cur_);
    cur_ = fwdStack_.pop();
    rebuild(false);
    syncControls();
    Invalidate(FALSE);
    if (cur_.person != before) GetParent()->PostMessage(WM_APP_SELECT, (WPARAM)cur_.person, 2);
}

void CLensPane::showPerson(HumanId id) {
    if (id < 0) { home(); return; }
    navigate(NavEntry{View::Person, id, -1}, false);
}

void CLensPane::showEvent(HumanId id, EventId ev) {
    navigate(NavEntry{View::Events, id, ev}, false);
}

void CLensPane::home() {
    navigate(NavEntry{View::Home, -1, -1}, false);
}

void CLensPane::resetForNewWorld() {
    backStack_.clear();
    fwdStack_.clear();
    playing_ = false;
    static_cast<HashView&>(*views_[(int)View::Hash]).setQuery(L"");
    static_cast<PathView&>(*views_[(int)View::Path]).setTiles(TileCoord{-1, -1}, TileCoord{-1, -1});
    find_.SetWindowText(L"");
    digestFilter_ = -1;
    feed_.setFilter(-1);
    cur_ = NavEntry{};
    rebuild(true);
    syncControls();
    refreshFeed();
    Invalidate(FALSE);
}

void CLensPane::openTab(View v) {
    NavEntry e = cur_;
    e.view = v;
    if (v == View::Causes && (e.event < 0 || !host_ || !host_->ready() ||
                              (size_t)e.event >= host_->sim().history().size()))
        e.event = defaultEvent(e.person);
    if (v == View::Hash) {                            // the tab looks up the selected person's name
        static_cast<HashView&>(*views_[(int)View::Hash]).setQuery(L"");
        if (e == cur_) rebuild(true);
    }
    navigate(e, false);
}

bool CLensPane::editing() const {
    return find_.GetSafeHwnd() && ::GetFocus() == find_.GetSafeHwnd();
}

void CLensPane::focusFind() {
    openTab(View::Hash);
    layout();
    find_.SetFocus();
    find_.SetSel(0, -1);
}

void CLensPane::doFind() {
    if (!host_ || !host_->ready()) return;
    CString text;
    find_.GetWindowText(text);
    std::wstring q(text);
    while (!q.empty() && q.back() == L' ') q.pop_back();
    while (!q.empty() && q.front() == L' ') q.erase(q.begin());
    if (q.empty()) return;
    // Be forgiving about what was typed: any case, the start of a name, or a number (40 or #40).
    // The lookup that is shown stays the real one: it runs on the full name found here.
    const DynArray<Human>& hs = host_->sim().humans();
    if (host_->names().find(hs, narrow(q)) < 0) {
        const std::wstring digits = q[0] == L'#' ? q.substr(1) : q;
        int best = -1, bestRank = 99;
        if (!digits.empty() && digits.size() < 7 && digits.find_first_not_of(L"0123456789") == std::wstring::npos) {
            const int id = _wtoi(digits.c_str());
            if ((size_t)id < hs.size()) best = id;
        } else {
            for (size_t i = 0; i < hs.size(); ++i) {
                const std::wstring name = widen(hs[i].name);
                if (name.size() < q.size() || _wcsnicmp(name.c_str(), q.c_str(), q.size()) != 0) continue;
                const int rank = (name.size() == q.size() ? 0 : 2) + (hs[i].alive ? 0 : 1);   // whole name first, then the living
                if (rank < bestRank) { bestRank = rank; best = (int)i; }
            }
        }
        if (best >= 0) { q = widen(hs[(size_t)best].name); find_.SetWindowText(q.c_str()); }
    }
    HashView& hv = static_cast<HashView&>(*views_[(int)View::Hash]);
    hv.setQuery(q);
    const tge::HumanId id = host_->names().find(host_->sim().humans(), narrow(q));
    const NavEntry e{View::Hash, id, -1};
    if (e == cur_) rebuild(true);
    else navigate(e, true);
    setStep(0);                                       // the lookup plays from the start
    setPlaying(true);
    SetFocus();
}

tge::HumanId CLensPane::hashFound() const {
    return static_cast<const HashView&>(*views_[(int)View::Hash]).found();
}

void CLensPane::setPathTiles(tge::TileCoord a, tge::TileCoord b) {
    static_cast<PathView&>(*views_[(int)View::Path]).setTiles(a, b);
    NavEntry e = cur_;
    e.view = View::Path;
    if (e == cur_) rebuild(true);
    else navigate(e, false);
    rebuild(true);
    setStep(0);
    setPlaying(true);
}

bool CLensPane::openView(const std::wstring& name) {
    for (int i = 0; i < (int)View::COUNT; ++i) {
        const std::wstring n = tabLabel((View)i);
        if (n.size() != name.size()) continue;
        bool same = true;
        for (size_t k = 0; k < n.size(); ++k) if (towlower(n[k]) != towlower(name[k])) same = false;
        if (same) { openTab((View)i); return true; }
    }
    return false;
}

void CLensPane::setStep(int k) {
    rebuild(false);
    const int n = (int)view().stepCount();
    step_ = k < 0 ? 0 : (k > n ? n : k);
    Invalidate(FALSE);
}

void CLensPane::stepBy(int delta) {
    setStep(step_ + delta);
}

void CLensPane::setPlaying(bool on) {
    playing_ = on;
    stepCarry_ = 0;
    lastMs_ = GetTickCount64();          // time before Play was pressed must not count as animation time
    syncControls();
}

void CLensPane::OnPlay() {
    const int n = (int)view().stepCount();
    if (n == 0) return;
    if (!playing_ && step_ >= n) step_ = 0;
    setPlaying(!playing_);
    Invalidate(FALSE);
}

void CLensPane::OnSpeed() {
    speedIdx_ = (speedIdx_ + 1) % 3;
    syncControls();
}

bool CLensPane::handleKey(UINT vk, bool lensFocus) {
    if (vk >= '0' && vk <= '9') {                     // 1..9, 0 = the first ten tabs, in the order on screen
        int nt; const View* ct = curatedTabs(nt);
        const int i = vk == '0' ? 9 : (int)(vk - '1');
        if (i < nt) openTab(ct[i]);
        return true;
    }
    if (vk == VK_OEM_PLUS || vk == VK_ADD) { OnLarger(); return true; }
    if (vk == VK_OEM_MINUS || vk == VK_SUBTRACT) { OnSmaller(); return true; }
    if (vk == 'C') { showCode_ = !showCode_; layout(); Invalidate(FALSE); return true; }
    if (vk == 'F') { focusFind(); return true; }
    if (!lensFocus) return false;
    if (vk == VK_SPACE) { OnPlay(); return true; }
    if (vk == VK_LEFT) { OnPrev(); return true; }
    if (vk == VK_RIGHT) { OnNext(); return true; }
    return false;
}

void CLensPane::OnTimer(UINT_PTR id) {
    if (id != ANIM_TIMER) return;
    const ULONGLONG now = GetTickCount64();
    double dt = (now - lastMs_) / 1000.0;
    if (dt > 0.25) dt = 0.25;            // after a slow frame go on from here instead of skipping steps
    lastMs_ = now;
    if (!playing_) return;
    stepCarry_ += dt * SPEEDS[speedIdx_] / 0.6;          // 1x = one tick every 0.6 s
    // Short traces move one step per tick; long ones (a path race has ~2000) take bigger strides,
    // so every animation finishes in about 40 ticks (~24 s at 1x). Next/Prev still move by one.
    const int stride = (int)view().stepCount() / 40 > 1 ? (int)view().stepCount() / 40 : 1;
    while (stepCarry_ >= 1.0) {
        stepCarry_ -= 1.0;
        stepBy(stride);
        if ((size_t)step_ >= view().stepCount()) { setPlaying(false); break; }
    }
}

void CLensPane::OnTabChange(NMHDR*, LRESULT* res) {
    int nt; const View* ct = curatedTabs(nt);
    const int s = tabs_.GetCurSel();
    if (s >= 0 && s < nt) openTab(ct[s]);
    *res = 0;
}

void CLensPane::layout() {
    CRect rc;
    GetClientRect(&rc);
    if (rc.Width() <= 0 || !tabs_.GetSafeHwnd()) return;
    if (playing_) showCode_ = true;      // animation always shows the executing pseudocode line
    // layout() runs on every paint: touch a child only when it really moves. MoveWindow repaints the
    // child even at the same place, which made every frame redraw all 20 controls.
    auto place = [&](CWnd& w, int x, int y, int cx, int cy) {
        CRect now;
        w.GetWindowRect(&now);
        ScreenToClient(&now);
        if (now != CRect(x, y, x + cx, y + cy)) w.MoveWindow(x, y, cx, cy);
    };
    const int m = theme::margin;
    place(back_, m, 8, 32, 28);
    place(fwd_, m + 36, 8, 32, 28);
    {   // Multiline tabs at a readable 9.5 pt. Rows wrap when items are inserted at the final
        // width, so re-insert only on width change. NEVER resize per paint: shrinking a child
        // invalidates the exposed parent strip, which repaints, which would resize again -- an
        // infinite paint loop that starves input (the Phase 8 flicker bug).
        if (tabWidth_ != rc.Width()) {
            tabWidth_ = rc.Width();
            tabs_.MoveWindow(8, theme::headerH, rc.Width() - 16, 3 * theme::tabsH + 8);
            tabs_.DeleteAllItems();
            tabs_.SetMinTabWidth(rc.Width() / 8);              // always two rows, so every subtext fits
            { int nt; const View* ct = curatedTabs(nt);
              for (int i = 0; i < nt; ++i) tabs_.InsertItem(i, tabLabel(ct[i])); }
            tabs_.SetCurSel(curatedIndex(cur_.view));
            // The selected row sits at the BOTTOM (multiline quirk), so the last item is not the
            // lowest one: take the max bottom over all rows.
            int bottom = 0;
            for (int i = 0; i < tabs_.GetItemCount(); ++i) {
                CRect r;
                tabs_.GetItemRect(i, &r);
                if (r.bottom > bottom) bottom = r.bottom;
            }
            tabsHeight_ = bottom + 2;
            if (tabsHeight_ < theme::tabsH) tabsHeight_ = theme::tabsH;
            tabs_.MoveWindow(8, theme::headerH, rc.Width() - 16, tabsHeight_);
        }
    }
    place(find_, rc.Width() - m - 160, 10, 160, 24);           // always in the header: F jumps here
    place(smaller_, rc.Width() - m - 252, 8, 30, 28);
    place(larger_, rc.Width() - m - 220, 8, 30, 28);
    const auto big = [&](int v) { return (int)(v * zoom_); };  // heights that hold text grow with it
    const bool anim = view().stepCount() > 0;
    const auto& lines = code_[(int)cur_.view];
    int codeH = 0;
    if (showCode_ && !lines.empty()) codeH = (int)(lines.size() * 18 * zoom_) + 12;
    // Story log docked at the bottom. In a short window, or with pseudocode open, the diagram needs
    // the room more: the log shrinks, down to its filter buttons.
    const int diagramTop = theme::headerH + tabsHeight_ + big(20);
    const int room = rc.bottom - big(theme::feedH) - big(theme::factsH) - (anim ? theme::footerH : 0) - codeH - 8 - diagramTop;
    const int wanted = zoom_ > 1.0f ? 323 : 280;              // 323: where large text fits every diagram
    feedH_ = big(theme::feedH) - (room < wanted ? wanted - room : 0);
    const int least = zoom_ > 1.0f ? big(100) : 72;           // larger text: always keep a line of the story in view
    if (feedH_ < least) feedH_ = least;
    const int feedH = feedH_;
    const int feedTop = rc.bottom - feedH;
    const int dw = (rc.Width() - 2 * m - 3 * 4) / 4;               // 4 chips x 2 rows: totals fit
    for (int i = 0; i < 8; ++i)
        place(digest_[i], m + (i % 4) * (dw + 4), feedTop + big(18) + (i / 4) * big(24), dw, big(22));
    place(feed_, m, feedTop + big(70), rc.Width() - 2 * m, feedH - big(70));
    facts_ = CRect(0, feedTop - big(theme::factsH), rc.right, feedTop);
    // Views without an animation do not need the step controls: the diagram gets that space.
    footer_ = CRect(0, facts_.top - (anim ? theme::footerH : 0), rc.right, facts_.top);
    for (CMFCButton* b : {&first_, &prev_, &play_, &next_, &last_, &speed_})
        if (((b->GetStyle() & WS_VISIBLE) != 0) != anim) b->ShowWindow(anim ? SW_SHOWNA : SW_HIDE);
    const int by = footer_.top + 8;
    place(first_, m, by, 32, 28);
    place(prev_, m + 36, by, 32, 28);
    place(play_, m + 72, by, 84, 28);
    place(next_, m + 160, by, 32, 28);
    place(last_, m + 196, by, 32, 28);
    place(speed_, m + 236, by, 44, 28);
    codeRect_ = CRect(0, footer_.top - codeH, rc.right, footer_.top);
    diagram_ = CRect(m, diagramTop, rc.right - m, codeRect_.top - 8);
}

LRESULT CLensPane::OnAppSelect(WPARAM w, LPARAM l) {
    return GetParent()->SendMessage(WM_APP_SELECT, w, l);
}

// The digest: how many of each class happened TODAY, as clickable chips. Clicking one filters the
// story log to that class's series; clicking a log line opens its cause-chain graph (Causes view).
namespace {
const int DIG_CLS[8] = {-1, (int)EventType::Theft, (int)EventType::Trade, (int)EventType::Hoarding,
                        (int)EventType::Death, (int)EventType::Hunger, (int)EventType::War, (int)EventType::Battle};
const wchar_t* DIG_LBL[8] = {L"All", L"Theft", L"Trade", L"Hoard", L"Death", L"Hunger", L"War", L"Battle"};
}

void CLensPane::refreshFeed() {
    feed_.refresh();
    if (!host_ || !host_->ready()) return;
    // Cumulative ledger: totals since day 0 (the event history is permanent and saved), so a
    // theft on any day stays counted forever, not just on the day it happened.
    digestDay_ = host_->feed.empty() ? host_->sim().tick() : host_->feed.back().tick;
    int counts[8] = {};
    for (const FeedItem& it : host_->feed)
        for (int i = 0; i < 8; ++i)
            if (DIG_CLS[i] < 0 || it.type == DIG_CLS[i]) ++counts[i];
    for (int i = 0; i < 8; ++i) {
        const bool active = DIG_CLS[i] == digestFilter_;
        const std::wstring label = std::wstring(DIG_LBL[i]) + L" " + std::to_wstring(counts[i]);
        CString shown;
        digest_[i].GetWindowText(shown);
        const COLORREF ink = active ? theme::lCurrentRef : theme::lTextRef;
        if (label == (LPCWSTR)shown && digestInk_[i] == ink) continue;     // runs every frame: skip what did not change
        digestInk_[i] = ink;
        digest_[i].SetWindowText(label.c_str());
        digest_[i].SetFaceColor(active ? RGB(0xC6, 0xE2, 0xF7) : theme::lBgRef, TRUE);
        digest_[i].SetTextColor(ink);
        digest_[i].SetTooltip(i == 0 ? L"Show every event in the story log"
                                     : (std::wstring(L"Show only ") + DIG_LBL[i] + L" events in the story log").c_str());
        digest_[i].Invalidate(FALSE);
    }
}

void CLensPane::OnDigest(UINT id) {
    const int i = (int)(id - IDC_LDIG0);
    if (i < 0 || i > 7) return;
    digestFilter_ = DIG_CLS[i];
    feed_.setFilter(digestFilter_);
    refreshFeed();
}

void CLensPane::OnSize(UINT type, int cx, int cy) {
    CWnd::OnSize(type, cx, cy);
    layout();
}

void CLensPane::render(CDC& dc, const CRect& rc) {
    if (!codeLoaded_ && host_ && host_->ready()) loadCode();
    rebuild(false);
    layout();
    Graphics g(dc.GetSafeHdc());
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    g.Clear(Color(theme::lBg));
    const PointF mouse((REAL)mouse_.x, (REAL)mouse_.y);
    hits_.clear();
    LensDraw d(g, zoom_, mouse, hits_);

    // Header: breadcrumb after the Back/Forward buttons.
    std::wstring crumb = L"Home";
    const LensContext c = context();
    if (c.personValid()) crumb += L"  ›  " + personLabel(*host_, cur_.person);
    if (cur_.view != View::Home) crumb += std::wstring(L"  ›  ") + viewName(cur_.view);
    if (cur_.view == View::Causes && c.eventValid()) crumb += L" #" + std::to_wstring(cur_.event);
    LensDraw fixed(g, 1.0f, mouse, hits_);              // header and step counter sit between buttons: one size
    fixed.text(crumb, RectF(96, 0, (REAL)rc.Width() - 96 - theme::margin - 258, (REAL)theme::headerH), fixed.title.get(), theme::lText);
    d.rule(0, (REAL)theme::headerH - 1, (REAL)rc.Width());
    if (HICON search = assets::icon(L"search_6B7C8F_16"))          // magnifier left of the Find box
        ::DrawIconEx(dc.GetSafeHdc(), rc.Width() - theme::margin - 182, 14, search, 16, 16, 0, nullptr, DI_NORMAL);
    // beginner aid: one plain-language line saying what the active view shows
    d.text(viewHelp(cur_.view), RectF((REAL)theme::margin, (REAL)(theme::headerH + tabsHeight_ + 2),
         (REAL)rc.Width() - 2 * theme::margin, d.px(16)), d.note.get(), 0xFF6B7C8F);
    // the story log docked at the bottom of this pane
    d.rule(0, (REAL)(rc.bottom - feedH_ - 1), (REAL)rc.Width());
    std::wstring hint = host_ && host_->ready() && host_->feed.empty()
        ? L"STORY SO FAR  ·  nothing has happened yet: press Run to start"
        : L"STORY SO FAR  ·  click a button to filter, click a line to see who and why";
    if (digestFilter_ >= 0 && host_ && host_->ready()) {
        int fi = 0; for (int i = 0; i < 8; ++i) if (DIG_CLS[i] == digestFilter_) fi = i;
        int total = 0, topActor = -1, topCount = 0; tge::Tick last = -1;
        std::vector<std::pair<int, int>> per;
        for (const FeedItem& it : host_->feed)
            if (it.type == digestFilter_) {
                ++total; last = it.tick;
                bool found = false;
                for (auto& p : per) if (p.first == it.actor) { ++p.second; found = true; break; }
                if (!found) per.push_back({it.actor, 1});
            }
        for (const auto& p : per) if (p.second > topCount) { topCount = p.second; topActor = p.first; }
        hint = std::wstring(DIG_LBL[fi]) + L" · " + std::to_wstring(total) + L" total · last day " +
               std::to_wstring(last);
        if (topActor >= 0) hint += L" · top: " + personLabel(*host_, topActor) + L" (" + std::to_wstring(topCount) + L")";
        hint += L" · click a line for who/why";
    }
    d.text(hint, RectF((REAL)theme::margin, (REAL)(rc.bottom - feedH_ + 2),
         (REAL)rc.Width() - 2 * theme::margin, d.px(16)), d.note.get(), 0xFF6B7C8F);

    // Diagram.
    const RectF area((REAL)diagram_.left, (REAL)diagram_.top, (REAL)diagram_.Width(), (REAL)diagram_.Height());
    if (host_ && host_->ready()) {
        g.SetClip(area);
        // The diagram grows with its room: 589 x 258 is the space it needs at normal size. A+ does not push it
        // further than that, because boxes would collide if their text outgrew them.
        const float fit = (std::min)(area.Width / 589.0f, area.Height / 258.0f);
        LensDraw dd(g, (std::max)(1.0f, (std::min)(fit, 2.0f)), mouse, hits_);
        view().draw(dd, area, c, step_);
        g.ResetClip();
        d.hovered = dd.hovered;
    }
    hovered_ = d.hovered;

    // Pseudocode strip.
    const auto& lines = code_[(int)cur_.view];
    if (codeRect_.Height() > 0) {
        SolidBrush bg{Color(theme::lRule)};
        g.FillRectangle(&bg, (REAL)codeRect_.left, (REAL)codeRect_.top, (REAL)codeRect_.Width(), (REAL)codeRect_.Height());
        const int cur = view().lineAt(step_);
        const float lh = 18 * zoom_;
        for (size_t i = 0; i < lines.size(); ++i) {
            const float y = codeRect_.top + 6 + i * lh;
            const bool on = (int)i + 1 == cur && (size_t)step_ < view().stepCount() + 1 && step_ > 0;
            if (on) {
                SolidBrush hi{Color(theme::lCurrent)};
                g.FillRectangle(&hi, (REAL)theme::margin - 4, y, (REAL)codeRect_.Width() - 2 * theme::margin + 8, lh);
            }
            d.text(std::to_wstring(i + 1), RectF((REAL)theme::margin, y, 20, lh), d.monoSmall.get(),
                   on ? 0xFFFFFFFF : theme::lDim);
            d.text((on ? L"▸ " : L"  ") + lines[i], RectF((REAL)theme::margin + 22, y, (REAL)codeRect_.Width() - 60, lh),
                   d.mono.get(), on ? 0xFFFFFFFF : theme::lText);
        }
    }

    // Footer: step counter; facts strip.
    const int n = (int)view().stepCount();
    if (n > 0) d.rule(0, (REAL)footer_.top, (REAL)rc.Width());
    if (n > 0) fixed.text(L"step " + std::to_wstring(step_) + L"/" + std::to_wstring(n) + L"  ·  " + SPEED_TEXT[speedIdx_], RectF((REAL)theme::margin + 296, (REAL)footer_.top, 260, (REAL)footer_.Height()), fixed.monoSmall.get(),
           theme::lDim);
    d.rule(0, (REAL)facts_.top, (REAL)rc.Width());
    d.text(view().facts(c, step_), RectF((REAL)theme::margin, (REAL)facts_.top, (REAL)rc.Width() - 2 * theme::margin,
                                         (REAL)facts_.Height()), d.monoSmall.get(), theme::lText);

    // Tooltip for the hovered node (drawn last, inside the diagram).
    if (hovered_ >= 0 && hovered_ < (int)hits_.size() && !hits_[(size_t)hovered_].tip.empty()) {
        const std::wstring& tip = hits_[(size_t)hovered_].tip;
        const SizeF sz = d.measure(tip, d.note.get());
        float tx = mouse.X + 14, ty = mouse.Y + 18;
        if (tx + sz.Width + 12 > rc.Width() - 4) tx = rc.Width() - sz.Width - 16;
        const RectF tr(tx, ty, sz.Width + 12, sz.Height + 6);
        SolidBrush bg{Color(theme::lBg)};
        Pen pen(Color(theme::lStroke), 1);
        g.FillRectangle(&bg, tr);
        g.DrawRectangle(&pen, tr);
        d.text(tip, RectF(tr.X + 6, tr.Y, tr.Width, tr.Height), d.note.get(), theme::lText);
    }
}

void CLensPane::OnPaint() {
    ++paints_;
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

void CLensPane::OnMouseMove(UINT, CPoint pt) {
    int now = -1;
    for (size_t i = 0; i < hits_.size(); ++i)
        if (hits_[i].r.Contains((REAL)pt.x, (REAL)pt.y)) now = (int)i;
    const bool chart = views_[(int)cur_.view] && views_[(int)cur_.view]->wantsHover();   // charts track the mouse
    // Repaint when the mouse enters or leaves something, not on every pixel: a moving mouse could
    // otherwise keep the window painting and hold up the animation timer.
    if (now == hovered_ && !chart) return;
    mouse_ = pt;
    Invalidate(FALSE);
}

void CLensPane::OnLButtonDown(UINT, CPoint pt) {
    SetFocus();
    for (size_t i = hits_.size(); i-- > 0;)
        if (hits_[i].r.Contains((REAL)pt.x, (REAL)pt.y)) {
            const NavEntry to = hits_[i].nav;
            navigate(to, true);
            return;
        }
}

BOOL CLensPane::OnSetCursor(CWnd* wnd, UINT hit, UINT msg) {
    if (hit == HTCLIENT && hovered_ >= 0) {
        ::SetCursor(::LoadCursor(nullptr, IDC_HAND));
        return TRUE;
    }
    return CWnd::OnSetCursor(wnd, hit, msg);
}

void CLensPane::OnXButtonDown(UINT, UINT button, CPoint) {
    if (button == XBUTTON1) goBack();
    else if (button == XBUTTON2) goForward();
}
