#define _WIN32_WINNT 0x0501
#include <winsock2.h>
#include <windows.h>
#include <string>
#include <stdio.h>
#include <stdlib.h>
#include <psapi.h>
#include <algorithm>
#include <shellapi.h>
#include <math.h>
#include <time.h>
#ifndef NO_ERROR
#define NO_ERROR 0L
#endif
#include <gdiplus.h>

using namespace Gdiplus;
#pragma comment (lib, "Gdiplus.lib")

#define ID_BTN_RAM 101
#define ID_BTN_TEMP 102
#define ID_BTN_DNS 103
#define ID_BTN_RECYCLE 104
#define ID_BTN_ALL 105

// GDI+ Variables
ULONG_PTR g_gdiplusToken;

// Global Variables
HINSTANCE hInst;
LPCWSTR szTitle = L"محسّن أداء النظام | System Optimizer";
LPCWSTR szWindowClass = L"NewSysOptimizerClass";

// Global Controls
HWND hBtnRam, hBtnTemp, hBtnDns, hBtnRecycle, hBtnAll;
HWND g_hWndMain = NULL;

// Global metrics
double g_CpuUsage = 0.0;
DWORD g_RamUsage = 0;
double g_smoothCpu = 0.0;
double g_smoothRam = 0.0;

static FILETIME s_prevIdleTime, s_prevKernelTime, s_prevUserTime;

// ---- CPU Load ----
bool CalculateCPULoad() {
    FILETIME idleTime, kernelTime, userTime;
    if (!GetSystemTimes(&idleTime, &kernelTime, &userTime))
        return false;

    ULARGE_INTEGER uilWait, uilKrnl, uilUser;
    ULARGE_INTEGER uipWait, uipKrnl, uipUser;

    uilWait.LowPart = idleTime.dwLowDateTime; uilWait.HighPart = idleTime.dwHighDateTime;
    uilKrnl.LowPart = kernelTime.dwLowDateTime; uilKrnl.HighPart = kernelTime.dwHighDateTime;
    uilUser.LowPart = userTime.dwLowDateTime; uilUser.HighPart = userTime.dwHighDateTime;

    uipWait.LowPart = s_prevIdleTime.dwLowDateTime; uipWait.HighPart = s_prevIdleTime.dwHighDateTime;
    uipKrnl.LowPart = s_prevKernelTime.dwLowDateTime; uipKrnl.HighPart = s_prevKernelTime.dwHighDateTime;
    uipUser.LowPart = s_prevUserTime.dwLowDateTime; uipUser.HighPart = s_prevUserTime.dwHighDateTime;

    ULONGLONG diffIdle = uilWait.QuadPart - uipWait.QuadPart;
    ULONGLONG diffSystem = (uilKrnl.QuadPart - uipKrnl.QuadPart) + (uilUser.QuadPart - uipUser.QuadPart);

    if (diffSystem > 0) {
        if (diffSystem >= diffIdle) {
            g_CpuUsage = ((diffSystem - diffIdle) * 100.0) / (double)diffSystem;
        } else {
            ULONGLONG totalTime = diffSystem + diffIdle;
            g_CpuUsage = (diffSystem * 100.0) / (double)totalTime;
        }
    } else {
        g_CpuUsage = 0.0;
    }

    s_prevIdleTime = idleTime;
    s_prevKernelTime = kernelTime;
    s_prevUserTime = userTime;
    return true;
}

// ---- Optimization Functions ----
void OptimizeRAM() {
    DWORD aProcesses[1024], cbNeeded, cProcesses;
    if (EnumProcesses(aProcesses, sizeof(aProcesses), &cbNeeded)) {
        cProcesses = cbNeeded / sizeof(DWORD);
        for (unsigned int i = 0; i < cProcesses; i++) {
            if (aProcesses[i] != 0) {
                HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_SET_QUOTA, FALSE, aProcesses[i]);
                if (hProcess) {
                    EmptyWorkingSet(hProcess);
                    CloseHandle(hProcess);
                }
            }
        }
    }
}

