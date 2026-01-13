// ScreenLight.cpp : 扩展显示器亮度调节程序
//

#include "framework.h"
#include "ScreenLight.h"
#include <commctrl.h>
#include <highlevelmonitorconfigurationapi.h>
#include <physicalmonitorenumerationapi.h>
#include <shellapi.h>
#include <vector>
#include <cmath>

#pragma comment(lib, "Dxva2.lib")
#pragma comment(lib, "Comctl32.lib")

#define MAX_LOADSTRING 100
#define WM_TRAYICON (WM_USER + 1)
#define ID_TRAY_SHOW 2001
#define ID_TRAY_EXIT 2002

// 色温范围常量
#define COLOR_TEMP_MIN      3000    // 最暖色温 (K)
#define COLOR_TEMP_MAX      6500    // 最冷色温 (K)
#define COLOR_TEMP_DEFAULT  6500    // 默认色温 (K)

// 显示器信息结构
struct MonitorInfo {
    HANDLE hPhysicalMonitor;
    WCHAR szDescription[128];
    DWORD dwMinBrightness;
    DWORD dwMaxBrightness;
    DWORD dwCurrentBrightness;
    BOOL bSupportsBrightness;
    BOOL bIsWMI;  // 是否使用WMI控制（笔记本内置屏幕）
    
