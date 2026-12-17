// MainFrame.cpp - see MainFrame.h.
#include "MainFrame.h"
#include "Assets.h"
#include "Theme.h"
#include "resource.h"
#include "GodDialog.h"
#include "WorldDialogs.h"
#include <afxdlgs.h>
#include <atlimage.h>
#include <dwmapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cstdio>

using namespace tge;

namespace {
const UINT_PTR CLOCK_TIMER = 1;
const UINT INDICATORS[] = {ID_SEPARATOR, ID_SEPARATOR, ID_SEPARATOR, ID_SEPARATOR};

// Dark menu bar + popups on Windows 10 2004+ / 11 via uxtheme's app-mode ordinals.
// Undocumented but stable since 2004; every pointer is checked, so on older Windows the
// menus simply stay light (the emergency fallback in FINISH_PLAN.md section 12).
// The app mode must be set BEFORE the first window is created (darkMenusAppMode, called
// from App); the per-window allow + theme flush afterwards, and again once visible.
namespace {
void enableDarkMenus(HWND hwnd) {
    HMODULE ux = GetModuleHandleW(L"uxtheme.dll");
    if (!ux) return;
    auto allowWin = (BOOL(WINAPI*)(HWND, BOOL))GetProcAddress(ux, (LPCSTR)133); // AllowDarkModeForWindow
    auto flush = (void(WINAPI*)())GetProcAddress(ux, (LPCSTR)136);              // FlushMenuThemes
    if (!allowWin || !flush) return;
    allowWin(hwnd, TRUE);
    flush();
}
} // namespace

class CAboutDlg : public CDialog {
public:
    CAboutDlg() : CDialog(IDD_ABOUT) {}
    BOOL OnInitDialog() override {
        CDialog::OnInitDialog();
        SetDlgItemText(IDC_ABOUT_TEXT,
            L"The God Experiment\r\n\r\n"
            L"Left: a living C++ world. The same seed always gives the same story.\r\n"
            L"Right: the DSA Lens, the real data structures behind it.\r\n\r\n"
            L"Window, menus, buttons, status bar, list and dialogs are MFC. "
            L"The diagrams and the map are custom-drawn inside MFC windows.\r\n\r\n"
            L"FastNoiseLite, nlohmann/json, doctest, Fluent UI System Icons (MIT); "
            L"Kenney Tiny Town + Tiny Farm (CC0); Cascadia Mono (OFL); Windows GDI+.");
        return TRUE;
    }
};
} // namespace

void darkMenusAppMode() {
    HMODULE ux = GetModuleHandleW(L"uxtheme.dll");
    if (!ux) return;
    auto setMode = (LONG(WINAPI*)(int))GetProcAddress(ux, (LPCSTR)135);          // SetPreferredAppMode
    if (setMode) setMode(2);                      // ForceDark: menus dark even on a light system
}

BEGIN_MESSAGE_MAP(CMainFrame, CFrameWnd)
    ON_WM_CREATE()
    ON_WM_SIZE()
    ON_WM_TIMER()
    ON_WM_GETMINMAXINFO()
    ON_WM_NCPAINT()
    ON_WM_MEASUREITEM()
    ON_WM_DRAWITEM()
    ON_COMMAND_RANGE(ID_VIEW_WEALTH, ID_VIEW_SORTING, &CMainFrame::OnAlgoView)
    ON_WM_ERASEBKGND()
    ON_MESSAGE(WM_APP_SELECT, &CMainFrame::OnAppSelect)
    ON_MESSAGE(WM_APP_TILE, &CMainFrame::OnAppTile)
    ON_COMMAND(ID_SIM_RUN, &CMainFrame::OnRun)
    ON_COMMAND(ID_SIM_PAUSE, &CMainFrame::OnPause)
    ON_COMMAND(ID_SIM_STEP, &CMainFrame::OnStep)
    ON_COMMAND(ID_SIM_SPEED1, &CMainFrame::OnSpeed1)
    ON_COMMAND(ID_SIM_SPEED5, &CMainFrame::OnSpeed5)
    ON_COMMAND(ID_SIM_SPEED20, &CMainFrame::OnSpeed20)
    ON_COMMAND(ID_FILE_NEW, &CMainFrame::OnFileNew)
    ON_COMMAND(ID_FILE_RESTART, &CMainFrame::OnFileRestart)
    ON_COMMAND(ID_HELP_GUIDE, &CMainFrame::OnGuide)
    ON_COMMAND(ID_MAP_ZOOMIN, &CMainFrame::OnMapZoomIn)
    ON_COMMAND(ID_MAP_ZOOMOUT, &CMainFrame::OnMapZoomOut)
    ON_COMMAND(ID_MAP_FIT, &CMainFrame::OnMapFit)
    ON_UPDATE_COMMAND_UI(ID_SIM_RUN, &CMainFrame::OnUpdateRun)
    ON_UPDATE_COMMAND_UI(ID_SIM_PAUSE, &CMainFrame::OnUpdatePause)
    ON_UPDATE_COMMAND_UI(ID_SIM_STEP, &CMainFrame::OnUpdateStep)
    ON_UPDATE_COMMAND_UI_RANGE(ID_SIM_SPEED1, ID_SIM_SPEED20, &CMainFrame::OnUpdateSpeed)
    ON_COMMAND(ID_FILE_SAVE, &CMainFrame::OnFileSave)
    ON_COMMAND(ID_FILE_OPEN, &CMainFrame::OnFileOpen)
    ON_COMMAND(ID_APP_ABOUT, &CMainFrame::OnAbout)
    ON_COMMAND(ID_GOD_FIRE, &CMainFrame::OnGodFire)
    ON_COMMAND(ID_GOD_FOOD, &CMainFrame::OnGodFood)
    ON_COMMAND(ID_GOD_EDIT, &CMainFrame::OnGodEdit)
    ON_UPDATE_COMMAND_UI(ID_GOD_EDIT, &CMainFrame::OnUpdateGodEdit)
