#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <windowsx.h>
#include <propidl.h>
#include <gdiplus.h>
#include <objidl.h>

#include "resource.h"

using namespace Gdiplus;

namespace
{
    const int kToolWidth = 68;
    const int kToolHeight = 36;
    const int kCloseSize = 16;
    const wchar_t kClassName[] = L"RegionToggleWindow";
    const wchar_t kSingleInstanceMutexName[] = L"Local\\RegionToggle.SingleInstance";
    const wchar_t kInternationalKey[] = L"Control Panel\\International";

    enum RegionState
    {
        RegionUnknown,
        RegionEnglishUnitedStates,
        RegionVietnameseVietnam
    };

    enum MouseTarget
    {
        TargetNone,
        TargetBackground,
        TargetClose
    };

    struct SettingValue
    {
        const wchar_t* name;
        const wchar_t* value;
    };

    struct ResourceImage
    {
        IStream* stream;
        Image* image;
    };

    const SettingValue kEnglishUnitedStatesValues[] =
    {
        { L"Locale", L"00000409" },
        { L"LocaleName", L"en-US" },
        { L"s1159", L"SA" },
        { L"s2359", L"CH" },
        { L"sCurrency", L"$" },
        { L"sDate", L"/" },
        { L"sDecimal", L"," },
        { L"sGrouping", L"3;0" },
        { L"sLanguage", L"ENU" },
        { L"sList", L"," },
        { L"sLongDate", L"dddd, dd MMMM yyyy" },
        { L"sMonDecimalSep", L"," },
        { L"sMonGrouping", L"3;0" },
        { L"sMonThousandSep", L"." },
        { L"sNativeDigits", L"0123456789" },
        { L"sNegativeSign", L"-" },
        { L"sPositiveSign", L"" },
        { L"sShortDate", L"dd/MM/yyyy" },
        { L"sShortTime", L"HH:mm" },
        { L"sThousand", L"." },
        { L"sTime", L":" },
        { L"sTimeFormat", L"HH:mm:ss" },
        { L"sYearMonth", L"MMMM yyyy" },
        { L"iCalendarType", L"1" },
        { L"iCountry", L"1" },
        { L"iCurrDigits", L"2" },
        { L"iCurrency", L"0" },
        { L"iDate", L"1" },
        { L"iDigits", L"2" },
        { L"iFirstDayOfWeek", L"0" },
        { L"iFirstWeekOfYear", L"0" },
        { L"iLZero", L"1" },
        { L"iMeasure", L"0" },
        { L"iNegCurr", L"8" },
        { L"iNegNumber", L"1" },
        { L"iPaperSize", L"1" },
        { L"iTime", L"1" },
        { L"iTimePrefix", L"0" },
        { L"iTLZero", L"1" },
        { L"NumShape", L"1" }
    };

    const SettingValue kVietnameseVietnamValues[] =
    {
        { L"Locale", L"0000042a" },
        { L"LocaleName", L"vi-VN" },
        { L"s1159", L"SA" },
        { L"s2359", L"CH" },
        { L"sCurrency", L"\x20ab" },
        { L"sDate", L"/" },
        { L"sDecimal", L"," },
        { L"sGrouping", L"3;0" },
        { L"sLanguage", L"VIT" },
        { L"sList", L"," },
        { L"sLongDate", L"dddd, dd MMMM yyyy" },
        { L"sMonDecimalSep", L"," },
        { L"sMonGrouping", L"3;0" },
        { L"sMonThousandSep", L"." },
        { L"sNativeDigits", L"0123456789" },
        { L"sNegativeSign", L"-" },
        { L"sPositiveSign", L"" },
        { L"sShortDate", L"dd/MM/yyyy" },
        { L"sShortTime", L"HH:mm" },
        { L"sThousand", L"." },
        { L"sTime", L":" },
        { L"sTimeFormat", L"HH:mm:ss" },
        { L"sYearMonth", L"MMMM yyyy" },
        { L"iCalendarType", L"1" },
        { L"iCountry", L"84" },
        { L"iCurrDigits", L"2" },
        { L"iCurrency", L"3" },
        { L"iDate", L"1" },
        { L"iDigits", L"2" },
        { L"iFirstDayOfWeek", L"0" },
        { L"iFirstWeekOfYear", L"0" },
        { L"iLZero", L"1" },
        { L"iMeasure", L"0" },
        { L"iNegCurr", L"8" },
        { L"iNegNumber", L"1" },
        { L"iPaperSize", L"9" },
        { L"iTime", L"1" },
        { L"iTimePrefix", L"0" },
        { L"iTLZero", L"1" },
        { L"NumShape", L"1" }
    };