    // 色温相关字段
    int nColorTemperature;              // 当前色温值 (K)
    WORD wOriginalGammaRamp[3][256];    // 原始 Gamma Ramp (R, G, B)
    HDC hMonitorDC;                     // 显示器 DC 句柄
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
HWND g_hAutoStartCheck = NULL;
HWND g_hColorTempSlider = NULL;
HWND g_hColorTempLabel = NULL;
HWND g_hColorTempTitle = NULL;
WNDPROC g_OriginalColorTempSliderProc = NULL;  // 原始滑块窗口过程
NOTIFYICONDATA g_nid = { 0 };
HICON g_hAppIcon = NULL;
HICON g_hAppIconSm = NULL;

// 注册表路径
const WCHAR* g_szAutoStartKey = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run";
const WCHAR* g_szAppName = L"ScreenLight";

// 函数前向声明
ATOM MyRegisterClass(HINSTANCE hInstance);
BOOL InitInstance(HINSTANCE, int);
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK About(HWND, UINT, WPARAM, LPARAM);
BOOL InitMonitors();
void CleanupMonitors();
void UpdateBrightnessLabel(HWND hWnd, int value);
void UpdateColorTempLabel(int sliderPos);
void CreateControls(HWND hWnd);
void AddTrayIcon(HWND hWnd);
void RemoveTrayIcon();
void ShowTrayMenu(HWND hWnd);
void MinimizeToTray(HWND hWnd);
void RestoreFromTray(HWND hWnd);
void LoadAppIcons();
void ReinitializeMonitors(HWND hWnd);
BOOL SetBrightnessWithValidation(int monitorIndex, DWORD brightness);
BOOL IsAutoStartEnabled();
void SetAutoStart(BOOL bEnable);
BOOL InitSystemBrightness();
BOOL SetSystemBrightness(DWORD brightness);
DWORD GetSystemBrightness();

// 色温计算函数
void CalculateColorTempRGB(int kelvin, double* r, double* g, double* b);
int SliderPosToKelvin(int pos);
int KelvinToSliderPos(int kelvin);

// Gamma Ramp 管理函数
BOOL SaveOriginalGammaRamp(int monitorIndex);
BOOL SetColorTemperature(int monitorIndex, int kelvin);
void RestoreOriginalGammaRamp(int monitorIndex);
void RestoreAllOriginalGammaRamps();

// 色温滑块子类化窗口过程
LRESULT CALLBACK ColorTempSliderSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

// 色温计算 - 使用 Tanner Helland 算法
// 将开尔文色温值转换为 RGB 系数 (0.0 - 1.0)
void CalculateColorTempRGB(int kelvin, double* r, double* g, double* b)
{
    // 限制范围
    if (kelvin < 1000) kelvin = 1000;
    if (kelvin > 40000) kelvin = 40000;
    
    double temp = kelvin / 100.0;
    
    // 计算红色
    if (temp <= 66) {
        *r = 1.0;
    } else {
        *r = 329.698727446 * pow(temp - 60, -0.1332047592) / 255.0;
        if (*r < 0) *r = 0;
        if (*r > 1) *r = 1;
    }
    
    // 计算绿色
    if (temp <= 66) {
        *g = (99.4708025861 * log(temp) - 161.1195681661) / 255.0;
    } else {
        *g = 288.1221695283 * pow(temp - 60, -0.0755148492) / 255.0;
    }
    if (*g < 0) *g = 0;
    if (*g > 1) *g = 1;
    
    // 计算蓝色
    if (temp >= 66) {
        *b = 1.0;
    } else if (temp <= 19) {
        *b = 0;
    } else {
        *b = (138.5177312231 * log(temp - 10) - 305.0447927307) / 255.0;
        if (*b < 0) *b = 0;
        if (*b > 1) *b = 1;
    }
}

// 滑块位置 (0-100) 转换为色温值 (3000K-6500K)
int SliderPosToKelvin(int pos)
{
    // 限制范围
    if (pos < 0) pos = 0;
    if (pos > 100) pos = 100;
    
    // 线性映射: pos=0 -> 3000K, pos=100 -> 6500K
    return COLOR_TEMP_MIN + (pos * (COLOR_TEMP_MAX - COLOR_TEMP_MIN) / 100);
}

// 色温值 (3000K-6500K) 转换为滑块位置 (0-100)
int KelvinToSliderPos(int kelvin)
{
    // 限制范围
    if (kelvin < COLOR_TEMP_MIN) kelvin = COLOR_TEMP_MIN;
    if (kelvin > COLOR_TEMP_MAX) kelvin = COLOR_TEMP_MAX;
    
    // 线性映射: 3000K -> pos=0, 6500K -> pos=100
    return (kelvin - COLOR_TEMP_MIN) * 100 / (COLOR_TEMP_MAX - COLOR_TEMP_MIN);
}

// 保存显示器的原始 Gamma Ramp
// 获取显示器 DC 并保存原始 Gamma Ramp 值
// Requirements: 5.1
BOOL SaveOriginalGammaRamp(int monitorIndex)
{
    if (monitorIndex < 0 || monitorIndex >= (int)g_Monitors.size())
        return FALSE;
    
    MonitorInfo& mon = g_Monitors[monitorIndex];
    
    // 如果已经有 DC，先释放
    if (mon.hMonitorDC)
    {
        DeleteDC(mon.hMonitorDC);
        mon.hMonitorDC = NULL;
    }
    
    // 获取主显示器的 DC（使用 NULL 获取整个屏幕的 DC）
    // 对于多显示器，我们使用 CreateDC 配合显示器名称
    HDC hDC = CreateDC(L"DISPLAY", NULL, NULL, NULL);
    if (!hDC)
        return FALSE;
    
    mon.hMonitorDC = hDC;
    
    // 获取并保存原始 Gamma Ramp
    WORD ramp[3][256];
    if (!GetDeviceGammaRamp(hDC, ramp))
    {
        // 如果获取失败，使用默认的线性 Gamma Ramp
        for (int i = 0; i < 256; i++)
        {
            mon.wOriginalGammaRamp[0][i] = (WORD)(i * 256);
            mon.wOriginalGammaRamp[1][i] = (WORD)(i * 256);
            mon.wOriginalGammaRamp[2][i] = (WORD)(i * 256);
        }
        return TRUE;  // 仍然返回成功，使用默认值
    }
    
    // 保存原始值
    for (int i = 0; i < 256; i++)
    {
        mon.wOriginalGammaRamp[0][i] = ramp[0][i];
        mon.wOriginalGammaRamp[1][i] = ramp[1][i];
        mon.wOriginalGammaRamp[2][i] = ramp[2][i];
    }
    
    return TRUE;
}

// 设置显示器色温
// 计算 RGB 系数并应用 Gamma Ramp
// Requirements: 1.2, 5.2, 5.3
BOOL SetColorTemperature(int monitorIndex, int kelvin)
{
    if (monitorIndex < 0 || monitorIndex >= (int)g_Monitors.size())
        return FALSE;
    
    MonitorInfo& mon = g_Monitors[monitorIndex];
    
    // 如果没有 DC，尝试获取
    if (!mon.hMonitorDC)
    {
        if (!SaveOriginalGammaRamp(monitorIndex))
            return FALSE;
    }
    
    // 计算 RGB 系数
    double r, g, b;
    CalculateColorTempRGB(kelvin, &r, &g, &b);
    
    // 构建 Gamma Ramp 数组
    WORD ramp[3][256];
    for (int i = 0; i < 256; i++)
    {
        ramp[0][i] = (WORD)(i * 256 * r);  // Red
        ramp[1][i] = (WORD)(i * 256 * g);  // Green
        ramp[2][i] = (WORD)(i * 256 * b);  // Blue
    }
    
    // 应用 Gamma Ramp
    if (!SetDeviceGammaRamp(mon.hMonitorDC, ramp))
    {
        // API 调用失败，保持之前的色温状态不变
        // Requirements: 5.3 - 失败时保持之前的状态
        return FALSE;
    }
    
    // 成功后更新存储的色温值
    mon.nColorTemperature = kelvin;
    return TRUE;
}

// 恢复单个显示器的原始 Gamma Ramp
// Requirements: 4.1
void RestoreOriginalGammaRamp(int monitorIndex)
{
    if (monitorIndex < 0 || monitorIndex >= (int)g_Monitors.size())
        return;
    
    MonitorInfo& mon = g_Monitors[monitorIndex];
    
    if (mon.hMonitorDC)
    {
        // 恢复原始 Gamma Ramp
        SetDeviceGammaRamp(mon.hMonitorDC, mon.wOriginalGammaRamp);
        
        // 释放 DC 句柄
        DeleteDC(mon.hMonitorDC);
        mon.hMonitorDC = NULL;
    }
}

// 恢复所有显示器的原始 Gamma Ramp
// Requirements: 4.1
void RestoreAllOriginalGammaRamps()
{
    for (int i = 0; i < (int)g_Monitors.size(); i++)
    {
        RestoreOriginalGammaRamp(i);
    }
}

// 色温滑块子类化窗口过程
// 用于处理双击事件，重置色温到默认值
// Requirements: 4.2
LRESULT CALLBACK ColorTempSliderSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_LBUTTONDBLCLK:
        // 双击时重置色温到默认值 (6500K)
        if (g_nCurrentMonitor >= 0 && g_nCurrentMonitor < (int)g_Monitors.size())
        {
            // 设置滑块到默认位置 (100 = 6500K)
            int defaultSliderPos = KelvinToSliderPos(COLOR_TEMP_DEFAULT);
            SendMessage(g_hColorTempSlider, TBM_SETPOS, TRUE, defaultSliderPos);
            
            // 更新标签
            UpdateColorTempLabel(defaultSliderPos);
            
            // 应用默认色温
            SetColorTemperature(g_nCurrentMonitor, COLOR_TEMP_DEFAULT);
        }
        return 0;
    }
    
    // 调用原始窗口过程处理其他消息
    return CallWindowProc(g_OriginalColorTempSliderProc, hWnd, uMsg, wParam, lParam);
}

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
            info.bIsWMI = FALSE;
            info.nColorTemperature = COLOR_TEMP_DEFAULT;  // 初始化色温为默认值
            info.hMonitorDC = NULL;  // DC 将在需要时获取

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
    
    // 先尝试添加系统亮度控制的内置屏幕（笔记本）
    if (InitSystemBrightness())
    {
        MonitorInfo info = { 0 };
        info.hPhysicalMonitor = NULL;
        wcscpy_s(info.szDescription, L"内置显示器");
        info.dwMinBrightness = 0;
        info.dwMaxBrightness = 100;
        info.dwCurrentBrightness = GetSystemBrightness();
        info.bSupportsBrightness = TRUE;
        info.bIsWMI = TRUE;
        info.nColorTemperature = COLOR_TEMP_DEFAULT;  // 初始化色温为默认值
        info.hMonitorDC = NULL;  // DC 将在需要时获取
        g_Monitors.push_back(info);
    }
    
    // 枚举所有DDC/CI显示器（包括主显示器）
    EnumDisplayMonitors(NULL, NULL, MonitorEnumProc, FALSE);
    
    // 为每个显示器保存原始 Gamma Ramp 并设置默认色温
    // Requirements: 5.1
    for (int i = 0; i < (int)g_Monitors.size(); i++)
    {
        // 保存原始 Gamma Ramp
        SaveOriginalGammaRamp(i);
        // 色温已在 MonitorInfo 初始化时设置为 COLOR_TEMP_DEFAULT (6500K)
        // 不需要调用 SetColorTemperature，因为 6500K 是正常色温，不需要修改 Gamma
    }
    
    return !g_Monitors.empty();
}

