// FeedList.h - the narrator feed: an MFC CListCtrl (report view, virtual data, custom-drawn rows).
// Rows: a coloured dot (green share/rescue, red theft/death/hoarding, blue hunger) + "Day N · sentence",
//        newest first. Virtual (LVS_OWNERDATA): the control asks for row i, we read SimHost::feed, so
//        thousands of lines cost nothing. Click a row -> WM_APP_SELECT(actor, source 1) to the parent;
//        the parent selects the actor and opens the Events view at that event (feedEvent()).
// Who uses it: WorldPane.
#pragma once
#include <afxcmn.h>
#include "SimHost.h"

class CFeedList : public CListCtrl {
    SimHost* host_ = nullptr;
    CFont font_;
    CFont monoFont_;               // Cascadia Mono for the "Day N" prefix (Consolas fallback)
    size_t shown_ = 0;
    tge::EventId lastClicked_ = -1;
    int filter_ = -1;                       // EventType class filter (-1 = all); digest chips set it
    std::vector<size_t> filtered_;          // indices into host feed, newest first, matching filter
    const FeedItem* itemAt(int row) const;
public:
    void attach(SimHost* host);
    void setTextSize(float zoom);           // row height follows the font
    void setFilter(int type) { filter_ = type; shown_ = (size_t)-1; refresh(); }
    int filter() const { return filter_; }
    void refresh();                         // call after the feed grew (keeps it cheap: count only)
    void resetAll() { shown_ = (size_t)-1; refresh(); }
    tge::EventId lastClickedEvent() const { return lastClicked_; }
protected:
    afx_msg void OnCustomDraw(NMHDR* nm, LRESULT* result);
    afx_msg void OnGetDispInfo(NMHDR* nm, LRESULT* result);
    afx_msg void OnInfoTip(NMHDR* nm, LRESULT* result);    // hover: the whole sentence, rows cut it off
    afx_msg void OnClick(NMHDR* nm, LRESULT* result);
    afx_msg void OnSize(UINT type, int cx, int cy);
    DECLARE_MESSAGE_MAP()
};