    HINSTANCE g_instance = nullptr;
    HANDLE g_singleInstanceMutex = nullptr;
    ULONG_PTR g_gdiplusToken = 0;
    ResourceImage g_usImage = {};
    ResourceImage g_vnImage = {};
    RegionState g_regionState = RegionUnknown;
    MouseTarget g_mouseTarget = TargetNone;
    bool g_mouseDown = false;
    bool g_dragged = false;
    bool g_closePressed = false;
    bool g_closeHover = false;
    POINT g_downPoint = {};
    POINT g_downWindowPoint = {};

    RECT CloseRect()
    {
        RECT rc = { kToolWidth - kCloseSize, 0, kToolWidth, kCloseSize };
        return rc;
    }

    void InvalidateCloseButton(HWND hwnd)
    {
        RECT rc = CloseRect();
        InvalidateRect(hwnd, &rc, FALSE);
    }

    bool PointInRect(const RECT& rc, POINT pt)
    {
        return pt.x >= rc.left && pt.x < rc.right && pt.y >= rc.top && pt.y < rc.bottom;
    }

    void ClosePreviousWindows()
    {
        HWND hwnd = nullptr;
        while ((hwnd = FindWindowExW(nullptr, hwnd, kClassName, nullptr)) != nullptr)
        {
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }
    }

    bool OwnSingleInstance()
    {
        g_singleInstanceMutex = CreateMutexW(nullptr, TRUE, kSingleInstanceMutexName);
        if (g_singleInstanceMutex == nullptr)
        {
            return false;
        }

        if (GetLastError() != ERROR_ALREADY_EXISTS)
        {
            return true;
        }

        ClosePreviousWindows();

        DWORD waitResult = WaitForSingleObject(g_singleInstanceMutex, 800);
        if (waitResult == WAIT_OBJECT_0 || waitResult == WAIT_ABANDONED)
        {
            return true;
        }

        CloseHandle(g_singleInstanceMutex);
        g_singleInstanceMutex = nullptr;
        return false;
    }

    void ReleaseSingleInstance()
    {
        if (g_singleInstanceMutex == nullptr)
        {
            return;
        }

        ReleaseMutex(g_singleInstanceMutex);
        CloseHandle(g_singleInstanceMutex);
        g_singleInstanceMutex = nullptr;
    }

    bool ReadRegistryString(HKEY root, const wchar_t* subkey, const wchar_t* valueName, wchar_t* buffer, DWORD cchBuffer)
    {
        DWORD type = 0;
        DWORD cbData = cchBuffer * sizeof(wchar_t);
        LONG result = RegGetValueW(root, subkey, valueName, RRF_RT_REG_SZ, &type, buffer, &cbData);
        if (result != ERROR_SUCCESS || cbData == 0)
        {
            if (cchBuffer > 0)
            {
                buffer[0] = L'\0';
            }
            return false;
        }

        buffer[cchBuffer - 1] = L'\0';
        return true;
    }

    RegionState ReadRegionState()
    {
        wchar_t localeName[64] = {};
        if (ReadRegistryString(HKEY_CURRENT_USER, kInternationalKey, L"LocaleName", localeName, 64))
        {
            if (lstrcmpiW(localeName, L"en-US") == 0)
            {
                return RegionEnglishUnitedStates;
            }

            if (lstrcmpiW(localeName, L"vi-VN") == 0)
            {
                return RegionVietnameseVietnam;
            }
        }

        wchar_t locale[64] = {};
        if (ReadRegistryString(HKEY_CURRENT_USER, kInternationalKey, L"Locale", locale, 64))
        {
            if (lstrcmpiW(locale, L"00000409") == 0)
            {
                return RegionEnglishUnitedStates;
            }

            if (lstrcmpiW(locale, L"0000042a") == 0)
            {
                return RegionVietnameseVietnam;
            }
        }

        return RegionUnknown;
    }

