// App.cpp - CWinApp: GDI+ startup/shutdown, command line, the main frame.
// Usage: TheGodExperiment.exe [--seed S] [--days N]   (--days runs the world N days before showing it)
//        TheGodExperiment.exe --shot out.png [--size 1280x720] [--seed S] [--days N] [--select ID]
//                             [--event E] [--find NAME] [--route sx,sy,gx,gy] [--view NAME] [--step K] [--mouse X,Y] [--fire X,Y,DAY] [--large]
//                             (renders one PNG and exits; section 3.5)
// Who uses it: Windows (entry point via MFC's wWinMain).
#include <afxwin.h>
#include <afxcontrolbars.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <cstdlib>
#include <cwchar>
#include "Assets.h"
#include "MainFrame.h"

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

class CGodApp : public CWinApp {
    ULONG_PTR gdiplusToken_ = 0;
public:
    BOOL InitInstance() override;
    int ExitInstance() override;
};

CGodApp theApp;

namespace {
ShotOptions parseArgs(uint64_t& seed) {
    ShotOptions o;
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; i < argc; ++i) {
        const std::wstring a = argv[i];
        const bool more = i + 1 < argc;
        if (a == L"--shot" && more) { o.enabled = true; o.path = argv[++i]; }
        else if (a == L"--size" && more) { swscanf_s(argv[++i], L"%dx%d", &o.width, &o.height); }
        else if (a == L"--seed" && more) { seed = _wcstoui64(argv[++i], nullptr, 10); }
        else if (a == L"--days" && more) { o.days = _wtoi(argv[++i]); }
        else if (a == L"--select" && more) { o.select = _wtoi(argv[++i]); }
        else if (a == L"--event" && more) { o.event = _wtoi(argv[++i]); }
        else if (a == L"--find" && more) { o.find = argv[++i]; }
        else if (a == L"--route" && more) { swscanf_s(argv[++i], L"%d,%d,%d,%d", &o.route[0], &o.route[1], &o.route[2], &o.route[3]); }
        else if (a == L"--view" && more) { o.view = argv[++i]; }
        else if (a == L"--step" && more) { o.step = _wtoi(argv[++i]); }
        else if (a == L"--mouse" && more) { swscanf_s(argv[++i], L"%d,%d", &o.mouse[0], &o.mouse[1]); }
        else if (a == L"--zoom" && more) { o.zoom = _wtoi(argv[++i]); }
        else if (a == L"--large") { o.large = true; }
        else if (a == L"--fire" && more) { swscanf_s(argv[++i], L"%d,%d,%d", &o.fire[0], &o.fire[1], &o.fire[2]); }
        else if (a == L"--uitest") { o.uitest = true; }
        else if (a == L"--legacy") { o.legacy = true; }
    }
    LocalFree(argv);
    o.seed = seed;
    return o;
}
} // namespace

BOOL CGodApp::InitInstance() {
    CWinApp::InitInstance();
    Gdiplus::GdiplusStartupInput in;
    Gdiplus::GdiplusStartup(&gdiplusToken_, &in, nullptr);

    uint64_t seed = 55;                                // the demo seed (data/scenarios/demo.json)
    const ShotOptions shot = parseArgs(seed);
    darkMenusAppMode();                                // before Create: the menu theme is picked at creation

    CMainFrame* frame = new CMainFrame();              // MFC deletes the frame in PostNcDestroy
    const CRect start(0, 0, shot.enabled ? shot.width : 1280, shot.enabled ? shot.height : 720);
    if (!frame->Create(nullptr, L"The God Experiment", WS_OVERLAPPEDWINDOW, start)) return FALSE;
    m_pMainWnd = frame;

    if (shot.enabled) {
        const bool ok = frame->takeShot(shot);
        frame->DestroyWindow();
        m_pMainWnd = nullptr;
        if (!ok) { std::fwprintf(stderr, L"shot failed\n"); }
        return FALSE;                                  // exit without a message loop
    }
    frame->setLegacy(shot.legacy);                     // --legacy used to work for --shot only
    if (!frame->initWorld(seed)) {
        AfxMessageBox(widen("The world could not start: " + frame->lastError()).c_str(), MB_ICONERROR);
        return FALSE;
    }
    if (shot.days > 0) frame->prerun(shot.days);       // Demo.bat starts on day 165 (FINISH_PLAN.md 10)
    frame->ShowWindow(SW_SHOWMAXIMIZED);
    frame->refreshDarkMenus();
    frame->UpdateWindow();
    if (shot.uitest) frame->runUiTest();               // ends with PostQuitMessage
    return TRUE;
}

int CGodApp::ExitInstance() {
    assets::shutdown();                            // GDI+ objects must die before GdiplusShutdown
    if (gdiplusToken_) Gdiplus::GdiplusShutdown(gdiplusToken_);
    return CWinApp::ExitInstance();
}
