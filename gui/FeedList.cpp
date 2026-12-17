// FeedList.cpp - see FeedList.h.
#include "FeedList.h"
#include "MapView.h"   // WM_APP_SELECT
#include "Theme.h"
#include <objidl.h>
#include <gdiplus.h>
#include <uxtheme.h>
#pragma comment(lib, "uxtheme.lib")

BEGIN_MESSAGE_MAP(CFeedList, CListCtrl)
    ON_NOTIFY_REFLECT(NM_CUSTOMDRAW, &CFeedList::OnCustomDraw)
    ON_NOTIFY_REFLECT(LVN_GETDISPINFO, &CFeedList::OnGetDispInfo)
    ON_NOTIFY_REFLECT(LVN_GETINFOTIP, &CFeedList::OnInfoTip)
    ON_NOTIFY_REFLECT(NM_CLICK, &CFeedList::OnClick)
    ON_WM_SIZE()
END_MESSAGE_MAP()

void CFeedList::attach(SimHost* host) {
    host_ = host;
    setTextSize(1.0f);
    SetBkColor(theme::lBgRef);          // the feed lives in the light Lens pane now
    SetTextBkColor(theme::lBgRef);
    SetTextColor(theme::lTextRef);
    SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_INFOTIP);
    InsertColumn(0, L"Narrator", LVCFMT_LEFT, 600);
    SetWindowTheme(GetSafeHwnd(), L"Explorer", nullptr);   // light scroll bar: the log sits in the light pane
}

void CFeedList::setTextSize(float zoom) {
    font_.DeleteObject();
    monoFont_.DeleteObject();
    font_.CreatePointFont((int)(105 * zoom), L"Segoe UI");
    Gdiplus::FontFamily cascadia(L"Cascadia Mono");
    monoFont_.CreatePointFont((int)(95 * zoom), cascadia.IsAvailable() ? L"Cascadia Mono" : L"Consolas");
    SetFont(&font_);
}

const FeedItem* CFeedList::itemAt(int row) const {
    if (!host_ || row < 0 || (size_t)row >= filtered_.size()) return nullptr;
    return &host_->feed[filtered_[(size_t)row]];
}

void CFeedList::refresh() {
    if (!host_ || shown_ == host_->feed.size()) return;
    shown_ = host_->feed.size();
    SetItemState(-1, 0, LVIS_SELECTED);                           // rows move down: the old highlight would be wrong
    filtered_.clear();
    for (size_t i = host_->feed.size(); i-- > 0;)                 // newest first
        if (filter_ < 0 || host_->feed[i].type == filter_) filtered_.push_back(i);
    SetItemCountEx((int)filtered_.size(), LVSICF_NOSCROLL | LVSICF_NOINVALIDATEALL);
    Invalidate(FALSE);
}

void CFeedList::OnGetDispInfo(NMHDR* nm, LRESULT* result) {
    NMLVDISPINFO* di = reinterpret_cast<NMLVDISPINFO*>(nm);
    const FeedItem* it = itemAt(di->item.iItem);
    if (it && (di->item.mask & LVIF_TEXT)) lstrcpyn(di->item.pszText, it->text.c_str(), di->item.cchTextMax);
    *result = 0;
}

void CFeedList::OnCustomDraw(NMHDR* nm, LRESULT* result) {
    NMLVCUSTOMDRAW* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(nm);
    switch (cd->nmcd.dwDrawStage) {
        case CDDS_PREPAINT:
            *result = CDRF_NOTIFYITEMDRAW;
            return;
        case CDDS_ITEMPREPAINT: {
            const int row = (int)cd->nmcd.dwItemSpec;
            const FeedItem* it = itemAt(row);
            CDC* dc = CDC::FromHandle(cd->nmcd.hdc);
            CRect rc;
            GetItemRect(row, &rc, LVIR_BOUNDS);
            // uItemState reports CDIS_SELECTED for every row under LVS_SHOWSELALWAYS: ask the list instead
            const bool sel = GetItemState(row, LVIS_SELECTED) != 0;
            dc->FillSolidRect(&rc, sel ? RGB(0xC6, 0xE2, 0xF7)
                                       : (row % 2 ? RGB(0xF1, 0xF5, 0xF9) : theme::lBgRef));  // zebra rows
            if (it) {
                const COLORREF dot = it->tone == 1 ? RGB(46, 125, 80) : (it->tone == 2 ? RGB(180, 60, 50) : RGB(74, 144, 200));
                CBrush b(dot);
                CPen p(PS_SOLID, 1, dot);
                CBrush* ob = dc->SelectObject(&b);
                CPen* op = dc->SelectObject(&p);
                const int cy = (rc.top + rc.bottom) / 2;
                dc->Ellipse(rc.left + 10, cy - 3, rc.left + 17, cy + 4);
                dc->SelectObject(ob);
                dc->SelectObject(op);
                dc->SetBkMode(TRANSPARENT);
                CRect tr = rc;
                tr.left += 30;
                tr.right -= 10;
                // "Day N" in mono dim, the sentence in Segoe UI: the eye lands on the story first
                const size_t sep = it->text.find(L" \x00B7 ");
                if (sep != std::wstring::npos) {
                    CFont* of = dc->SelectObject(&monoFont_);
                    dc->SetTextColor(RGB(0x6B, 0x7C, 0x8F));
                    const std::wstring day = it->text.substr(0, sep);
                    CRect dr = tr;
                    dc->DrawText(day.c_str(), (int)day.size(), &dr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_CALCRECT);
                    dc->DrawText(day.c_str(), (int)day.size(), &tr, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
                    tr.left += dr.Width() + 8;
                    dc->SelectObject(of);
                }
                CFont* of = dc->SelectObject(&font_);
                dc->SetTextColor(it->tone == 0 ? RGB(0x6B, 0x7C, 0x8F) : theme::lTextRef);
                const std::wstring rest = sep != std::wstring::npos ? it->text.substr(sep + 3) : it->text;
                dc->DrawText(rest.c_str(), (int)rest.size(), &tr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
                dc->SelectObject(of);
            }
            *result = CDRF_SKIPDEFAULT;
            return;
        }
    }
    *result = CDRF_DODEFAULT;
}

void CFeedList::OnInfoTip(NMHDR* nm, LRESULT* result) {
    NMLVGETINFOTIP* tip = reinterpret_cast<NMLVGETINFOTIP*>(nm);
    if (const FeedItem* it = itemAt(tip->iItem)) lstrcpyn(tip->pszText, it->text.c_str(), tip->cchTextMax);
    *result = 0;
}

void CFeedList::OnClick(NMHDR* nm, LRESULT* result) {
    const NMITEMACTIVATE* ia = reinterpret_cast<NMITEMACTIVATE*>(nm);
    const FeedItem* it = itemAt(ia->iItem);
    if (it) {
        lastClicked_ = it->event;
        GetParent()->SendMessage(WM_APP_SELECT, (WPARAM)it->actor, 1);
    }
    *result = 0;
}

void CFeedList::OnSize(UINT type, int cx, int cy) {
    CListCtrl::OnSize(type, cx, cy);
    if (GetSafeHwnd() && GetHeaderCtrl()) SetColumnWidth(0, cx > 40 ? cx - 4 : 40);
}