    bool ApplySettingValues(const SettingValue* values, int valueCount)
    {
        HKEY key = nullptr;
        LONG result = RegCreateKeyExW(
            HKEY_CURRENT_USER,
            kInternationalKey,
            0,
            nullptr,
            REG_OPTION_NON_VOLATILE,
            KEY_SET_VALUE,
            nullptr,
            &key,
            nullptr);

        if (result != ERROR_SUCCESS)
        {
            return false;
        }

        for (int i = 0; i < valueCount; ++i)
        {
            const wchar_t* data = values[i].value;
            DWORD cbData = (lstrlenW(data) + 1) * sizeof(wchar_t);
            RegSetValueExW(key, values[i].name, 0, REG_SZ, reinterpret_cast<const BYTE*>(data), cbData);
        }

        RegCloseKey(key);
        return true;
    }

    void BroadcastInternationalChange()
    {
        DWORD_PTR unused = 0;
        SendMessageTimeoutW(
            HWND_BROADCAST,
            WM_SETTINGCHANGE,
            0,
            reinterpret_cast<LPARAM>(L"intl"),
            SMTO_ABORTIFHUNG,
            100,
            &unused);
    }

    void ApplyRegion(HWND hwnd, RegionState nextState)
    {
        if (nextState == RegionEnglishUnitedStates)
        {
            ApplySettingValues(kEnglishUnitedStatesValues, sizeof(kEnglishUnitedStatesValues) / sizeof(kEnglishUnitedStatesValues[0]));
        }
        else
        {
            ApplySettingValues(kVietnameseVietnamValues, sizeof(kVietnameseVietnamValues) / sizeof(kVietnameseVietnamValues[0]));
        }

        g_regionState = nextState;
        InvalidateRect(hwnd, nullptr, FALSE);
        BroadcastInternationalChange();
    }

    void ToggleRegion(HWND hwnd)
    {
        RegionState state = ReadRegionState();
        if (state == RegionVietnameseVietnam)
        {
            ApplyRegion(hwnd, RegionEnglishUnitedStates);
        }
        else
        {
            ApplyRegion(hwnd, RegionVietnameseVietnam);
        }
    }

    void ReleaseResourceImage(ResourceImage* resourceImage)
    {
        if (resourceImage->image != nullptr)
        {
            delete resourceImage->image;
            resourceImage->image = nullptr;
        }

        if (resourceImage->stream != nullptr)
        {
            resourceImage->stream->Release();
            resourceImage->stream = nullptr;
        }
    }

    ResourceImage LoadResourceImage(int resourceId)
    {
        ResourceImage result = {};
        HRSRC resource = FindResourceW(g_instance, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
        if (resource == nullptr)
        {
            return result;
        }

        DWORD size = SizeofResource(g_instance, resource);
        HGLOBAL loaded = LoadResource(g_instance, resource);
        void* source = LockResource(loaded);
        if (size == 0 || source == nullptr)
        {
            return result;
        }

        HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
        if (memory == nullptr)
        {
            return result;
        }

        void* target = GlobalLock(memory);
        if (target == nullptr)
        {
            GlobalFree(memory);
            return result;
        }

        CopyMemory(target, source, size);
        GlobalUnlock(memory);

        IStream* stream = nullptr;
        if (CreateStreamOnHGlobal(memory, TRUE, &stream) != S_OK)
        {
            GlobalFree(memory);
            return result;
        }

        Image* image = Image::FromStream(stream, FALSE);
        if (image == nullptr || image->GetLastStatus() != Ok)
        {
            delete image;
            stream->Release();
            return result;
        }

        result.stream = stream;
        result.image = image;
        return result;
    }

    void DrawCloseButton(HDC hdc)
    {
        RECT rc = CloseRect();
        COLORREF fillColor = RGB(255, 255, 255);
        if (g_closePressed)
        {
            fillColor = RGB(230, 230, 230);
        }
        else if (g_closeHover)
        {
            fillColor = RGB(245, 245, 245);
        }

        HBRUSH brush = CreateSolidBrush(fillColor);
        FillRect(hdc, &rc, brush);
        DeleteObject(brush);

        HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(210, 210, 210));
        HGDIOBJ oldPen = SelectObject(hdc, borderPen);
        HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(borderPen);

        HPEN xPen = CreatePen(PS_SOLID, 1, RGB(255, 0, 0));
        oldPen = SelectObject(hdc, xPen);
        MoveToEx(hdc, rc.left + 5, rc.top + 4, nullptr);
        LineTo(hdc, rc.right - 5, rc.bottom - 4);
        MoveToEx(hdc, rc.right - 5, rc.top + 4, nullptr);
        LineTo(hdc, rc.left + 5, rc.bottom - 4);
        SelectObject(hdc, oldPen);
        DeleteObject(xPen);
    }