END_MESSAGE_MAP()

std::wstring CMainFrame::dataDir() const {
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileName(nullptr, exe, MAX_PATH);
    std::wstring dir(exe);
    dir = dir.substr(0, dir.find_last_of(L"\\/"));
    const std::wstring nextToExe = dir + L"\\data";
    if (GetFileAttributes((nextToExe + L"\\populations\\templates.json").c_str()) != INVALID_FILE_ATTRIBUTES)
        return nextToExe;
    return L"data";                                   // running from the repo root
}

void CMainFrame::OnAlgoView(UINT id) {
    switch (id) {
        case ID_VIEW_WEALTH: lens_.openView(L"Wealth"); break;
        case ID_VIEW_HEAPS: lens_.openView(L"Heaps"); break;
        case ID_VIEW_PATH: lens_.openView(L"Path"); break;
        case ID_VIEW_GRID: lens_.openView(L"Grid"); break;
        case ID_VIEW_SORTING: lens_.openView(L"Sorting"); break;
    }
}

void CMainFrame::refreshDarkMenus() {
    enableDarkMenus(m_hWnd);
    DrawMenuBar();
}

void CMainFrame::buildMenu() {
    CMenu file, view, god, help;
    file.CreatePopupMenu();
    file.AppendMenu(MF_STRING, ID_FILE_NEW, L"&New world...\tCtrl+N");
    file.AppendMenu(MF_STRING, ID_FILE_RESTART, L"&Restart this world\tCtrl+R");
    file.AppendMenu(MF_SEPARATOR);
    file.AppendMenu(MF_STRING, ID_FILE_OPEN, L"&Load...\tCtrl+O");
    file.AppendMenu(MF_STRING, ID_FILE_SAVE, L"&Save...\tCtrl+S");
    file.AppendMenu(MF_SEPARATOR);
    file.AppendMenu(MF_STRING, ID_APP_EXIT, L"E&xit");
    view.CreatePopupMenu();
    view.AppendMenu(MF_STRING, ID_SIM_RUN, L"&Run\tSpace");
    view.AppendMenu(MF_STRING, ID_SIM_PAUSE, L"&Pause\tSpace");
    view.AppendMenu(MF_STRING, ID_SIM_STEP, L"&Step one day\tRight");
    view.AppendMenu(MF_SEPARATOR);
    view.AppendMenu(MF_STRING, ID_SIM_SPEED1, L"Speed &1x");
    view.AppendMenu(MF_STRING, ID_SIM_SPEED5, L"Speed &5x");
    view.AppendMenu(MF_STRING, ID_SIM_SPEED20, L"Speed &20x");
    view.AppendMenu(MF_SEPARATOR);
    view.AppendMenu(MF_STRING, ID_MAP_ZOOMIN, L"Zoom map &in\tCtrl++");
    view.AppendMenu(MF_STRING, ID_MAP_ZOOMOUT, L"Zoom map &out\tCtrl+-");
    view.AppendMenu(MF_STRING, ID_MAP_FIT, L"Show the &village\tCtrl+0");
    view.AppendMenu(MF_SEPARATOR);
    CMenu algo;
    algo.CreatePopupMenu();
    algo.AppendMenu(MF_STRING, ID_VIEW_WEALTH, L"&Wealth · AVL tree");
    algo.AppendMenu(MF_STRING, ID_VIEW_HEAPS, L"&Heaps · priority queue");
    algo.AppendMenu(MF_STRING, ID_VIEW_PATH, L"&Path · BFS / Dijkstra / A*");
    algo.AppendMenu(MF_STRING, ID_VIEW_GRID, L"&Grid · spatial hash");
    algo.AppendMenu(MF_STRING, ID_VIEW_SORTING, L"&Sorting · merge sort");
    view.AppendMenu(MF_POPUP | MF_STRING, (UINT_PTR)algo.Detach(), L"&Algorithms");
    god.CreatePopupMenu();
    help.CreatePopupMenu();
    god.AppendMenu(MF_STRING, ID_GOD_FIRE, L"Start a &fire... (click a tile)");
    god.AppendMenu(MF_STRING, ID_GOD_FOOD, L"Add 10 f&ood... (click a tile)");
    god.AppendMenu(MF_SEPARATOR);
    god.AppendMenu(MF_STRING, ID_GOD_EDIT, L"&Edit the selected person...");
    help.AppendMenu(MF_STRING, ID_HELP_GUIDE, L"&Quick guide\tF1");
    help.AppendMenu(MF_STRING, ID_APP_ABOUT, L"&About The God Experiment");
    menu_.CreateMenu();
    struct T { CMenu* m; const wchar_t* label; };
    const T tops[] = {{&file, L"File"}, {&view, L"View"}, {&god, L"God Mode"}, {&help, L"Help"}};
    for (const T& t : tops) {
        auto item = std::make_unique<TopMenuItem>();
        item->text = t.label;
        menu_.AppendMenu(MF_POPUP | MF_OWNERDRAW, (UINT_PTR)t.m->Detach(), (LPCWSTR)item.get());
        topItems_.push_back(std::move(item));
    }
    SetMenu(&menu_);
}