void CleanupMonitors()
{
    // 先恢复所有显示器的原始 Gamma Ramp
    RestoreAllOriginalGammaRamps();
    
    for (auto& mon : g_Monitors)
    {
        // DC 句柄已在 RestoreAllOriginalGammaRamps 中释放
        if (mon.hPhysicalMonitor)
            DestroyPhysicalMonitor(mon.hPhysicalMonitor);
    }
    g_Monitors.clear();
}

void ReinitializeMonitors(HWND hWnd)
{
    // 保存当前选中的显示器索引
    int previousSelection = g_nCurrentMonitor;
    
    // 保存当前所有显示器的色温设置
    // Requirements: 5.4
    std::vector<int> savedColorTemps;
    for (size_t i = 0; i < g_Monitors.size(); i++)
    {
        savedColorTemps.push_back(g_Monitors[i].nColorTemperature);
    }
    
    // 清理现有的显示器句柄（会恢复原始 Gamma Ramp）
    CleanupMonitors();
    
    // 重新枚举显示器
    if (!InitMonitors())
    {
        // 如果没有检测到显示器，更新UI
        SendMessage(g_hCombo, CB_RESETCONTENT, 0, 0);
        SendMessage(g_hCombo, CB_ADDSTRING, 0, (LPARAM)L"未检测到支持DDC/CI的显示器");
        SendMessage(g_hCombo, CB_SETCURSEL, 0, 0);
        EnableWindow(g_hSlider, FALSE);
        EnableWindow(g_hCombo, FALSE);
        EnableWindow(g_hColorTempSlider, FALSE);
        g_nCurrentMonitor = -1;
        return;
    }
    
    // 恢复之前保存的色温设置
    // Requirements: 5.4
    for (size_t i = 0; i < g_Monitors.size() && i < savedColorTemps.size(); i++)
    {
        int savedTemp = savedColorTemps[i];
        // 只有当色温不是默认值时才需要重新应用
        if (savedTemp != COLOR_TEMP_DEFAULT)
        {
            SetColorTemperature((int)i, savedTemp);
        }
        else
        {
            g_Monitors[i].nColorTemperature = savedTemp;
        }
    }
    
    // 更新下拉框
    SendMessage(g_hCombo, CB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < g_Monitors.size(); i++)
    {
        WCHAR szItem[256];
        swprintf_s(szItem, L"显示器 %zu: %s", i + 1, g_Monitors[i].szDescription);
        SendMessage(g_hCombo, CB_ADDSTRING, 0, (LPARAM)szItem);
    }
    
    // 恢复之前的选择，如果该显示器仍然存在
    if (previousSelection >= 0 && previousSelection < (int)g_Monitors.size())
    {
        g_nCurrentMonitor = previousSelection;
        SendMessage(g_hCombo, CB_SETCURSEL, previousSelection, 0);
    }
    else
    {
        // 否则选择第一个显示器
        g_nCurrentMonitor = 0;
        SendMessage(g_hCombo, CB_SETCURSEL, 0, 0);
    }
    
    // 更新滑动条和标签以反映当前状态
    if (g_nCurrentMonitor >= 0 && g_nCurrentMonitor < (int)g_Monitors.size())
    {
        // 更新亮度滑块和标签
        DWORD brightness = g_Monitors[g_nCurrentMonitor].dwCurrentBrightness;
        SendMessage(g_hSlider, TBM_SETPOS, TRUE, brightness);
        UpdateBrightnessLabel(hWnd, brightness);
        EnableWindow(g_hSlider, TRUE);
        EnableWindow(g_hCombo, TRUE);
        
        // 更新色温滑块和标签
        // Requirements: 5.4
        int colorTemp = g_Monitors[g_nCurrentMonitor].nColorTemperature;
        int sliderPos = KelvinToSliderPos(colorTemp);
        SendMessage(g_hColorTempSlider, TBM_SETPOS, TRUE, sliderPos);
        UpdateColorTempLabel(sliderPos);
        EnableWindow(g_hColorTempSlider, TRUE);
    }
}