void CleanTempFiles() {
    WCHAR tempPath[MAX_PATH];
    if (GetTempPathW(MAX_PATH, tempPath)) {
        WCHAR deletePath[MAX_PATH + 2] = {0};
        swprintf(deletePath, L"%s*", tempPath);
        SHFILEOPSTRUCTW fileOp = {0};
        fileOp.wFunc = FO_DELETE;
        fileOp.pFrom = deletePath;
        fileOp.fFlags = FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
        SHFileOperationW(&fileOp);
    }
    
    // Windows Temp
    WCHAR winTempPath[MAX_PATH];
    if (GetWindowsDirectoryW(winTempPath, MAX_PATH)) {
        wcscat(winTempPath, L"\\Temp\\*");
        WCHAR deleteWinPath[MAX_PATH + 2] = {0};
        wcscpy(deleteWinPath, winTempPath);
        SHFILEOPSTRUCTW fileOp2 = {0};
        fileOp2.wFunc = FO_DELETE;
        fileOp2.pFrom = deleteWinPath;
        fileOp2.fFlags = FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
        SHFileOperationW(&fileOp2);
    }
}

void EmptyRecycleBinCmd(HWND hwnd) {
    SHEmptyRecycleBinW(hwnd, NULL, SHERB_NOCONFIRMATION | SHERB_NOPROGRESSUI | SHERB_NOSOUND);
}

void FlushDNS() {
    system("ipconfig /flushdns");
}

void CustomDrawButton(LPDRAWITEMSTRUCT pdis, LPCWSTR btnText, Color baseColor, Color glowColor) {
    Graphics graphics(pdis->hDC);
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);

    RectF rect((float)pdis->rcItem.left, (float)pdis->rcItem.top, 
               (float)(pdis->rcItem.right - pdis->rcItem.left), 
               (float)(pdis->rcItem.bottom - pdis->rcItem.top));

    SolidBrush bgBrush(Color(255, 15, 15, 25)); // Background match
    graphics.FillRectangle(&bgBrush, rect);

    float corner = 10.0f;
    GraphicsPath path;
    path.AddArc(rect.X + 2, rect.Y + 2, corner, corner, 180, 90);
    path.AddArc(rect.X + rect.Width - corner - 2, rect.Y + 2, corner, corner, 270, 90);
    path.AddArc(rect.X + rect.Width - corner - 2, rect.Y + rect.Height - corner - 2, corner, corner, 0, 90);
    path.AddArc(rect.X + 2, rect.Y + rect.Height - corner - 2, corner, corner, 90, 90);
    path.CloseFigure();

    Color c1 = baseColor;
    Color c2 = Color(255, std::max<int>(0, (int)baseColor.GetR() - 50), std::max<int>(0, (int)baseColor.GetG() - 50), std::max<int>(0, (int)baseColor.GetB() - 50));
    
    if (pdis->itemState & ODS_SELECTED) {
        c1 = glowColor;
        c2 = baseColor;
    }

    LinearGradientBrush grad(rect, c1, c2, LinearGradientModeVertical);
    graphics.FillPath(&grad, &path);

    Pen borderPen(glowColor, 2.0f);
    graphics.DrawPath(&borderPen, &path);

    FontFamily ff(L"Segoe UI");
    Font font(&ff, 16, FontStyleBold, UnitPixel);
    SolidBrush textBrush(Color(255, 255, 255, 255));
    
    RectF textRect;
    StringFormat format;
    format.SetFormatFlags(StringFormatFlagsDirectionRightToLeft);
    graphics.MeasureString(btnText, -1, &font, rect, &format, &textRect);
    
    // Center text manually since RTL flag messes up default centering sometimes
    graphics.DrawString(btnText, -1, &font, PointF(rect.X + (rect.Width + textRect.Width) / 2, rect.Y + (rect.Height - textRect.Height) / 2), &format, &textBrush);
}

LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);

