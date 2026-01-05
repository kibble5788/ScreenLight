// ScreenLight.cpp : 扩展显示器亮度调节程序
//

#include "framework.h"
#include "ScreenLight.h"
#include <commctrl.h>
#include <highlevelmonitorconfigurationapi.h>
#include <physicalmonitorenumerationapi.h>
#include <shellapi.h>
#include <vector>

#pragma comment(lib, "Dxva2.lib")
#pragma comment(lib, "Comctl32.lib")

#define MAX_LOADSTRING 100
#define WM_TRAYICON (WM_USER + 1)
#define ID_TRAY_SHOW 2001
#define ID_TRAY_EXIT 2002

// 显示器信息结构
struct MonitorInfo {
    HANDLE hPhysicalMonitor;
    WCHAR szDescription[128];
    DWORD dwMinBrightness;
    DWORD dwMaxBrightness;
    DWORD dwCurrentBrightness;
    BOOL bSupportsBrightness;
};

// 全局变量
HINSTANCE hInst;
WCHAR szTitle[MAX_LOADSTRING];
WCHAR szWindowClass[MAX_LOADSTRING];
std::vector<MonitorInfo> g_Monitors;
int g_nCurrentMonitor = -1;
HWND g_hSlider = NULL;
HWND g_hLabel = NULL;
HWND g_hCombo = NULL;
HWND g_hMonLabel = NULL;
HWND g_hBrightLabel = NULL;
HBRUSH g_hWhiteBrush = NULL;
HWND g_hMainWnd = NULL;
NOTIFYICONDATA g_nid = { 0 };
HICON g_hAppIcon = NULL;
HICON g_hAppIconSm = NULL;

// 函数前向声明
ATOM MyRegisterClass(HINSTANCE hInstance);
BOOL InitInstance(HINSTANCE, int);
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
BOOL InitMonitors();
void CleanupMonitors();
void UpdateBrightnessLabel(HWND hWnd, int value);
void CreateControls(HWND hWnd);
void AddTrayIcon(HWND hWnd);
void RemoveTrayIcon();
void ShowTrayMenu(HWND hWnd);
void MinimizeToTray(HWND hWnd);
void RestoreFromTray(HWND hWnd);
void LoadAppIcons();

// 显示器枚举回调
BOOL CALLBACK MonitorEnumProc(HMONITOR hMonitor, HDC hdcMonitor, LPRECT lprcMonitor, LPARAM dwData)
{
    MONITORINFOEX mi;
    ZeroMemory(&mi, sizeof(mi));
    mi.cbSize = sizeof(mi);
    GetMonitorInfo(hMonitor, &mi);

    // 检查是否只枚举非主显示器（通过 dwData 参数控制）
    BOOL bSkipPrimary = (BOOL)dwData;
    if (bSkipPrimary && (mi.dwFlags & MONITORINFOF_PRIMARY))
        return TRUE;

    DWORD numMonitors = 0;
    if (!GetNumberOfPhysicalMonitorsFromHMONITOR(hMonitor, &numMonitors) || numMonitors == 0)
        return TRUE;

    PHYSICAL_MONITOR* pMonitors = new PHYSICAL_MONITOR[numMonitors];
    if (GetPhysicalMonitorsFromHMONITOR(hMonitor, numMonitors, pMonitors))
    {
        for (DWORD i = 0; i < numMonitors; i++)
        {
            MonitorInfo info = { 0 };
            info.hPhysicalMonitor = pMonitors[i].hPhysicalMonitor;
            wcscpy_s(info.szDescription, pMonitors[i].szPhysicalMonitorDescription);

            // 尝试获取亮度
            DWORD minVal = 0, curVal = 0, maxVal = 0;
            if (GetMonitorBrightness(info.hPhysicalMonitor, &minVal, &curVal, &maxVal))
            {
                info.dwMinBrightness = minVal;
                info.dwMaxBrightness = maxVal;
                info.dwCurrentBrightness = curVal;
                info.bSupportsBrightness = TRUE;
                g_Monitors.push_back(info);
            }
            else
            {
                DestroyPhysicalMonitor(info.hPhysicalMonitor);
            }
        }
    }
    delete[] pMonitors;
    return TRUE;
}

BOOL InitMonitors()
{
    g_Monitors.clear();
    // 枚举所有显示器（包括主显示器）
    EnumDisplayMonitors(NULL, NULL, MonitorEnumProc, FALSE);
    return !g_Monitors.empty();
}

void CleanupMonitors()
{
    for (auto& mon : g_Monitors)
    {
        if (mon.hPhysicalMonitor)
            DestroyPhysicalMonitor(mon.hPhysicalMonitor);
    }
    g_Monitors.clear();
}

void AddTrayIcon(HWND hWnd)
{
    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize = sizeof(NOTIFYICONDATA);
    g_nid.hWnd = hWnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = g_hAppIconSm;
    wcscpy_s(g_nid.szTip, L"显示器亮度调节");
    Shell_NotifyIcon(NIM_ADD, &g_nid);
}

