// MainFrame.h - the main window: CFrameWnd (no Doc/View) with an MFC menu (CMenu), a status bar
//          (CStatusBar: day, alive, stateHash, FPS) and two child panes split at EXACTLY clientWidth/2.
// The clock: SetTimer every 30 ms; while running, 1x/5x/20x = 2/10/40 days per real second.
// Keys: Space run/pause, Right arrow = step (paused), Esc = clear selection.
// --shot: render the whole window into a PNG and quit (FINISH_PLAN.md section 3.5).
// Who uses it: App.
#pragma once
#include <afxwin.h>
#include <afxext.h>
#include <memory>
#include <string>
#include <vector>
#include "SimHost.h"
#include "WorldPane.h"
#include "lens/LensPane.h"

struct ShotOptions {
    bool enabled = false;
    std::wstring path;
    int width = 1280, height = 720;
    uint64_t seed = 55;
    int days = 0;
    tge::HumanId select = -1;
    tge::EventId event = -1;      // --event: select its first actor and open the Lens on it
    std::wstring view;
    int step = -1;
    std::wstring find;            // --find NAME: type it into the Find box (Hash view)
    int route[4] = {-1, -1, -1, -1};   // --route sx,sy,gx,gy: the Path view tiles
    int mouse[2] = {-1, -1};           // --mouse x,y: Lens-pane client point for hover shots (charts)
    int zoom = 0;                      // --zoom px: map tile size for the shot (8/16/24/32/48)
    bool large = false;                // --large: large text on the right side
    int fire[3] = {-1, -1, 0};         // --fire x,y,day: God Mode StartFire on that tile on that day (shots)
    bool uitest = false;               // --uitest: drive the real message paths and log PASS/FAIL
    bool legacy = false;               // --legacy: the pinned 64x64 demo world (politics off)
};

void darkMenusAppMode();         // uxtheme ForceDark before the first window exists (App calls it)

// The five pure-algorithm demos removed from the curated tab strip (Phase 14), kept in View>Algorithms.
enum : UINT { ID_VIEW_WEALTH = 32901, ID_VIEW_HEAPS, ID_VIEW_PATH, ID_VIEW_GRID, ID_VIEW_SORTING,
              ID_FILE_RESTART, ID_HELP_GUIDE, ID_MAP_ZOOMIN, ID_MAP_ZOOMOUT, ID_MAP_FIT };

struct TopMenuItem { std::wstring text; };   // owner-drawn menu-bar label (dark band)

// Owner-drawn dark status bar: CStatusBar routes WM_DRAWITEM to this virtual (barstat.cpp).
class CDarkStatusBar : public CStatusBar {
public:
    CFont font_, mono_;            // Segoe UI for counts, Cascadia Mono for the hash
protected:
    void DrawItem(LPDRAWITEMSTRUCT dis) override;
};

class CMainFrame : public CFrameWnd {
    SimHost host_;
    CWorldPane world_;
    CLensPane lens_;
    CDarkStatusBar status_;
    CMenu menu_;
    std::vector<std::unique_ptr<TopMenuItem>> topItems_;
    bool running_ = false;
    int speed_ = 1;
    double carry_ = 0;
    ULONGLONG lastMs_ = 0;
    ULONGLONG lensMs_ = 0;        // when the right side was last refreshed while running
    int frames_ = 0;
    ULONGLONG fpsFrom_ = 0;
    int fps_ = 0;
    tge::HumanId selected_ = -1;
    int pathPick_ = 0;            // P mode: 0 off, 1 waiting for the start tile, 2 for the goal
    int godPick_ = 0;             // God Mode tile pick: 0 off, 1 start a fire, 2 add food
    std::wstring hint_;           // status-bar pane 2 text while picking / after a God Mode command (else the hash)
    void setHint(const wchar_t* s) { hint_ = s; updateStatusBar(); }
    tge::TileCoord pickA_{-1, -1};
    void startPathPick();
    bool ready_ = false;
    bool startLegacy_ = false;         // what the command line asked for: New world goes back to it
    bool uiTest_ = false;              // --uitest: no dialog may wait for a person
    bool familyOn_ = false;            // the Family tab is open: the map rings the relatives
    bool legacy_ = false;              // --legacy / --shot --legacy: pinned 64x64 demo world

    void buildMenu();
    void setClock(bool running, int speed);
    void stepDays(int n);
    void refreshAll();
    void updateStatusBar();
    void select(tge::HumanId id, int source);
    std::wstring dataDir() const;
    void worldReplaced();              // after New / Restart / Load: drop everything that pointed at the old world

public:
    bool initWorld(uint64_t seed);
    void setLegacy(bool on) { legacy_ = startLegacy_ = on; }
    bool takeShot(const ShotOptions& o);
    bool runUiTest();                // --uitest: drive the real message paths, log PASS/FAIL per stage
    void refreshDarkMenus();       // re-apply after ShowWindow: the theme flush needs a visible window
    void prerun(int days) { stepDays(days); refreshAll(); }   // --days N without --shot: start the demo later
    const std::string& lastError() const { return host_.lastError(); }

protected:
    afx_msg int OnCreate(LPCREATESTRUCT cs);
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnTimer(UINT_PTR id);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* mmi);
    afx_msg void OnNcPaint();
    afx_msg void OnMeasureItem(int id, LPMEASUREITEMSTRUCT mis);
    afx_msg void OnDrawItem(int id, LPDRAWITEMSTRUCT dis);
    afx_msg void OnAlgoView(UINT id);
    afx_msg BOOL OnEraseBkgnd(CDC*) { return TRUE; }
    afx_msg LRESULT OnAppSelect(WPARAM w, LPARAM l);
    afx_msg LRESULT OnAppTile(WPARAM w, LPARAM l);
    afx_msg void OnRun();
    afx_msg void OnPause();
    afx_msg void OnStep();
    afx_msg void OnSpeed1();
    afx_msg void OnSpeed5();
    afx_msg void OnSpeed20();
    afx_msg void OnFileNew();
    afx_msg void OnFileRestart();
    afx_msg void OnGuide();
    afx_msg void OnMapZoomIn() { world_.map.zoomBy(1); }
    afx_msg void OnMapZoomOut() { world_.map.zoomBy(-1); }
    afx_msg void OnMapFit() { world_.map.fitIsland(); }
    afx_msg void OnUpdateRun(CCmdUI* ui) { ui->SetRadio(running_); }
    afx_msg void OnUpdatePause(CCmdUI* ui) { ui->SetRadio(!running_); }
    afx_msg void OnUpdateStep(CCmdUI* ui) { ui->Enable(!running_); }
    afx_msg void OnUpdateSpeed(CCmdUI* ui);
    afx_msg void OnFileSave();
    afx_msg void OnFileOpen();
    afx_msg void OnGodFire();
    afx_msg void OnGodFood();
    afx_msg void OnGodEdit();
    afx_msg void OnUpdateGodEdit(CCmdUI* ui);
    afx_msg void OnAbout();
    BOOL PreTranslateMessage(MSG* msg) override;
    DECLARE_MESSAGE_MAP()
};