    void PaintWindow(HWND hwnd)
    {
        PAINTSTRUCT ps = {};
        HDC hdc = BeginPaint(hwnd, &ps);

        {
            Graphics graphics(hdc);
            graphics.SetInterpolationMode(InterpolationModeNearestNeighbor);
            graphics.SetPixelOffsetMode(PixelOffsetModeHalf);

            Image* image = nullptr;
            if (g_regionState == RegionEnglishUnitedStates)
            {
                image = g_usImage.image;
            }
            else if (g_regionState == RegionVietnameseVietnam)
            {
                image = g_vnImage.image;
            }

            if (image != nullptr)
            {
                graphics.DrawImage(image, 0, 0, kToolWidth, kToolHeight);
            }
            else
            {
                SolidBrush lightBrush(Color(255, 224, 224, 224));
                SolidBrush darkBrush(Color(255, 176, 176, 176));
                graphics.FillRectangle(&lightBrush, 0, 0, kToolWidth, kToolHeight);

                const int cellSize = 4;
                for (int y = 0; y < kToolHeight; y += cellSize)
                {
                    for (int x = 0; x < kToolWidth; x += cellSize)
                    {
                        if (((x / cellSize) + (y / cellSize)) % 2 != 0)
                        {
                            graphics.FillRectangle(&darkBrush, x, y, cellSize, cellSize);
                        }
                    }
                }
            }
        }

        DrawCloseButton(hdc);
        EndPaint(hwnd, &ps);
    }

    void RefreshRegion(HWND hwnd)
    {
        RegionState state = ReadRegionState();
        if (state != g_regionState)
        {
            g_regionState = state;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
    }

    void UpdateCursor(POINT pt)
    {
        (void)pt;
        SetCursor(LoadCursorW(nullptr, IDC_HAND));
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case WM_CREATE:
            g_regionState = ReadRegionState();
            SetTimer(hwnd, 1, 700, nullptr);
            return 0;

        case WM_TIMER:
            RefreshRegion(hwnd);
            return 0;

        case WM_SETTINGCHANGE:
            RefreshRegion(hwnd);
            return 0;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT:
            PaintWindow(hwnd);
            return 0;

        case WM_SETCURSOR:
        {
            POINT pt = {};
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            UpdateCursor(pt);
            return TRUE;
        }

        case WM_MOUSEMOVE:
        {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            bool closeHover = PointInRect(CloseRect(), pt);
            if (closeHover != g_closeHover)
            {
                g_closeHover = closeHover;
                InvalidateCloseButton(hwnd);
            }

            UpdateCursor(pt);

            if (g_mouseDown && g_mouseTarget == TargetBackground)
            {
                POINT screenPoint = {};
                GetCursorPos(&screenPoint);
                int dx = screenPoint.x - g_downPoint.x;
                int dy = screenPoint.y - g_downPoint.y;

                if (dx < -3 || dx > 3 || dy < -3 || dy > 3)
                {
                    g_dragged = true;
                    SetWindowPos(
                        hwnd,
                        nullptr,
                        g_downWindowPoint.x + dx,
                        g_downWindowPoint.y + dy,
                        0,
                        0,
                        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                }
            }
            else if (g_mouseDown && g_mouseTarget == TargetClose)
            {
                bool pressed = closeHover;
                if (pressed != g_closePressed)
                {
                    g_closePressed = pressed;
                    InvalidateCloseButton(hwnd);
                }
            }

            return 0;
        }

        case WM_MOUSELEAVE:
            g_closeHover = false;
            InvalidateCloseButton(hwnd);
            return 0;

        case WM_LBUTTONDOWN:
        {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            SetCapture(hwnd);
            g_mouseDown = true;
            g_dragged = false;
            g_mouseTarget = PointInRect(CloseRect(), pt) ? TargetClose : TargetBackground;
            GetCursorPos(&g_downPoint);
            RECT windowRect = {};
            GetWindowRect(hwnd, &windowRect);
            g_downWindowPoint.x = windowRect.left;
            g_downWindowPoint.y = windowRect.top;

            if (g_mouseTarget == TargetClose)
            {
                g_closePressed = true;
                InvalidateCloseButton(hwnd);
            }

            return 0;
        }

        case WM_LBUTTONUP:
        {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            MouseTarget target = g_mouseTarget;
            bool dragged = g_dragged;
            bool closeClick = target == TargetClose && PointInRect(CloseRect(), pt);

            g_mouseDown = false;
            g_dragged = false;
            g_mouseTarget = TargetNone;
            g_closePressed = false;
            ReleaseCapture();
            InvalidateCloseButton(hwnd);

            if (closeClick)
            {
                DestroyWindow(hwnd);
                return 0;
            }

            if (target == TargetBackground && !dragged && pt.x >= 0 && pt.x < kToolWidth && pt.y >= 0 && pt.y < kToolHeight)
            {
                ToggleRegion(hwnd);
            }

            return 0;
        }

        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE)
            {
                DestroyWindow(hwnd);
                return 0;
            }
            break;

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;
        }

        return DefWindowProcW(hwnd, message, wParam, lParam);
    }