void RemoveTrayIcon()
{
    Shell_NotifyIcon(NIM_DELETE, &g_nid);
}

void ShowTrayMenu(HWND hWnd)
{
    POINT pt;
    GetCursorPos(&pt);
    
    HMENU hMenu = CreatePopupMenu();
    AppendMenu(hMenu, MF_STRING, ID_TRAY_SHOW, L"显示窗口");
    AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenu(hMenu, MF_STRING, ID_TRAY_EXIT, L"退出");
    
    SetForegroundWindow(hWnd);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hWnd, NULL);
    DestroyMenu(hMenu);
}

void MinimizeToTray(HWND hWnd)
{
    ShowWindow(hWnd, SW_HIDE);
}

void RestoreFromTray(HWND hWnd)
{
    ShowWindow(hWnd, SW_SHOW);
    SetForegroundWindow(hWnd);
}

void LoadAppIcons()
{
    // 从 imageres.dll 加载显示器图标 (索引 -141 是显示器图标)
    // 或者从 shell32.dll 加载 (索引 -16 是显示器图标)
    HMODULE hShell32 = LoadLibrary(L"imageres.dll");
    if (hShell32)
    {
        g_hAppIcon = (HICON)LoadImage(hShell32, MAKEINTRESOURCE(141), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
        g_hAppIconSm = (HICON)LoadImage(hShell32, MAKEINTRESOURCE(141), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
        FreeLibrary(hShell32);
    }
    
    // 如果加载失败，使用默认图标
    if (!g_hAppIcon)
        g_hAppIcon = LoadIcon(NULL, IDI_APPLICATION);
    if (!g_hAppIconSm)
        g_hAppIconSm = LoadIcon(NULL, IDI_APPLICATION);
}

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
                     _In_opt_ HINSTANCE hPrevInstance,
                     _In_ LPWSTR lpCmdLine,
                     _In_ int nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    // 创建白色画刷
    g_hWhiteBrush = CreateSolidBrush(RGB(255, 255, 255));

    // 加载显示器图标
    LoadAppIcons();

    // 初始化通用控件
    INITCOMMONCONTROLSEX icex;
    ZeroMemory(&icex, sizeof(icex));
    icex.dwSize = sizeof(icex);
    icex.dwICC = ICC_BAR_CLASSES;
    InitCommonControlsEx(&icex);

    LoadStringW(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);
    LoadStringW(hInstance, IDC_SCREENLIGHT, szWindowClass, MAX_LOADSTRING);
    MyRegisterClass(hInstance);

    if (!InitInstance(hInstance, nCmdShow))
        return FALSE;

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // 清理资源
    if (g_hWhiteBrush)
        DeleteObject(g_hWhiteBrush);
    if (g_hAppIcon)
        DestroyIcon(g_hAppIcon);
    if (g_hAppIconSm)
        DestroyIcon(g_hAppIconSm);

    return (int)msg.wParam;
}

ATOM MyRegisterClass(HINSTANCE hInstance)
{
    WNDCLASSEXW wcex;
    ZeroMemory(&wcex, sizeof(wcex));
    wcex.cbSize = sizeof(WNDCLASSEX);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.hInstance = hInstance;
    wcex.hIcon = g_hAppIcon;
    wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wcex.lpszClassName = szWindowClass;
    wcex.hIconSm = g_hAppIconSm;
    return RegisterClassExW(&wcex);
}

BOOL InitInstance(HINSTANCE hInstance, int nCmdShow)
{
    hInst = hInstance;

    // 创建固定大小窗口
    DWORD dwStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc = { 0, 0, 420, 150 };
    AdjustWindowRect(&rc, dwStyle, FALSE);

    HWND hWnd = CreateWindowW(szWindowClass, L"显示器亮度调节", dwStyle,
        CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
        nullptr, nullptr, hInstance, nullptr);

    if (!hWnd)
        return FALSE;

    g_hMainWnd = hWnd;
    AddTrayIcon(hWnd);

    ShowWindow(hWnd, nCmdShow);
    UpdateWindow(hWnd);
    return TRUE;
}

void CreateControls(HWND hWnd)
{
    HFONT hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);

    // 显示器选择标签
    g_hMonLabel = CreateWindowW(L"STATIC", L"显示器:", WS_CHILD | WS_VISIBLE,
        20, 20, 60, 20, hWnd, NULL, hInst, NULL);
    SendMessage(g_hMonLabel, WM_SETFONT, (WPARAM)hFont, TRUE);

    // 显示器下拉框
    g_hCombo = CreateWindowW(L"COMBOBOX", NULL,
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        85, 17, 310, 200, hWnd, (HMENU)IDC_MONITOR_COMBO, hInst, NULL);
    SendMessage(g_hCombo, WM_SETFONT, (WPARAM)hFont, TRUE);

    // 亮度标签
    g_hBrightLabel = CreateWindowW(L"STATIC", L"亮度:", WS_CHILD | WS_VISIBLE,
        20, 60, 50, 20, hWnd, NULL, hInst, NULL);
    SendMessage(g_hBrightLabel, WM_SETFONT, (WPARAM)hFont, TRUE);

    // 滑动条
    g_hSlider = CreateWindowW(TRACKBAR_CLASSW, NULL,
        WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_AUTOTICKS,
        75, 55, 260, 30, hWnd, (HMENU)IDC_BRIGHTNESS_SLIDER, hInst, NULL);
    SendMessage(g_hSlider, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessage(g_hSlider, TBM_SETTICFREQ, 10, 0);

    // 百分比标签
    g_hLabel = CreateWindowW(L"STATIC", L"0%", WS_CHILD | WS_VISIBLE | SS_CENTER,
        340, 60, 50, 20, hWnd, (HMENU)IDC_BRIGHTNESS_LABEL, hInst, NULL);
    SendMessage(g_hLabel, WM_SETFONT, (WPARAM)hFont, TRUE);

    // 初始化显示器
    if (InitMonitors())
    {
        for (size_t i = 0; i < g_Monitors.size(); i++)
        {
            WCHAR szItem[256];
            swprintf_s(szItem, L"显示器 %zu: %s", i + 1, g_Monitors[i].szDescription);
            SendMessage(g_hCombo, CB_ADDSTRING, 0, (LPARAM)szItem);
        }
        SendMessage(g_hCombo, CB_SETCURSEL, 0, 0);
        g_nCurrentMonitor = 0;

        // 设置初始亮度值
        DWORD brightness = g_Monitors[0].dwCurrentBrightness;
        SendMessage(g_hSlider, TBM_SETPOS, TRUE, brightness);
        UpdateBrightnessLabel(hWnd, brightness);
    }
    else
    {
        SendMessage(g_hCombo, CB_ADDSTRING, 0, (LPARAM)L"未检测到支持DDC/CI的显示器");
        SendMessage(g_hCombo, CB_SETCURSEL, 0, 0);
        EnableWindow(g_hSlider, FALSE);
        EnableWindow(g_hCombo, FALSE);
    }
}

void UpdateBrightnessLabel(HWND hWnd, int value)
{
    WCHAR szText[16];
    swprintf_s(szText, L"%d%%", value);
    SetWindowText(g_hLabel, szText);
    // 强制重绘标签区域
    InvalidateRect(g_hLabel, NULL, TRUE);
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
        CreateControls(hWnd);
        break;

    case WM_CTLCOLORSTATIC:
        {
            HDC hdcStatic = (HDC)wParam;
            SetBkColor(hdcStatic, RGB(255, 255, 255));
            return (LRESULT)g_hWhiteBrush;
        }

    case WM_SYSCOMMAND:
        // 拦截最小化和关闭按钮
        if (wParam == SC_MINIMIZE || wParam == SC_CLOSE)
        {
            MinimizeToTray(hWnd);
            return 0;
        }
        return DefWindowProc(hWnd, message, wParam, lParam);

    case WM_CLOSE:
        // 点击关闭按钮时最小化到托盘
        MinimizeToTray(hWnd);
        return 0;

    case WM_TRAYICON:
        if (lParam == WM_LBUTTONDBLCLK)
        {
            RestoreFromTray(hWnd);
        }
        else if (lParam == WM_RBUTTONUP)
        {
            ShowTrayMenu(hWnd);
        }
        break;

    case WM_COMMAND:
        if (LOWORD(wParam) == ID_TRAY_SHOW)
        {
            RestoreFromTray(hWnd);
        }
        else if (LOWORD(wParam) == ID_TRAY_EXIT)
        {
            RemoveTrayIcon();
            DestroyWindow(hWnd);
        }
        else if (LOWORD(wParam) == IDC_MONITOR_COMBO && HIWORD(wParam) == CBN_SELCHANGE)
        {
            int sel = (int)SendMessage(g_hCombo, CB_GETCURSEL, 0, 0);
            if (sel >= 0 && sel < (int)g_Monitors.size())
            {
                g_nCurrentMonitor = sel;
                DWORD brightness = g_Monitors[sel].dwCurrentBrightness;
                SendMessage(g_hSlider, TBM_SETPOS, TRUE, brightness);
                UpdateBrightnessLabel(hWnd, brightness);
            }
        }
        break;

    case WM_HSCROLL:
        if ((HWND)lParam == g_hSlider && g_nCurrentMonitor >= 0)
        {
            int pos = (int)SendMessage(g_hSlider, TBM_GETPOS, 0, 0);
            UpdateBrightnessLabel(hWnd, pos);

            // 设置显示器亮度
            MonitorInfo& mon = g_Monitors[g_nCurrentMonitor];
            DWORD newBrightness = mon.dwMinBrightness + 
                (pos * (mon.dwMaxBrightness - mon.dwMinBrightness) / 100);
            SetMonitorBrightness(mon.hPhysicalMonitor, newBrightness);
            mon.dwCurrentBrightness = pos;
        }
        break;

    case WM_DESTROY:
        CleanupMonitors();
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}
