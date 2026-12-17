// LensPane.h - the right half, "The DSA Lens" (FINISH_PLAN.md 3.1/3.3/3.4):
//   header: Back/Forward CMFCButtons (two hand-written Stacks of NavEntry) + breadcrumb,
//   tabs: CTabCtrl (custom-painted, dimmed when a view does not apply to the selection),
//   diagram: the current LensView drawn with GDI+ via LensDraw (shared hit-test, hover, tooltip),
//   pseudocode strip (current line highlighted from the trace step; C toggles it),
//   step controls: |< < Play > >| CMFCButtons + speed, an animation timer replaying the trace,
//   facts strip: the algorithm, its big-O and live counters.
// The Lens never mutates the sim: views read const accessors. Clicking a person in a diagram tells
// the frame (WM_APP_SELECT, source 2) so the map follows.
// Complexity: navigation O(1) (Stack push/pop); drawing O(nodes on screen).
// Who uses it: MainFrame.
#pragma once
#include <afxwin.h>
#include <afxcmn.h>
#include <afxbutton.h>
#include <memory>
#include <string>
#include <vector>
#include "SimHost.h"
#include "core/dsa/Stack.h"
#include "lens/LensTypes.h"
#include "lens/LensDraw.h"
#include "lens/LensView.h"
#include "FeedList.h"

class CLensTabs : public CTabCtrl {
public:
    bool dim[(int)View::COUNT] = {};
    CFont infoFont_;                 // 7.5 pt: the per-tab info subtext
protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC*) { return TRUE; }
    DECLARE_MESSAGE_MAP()
};

enum : UINT { IDC_LDIG0 = 34030, IDC_LDIG1, IDC_LDIG2, IDC_LDIG3, IDC_LDIG4, IDC_LDIG5, IDC_LDIG6, IDC_LDIG7 };

class CLensPane : public CWnd {
    SimHost* host_ = nullptr;
    CLensTabs tabs_;
    CMFCButton digest_[8];         // today's per-class counts; click filters the story log
    int digestFilter_ = -1;
    COLORREF digestInk_[8] = {CLR_INVALID, CLR_INVALID, CLR_INVALID, CLR_INVALID,
                              CLR_INVALID, CLR_INVALID, CLR_INVALID, CLR_INVALID};   // last colour set
    tge::Tick digestDay_ = 0;
    CFont font_;
    CMFCButton back_, fwd_, first_, prev_, play_, next_, last_, speed_;
    CMFCButton smaller_, larger_;               // A- / A+ in the header: text size
    CEdit find_;                                // Find-person box (Hash view), cue "Find a person…"
    CFont findFont_;
    CFont tabFont_;              // Segoe UI 9.5: readable tabs, two rows when 14 labels do not fit one
    CFont digFont_;              // 8.5 pt: digest chips fit 3-digit cumulative totals
    int feedH_ = 176;            // height of the story log; a short window gives some of it to the diagram
    int tabsHeight_ = 60;        // measured tab strip height (one or two rows), set in layout()
    int tabWidth_ = 0;           // width the tab items were inserted at (multiline wraps on insert)
    tge::Stack<NavEntry> backStack_, fwdStack_;
    NavEntry cur_;
    std::unique_ptr<LensView> views_[(int)View::COUNT];
    std::vector<std::wstring> code_[(int)View::COUNT];
    int step_ = 0;
    bool playing_ = false;
    int speedIdx_ = 1;                          // 0.5x, 1x, 2x
    double stepCarry_ = 0;
    ULONGLONG lastMs_ = 0;
    bool showCode_ = false;        // pseudocode collapsed by default (C toggles; auto-on while playing)
    bool codeLoaded_ = false;
    float zoom_ = 1.0f;            // text size: 1.0, or 1.25 for large text
    std::vector<HitTarget> hits_;
    int hovered_ = -1;
    CPoint mouse_{-1, -1};
    tge::Tick builtTick_ = -1;
    NavEntry builtNav_{View::COUNT, -2, -2};
    CRect diagram_, codeRect_, footer_, facts_;
    int paints_ = 0;               // OnPaint counter (--uitest repaint-loop probe)

    LensContext context() const;
    LensView& view() { return *views_[(int)cur_.view]; }
    void rebuild(bool force);
    void layout();
    void navigate(const NavEntry& e, bool tellFrame);
    void syncControls();
    void loadCode();
    tge::EventId defaultEvent(tge::HumanId person) const;
    void setPlaying(bool on);
    void stepBy(int delta);
    void styleButton(CMFCButton& b);

public:
    BOOL create(CWnd* parent, SimHost* host);
    void showPerson(tge::HumanId id);                 // map click: Person view
    void showEvent(tge::HumanId id, tge::EventId ev); // feed click: Events at that node
    void home();                                      // Esc / new world
    void openTab(View v);
    bool openView(const std::wstring& name);          // --view (case-insensitive tab name)
    void setStep(int k);                              // --step
    void setMouse(CPoint p) { mouse_ = p; Invalidate(FALSE); }   // --mouse (shots of hover states)
    void setLargeText(bool large);                    // A- / A+, the - and + keys, --large
    bool largeText() const { return zoom_ > 1.0f; }
    void goBack();
    void goForward();
    void resetForNewWorld();                          // new / loaded world: old ids and filters mean nothing
    bool handleKey(UINT vk, bool lensFocus);          // keyboard map; true if used
    bool editing() const;                             // the Find box has the keyboard
    void doFind();                                    // Enter in the Find box: NameIndex lookup
    void findName(const std::wstring& s) { openTab(View::Hash); layout(); find_.SetWindowText(s.c_str()); doFind(); }
    void focusFind();                                 // F: open Hash and put the caret in the box
    void setPathTiles(tge::TileCoord a, tge::TileCoord b);   // P + two map clicks
    tge::HumanId hashFound() const;
    void render(CDC& dc, const CRect& rc);
    // --uitest probes (read-only): animation state and a paint counter for repaint-loop detection
    bool playing() const { return playing_; }
    int step() const { return step_; }
    View currentView() const { return cur_.view; }
    NavEntry current() const { return cur_; }
    int paintCount() const { return paints_; }
    void resetPaintCount() { paints_ = 0; }
    CFeedList feed_;                 // the story log lives here now (right pane, bottom)
    void refreshFeed();              // feed count + today's per-class digest chips

protected:
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC*) { return TRUE; }
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnTimer(UINT_PTR id);
    afx_msg void OnMouseMove(UINT flags, CPoint pt);
    afx_msg void OnLButtonDown(UINT flags, CPoint pt);
    afx_msg BOOL OnSetCursor(CWnd* wnd, UINT hit, UINT msg);
    afx_msg void OnXButtonDown(UINT flags, UINT button, CPoint pt);
    afx_msg void OnTabChange(NMHDR* nm, LRESULT* res);
    afx_msg LRESULT OnAppSelect(WPARAM w, LPARAM l);   // feed click -> frame selects + opens Events

    afx_msg void OnBack() { goBack(); }
    afx_msg void OnForward() { goForward(); }
    afx_msg void OnFirst() { setPlaying(false); setStep(0); }
    afx_msg void OnPrev() { setPlaying(false); stepBy(-1); }
    afx_msg void OnPlay();
    afx_msg void OnNext() { setPlaying(false); stepBy(1); }
    afx_msg void OnLast() { setPlaying(false); setStep(1 << 30); }
    afx_msg void OnSpeed();
    afx_msg void OnSmaller() { setLargeText(false); }
    afx_msg void OnLarger() { setLargeText(true); }
    afx_msg void OnDigest(UINT id);
    DECLARE_MESSAGE_MAP()
};