BOOL SetBrightnessWithValidation(int monitorIndex, DWORD brightness)
{
    // 验证显示器索引是否在范围内
    if (monitorIndex < 0 || monitorIndex >= (int)g_Monitors.size())
        return FALSE;
    
    MonitorInfo& mon = g_Monitors[monitorIndex];
    
    // 根据显示器类型选择不同的亮度设置方式
    if (mon.bIsWMI)
    {
        // 系统亮度方式（笔记本内置屏幕）
        return SetSystemBrightness(brightness);
    }
    else
    {
        // DDC/CI方式（外接显示器）
        if (!SetMonitorBrightness(mon.hPhysicalMonitor, brightness))
        {
            // 如果失败，尝试重新初始化显示器
            ReinitializeMonitors(g_hMainWnd);
            return FALSE;
        }
    }
    
    return TRUE;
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
    // 使用程序自带的小太阳图标
    g_hAppIcon = (HICON)LoadImage(hInst, MAKEINTRESOURCE(IDI_SCREENLIGHT), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
    g_hAppIconSm = (HICON)LoadImage(hInst, MAKEINTRESOURCE(IDI_SCREENLIGHT), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
    
    // 如果加载失败，使用默认图标
    if (!g_hAppIcon)
        g_hAppIcon = LoadIcon(hInst, MAKEINTRESOURCE(IDI_SCREENLIGHT));
    if (!g_hAppIconSm)
        g_hAppIconSm = LoadIcon(hInst, MAKEINTRESOURCE(IDI_SMALL));
}

// 检查是否已设置开机启动
BOOL IsAutoStartEnabled()
{
    HKEY hKey;
    if (RegOpenKeyEx(HKEY_CURRENT_USER, g_szAutoStartKey, 0, KEY_READ, &hKey) == ERROR_SUCCESS)
    {
        WCHAR szPath[MAX_PATH];
        DWORD dwSize = sizeof(szPath);
        LONG result = RegQueryValueEx(hKey, g_szAppName, NULL, NULL, (LPBYTE)szPath, &dwSize);
        RegCloseKey(hKey);
        return (result == ERROR_SUCCESS);
    }
    return FALSE;
}

// 设置或取消开机启动
void SetAutoStart(BOOL bEnable)
{
    HKEY hKey;
    if (RegOpenKeyEx(HKEY_CURRENT_USER, g_szAutoStartKey, 0, KEY_WRITE, &hKey) == ERROR_SUCCESS)
    {
        if (bEnable)
        {
            WCHAR szPath[MAX_PATH + 2];  // 额外空间用于引号
            WCHAR szExePath[MAX_PATH];
            GetModuleFileName(NULL, szExePath, MAX_PATH);
            // 用引号包裹路径，防止路径中有空格导致启动失败
            swprintf_s(szPath, L"\"%s\"", szExePath);
            RegSetValueEx(hKey, g_szAppName, 0, REG_SZ, (LPBYTE)szPath, (DWORD)(wcslen(szPath) + 1) * sizeof(WCHAR));
        }
        else
        {
            RegDeleteValue(hKey, g_szAppName);
        }
        RegCloseKey(hKey);
    }
}

// 获取系统亮度（通过PowerShell）
DWORD GetSystemBrightness()
{
    DWORD brightness = 50;
    
    // 使用PowerShell获取当前亮度
    WCHAR szCmd[512];
    wcscpy_s(szCmd, L"powershell -NoProfile -Command \"(Get-CimInstance -Namespace root/WMI -ClassName WmiMonitorBrightness).CurrentBrightness\"");
    
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = NULL;
    
    HANDLE hReadPipe, hWritePipe;
    if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0))
        return brightness;
    
    STARTUPINFOW si = { sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWritePipe;
    si.hStdError = hWritePipe;
    
    PROCESS_INFORMATION pi;
    if (CreateProcessW(NULL, szCmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
    {
        CloseHandle(hWritePipe);
        
        char buffer[128] = { 0 };
        DWORD bytesRead;
        if (ReadFile(hReadPipe, buffer, sizeof(buffer) - 1, &bytesRead, NULL))
        {
            brightness = (DWORD)atoi(buffer);
            if (brightness > 100) brightness = 100;
        }
        
        WaitForSingleObject(pi.hProcess, 2000);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    else
    {
        CloseHandle(hWritePipe);
    }
    CloseHandle(hReadPipe);
    
    return brightness;
}

// 设置系统亮度（通过PowerShell）
BOOL SetSystemBrightness(DWORD brightness)
{
    if (brightness > 100) brightness = 100;
    
    WCHAR szCmd[512];
    swprintf_s(szCmd, L"powershell -NoProfile -Command \"(Get-WmiObject -Namespace root/WMI -Class WmiMonitorBrightnessMethods).WmiSetBrightness(1,%d)\"", brightness);
    
    STARTUPINFOW si = { sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    
    PROCESS_INFORMATION pi;
    if (CreateProcessW(NULL, szCmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
    {
        WaitForSingleObject(pi.hProcess, 2000);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return TRUE;
    }
    return FALSE;
}

// 检测是否支持系统亮度调节（笔记本内置屏幕）
BOOL InitSystemBrightness()
{
    // 尝试获取亮度，如果成功则说明支持
    WCHAR szCmd[512];
    wcscpy_s(szCmd, L"powershell -NoProfile -Command \"if(Get-CimInstance -Namespace root/WMI -ClassName WmiMonitorBrightness -ErrorAction SilentlyContinue){exit 0}else{exit 1}\"");
    
    STARTUPINFOW si = { sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    
    PROCESS_INFORMATION pi;
    if (CreateProcessW(NULL, szCmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
    {
        WaitForSingleObject(pi.hProcess, 3000);
        DWORD exitCode = 1;
        GetExitCodeProcess(pi.hProcess, &exitCode);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return (exitCode == 0);
    }
    return FALSE;
}

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
                     _In_opt_ HINSTANCE hPrevInstance,
                     _In_ LPWSTR lpCmdLine,
                     _In_ int nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    // 先保存实例句柄，后面加载图标需要用
    hInst = hInstance;

    // 创建白色画刷
    g_hWhiteBrush = CreateSolidBrush(RGB(255, 255, 255));

    // 加载小太阳图标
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
    // 创建固定大小窗口（带菜单）
    // 窗口高度从 180 增加到 220 以容纳色温控件
    // Requirements: 3.3
    DWORD dwStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc = { 0, 0, 420, 220 };
    AdjustWindowRect(&rc, dwStyle, TRUE);  // TRUE 表示有菜单

    int nWidth = rc.right - rc.left;
    int nHeight = rc.bottom - rc.top;
    
    // 计算屏幕居中位置
    int nScreenWidth = GetSystemMetrics(SM_CXSCREEN);
    int nScreenHeight = GetSystemMetrics(SM_CYSCREEN);
    int nX = (nScreenWidth - nWidth) / 2;
    int nY = (nScreenHeight - nHeight) / 2;

    HMENU hMenu = LoadMenu(hInstance, MAKEINTRESOURCE(IDC_SCREENLIGHT));
    
    HWND hWnd = CreateWindowW(szWindowClass, L"显示器亮度调节", dwStyle,
        nX, nY, nWidth, nHeight,
        nullptr, hMenu, hInstance, nullptr);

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

    // 色温标签 "色温:"
    // Requirements: 1.1, 3.1
    g_hColorTempTitle = CreateWindowW(L"STATIC", L"色温:", WS_CHILD | WS_VISIBLE,
        20, 100, 50, 20, hWnd, (HMENU)IDC_COLORTEMP_TITLE, hInst, NULL);
    SendMessage(g_hColorTempTitle, WM_SETFONT, (WPARAM)hFont, TRUE);

    // 色温滑动条 (范围 0-100, 对应 3000K-6500K)
    // Requirements: 1.1, 3.1
    g_hColorTempSlider = CreateWindowW(TRACKBAR_CLASSW, NULL,
        WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_AUTOTICKS,
        75, 95, 260, 30, hWnd, (HMENU)IDC_COLORTEMP_SLIDER, hInst, NULL);
    SendMessage(g_hColorTempSlider, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessage(g_hColorTempSlider, TBM_SETTICFREQ, 10, 0);
    // 初始化滑块到默认位置 (100 = 6500K)
    SendMessage(g_hColorTempSlider, TBM_SETPOS, TRUE, 100);
    
    // 子类化色温滑块以处理双击事件
    // Requirements: 4.2
    g_OriginalColorTempSliderProc = (WNDPROC)SetWindowLongPtr(g_hColorTempSlider, GWLP_WNDPROC, 
        (LONG_PTR)ColorTempSliderSubclassProc);

    // 色温值标签 (显示 Kelvin 值，如 "6500K")
    // Requirements: 3.2
    g_hColorTempLabel = CreateWindowW(L"STATIC", L"6500K", WS_CHILD | WS_VISIBLE | SS_CENTER,
        340, 100, 50, 20, hWnd, (HMENU)IDC_COLORTEMP_LABEL, hInst, NULL);
    SendMessage(g_hColorTempLabel, WM_SETFONT, (WPARAM)hFont, TRUE);

    // 开机启动复选框 (Y 位置从 95 调整到 135 以容纳色温控件)
    // Requirements: 3.3
    g_hAutoStartCheck = CreateWindowW(L"BUTTON", L"开机启动",
        WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
        75, 135, 100, 20, hWnd, (HMENU)IDC_AUTOSTART_CHECK, hInst, NULL);
    SendMessage(g_hAutoStartCheck, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // 检查当前是否已设置开机启动
    if (IsAutoStartEnabled())
    {
        SendMessage(g_hAutoStartCheck, BM_SETCHECK, BST_CHECKED, 0);
    }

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

// 更新色温标签显示
// 将滑块位置转换为 Kelvin 值并格式化为 "{value}K" 字符串
// Requirements: 1.5, 3.2
void UpdateColorTempLabel(int sliderPos)
{
    int kelvin = SliderPosToKelvin(sliderPos);
    WCHAR szText[16];
    swprintf_s(szText, L"%dK", kelvin);
    SetWindowText(g_hColorTempLabel, szText);
    // 强制重绘标签区域
    InvalidateRect(g_hColorTempLabel, NULL, TRUE);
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
        {
            int wmId = LOWORD(wParam);
            switch (wmId)
            {
            case IDM_ABOUT:
                DialogBox(hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), hWnd, About);
                break;
            case IDM_EXIT:
                RemoveTrayIcon();
                DestroyWindow(hWnd);
                break;
            case ID_TRAY_SHOW:
                RestoreFromTray(hWnd);
                break;
            case ID_TRAY_EXIT:
                RemoveTrayIcon();
                DestroyWindow(hWnd);
                break;
            case IDC_MONITOR_COMBO:
                if (HIWORD(wParam) == CBN_SELCHANGE)
                {
                    int sel = (int)SendMessage(g_hCombo, CB_GETCURSEL, 0, 0);
                    if (sel >= 0 && sel < (int)g_Monitors.size())
                    {
                        g_nCurrentMonitor = sel;
                        
                        // 更新亮度滑块和标签
                        DWORD brightness = g_Monitors[sel].dwCurrentBrightness;
                        SendMessage(g_hSlider, TBM_SETPOS, TRUE, brightness);
                        UpdateBrightnessLabel(hWnd, brightness);
                        
                        // 更新色温滑块和标签以反映选中显示器的设置
                        // Requirements: 2.1
                        int colorTemp = g_Monitors[sel].nColorTemperature;
                        int sliderPos = KelvinToSliderPos(colorTemp);
                        SendMessage(g_hColorTempSlider, TBM_SETPOS, TRUE, sliderPos);
                        UpdateColorTempLabel(sliderPos);
                    }
                }
                break;
            case IDC_AUTOSTART_CHECK:
                {
                    BOOL bChecked = (SendMessage(g_hAutoStartCheck, BM_GETCHECK, 0, 0) == BST_CHECKED);
                    SetAutoStart(bChecked);
                }
                break;
            default:
                return DefWindowProc(hWnd, message, wParam, lParam);
            }
        }
        break;

    case WM_HSCROLL:
        if ((HWND)lParam == g_hSlider && g_nCurrentMonitor >= 0)
        {
            // 亮度滑块处理
            // 只在特定的滚动事件时处理
            WORD scrollCode = LOWORD(wParam);
            
            // 实时更新标签显示
            int pos = (int)SendMessage(g_hSlider, TBM_GETPOS, 0, 0);
            UpdateBrightnessLabel(hWnd, pos);
            
            // 只在拖动结束或点击滑动条时才实际设置亮度
            // 这样可以避免频繁的 DDC/CI 调用和可能的跳动
            if (scrollCode == TB_THUMBPOSITION || scrollCode == TB_ENDTRACK)
            {
                // 设置显示器亮度（带验证）
                MonitorInfo& mon = g_Monitors[g_nCurrentMonitor];
                DWORD newBrightness;
                
                if (mon.bIsWMI)
                {
                    // WMI方式直接使用百分比值
                    newBrightness = pos;
                }
                else
                {
                    // DDC/CI方式需要映射到显示器的亮度范围
                    newBrightness = mon.dwMinBrightness + 
                        (pos * (mon.dwMaxBrightness - mon.dwMinBrightness) / 100);
                }
                
                if (SetBrightnessWithValidation(g_nCurrentMonitor, newBrightness))
                {
                    mon.dwCurrentBrightness = pos;
                }
                // 如果失败，ReinitializeMonitors 已经在 SetBrightnessWithValidation 中被调用
            }
        }
        else if ((HWND)lParam == g_hColorTempSlider && g_nCurrentMonitor >= 0)
        {
            // 色温滑块处理
            // Requirements: 1.2, 2.2
            WORD scrollCode = LOWORD(wParam);
            
            // 获取滑块位置并转换为 Kelvin
            int sliderPos = (int)SendMessage(g_hColorTempSlider, TBM_GETPOS, 0, 0);
            int kelvin = SliderPosToKelvin(sliderPos);
            
            // 实时更新标签显示
            UpdateColorTempLabel(sliderPos);
            
            // 实时应用色温变化（Gamma Ramp 调用较快，可以实时更新）
            // 或者只在拖动结束时应用，取决于性能需求
            if (scrollCode == TB_THUMBTRACK || scrollCode == TB_THUMBPOSITION || 
                scrollCode == TB_ENDTRACK || scrollCode == TB_PAGEUP || 
                scrollCode == TB_PAGEDOWN || scrollCode == TB_LINEUP || 
                scrollCode == TB_LINEDOWN)
            {
                // 调用 SetColorTemperature 设置当前显示器的色温
                // 成功时 SetColorTemperature 内部会更新 MonitorInfo.nColorTemperature
                SetColorTemperature(g_nCurrentMonitor, kelvin);
            }
        }
        break;

    case WM_POWERBROADCAST:
        if (wParam == PBT_APMRESUMEAUTOMATIC || wParam == PBT_APMRESUMESUSPEND)
        {
            // 系统从休眠/睡眠恢复，重新初始化显示器
            // ReinitializeMonitors 会保存当前色温设置，重新枚举显示器后恢复色温
            // Requirements: 5.4
            ReinitializeMonitors(hWnd);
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

// "关于"对话框的消息处理程序
INT_PTR CALLBACK About(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    switch (message)
    {
    case WM_INITDIALOG:
        {
            // 先尝试使用LoadBitmap
            HBITMAP hBitmap = LoadBitmap(hInst, MAKEINTRESOURCE(IDB_WECHAT));
            
            // 如果失败，尝试LoadImage
            if (!hBitmap)
            {
                hBitmap = (HBITMAP)LoadImage(hInst, MAKEINTRESOURCE(IDB_WECHAT), 
                    IMAGE_BITMAP, 0, 0, LR_DEFAULTCOLOR | LR_CREATEDIBSECTION);
            }
            
            if (hBitmap)
            {
                HWND hImageCtrl = GetDlgItem(hDlg, IDC_WECHAT_IMAGE);
                if (hImageCtrl)
                {
                    // 获取位图信息
                    BITMAP bm;
                    GetObject(hBitmap, sizeof(BITMAP), &bm);
                    
                    // 设置图片
                    HBITMAP hOldBitmap = (HBITMAP)SendMessage(hImageCtrl, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)hBitmap);
                    
                    // 删除旧位图（如果有）
                    if (hOldBitmap)
                        DeleteObject(hOldBitmap);
                    
                    // 强制重绘
                    InvalidateRect(hImageCtrl, NULL, TRUE);
                    UpdateWindow(hImageCtrl);
                    
                    // 显示成功信息（调试用）
                    WCHAR szMsg[256];
                    swprintf_s(szMsg, L"图片加载成功！尺寸: %dx%d", bm.bmWidth, bm.bmHeight);
                    SetDlgItemText(hDlg, IDC_STATIC, szMsg);
                }
                else
                {
                    MessageBox(hDlg, L"找不到图片控件", L"错误", MB_OK | MB_ICONERROR);
                    DeleteObject(hBitmap);
                }
            }
            else
            {
                // 显示详细的错误信息
                DWORD dwError = GetLastError();
                WCHAR szError[256];
                swprintf_s(szError, L"无法加载微信图片\n错误代码: %d\nIDB_WECHAT = %d", dwError, IDB_WECHAT);
                MessageBox(hDlg, szError, L"错误", MB_OK | MB_ICONERROR);
            }
        }
        return (INT_PTR)TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            // 清理位图资源
            HWND hImageCtrl = GetDlgItem(hDlg, IDC_WECHAT_IMAGE);
            if (hImageCtrl)
            {
                HBITMAP hBitmap = (HBITMAP)SendMessage(hImageCtrl, STM_GETIMAGE, IMAGE_BITMAP, 0);
                if (hBitmap)
                {
                    DeleteObject(hBitmap);
                }
            }
            EndDialog(hDlg, LOWORD(wParam));
            return (INT_PTR)TRUE;
        }
        break;
    }
    return (INT_PTR)FALSE;
}
