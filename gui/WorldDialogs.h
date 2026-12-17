// WorldDialogs.h - two small MFC dialogs: "New world" (pick or roll a seed) and "Quick guide" (F1).
// The seed is only chosen here; the world itself is still built by SimHost from that seed alone,
// so the same number always gives the same world.
// Complexity: O(1). Who uses it: MainFrame (File > New world, Help > Quick guide).
#pragma once
#include <afxwin.h>
#include <cstdint>

class CNewWorldDlg : public CDialog {
public:
    uint64_t seed;                 // in: the current world's seed; out: the chosen one
    CNewWorldDlg(uint64_t current, CWnd* parent);
protected:
    BOOL OnInitDialog() override;
    void OnOK() override;
    afx_msg void OnRandom();
    DECLARE_MESSAGE_MAP()
};

class CGuideDlg : public CDialog {
public:
    explicit CGuideDlg(CWnd* parent);
protected:
    BOOL OnInitDialog() override;
};