// The menu bar band is non-client: fill it dark after the default paint, then the owner-drawn
// top-level items (WM_DRAWITEM) paint their own highlight on top. Popups stay system menus.
void CMainFrame::OnNcPaint() {
    Default();
    CWindowDC dc(this);
    CRect wr, cr;
    GetWindowRect(&wr);
    GetClientRect(&cr);
    ClientToScreen(&cr);
    const int mh = GetSystemMetrics(SM_CYMENU);
    const CRect band(cr.left - wr.left, cr.top - wr.top - mh, cr.right - wr.left, cr.top - wr.top);
    dc.FillSolidRect(&band, theme::wPanel);
    dc.FillSolidRect(band.left, band.bottom - 1, band.Width(), 1, theme::wLine);
    CMenu* m = GetMenu();
    if (!m) return;
    CFont* of = dc.SelectObject(&status_.font_);
    dc.SetBkMode(TRANSPARENT);
    dc.SetTextColor(theme::wText);
    for (int i = 0; i < m->GetMenuItemCount(); ++i) {
        CRect r;
        if (!GetMenuItemRect(m_hWnd, m->m_hMenu, i, &r)) continue;
        r.OffsetRect(-wr.left, -wr.top);
        dc.DrawText(topItems_[(size_t)i]->text.c_str(), &r, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
    }
    dc.SelectObject(of);
}

void CMainFrame::OnMeasureItem(int id, LPMEASUREITEMSTRUCT mis) {
    if (mis->CtlType != ODT_MENU) { CFrameWnd::OnMeasureItem(id, mis); return; }
    auto* it = (TopMenuItem*)mis->itemData;
    CClientDC dc(this);
    CFont* of = dc.SelectObject(&status_.font_);
    const CSize sz = dc.GetTextExtent(it->text.c_str(), (int)it->text.size());
    dc.SelectObject(of);
    mis->itemWidth = (UINT)sz.cx + 20;
    mis->itemHeight = (UINT)GetSystemMetrics(SM_CYMENU);
}

void CMainFrame::OnDrawItem(int id, LPDRAWITEMSTRUCT dis) {
    if (dis->CtlType != ODT_MENU) { CFrameWnd::OnDrawItem(id, dis); return; }
    CDC* dc = CDC::FromHandle(dis->hDC);
    const CRect rc = dis->rcItem;
    dc->FillSolidRect(&rc, (dis->itemState & ODS_SELECTED) ? theme::wLine : theme::wPanel);
    auto* it = (TopMenuItem*)dis->itemData;
    CFont* of = dc->SelectObject(&status_.font_);
    dc->SetBkMode(TRANSPARENT);
    dc->SetTextColor(theme::wText);
    CRect tr = rc;
    dc->DrawText(it->text.c_str(), &tr, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
    dc->SelectObject(of);
}

int CMainFrame::OnCreate(LPCREATESTRUCT cs) {
    if (CFrameWnd::OnCreate(cs) == -1) return -1;
    BOOL dark = TRUE;                                  // dark title bar (Windows 10 2004+ / 11)
    if (FAILED(DwmSetWindowAttribute(m_hWnd, 20, &dark, sizeof(dark))))
        DwmSetWindowAttribute(m_hWnd, 19, &dark, sizeof(dark));
    assets::init(dataDir());                           // fonts, icons, sprites (missing -> fallbacks)
    buildMenu();
    enableDarkMenus(m_hWnd);
    DrawMenuBar();
    status_.Create(this);
    status_.SetIndicators(INDICATORS, 4);
    status_.SetPaneInfo(0, ID_SEPARATOR, SBPS_OWNERDRAW, 90);
    status_.SetPaneInfo(1, ID_SEPARATOR, SBPS_OWNERDRAW, 150);   // "N alive · M homes"
    status_.SetPaneInfo(2, ID_SEPARATOR, SBPS_OWNERDRAW | SBPS_STRETCH, 200);
    status_.SetPaneInfo(3, ID_SEPARATOR, SBPS_OWNERDRAW, 80);
    status_.font_.CreatePointFont(90, L"Segoe UI");
    Gdiplus::FontFamily cascadia(L"Cascadia Mono");
    status_.mono_.CreatePointFont(90, cascadia.IsAvailable() ? L"Cascadia Mono" : L"Consolas");
    world_.create(this, &host_);
    lens_.create(this, &host_);
    SetTimer(CLOCK_TIMER, 30, nullptr);
    lastMs_ = fpsFrom_ = GetTickCount64();
    return 0;
}

bool CMainFrame::initWorld(uint64_t seed) {
    // Default: the empire scenario (96x96, 110 people, kings/wars/science on). --legacy keeps the
    // pinned 64x64 demo world byte-identical for the graded demo check and old screenshots.
    const bool ok = legacy_ ? host_.init(dataDir(), seed, DEFAULT_POPULATION)
                            : host_.initEx(dataDir(), seed, 200, 96, 96, true);
    if (!ok) return false;
    ready_ = true;
    worldReplaced();
    return true;
}

void CMainFrame::worldReplaced() {
    selected_ = -1;
    pathPick_ = godPick_ = 0;
    world_.map.pickTiles = false;
    hint_.clear();
    world_.map.rebake();
    world_.map.setSelected(-1);
    world_.map.fitIsland();
    lens_.resetForNewWorld();
    SetWindowText((L"The God Experiment  -  world " + std::to_wstring(host_.seed())).c_str());
    refreshAll();
}

void CMainFrame::OnSize(UINT type, int cx, int cy) {
    CFrameWnd::OnSize(type, cx, cy);
    if (!world_.GetSafeHwnd()) return;
    CRect rc;
    RepositionBars(AFX_IDW_CONTROLBAR_FIRST, AFX_IDW_CONTROLBAR_LAST, AFX_IDW_PANE_FIRST, reposQuery, &rc);
    const int half = rc.Width() / 2;                   // exactly half of the client width
    world_.MoveWindow(rc.left, rc.top, half, rc.Height());
    lens_.MoveWindow(rc.left + half, rc.top, rc.Width() - half, rc.Height());
    if (ready_) world_.map.fitIsland();
}

void CMainFrame::OnGetMinMaxInfo(MINMAXINFO* mmi) {
    mmi->ptMinTrackSize.x = 1280;
    mmi->ptMinTrackSize.y = 720;
}

// The status bar is owner-drawn so it belongs to the dark half of the theme instead of
// wearing the system's white control colour. Pane 2 = hash (mono) or the pick hint (gold).
void CDarkStatusBar::DrawItem(LPDRAWITEMSTRUCT dis) {
    CDC* dc = CDC::FromHandle(dis->hDC);
    const CRect rc = dis->rcItem;
    dc->FillSolidRect(&rc, theme::wPanel);
    dc->FillSolidRect(rc.left, rc.top, rc.Width(), 1, theme::wLine);
    const int pane = (int)dis->itemID;
    CString text;
    GetPaneText(pane, text);
    CFont* of = dc->SelectObject(pane == 2 ? &mono_ : &font_);
    dc->SetBkMode(TRANSPARENT);
    const bool hash = pane == 2 && text.Left(9) == L"stateHash";
    dc->SetTextColor(pane == 3 || hash ? theme::wDim : (pane == 2 ? theme::wSel : theme::wText));
    CRect tr = rc;
    tr.left += 8;
    tr.right -= 6;
    dc->DrawText(text, &tr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    dc->SelectObject(of);
}

void CMainFrame::setClock(bool running, int speed) {
    running_ = running;
    speed_ = speed;
    carry_ = 0;
    world_.setClock(running, speed);
    if (!running && ready_) refreshAll();             // pausing shows the exact current day everywhere
    else updateStatusBar();
}

void CMainFrame::stepDays(int n) {
    if (n > 0 && !pathPick_ && !godPick_) hint_.clear();   // a queued God Mode note is done once a day runs
    for (int i = 0; i < n; ++i) host_.step();
}

void CMainFrame::refreshAll() {
    world_.refreshStatus();
    lens_.refreshFeed();
    world_.map.Invalidate(FALSE);
    lens_.Invalidate(FALSE);
    updateStatusBar();
}

void CMainFrame::updateStatusBar() {
    if (!ready_ || !status_.GetSafeHwnd()) return;
    if (world_.map.banner != hint_) { world_.map.banner = hint_; world_.map.Invalidate(FALSE); }   // prompts belong where the eyes are
    wchar_t buf[64];
    swprintf_s(buf, L"Day %lld", (long long)host_.sim().tick());
    status_.SetPaneText(0, buf);
    swprintf_s(buf, L"%d alive · %d homes", host_.alive(), world_.map.homeCount());
    status_.SetPaneText(1, buf);
    swprintf_s(buf, L"stateHash 0x%016llx", (unsigned long long)host_.sim().stateHash());
    status_.SetPaneText(2, hint_.empty() ? buf : hint_.c_str());   // a pick prompt / God Mode note wins over the hash
    swprintf_s(buf, L"%d FPS", fps_);
    status_.SetPaneText(3, buf);
}

void CMainFrame::OnTimer(UINT_PTR id) {
    if (id != CLOCK_TIMER || !ready_) return;
    const ULONGLONG now = GetTickCount64();
    const double dt = (now - lastMs_) / 1000.0;
    lastMs_ = now;
    const bool fam = lens_.currentView() == View::Family;
    if (fam != familyOn_) { familyOn_ = fam; world_.map.setFamilyRings(fam); }
    if (running_) {
        const double daysPerSecond = speed_ == 1 ? 2.0 : (speed_ == 5 ? 10.0 : 40.0);
        carry_ += daysPerSecond * dt;
        int n = (int)carry_;
        if (n > 8) n = 8;                             // never fall behind more than 8 days per frame
        carry_ -= (int)carry_;
        if (n > 0) {
            // A slow PC gets fewer days per frame, never a queue of overdue frames that blocks the window.
            for (int i = 0; i < n; ++i) {
                stepDays(1);
                if (GetTickCount64() - now > 30) break;
            }
            // The map moves every frame; text nobody can read that fast follows about 8 times a second.
            if (now - lensMs_ >= 120) { lensMs_ = now; refreshAll(); }
            else { world_.refreshStatus(); world_.map.Invalidate(FALSE); }
            ++frames_;
        }
    }
    if (now - fpsFrom_ >= 1000) {
        fps_ = (int)(frames_ * 1000 / (now - fpsFrom_));
        frames_ = 0;
        fpsFrom_ = now;
        updateStatusBar();
    }
}

void CMainFrame::select(HumanId id, int source) {
    if (running_) setClock(false, speed_);            // clicking the world auto-pauses
    selected_ = id;
    world_.map.setSelected(id);
    if (source != 0) world_.map.reveal(id);           // found by name, feed or Lens: bring them into view
    if (source == 2) return;                          // the Lens itself asked: it is already there
    if (id < 0) lens_.home();
    else if (source == 1) lens_.showEvent(id, lens_.feed_.lastClickedEvent());
    else lens_.showPerson(id);
}

LRESULT CMainFrame::OnAppSelect(WPARAM w, LPARAM l) {
    select((HumanId)(int)w, (int)l);
    return 0;
}

void CMainFrame::startPathPick() {
    if (running_) setClock(false, speed_);
    pathPick_ = 1;
    world_.map.pickTiles = true;
    setHint(L"Path mode: click the START tile on the map (Esc cancels)");
}

// ---- God Mode: every change is a Command; the sim applies it when the next day runs (rule 4).
void CMainFrame::OnGodFire() {
    if (!ready_) return;
    if (running_) setClock(false, speed_);
    pathPick_ = 0;
    godPick_ = 1;
    world_.map.pickTiles = true;
    setHint(L"God Mode: click a tile to set on fire (Esc cancels)");
}

void CMainFrame::OnGodFood() {
    if (!ready_) return;
    if (running_) setClock(false, speed_);
    pathPick_ = 0;
    godPick_ = 2;
    world_.map.pickTiles = true;
    setHint(L"God Mode: click a tile to add 10 food (Esc cancels)");
}

void CMainFrame::OnUpdateGodEdit(CCmdUI* ui) {
    const bool ok = ready_ && selected_ >= 0 && (size_t)selected_ < host_.sim().humans().size() &&
                    host_.sim().humans()[(size_t)selected_].alive;
    ui->Enable(ok);
}

void CMainFrame::OnGodEdit() {
    if (!ready_ || selected_ < 0 || (size_t)selected_ >= host_.sim().humans().size()) return;
    const Human& h = host_.sim().humans()[(size_t)selected_];
    if (!h.alive) return;
    if (running_) setClock(false, speed_);
    std::wstring name;
    const int n = MultiByteToWideChar(CP_UTF8, 0, h.name.c_str(), (int)h.name.size(), nullptr, 0);
    name.resize((size_t)n);
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, h.name.c_str(), (int)h.name.size(), &name[0], n);
    CGodEditDlg dlg(h, name + L" #" + std::to_wstring(h.id), this);
    if (dlg.DoModal() != IDOK) return;
    host_.simForCommands().pushCommand(Command{CmdType::EditAttribute, dlg.selector, 0, dlg.amount, 0, h.id});
    setHint(L"God Mode: edit queued; it applies when the next day runs (Step or Run)");
}

LRESULT CMainFrame::OnAppTile(WPARAM w, LPARAM l) {
    const TileCoord t{(decltype(TileCoord::x))(int)w, (decltype(TileCoord::y))(int)l};
    if (godPick_) {
        const int kind = godPick_;
        godPick_ = 0;
        world_.map.pickTiles = false;
        wchar_t buf[128];
        if (kind == 1) {
            host_.simForCommands().pushCommand(Command{CmdType::StartFire, t.x, t.y, 5, 0, -1});
            swprintf_s(buf, L"God Mode: fire queued at %d,%d; it starts when the next day runs (Step or Run)", (int)t.x, (int)t.y);
        } else {
            host_.simForCommands().pushCommand(Command{CmdType::AddResource, t.x, t.y, (int)Resource::Food, 10, -1});
            swprintf_s(buf, L"God Mode: 10 food queued at %d,%d; added when the next day runs", (int)t.x, (int)t.y);
        }
        setHint(buf);
        return 0;
    }
    if (pathPick_ == 1) {
        pickA_ = t;
        pathPick_ = 2;
        setHint(L"Path mode: now click the GOAL tile");
        return 0;
    }
    pathPick_ = 0;
    world_.map.pickTiles = false;
    hint_.clear();
    lens_.setPathTiles(pickA_, t);
    updateStatusBar();
    return 0;
}

void CMainFrame::OnRun()     { setClock(true, speed_); }
void CMainFrame::OnPause()   { setClock(false, speed_); }
void CMainFrame::OnStep()    { if (!running_) { stepDays(1); refreshAll(); } }
void CMainFrame::OnSpeed1()  { setClock(running_, 1); }
void CMainFrame::OnSpeed5()  { setClock(running_, 5); }
void CMainFrame::OnSpeed20() { setClock(running_, 20); }

void CMainFrame::OnFileNew() {
    setClock(false, speed_);
    uint64_t seed = host_.seed();
    if (!uiTest_) {
        CNewWorldDlg dlg(seed, this);
        if (dlg.DoModal() != IDOK) return;
        seed = dlg.seed;
        legacy_ = startLegacy_;
    }
    if (!initWorld(seed))
        AfxMessageBox(widen("The world could not start: " + host_.lastError()).c_str(), MB_ICONERROR);
}

void CMainFrame::OnFileRestart() {
    setClock(false, speed_);
    if (!uiTest_ && host_.sim().tick() > 0 &&
        AfxMessageBox(L"Go back to day 0 of this world?\n\nEverything since then is lost unless you saved it.",
                      MB_ICONQUESTION | MB_YESNO) != IDYES) return;
    initWorld(host_.seed());
}

void CMainFrame::OnGuide() {
    if (running_) setClock(false, speed_);
    CGuideDlg dlg(this);
    dlg.DoModal();
}

void CMainFrame::OnUpdateSpeed(CCmdUI* ui) {
    const int v = ui->m_nID == ID_SIM_SPEED1 ? 1 : (ui->m_nID == ID_SIM_SPEED5 ? 5 : 20);
    ui->SetRadio(v == speed_);
}

void CMainFrame::OnFileSave() {
    setClock(false, speed_);
    const std::wstring name = L"world-" + std::to_wstring(host_.seed()) + L"-day-" + std::to_wstring(host_.sim().tick()) + L".json";
    CFileDialog dlg(FALSE, L"json", name.c_str(), OFN_OVERWRITEPROMPT, L"Saved worlds (*.json)|*.json||", this);
    if (dlg.DoModal() != IDOK) return;
    if (!host_.save(std::wstring(dlg.GetPathName())))
        AfxMessageBox(L"The world could not be saved there. Try another folder.", MB_ICONWARNING);
    else setHint((L"Saved as " + std::wstring(dlg.GetFileName())).c_str());
}

void CMainFrame::OnFileOpen() {
    setClock(false, speed_);
    CFileDialog dlg(TRUE, L"json", nullptr, OFN_FILEMUSTEXIST, L"Saved worlds (*.json)|*.json||", this);
    if (dlg.DoModal() != IDOK) return;
    if (!host_.load(std::wstring(dlg.GetPathName()))) {
        AfxMessageBox(widen("The world could not be loaded: " + host_.lastError()).c_str(), MB_ICONWARNING);
        return;
    }
    legacy_ = !host_.politicsEnabled();               // Restart rebuilds the same kind of world
    worldReplaced();
}

void CMainFrame::OnAbout() {
    CAboutDlg dlg;
    dlg.DoModal();
}

BOOL CMainFrame::PreTranslateMessage(MSG* msg) {
    if (!IsWindowEnabled()) return CFrameWnd::PreTranslateMessage(msg);   // a dialog is open: its keys are its own
    if (msg->message == WM_SYSKEYDOWN && (msg->wParam == VK_LEFT || msg->wParam == VK_RIGHT)) {
        if (msg->wParam == VK_LEFT) lens_.goBack(); else lens_.goForward();   // Alt+Left / Alt+Right
        return TRUE;
    }
    if (msg->message == WM_KEYDOWN && lens_.editing()) {          // typing in the Find box
        if (msg->wParam == VK_RETURN) { lens_.doFind(); return TRUE; }
        if (msg->wParam == VK_ESCAPE) { lens_.SetFocus(); return TRUE; }
        return CFrameWnd::PreTranslateMessage(msg);              // letters, digits, space go to the box
    }
    if (msg->message == WM_KEYDOWN && msg->wParam == 'P' && GetKeyState(VK_CONTROL) >= 0) {
        startPathPick();
        return TRUE;
    }
    if (msg->message == WM_KEYDOWN) {
        const bool ctrl = GetKeyState(VK_CONTROL) < 0;
        CWnd* focus = GetFocus();
        const bool lensFocus = focus && (focus == &lens_ || lens_.IsChild(focus));
        switch (msg->wParam) {
            case 'N': if (ctrl) { OnFileNew(); return TRUE; } break;
            case 'R': if (ctrl) { OnFileRestart(); return TRUE; } break;
            case VK_F1: OnGuide(); return TRUE;
            case VK_OEM_PLUS: case VK_ADD: if (ctrl) { OnMapZoomIn(); return TRUE; } break;
            case VK_OEM_MINUS: case VK_SUBTRACT: if (ctrl) { OnMapZoomOut(); return TRUE; } break;
            case '0': case VK_NUMPAD0: if (ctrl) { OnMapFit(); return TRUE; } break;
            case 'S': if (ctrl) { OnFileSave(); return TRUE; } break;
            case 'O': if (ctrl) { OnFileOpen(); return TRUE; } break;
            case VK_ESCAPE:
                if (pathPick_ || godPick_) { pathPick_ = 0; godPick_ = 0; world_.map.pickTiles = false; hint_.clear(); updateStatusBar(); return TRUE; }
                select(-1, 0);
                return TRUE;
        }
        if (!ctrl && lens_.handleKey((UINT)msg->wParam, lensFocus)) return TRUE;   // Lens keys first
        switch (msg->wParam) {
            case VK_SPACE: setClock(!running_, speed_); return TRUE;
            case VK_RIGHT: if (!running_) { OnStep(); return TRUE; } break;
        }
    }
    return CFrameWnd::PreTranslateMessage(msg);
}

// --uitest: a real interaction test. Every stage goes through the same message path a click or
// key press uses (WM_COMMAND, WM_APP_TILE, WM_KEYDOWN via PreTranslateMessage), pumps the message
// loop between stages, and logs PASS/FAIL to %TEMP%\tge_uitest.log. Stage 1 measures the idle
// repaint rate: a paint loop (the Phase 8 flicker bug) shows up as dozens of paints per second.
bool CMainFrame::runUiTest() {
    uiTest_ = true;
    FILE* log = nullptr;
    wchar_t tmpDir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmpDir);                  // ends with a backslash
    _wfopen_s(&log, (std::wstring(tmpDir) + L"tge_uitest.log").c_str(), L"w");
    int fails = 0;
    auto pump = [&](int ms) {
        const ULONGLONG end = GetTickCount64() + (ULONGLONG)ms;
        while (GetTickCount64() < end) {
            MSG m;
            while (GetTickCount64() < end && PeekMessage(&m, nullptr, 0, 0, PM_REMOVE)) {   // timers never run dry on a slow PC
                if (m.message >= WM_MOUSEFIRST && m.message <= WM_MOUSELAST) continue;   // the real mouse must not disturb the test
                if (!AfxGetApp()->PreTranslateMessage(&m)) { TranslateMessage(&m); DispatchMessage(&m); }
            }
            Sleep(5);
        }
    };
    auto check = [&](const wchar_t* name, bool ok, const wchar_t* detail = L"") {
        if (!ok) ++fails;
        if (log) { fwprintf(log, L"UITEST %s %s %s\n", ok ? L"PASS" : L"FAIL", name, detail); fflush(log); }
    };
    auto cmd = [&](UINT id) { SendMessage(WM_COMMAND, id, 0); };
    // Lens buttons are children of the Lens pane: a real click delivers WM_COMMAND to the pane,
    // not to the frame, so the harness must do the same.
    auto lcmd = [&](UINT id) { lens_.SendMessage(WM_COMMAND, id, 0); };
    auto findTile = [&](Terrain t) {
        const World& w = host_.sim().world();
        for (int y = 5; y < w.height() - 5; ++y)
            for (int x = 5; x < w.width() - 5; ++x)
                if (w.tile({(int16_t)x, (int16_t)y}).terrain == t) return TileCoord{(int16_t)x, (int16_t)y};
        return TileCoord{30, 30};
    };

    pump(200);
    const int pop0 = host_.alive();      // scenario population, before any deaths
    lens_.resetPaintCount();
    pump(1200);
    const int idle = lens_.paintCount();
    wchar_t det[96];
    swprintf_s(det, L"%d paints/1.2s", idle);
    check(L"idle-repaint", idle <= 2, det);

    const TileCoord ft = findTile(Terrain::Grass);
    cmd(ID_GOD_FIRE);
    check(L"god-fire-arm", world_.map.pickTiles && hint_.find(L"fire") != std::wstring::npos);
    SendMessage(WM_APP_TILE, ft.x, ft.y);
    check(L"god-fire-tile", !world_.map.pickTiles && hint_.find(L"queued") != std::wstring::npos);
    cmd(ID_SIM_STEP);
    swprintf_s(det, L"fire=%d at %d,%d", (int)host_.sim().world().tile(ft).fire, (int)ft.x, (int)ft.y);
    check(L"god-fire-applies", host_.sim().world().tile(ft).fire > 0, det);

    const TileCoord mt = findTile(Terrain::Mountain);
    const int before = host_.sim().world().tile(mt).stock[(int)Resource::Food];
    cmd(ID_GOD_FOOD);
    SendMessage(WM_APP_TILE, mt.x, mt.y);
    cmd(ID_SIM_STEP);
    const int delta = host_.sim().world().tile(mt).stock[(int)Resource::Food] - before;
    swprintf_s(det, L"delta=%d", delta);
    check(L"god-food-applies", delta == 10, det);

    cmd(ID_GOD_FIRE);
    PostMessage(WM_KEYDOWN, VK_ESCAPE, 0);
    pump(80);
    check(L"esc-cancels-pick", !world_.map.pickTiles && !godPick_ && !pathPick_);

    SendMessage(WM_APP_SELECT, 40, 0);
    check(L"select-opens-person", lens_.currentView() == View::Person);

    bool tabsOk = true;
    for (int i = 0; i < (int)View::COUNT; ++i) {
        lens_.openTab((View)i);
        pump(25);
        if (lens_.currentView() != (View)i) tabsOk = false;
    }
    check(L"tab-sweep-all-14", tabsOk);

    lens_.openTab(View::Causes);
    pump(50);
    lcmd(IDC_LPLAY);
    pump(900);
    const bool played = lens_.playing() && lens_.step() > 0;
    lcmd(IDC_LPLAY);
    check(L"lens-play-pause", played && !lens_.playing());
    const int s = lens_.step();
    lcmd(IDC_LNEXT);
    const bool nxt = lens_.step() == s + 1;
    lcmd(IDC_LPREV);
    check(L"lens-next-prev", nxt && lens_.step() == s);

    PostMessage(WM_KEYDOWN, 'P', 0);
    pump(80);
    const bool armed = world_.map.pickTiles;
    SendMessage(WM_APP_TILE, 10, 30);
    SendMessage(WM_APP_TILE, 50, 30);
    pump(50);
    check(L"path-pick-two-tiles", armed && lens_.currentView() == View::Path);

    lens_.findName(L"Fenn");
    swprintf_s(det, L"found=%d", (int)lens_.hashFound());
    check(L"find-name-hash", lens_.hashFound() == 40, det);

    const NavEntry at0 = lens_.current();
    lcmd(IDC_LBACK);
    pump(40);
    const NavEntry at1 = lens_.current();
    lcmd(IDC_LFWD);
    pump(40);
    check(L"back-forward-stacks", at1 != at0 && lens_.current() == at0);

    const auto h0 = host_.sim().stateHash();
    const auto t0 = host_.sim().tick();
    const std::wstring sp = std::wstring(tmpDir) + L"tge_uitest_save.json";
    const bool sv = host_.save(sp);
    const bool ld = host_.load(sp);
    check(L"save-load-roundtrip", sv && ld && host_.sim().stateHash() == h0 && host_.sim().tick() == t0);

    cmd(ID_SIM_RUN);
    pump(800);                                       // 1x = 2 days/s: 0.8 s must yield >= 1 day
    const bool ran = host_.sim().tick() > t0;
    cmd(ID_SIM_PAUSE);
    const auto t1 = host_.sim().tick();
    pump(250);
    check(L"run-pause-clock", ran && host_.sim().tick() == t1);

    cmd(ID_SIM_SPEED20);
    cmd(ID_SIM_RUN);
    pump(300);
    const auto t2 = host_.sim().tick();
    cmd(ID_SIM_PAUSE);
    swprintf_s(det, L"days in 0.3s at 20x = %lld", (long long)(t2 - t1));
    check(L"speed-20x", t2 > t1, det);

    lens_.SetFocus();
    PostMessage(WM_KEYDOWN, VK_OEM_PLUS, 0);
    pump(60);
    const bool grew = lens_.largeText();
    PostMessage(WM_KEYDOWN, VK_OEM_MINUS, 0);
    pump(60);
    check(L"lens-zoom-keys", grew && !lens_.largeText());
    lcmd(IDC_LLARGER);
    const bool large = lens_.largeText();
    lcmd(IDC_LSMALLER);
    check(L"text-size-buttons", large && !lens_.largeText());

    // the window must keep up at 20x: cost of one whole frame (days + both halves drawn), best of 12,
    // so other programs running on this PC do not decide the result
    cmd(ID_SIM_RUN);
    double best = 1e9;
    LARGE_INTEGER hz, qa, qb;
    QueryPerformanceFrequency(&hz);
    for (int i = 0; i < 12; ++i) {
        Sleep(60);
        QueryPerformanceCounter(&qa);
        SendMessage(WM_TIMER, CLOCK_TIMER, 0);
        RedrawWindow(nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN);
        QueryPerformanceCounter(&qb);
        const double ms = (qb.QuadPart - qa.QuadPart) * 1000.0 / hz.QuadPart;
        if (ms < best) best = ms;
    }
    cmd(ID_SIM_PAUSE);
    swprintf_s(det, L"best frame %.0f ms", best);
    check(L"speed-20x-smooth", best < 60, det);

    lens_.findName(L"fenn");
    const bool lower = lens_.hashFound() == 40;
    lens_.findName(L"#40");
    check(L"find-any-case-or-number", lower && lens_.hashFound() == 40);

    world_.map.setFamilyRings(false);
    cmd(ID_FILE_NEW);
    pump(150);
    swprintf_s(det, L"tick=%lld alive=%d", (long long)host_.sim().tick(), host_.alive());
    check(L"new-world-resets", host_.sim().tick() == 0 && host_.alive() == pop0, det);

    SendMessage(WM_APP_SELECT, 40, 1);                 // a feed row click: Events at that node
    check(L"feed-click-opens-events", lens_.currentView() == View::Events);

    const int greed0 = host_.sim().humans()[40].greed; // traits do not drift per tick: exact assert
    host_.simForCommands().pushCommand(Command{CmdType::EditAttribute, 4, 0, 5, 0, 40});
    cmd(ID_SIM_STEP);
    const int greed1 = host_.sim().humans()[40].greed;
    swprintf_s(det, L"greed %d -> %d", greed0, greed1);
    check(L"god-edit-command", greed1 == greed0 + 5, det);

    const int z0 = world_.map.tileSize();
    world_.map.SendMessage(WM_MOUSEWHEEL, MAKEWPARAM(0, 120), MAKELPARAM(200, 200));
    swprintf_s(det, L"tile %d -> %d", z0, world_.map.tileSize());
    check(L"wheel-zoom", world_.map.tileSize() != z0, det);

    HumanId hid = -1;
    for (size_t i = 0; i < host_.sim().humans().size(); ++i)
        if (host_.sim().humans()[i].alive) { hid = (HumanId)i; break; }
    const Human& hp = host_.sim().humans()[(size_t)hid];
    world_.map.centerOn(hid);
    const CPoint scr = world_.map.toScreen(hp.pos.x, hp.pos.y);
    const int ts = world_.map.tileSize();
    world_.map.SendMessage(WM_MOUSEMOVE, 0, MAKELPARAM(scr.x + ts / 2, scr.y + ts / 2));
    swprintf_s(det, L"id=%d alive=%d pos=%d,%d tile=%d screen=%d,%d hover=%d",
               (int)hid, (int)hp.alive, (int)hp.pos.x, (int)hp.pos.y, ts, scr.x, scr.y, (int)world_.map.hoverId());
    check(L"hover-picks-person", world_.map.hoverId() == hid, det);

    if (log) {
        fwprintf(log, L"UITEST SUMMARY %d failures\n", fails);
        fclose(log);
    }
    PostQuitMessage(0);
    return fails == 0;
}

bool CMainFrame::takeShot(const ShotOptions& o) {
    legacy_ = o.legacy;
    if (!initWorld(o.seed)) return false;
    if (o.fire[0] >= 0 && o.fire[2] >= 0 && o.fire[2] <= o.days) {        // a fire started through the real Command path
        stepDays(o.fire[2]);
        host_.simForCommands().pushCommand(Command{CmdType::StartFire, o.fire[0], o.fire[1], 5, 0, -1});
        stepDays(o.days - o.fire[2]);
    } else stepDays(o.days);
    if (o.select >= 0) select(o.select, 0);
    if (o.event >= 0 && (size_t)o.event < host_.sim().history().size()) {
        const EventRecord& e = host_.sim().history().get(o.event);
        const HumanId actor = e.actors.size() > 0 ? e.actors[0] : -1;
        select(actor, 2);                              // map follows; the Lens opens on the event below
        lens_.showEvent(actor, o.event);
    }
    lens_.setLargeText(o.large);
    if (!o.view.empty()) lens_.openView(o.view);
    const bool animated = !o.find.empty() || o.route[0] >= 0;
    if (!o.find.empty()) lens_.findName(o.find);
    if (o.route[0] >= 0)
        lens_.setPathTiles(TileCoord{(decltype(TileCoord::x))o.route[0], (decltype(TileCoord::y))o.route[1]},
                           TileCoord{(decltype(TileCoord::x))o.route[2], (decltype(TileCoord::y))o.route[3]});
    if (o.step >= 0) lens_.setStep(o.step);
    if (o.mouse[0] >= 0) lens_.setMouse(CPoint(o.mouse[0], o.mouse[1]));
    else if (animated) lens_.setStep(1 << 30);         // a shot shows the finished lookup / race
    refreshAll();
    ShowWindow(SW_SHOWNOACTIVATE);
    refreshDarkMenus();
    if (o.zoom > 0) {                                  // after ShowWindow: OnSize re-fits the island
        world_.map.setZoom(o.zoom);
        if (o.select >= 0) world_.map.centerOn(o.select);
    }
    RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN | RDW_FRAME);
    CRect wr;
    GetWindowRect(&wr);
    CClientDC screen(this);
    CDC mem;
    mem.CreateCompatibleDC(&screen);
    CBitmap bmp;
    bmp.CreateCompatibleBitmap(&screen, wr.Width(), wr.Height());
    CBitmap* old = mem.SelectObject(&bmp);
    ::PrintWindow(m_hWnd, mem.GetSafeHdc(), 2 /* PW_RENDERFULLCONTENT */);
    mem.SelectObject(old);
    CImage img;
    img.Attach((HBITMAP)bmp.Detach());
    const bool saved = SUCCEEDED(img.Save(o.path.c_str(), Gdiplus::ImageFormatPNG));
    return saved;
}

