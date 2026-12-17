// WorldDialogs.cpp - see WorldDialogs.h.
#include "WorldDialogs.h"
#include "resource.h"
#include <cwchar>
#include <string>

BEGIN_MESSAGE_MAP(CNewWorldDlg, CDialog)
    ON_BN_CLICKED(IDC_NEW_RANDOM, &CNewWorldDlg::OnRandom)
END_MESSAGE_MAP()

CNewWorldDlg::CNewWorldDlg(uint64_t current, CWnd* parent) : CDialog(IDD_NEW_WORLD, parent), seed(current) {}

BOOL CNewWorldDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    ((CEdit*)GetDlgItem(IDC_NEW_SEED))->SetLimitText(9);
    OnRandom();                                        // "New world" should give a new one by default
    return TRUE;
}

void CNewWorldDlg::OnRandom() {
    // The GUI picks a number from the clock; the simulation never reads the clock.
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    const uint32_t mixed = (uint32_t)(t.QuadPart ^ (t.QuadPart >> 17)) * 2654435761U;
    SetDlgItemText(IDC_NEW_SEED, std::to_wstring(mixed % 99999 + 1).c_str());
}

void CNewWorldDlg::OnOK() {
    CString text;
    GetDlgItemText(IDC_NEW_SEED, text);
    text.Trim();
    if (text.IsEmpty() || text.SpanIncluding(L"0123456789") != text) {
        MessageBox(L"Type a whole number, for example 55.", L"New world", MB_ICONINFORMATION);
        GetDlgItem(IDC_NEW_SEED)->SetFocus();
        return;
    }
    seed = _wcstoui64(text, nullptr, 10);
    CDialog::OnOK();
}

CGuideDlg::CGuideDlg(CWnd* parent) : CDialog(IDD_GUIDE, parent) {}

BOOL CGuideDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    SetDlgItemText(IDC_GUIDE_LEFT,
        L"GETTING STARTED\r\n"
        L"1. Press Run (Space). Days start to pass.\r\n"
        L"2. Click a villager on the map. The world pauses and the right side shows who they are "
        L"and why they did what they did.\r\n"
        L"3. Click a line in the story log to see that event, then open Causes to see what led to it.\r\n"
        L"4. Change something: God Mode starts a fire, adds food or edits a person.\r\n\r\n"
        L"ON THE MAP\r\n"
        L"Coloured land: the four kingdoms\r\n"
        L"Gold crown: a king\r\n"
        L"Red X: the front line of a war\r\n"
        L"Red house: the home of a couple\r\n"
        L"Red dot on a villager: stealing\r\n"
        L"Green dot on a villager: sharing\r\n"
        L"Dark tile: burnt by a fire");
    SetDlgItemText(IDC_GUIDE_RIGHT,
        L"WORLD\r\n"
        L"Space\t\tRun or pause\r\n"
        L"Right arrow\tOne day forward\r\n"
        L"Mouse wheel\tZoom the map\r\n"
        L"Drag\t\tMove the map\r\n"
        L"Ctrl+0\t\tBack to the village\r\n"
        L"Esc\t\tCancel or clear selection\r\n\r\n"
        L"RIGHT SIDE\r\n"
        L"1 to 9, 0\t\tOpen a tab\r\n"
        L"F\t\tFind a person by name\r\n"
        L"P\t\tPick two tiles for a path\r\n"
        L"C\t\tShow or hide pseudocode\r\n"
        L"+ / -\t\tLarger or normal text\r\n"
        L"Alt+Left, Right\tBack, forward\r\n\r\n"
        L"FILE\r\n"
        L"Ctrl+N\t\tNew world\r\n"
        L"Ctrl+R\t\tRestart this world\r\n"
        L"Ctrl+S, Ctrl+O\tSave, load");
    return TRUE;
}