    void SetDpiAware()
    {
        HMODULE user32 = LoadLibraryW(L"user32.dll");
        if (user32 != nullptr)
        {
            typedef BOOL (WINAPI *SetProcessDpiAwarenessContextProc)(HANDLE);
            SetProcessDpiAwarenessContextProc setProcessDpiAwarenessContext =
                reinterpret_cast<SetProcessDpiAwarenessContextProc>(GetProcAddress(user32, "SetProcessDpiAwarenessContext"));

            if (setProcessDpiAwarenessContext != nullptr)
            {
                setProcessDpiAwarenessContext(reinterpret_cast<HANDLE>(-4));
                FreeLibrary(user32);
                return;
            }

            FreeLibrary(user32);
        }

        SetProcessDPIAware();
    }

    POINT InitialWindowPosition()
    {
        RECT workArea = {};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);

        POINT pt = {};
        pt.x = workArea.left + ((workArea.right - workArea.left) - kToolWidth) / 2;
        pt.y = workArea.top + ((workArea.bottom - workArea.top) - kToolHeight) / 2;
        return pt;
    }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int)
{
    g_instance = instance;
    if (!OwnSingleInstance())
    {
        return 0;
    }

    SetDpiAware();

    HRESULT oleResult = OleInitialize(nullptr);

    GdiplusStartupInput startupInput = {};
    if (GdiplusStartup(&g_gdiplusToken, &startupInput, nullptr) != Ok)
    {
        if (SUCCEEDED(oleResult))
        {
            OleUninitialize();
        }
        ReleaseSingleInstance();
        return 1;
    }

    g_usImage = LoadResourceImage(IDR_US_GIF);
    g_vnImage = LoadResourceImage(IDR_VN_GIF);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP));
    wc.hIconSm = LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP));
    wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(WHITE_BRUSH));
    wc.lpszClassName = kClassName;

    if (RegisterClassExW(&wc) == 0)
    {
        ReleaseResourceImage(&g_usImage);
        ReleaseResourceImage(&g_vnImage);
        GdiplusShutdown(g_gdiplusToken);
        if (SUCCEEDED(oleResult))
        {
            OleUninitialize();
        }
        ReleaseSingleInstance();
        return 1;
    }

    POINT position = InitialWindowPosition();
    HWND hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
        kClassName,
        L"RegionToggle",
        WS_POPUP,
        position.x,
        position.y,
        kToolWidth,
        kToolHeight,
        nullptr,
        nullptr,
        instance,
        nullptr);

    if (hwnd == nullptr)
    {
        ReleaseResourceImage(&g_usImage);
        ReleaseResourceImage(&g_vnImage);
        GdiplusShutdown(g_gdiplusToken);
        if (SUCCEEDED(oleResult))
        {
            OleUninitialize();
        }
        ReleaseSingleInstance();
        return 1;
    }

    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    ReleaseResourceImage(&g_usImage);
    ReleaseResourceImage(&g_vnImage);
    GdiplusShutdown(g_gdiplusToken);
    if (SUCCEEDED(oleResult))
    {
        OleUninitialize();
    }
    ReleaseSingleInstance();

    return static_cast<int>(msg.wParam);
}