int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    hInst = hInstance;

    WNDCLASSEXW wcex;
    wcex.cbSize = sizeof(WNDCLASSEX);
    wcex.style          = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc    = WndProc;
    wcex.cbClsExtra     = 0;
    wcex.cbWndExtra     = 0;
    wcex.hInstance      = hInstance;
    wcex.hIcon          = LoadIcon(hInstance, IDI_APPLICATION);
    wcex.hCursor        = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground  = CreateSolidBrush(RGB(15, 15, 25)); // Dark BG
    wcex.lpszMenuName   = nullptr;
    wcex.lpszClassName  = szWindowClass;
    wcex.hIconSm        = LoadIcon(wcex.hInstance, IDI_APPLICATION);

    RegisterClassExW(&wcex);

    HWND hWnd = CreateWindowW(szWindowClass, szTitle, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
      CW_USEDEFAULT, 0, 700, 500, nullptr, nullptr, hInstance, nullptr);

    if (!hWnd) return FALSE;

    GdiplusStartupInput gdiplusStartupInput;
    GdiplusStartup(&g_gdiplusToken, &gdiplusStartupInput, NULL);

    ShowWindow(hWnd, nCmdShow);
    UpdateWindow(hWnd);

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    GdiplusShutdown(g_gdiplusToken);
    return (int)msg.wParam;
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
        g_hWndMain = hWnd;
        GetSystemTimes(&s_prevIdleTime, &s_prevKernelTime, &s_prevUserTime);
        SetTimer(hWnd, 1, 16, NULL); // 60 FPS

        // Buttons
        hBtnAll = CreateWindowW(L"BUTTON", L"", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
            40, 360, 600, 60, hWnd, (HMENU)ID_BTN_ALL, hInst, NULL);
        
        hBtnRam = CreateWindowW(L"BUTTON", L"", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
            360, 210, 280, 50, hWnd, (HMENU)ID_BTN_RAM, hInst, NULL);
        hBtnTemp = CreateWindowW(L"BUTTON", L"", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
            40, 210, 280, 50, hWnd, (HMENU)ID_BTN_TEMP, hInst, NULL);
        
        hBtnDns = CreateWindowW(L"BUTTON", L"", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
            360, 280, 280, 50, hWnd, (HMENU)ID_BTN_DNS, hInst, NULL);
        hBtnRecycle = CreateWindowW(L"BUTTON", L"", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_OWNERDRAW,
            40, 280, 280, 50, hWnd, (HMENU)ID_BTN_RECYCLE, hInst, NULL);
        break;

    case WM_ERASEBKGND:
        return (LRESULT)1;

    case WM_DRAWITEM:
    {
        LPDRAWITEMSTRUCT pdis = (LPDRAWITEMSTRUCT)lParam;
        if (pdis->CtlID == ID_BTN_RAM) CustomDrawButton(pdis, L"تنظيف الرام (RAM Boost)", Color(255, 0, 150, 200), Color(255, 0, 255, 255));
        else if (pdis->CtlID == ID_BTN_TEMP) CustomDrawButton(pdis, L"حذف الملفات المؤقتة", Color(255, 200, 100, 0), Color(255, 255, 150, 0));
        else if (pdis->CtlID == ID_BTN_DNS) CustomDrawButton(pdis, L"تفريغ كاش الشبكة (DNS)", Color(255, 50, 150, 50), Color(255, 100, 255, 100));
        else if (pdis->CtlID == ID_BTN_RECYCLE) CustomDrawButton(pdis, L"إفراغ سلة المهملات", Color(255, 150, 50, 50), Color(255, 255, 100, 100));
        else if (pdis->CtlID == ID_BTN_ALL) CustomDrawButton(pdis, L"🚀 تفعيل وضع الأداء الأقصى 🚀", Color(255, 100, 0, 200), Color(255, 200, 0, 255));
        return TRUE;
    }

    case WM_COMMAND:
    {
        int wmId = LOWORD(wParam);
        std::wstring msg = L"تم إنجاز المهام بنجاح:\n\n";
        bool actionTaken = false;

        if (wmId == ID_BTN_RAM || wmId == ID_BTN_ALL) {
            OptimizeRAM();
            msg += L"✔️ تنظيف الذاكرة العشوائية\n";
            actionTaken = true;
        }
        if (wmId == ID_BTN_TEMP || wmId == ID_BTN_ALL) {
            CleanTempFiles();
            msg += L"✔️ حذف الملفات المؤقتة\n";
            actionTaken = true;
        }
        if (wmId == ID_BTN_DNS || wmId == ID_BTN_ALL) {
            FlushDNS();
            msg += L"✔️ تفريغ كاش الشبكة DNS\n";
            actionTaken = true;
        }
        if (wmId == ID_BTN_RECYCLE || wmId == ID_BTN_ALL) {
            EmptyRecycleBinCmd(hWnd);
            msg += L"✔️ إفراغ سلة المهملات\n";
            actionTaken = true;
        }

        if (actionTaken) {
            MessageBoxW(hWnd, msg.c_str(), L"تم التحسين", MB_OK | MB_ICONINFORMATION);
            MessageBeep(MB_OK);
        }
    }
    break;

    case WM_TIMER:
        if (wParam == 1) {
            static int frameCount = 0;
            frameCount++;

            if (frameCount >= 60) {
                CalculateCPULoad();
                MEMORYSTATUSEX memInfo;
                memInfo.dwLength = sizeof(MEMORYSTATUSEX);
                GlobalMemoryStatusEx(&memInfo);
                g_RamUsage = memInfo.dwMemoryLoad;
                frameCount = 0;
            }

            g_smoothCpu += (g_CpuUsage - g_smoothCpu) * 0.1;
            g_smoothRam += (g_RamUsage - g_smoothRam) * 0.1;

            InvalidateRect(hWnd, NULL, FALSE);
        }
        break;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);

        RECT clientRect;
        GetClientRect(hWnd, &clientRect);
        int width = clientRect.right - clientRect.left;
        int height = clientRect.bottom - clientRect.top;

        HDC hdcMem = CreateCompatibleDC(hdc);
        HBITMAP hbmMem = CreateCompatibleBitmap(hdc, width, height);
        HBITMAP hbmOld = (HBITMAP)SelectObject(hdcMem, hbmMem);

        Graphics graphics(hdcMem);
        graphics.SetSmoothingMode(SmoothingModeAntiAlias);
        graphics.SetTextRenderingHint(TextRenderingHintAntiAlias);

        LinearGradientBrush bgBrush(Point(0, 0), Point(0, height), Color(255, 10, 15, 25), Color(255, 20, 25, 40));
        graphics.FillRectangle(&bgBrush, 0, 0, width, height);

        Pen gridPen(Color(10, 255, 255, 255), 1.0f);
        for (int i = 0; i < width; i += 40) graphics.DrawLine(&gridPen, i, 0, i, height);
        for (int i = 0; i < height; i += 40) graphics.DrawLine(&gridPen, 0, i, width, i);

        FontFamily ffTitle(L"Segoe UI");
        Font fontTitle(&ffTitle, 32, FontStyleBold, UnitPixel);
        SolidBrush titleBrush(Color(255, 255, 255, 255));
        
        StringFormat formatRTL;
        formatRTL.SetFormatFlags(StringFormatFlagsDirectionRightToLeft);

        graphics.DrawString(L"تطبيق تحسين أداء النظام", -1, &fontTitle, PointF(width - 40, 20), &formatRTL, &titleBrush);

        Font fontSub(&ffTitle, 16, FontStyleRegular, UnitPixel);
        SolidBrush subBrush(Color(255, 150, 150, 160));
        graphics.DrawString(L"System Performance Optimizer - V1.0", -1, &fontSub, PointF(width - 40, 60), &formatRTL, &subBrush);

        Font fontDev(&ffTitle, 14, FontStyleBold, UnitPixel);
        SolidBrush devBrush(Color(255, 255, 200, 50)); // لون ذهبي خفيف
        graphics.DrawString(L"فريق التطوير: 1. نور الحسن   2. معصومة   3. داليا   4. بنين", -1, &fontDev, PointF(width - 40, height - 35), &formatRTL, &devBrush);

        auto DrawGauge = [&](int x, int y, double val, Color color, const WCHAR* label) {
            int size = 120;
            RectF rect(x, y, size, size);
            Pen trackPen(Color(30, 255, 255, 255), 8.0f);
            graphics.DrawArc(&trackPen, rect, 135, 270);
            Pen progPen(color, 8.0f);
            progPen.SetStartCap(LineCapRound);
            progPen.SetEndCap(LineCapRound);
            graphics.DrawArc(&progPen, rect, 135, (float)(270 * val / 100.0));
            WCHAR valStr[16]; swprintf(valStr, L"%d%%", (int)val);
            Font fontVal(&ffTitle, 24, FontStyleBold, UnitPixel);
            SolidBrush valBrush(Color(255, 255, 255, 255));
            RectF textRect;
            StringFormat formatLTR; // Standard LTR for numbers
            graphics.MeasureString(valStr, -1, &fontVal, rect, &formatLTR, &textRect);
            graphics.DrawString(valStr, -1, &fontVal, PointF(x + (size - textRect.Width) / 2, y + (size - textRect.Height) / 2), &valBrush);
            
            Font fontLabelInner(&ffTitle, 14, FontStyleBold, UnitPixel);
            SolidBrush labelBrush(Color(200, color.GetR(), color.GetG(), color.GetB()));
            graphics.MeasureString(label, -1, &fontLabelInner, rect, &formatLTR, &textRect);
            graphics.DrawString(label, -1, &fontLabelInner, PointF(x + (size - textRect.Width) / 2, y + size + 5), &labelBrush);
        };

        DrawGauge(200, 50, g_smoothRam, Color(255, 0, 200, 255), L"RAM USAGE");
        DrawGauge(50, 50, g_smoothCpu, Color(255, 255, 0, 100), L"CPU LOAD");

        BitBlt(hdc, 0, 0, width, height, hdcMem, 0, 0, SRCCOPY);
        SelectObject(hdcMem, hbmOld);
        DeleteObject(hbmMem);
        DeleteDC(hdcMem);
        EndPaint(hWnd, &ps);
    }
    break;

    case WM_DESTROY:
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}
