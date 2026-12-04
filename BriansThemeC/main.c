#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <strsafe.h>
#include <stdlib.h>
#include <wchar.h>

#define APP_TITLE L"Brian's Theme"
#define MAIN_CLASS L"BriansThemeMainWindow"
#define PREFS_CLASS L"BriansThemePreferencesWindow"
#define TIMER_ID 1
#define STATUS_HEIGHT 54

#define IDM_PREFERENCES 1001
#define IDM_EXIT 1002
#define IDM_ABOUT 1003

#define ID_FOLLOW_SYSTEM 2001
#define ID_LIGHT_THEME 2002
#define ID_DARK_THEME 2003
#define ID_LIGHT_BG 2010
#define ID_LIGHT_FG 2011
#define ID_DARK_BG 2012
#define ID_DARK_FG 2013
#define ID_SEGMENT_DELAY 2020
#define ID_PATTERN_PAUSE 2021
#define ID_OK 2030
#define ID_CANCEL 2031

typedef struct AppSettings {
    COLORREF lightBackground;
    COLORREF lightForeground;
    COLORREF darkBackground;
    COLORREF darkForeground;
    BOOL followSystemTheme;
    BOOL lightTheme;
    int segmentDelayMs;
    int patternPauseMs;
} AppSettings;

static HWND g_mainWindow;
static HWND g_preferencesWindow;
static AppSettings g_settings;
static AppSettings g_preferencesDraft;
static wchar_t g_settingsPath[MAX_PATH];
static COLORREF g_customColors[16];
static BOOL g_showTitle = TRUE;
static BOOL g_animating;
static int g_step = 3;
static int g_centerX = 140;
static int g_centerY = 80;
static int g_segmentCount;
static int g_segmentsDrawn;
static ULONGLONG g_patternFinishedAt;

static COLORREF CurrentBackground(void)
{
    return g_settings.lightTheme ? g_settings.lightBackground : g_settings.darkBackground;
}

static COLORREF CurrentForeground(void)
{
    return g_settings.lightTheme ? g_settings.lightForeground : g_settings.darkForeground;
}

static BOOL ReadSystemTheme(void)
{
    DWORD value = 1;
    DWORD size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER,
                     L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &value, &size) == ERROR_SUCCESS)
        return value != 0;
    return TRUE;
}

static int ClampInt(int value, int minimum, int maximum)
{
    if (value < minimum)
        return minimum;
    if (value > maximum)
        return maximum;
    return value;
}

static void LoadSettings(void)
{
    wchar_t appData[MAX_PATH];
    DWORD length = GetEnvironmentVariableW(L"APPDATA", appData, ARRAYSIZE(appData));

    g_settings.lightBackground = RGB(255, 255, 255);
    g_settings.lightForeground = RGB(0, 0, 0);
    g_settings.darkBackground = RGB(0, 0, 0);
    g_settings.darkForeground = RGB(255, 255, 255);
    g_settings.followSystemTheme = TRUE;
    g_settings.lightTheme = TRUE;
    g_settings.segmentDelayMs = 12;
    g_settings.patternPauseMs = 1600;
    g_settingsPath[0] = L'\0';

    if (length == 0 || length >= ARRAYSIZE(appData))
        return;

    wchar_t directory[MAX_PATH];
    if (FAILED(StringCchPrintfW(directory, ARRAYSIZE(directory), L"%s\\BriansThemeC", appData)))
        return;
    if (!CreateDirectoryW(directory, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
        return;
    if (FAILED(StringCchPrintfW(g_settingsPath, ARRAYSIZE(g_settingsPath),
                                L"%s\\settings.ini", directory)))
        g_settingsPath[0] = L'\0';

    if (g_settingsPath[0] == L'\0')
        return;

    g_settings.lightBackground = (COLORREF)GetPrivateProfileIntW(
        L"Colors", L"LightBackground", (int)g_settings.lightBackground, g_settingsPath) & 0xFFFFFF;
    g_settings.lightForeground = (COLORREF)GetPrivateProfileIntW(
        L"Colors", L"LightForeground", (int)g_settings.lightForeground, g_settingsPath) & 0xFFFFFF;
    g_settings.darkBackground = (COLORREF)GetPrivateProfileIntW(
        L"Colors", L"DarkBackground", (int)g_settings.darkBackground, g_settingsPath) & 0xFFFFFF;
    g_settings.darkForeground = (COLORREF)GetPrivateProfileIntW(
        L"Colors", L"DarkForeground", (int)g_settings.darkForeground, g_settingsPath) & 0xFFFFFF;
    g_settings.followSystemTheme = GetPrivateProfileIntW(
        L"Preferences", L"FollowSystemTheme", g_settings.followSystemTheme, g_settingsPath) != 0;
    g_settings.lightTheme = GetPrivateProfileIntW(
        L"Preferences", L"LightTheme", g_settings.lightTheme, g_settingsPath) != 0;
    g_settings.segmentDelayMs = ClampInt(GetPrivateProfileIntW(
        L"Preferences", L"SegmentDelayMs", g_settings.segmentDelayMs, g_settingsPath), 0, 1000);
    g_settings.patternPauseMs = ClampInt(GetPrivateProfileIntW(
        L"Preferences", L"PatternPauseMs", g_settings.patternPauseMs, g_settingsPath), 0, 5000);

    if (g_settings.followSystemTheme)
        g_settings.lightTheme = ReadSystemTheme();
}

static BOOL SaveInteger(const wchar_t *section, const wchar_t *key, int value)
{
    wchar_t text[24];
    if (g_settingsPath[0] == L'\0' ||
        FAILED(StringCchPrintfW(text, ARRAYSIZE(text), L"%d", value)))
        return FALSE;
    return WritePrivateProfileStringW(section, key, text, g_settingsPath);
}

static BOOL SaveSettings(void)
{
    if (g_settingsPath[0] == L'\0')
        return FALSE;
    return SaveInteger(L"Colors", L"LightBackground", (int)g_settings.lightBackground) &&
           SaveInteger(L"Colors", L"LightForeground", (int)g_settings.lightForeground) &&
           SaveInteger(L"Colors", L"DarkBackground", (int)g_settings.darkBackground) &&
           SaveInteger(L"Colors", L"DarkForeground", (int)g_settings.darkForeground) &&
           SaveInteger(L"Preferences", L"FollowSystemTheme", g_settings.followSystemTheme) &&
           SaveInteger(L"Preferences", L"LightTheme", g_settings.lightTheme) &&
           SaveInteger(L"Preferences", L"SegmentDelayMs", g_settings.segmentDelayMs) &&
           SaveInteger(L"Preferences", L"PatternPauseMs", g_settings.patternPauseMs);
}

static void StartPattern(void)
{
    int xCount;
    int yCount;

    g_step = 2 + rand() % 3;
    g_centerX = rand() % 280;
    g_centerY = rand() % 160;
    xCount = 278 / g_step + 1;
    yCount = 158 / g_step + 1;
    g_segmentCount = 4 * (xCount + yCount);
    g_segmentsDrawn = 0;
    g_patternFinishedAt = 0;
    InvalidateRect(g_mainWindow, NULL, FALSE);
}

static void DrawPatternSegment(HDC dc, const RECT *area, int index)
{
    int width = area->right - area->left;
    int height = area->bottom - area->top;
    int xCount = 278 / g_step + 1;
    int horizontalCount = xCount * 4;
    double scaleX;
    double scaleY;
    int xCenter;
    int yCenter;
    int x1;
    int y1;
    int x2;
    int y2;
    int group;
    int half;
    int coordinate;
    int side;
    COLORREF color;
    HPEN pen;
    HPEN oldPen;

    if (width <= 0 || height <= 0)
        return;

    scaleX = (double)width / 280.0;
    scaleY = (double)height / 160.0;
    xCenter = area->left + (int)(g_centerX * scaleX);
    yCenter = area->top + (int)(g_centerY * scaleY);

    if (index < horizontalCount) {
        group = index / 2;
        half = index % 2;
        coordinate = (group / 2) * g_step;
        side = group % 2;
        color = side == 0 ? CurrentForeground() : CurrentBackground();
        if (half == 0) {
            x1 = area->left + (int)((coordinate + side) * scaleX);
            y1 = area->top;
            x2 = xCenter;
            y2 = yCenter;
        } else {
            x1 = xCenter;
            y1 = yCenter;
            x2 = area->left + (int)((279 - coordinate - side) * scaleX);
            y2 = area->bottom - 1;
        }
    } else {
        int verticalIndex = index - horizontalCount;
        group = verticalIndex / 2;
        half = verticalIndex % 2;
        coordinate = (group / 2) * g_step;
        side = group % 2;
        color = side == 0 ? CurrentForeground() : CurrentBackground();
        if (half == 0) {
            x1 = area->right - 1;
            y1 = area->top + (int)((coordinate + side) * scaleY);
            x2 = xCenter;
            y2 = yCenter;
        } else {
            x1 = xCenter;
            y1 = yCenter;
            x2 = area->left;
            y2 = area->top + (int)((159 - coordinate - side) * scaleY);
        }
    }

    pen = CreatePen(PS_SOLID, 1, color);
    if (pen == NULL)
        return;
    oldPen = (HPEN)SelectObject(dc, pen);
    MoveToEx(dc, x1, y1, NULL);
    LineTo(dc, x2, y2);
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

static void DrawCenteredText(HDC dc, const wchar_t *text, int y, int height,
                             int pointSize, int weight, COLORREF color, int width)
{
    HFONT font = CreateFontW(-MulDiv(pointSize, GetDeviceCaps(dc, LOGPIXELSY), 72),
                             0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT oldFont = (HFONT)SelectObject(dc, font);
    RECT rect;
    SetTextColor(dc, color);
    rect.left = 0;
    rect.top = y;
    rect.right = width;
    rect.bottom = y + height;
    DrawTextW(dc, text, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, oldFont);
    DeleteObject(font);
}

static void PaintMainWindow(HWND window, HDC dc)
{
    RECT client;
    RECT drawing;
    RECT status;
    HBRUSH background;
    HBRUSH statusBrush;
    COLORREF foreground = CurrentForeground();

    GetClientRect(window, &client);
    drawing = client;
    drawing.bottom -= STATUS_HEIGHT;
    if (drawing.bottom < drawing.top)
        drawing.bottom = drawing.top;
    status = client;
    status.top = drawing.bottom;

    background = CreateSolidBrush(CurrentBackground());
    FillRect(dc, &drawing, background);
    DeleteObject(background);

    if (g_showTitle) {
        int areaHeight = drawing.bottom - drawing.top;
        DrawCenteredText(dc, L"BRIAN'S THEME", (int)(areaHeight * 0.16), 64,
                         28, FW_BOLD, foreground, client.right);
        DrawCenteredText(dc, L"BY", (int)(areaHeight * 0.40), 40,
                         15, FW_NORMAL, foreground, client.right);
        DrawCenteredText(dc, L"BRIAN HOWARD", (int)(areaHeight * 0.48), 40,
                         13, FW_NORMAL, foreground, client.right);
        DrawCenteredText(dc, L"COPYRIGHT 1979, APPLE COMPUTER INC.",
                         (int)(areaHeight * 0.60), 40, 13, FW_NORMAL,
                         foreground, client.right);
        DrawCenteredText(dc, L"PRESS ENTER TO CONTINUE...",
                         (int)(areaHeight * 0.78), 40, 13, FW_NORMAL,
                         foreground, client.right);
    } else {
        int index;
        SetBkMode(dc, TRANSPARENT);
        for (index = 0; index < g_segmentsDrawn; ++index)
            DrawPatternSegment(dc, &drawing, index);
    }

    statusBrush = CreateSolidBrush(g_settings.lightTheme ? GetSysColor(COLOR_BTNFACE) : RGB(30, 30, 30));
    FillRect(dc, &status, statusBrush);
    DeleteObject(statusBrush);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, foreground);
    if (g_showTitle) {
        DrawTextW(dc, L"Press Enter to continue...", -1, &status,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    } else {
        wchar_t message[96];
        StringCchPrintfW(message, ARRAYSIZE(message),
                         L"STEPPING BY %d\r\nPress Escape to return to the title", g_step);
        DrawTextW(dc, message, -1, &status,
                  DT_CENTER | DT_VCENTER | DT_WORDBREAK | DT_NOPREFIX);
    }
}

static void UpdateColorButton(HWND window, int id, COLORREF color)
{
    wchar_t text[48];
    wchar_t *name;

    switch (id) {
    case ID_LIGHT_BG: name = L"Light background"; break;
    case ID_LIGHT_FG: name = L"Light foreground"; break;
    case ID_DARK_BG: name = L"Dark background"; break;
    default: name = L"Dark foreground"; break;
    }
    StringCchPrintfW(text, ARRAYSIZE(text), L"%s  (#%02X%02X%02X)",
                     name, GetRValue(color), GetGValue(color), GetBValue(color));
    SetWindowTextW(GetDlgItem(window, id), text);
}

static HWND CreateChild(HWND parent, const wchar_t *className, const wchar_t *text,
                        DWORD style, int x, int y, int width, int height, int id)
{
    HWND control = CreateWindowExW(0, className, text,
                                   WS_CHILD | WS_VISIBLE | style,
                                   x, y, width, height, parent,
                                   (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    if (control != NULL)
        SendMessageW(control, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    return control;
}

static BOOL CreatePreferencesControls(HWND window)
{
    if (CreateChild(window, L"BUTTON", L"Follow Windows theme", BS_AUTOCHECKBOX | WS_TABSTOP,
                    18, 16, 260, 26, ID_FOLLOW_SYSTEM) == NULL ||
        CreateChild(window, L"BUTTON", L"Light theme", BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP,
                    18, 50, 130, 24, ID_LIGHT_THEME) == NULL ||
        CreateChild(window, L"BUTTON", L"Dark theme", BS_AUTORADIOBUTTON | WS_TABSTOP,
                    165, 50, 130, 24, ID_DARK_THEME) == NULL ||
        CreateChild(window, L"STATIC", L"Light palette", 0, 18, 86, 220, 22, -1) == NULL ||
        CreateChild(window, L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP,
                    18, 110, 365, 32, ID_LIGHT_BG) == NULL ||
        CreateChild(window, L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP,
                    18, 146, 365, 32, ID_LIGHT_FG) == NULL ||
        CreateChild(window, L"STATIC", L"Dark palette", 0, 18, 190, 220, 22, -1) == NULL ||
        CreateChild(window, L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP,
                    18, 214, 365, 32, ID_DARK_BG) == NULL ||
        CreateChild(window, L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP,
                    18, 250, 365, 32, ID_DARK_FG) == NULL ||
        CreateChild(window, L"STATIC", L"Segment delay (ms)", 0, 18, 294, 120, 22, -1) == NULL ||
        CreateChild(window, L"EDIT", L"", ES_NUMBER | WS_TABSTOP | WS_BORDER,
                    145, 292, 70, 24, ID_SEGMENT_DELAY) == NULL ||
        CreateChild(window, L"STATIC", L"Pattern pause (ms)", 0, 225, 294, 120, 22, -1) == NULL ||
        CreateChild(window, L"EDIT", L"", ES_NUMBER | WS_TABSTOP | WS_BORDER,
                    335, 292, 70, 24, ID_PATTERN_PAUSE) == NULL ||
        CreateChild(window, L"BUTTON", L"OK", BS_DEFPUSHBUTTON | WS_TABSTOP,
                    222, 338, 82, 30, ID_OK) == NULL ||
        CreateChild(window, L"BUTTON", L"Cancel", BS_PUSHBUTTON | WS_TABSTOP,
                    312, 338, 92, 30, ID_CANCEL) == NULL)
        return FALSE;
    return TRUE;
}

static void SyncPreferencesControls(HWND window)
{
    wchar_t value[24];
    SendMessageW(GetDlgItem(window, ID_FOLLOW_SYSTEM), BM_SETCHECK,
                 g_preferencesDraft.followSystemTheme ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(GetDlgItem(window, ID_LIGHT_THEME), BM_SETCHECK,
                 g_preferencesDraft.lightTheme ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(GetDlgItem(window, ID_DARK_THEME), BM_SETCHECK,
                 g_preferencesDraft.lightTheme ? BST_UNCHECKED : BST_CHECKED, 0);
    StringCchPrintfW(value, ARRAYSIZE(value), L"%d", g_preferencesDraft.segmentDelayMs);
    SetWindowTextW(GetDlgItem(window, ID_SEGMENT_DELAY), value);
    StringCchPrintfW(value, ARRAYSIZE(value), L"%d", g_preferencesDraft.patternPauseMs);
    SetWindowTextW(GetDlgItem(window, ID_PATTERN_PAUSE), value);
    UpdateColorButton(window, ID_LIGHT_BG, g_preferencesDraft.lightBackground);
    UpdateColorButton(window, ID_LIGHT_FG, g_preferencesDraft.lightForeground);
    UpdateColorButton(window, ID_DARK_BG, g_preferencesDraft.darkBackground);
    UpdateColorButton(window, ID_DARK_FG, g_preferencesDraft.darkForeground);
}

static COLORREF *DraftColorForId(int id)
{
    switch (id) {
    case ID_LIGHT_BG: return &g_preferencesDraft.lightBackground;
    case ID_LIGHT_FG: return &g_preferencesDraft.lightForeground;
    case ID_DARK_BG: return &g_preferencesDraft.darkBackground;
    case ID_DARK_FG: return &g_preferencesDraft.darkForeground;
    default: return NULL;
    }
}

static void ChooseDraftColor(HWND window, int id)
{
    COLORREF *target = DraftColorForId(id);
    CHOOSECOLORW dialog;
    if (target == NULL)
        return;
    ZeroMemory(&dialog, sizeof(dialog));
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = window;
    dialog.rgbResult = *target;
    dialog.lpCustColors = g_customColors;
    dialog.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&dialog)) {
        *target = dialog.rgbResult;
        UpdateColorButton(window, id, *target);
    }
}

static BOOL ReadNumber(HWND window, int id, int minimum, int maximum, int *result)
{
    wchar_t text[32];
    wchar_t *end;
    long value;
    if (GetWindowTextW(GetDlgItem(window, id), text, ARRAYSIZE(text)) == 0)
        return FALSE;
    value = wcstol(text, &end, 10);
    if (*end != L'\0' || value < minimum || value > maximum)
        return FALSE;
    *result = (int)value;
    return TRUE;
}

static void ClosePreferences(HWND window, BOOL apply)
{
    if (apply) {
        int segmentDelay;
        int patternPause;
        if (!ReadNumber(window, ID_SEGMENT_DELAY, 0, 1000, &segmentDelay) ||
            !ReadNumber(window, ID_PATTERN_PAUSE, 0, 5000, &patternPause)) {
            MessageBoxW(window, L"Enter a segment delay from 0 to 1000 and a pattern pause from 0 to 5000.",
                        APP_TITLE, MB_OK | MB_ICONWARNING);
            return;
        }
        g_preferencesDraft.followSystemTheme =
            SendMessageW(GetDlgItem(window, ID_FOLLOW_SYSTEM), BM_GETCHECK, 0, 0) == BST_CHECKED;
        g_preferencesDraft.lightTheme =
            SendMessageW(GetDlgItem(window, ID_LIGHT_THEME), BM_GETCHECK, 0, 0) == BST_CHECKED;
        g_preferencesDraft.segmentDelayMs = segmentDelay;
        g_preferencesDraft.patternPauseMs = patternPause;
        g_settings = g_preferencesDraft;
        if (g_settings.followSystemTheme)
            g_settings.lightTheme = ReadSystemTheme();
        if (!SaveSettings())
            MessageBoxW(window, L"Preferences were applied, but could not be saved.",
                        APP_TITLE, MB_OK | MB_ICONWARNING);
        if (g_animating) {
            SetTimer(g_mainWindow, TIMER_ID, (UINT)(g_settings.segmentDelayMs > 0
                       ? g_settings.segmentDelayMs : 1), NULL);
            InvalidateRect(g_mainWindow, NULL, FALSE);
        }
    }
    DestroyWindow(window);
}

static LRESULT CALLBACK PreferencesWindowProc(HWND window, UINT message,
                                               WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_CREATE:
        if (!CreatePreferencesControls(window))
            return -1;
        SyncPreferencesControls(window);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case ID_LIGHT_BG:
        case ID_LIGHT_FG:
        case ID_DARK_BG:
        case ID_DARK_FG:
            if (HIWORD(wParam) == BN_CLICKED)
                ChooseDraftColor(window, LOWORD(wParam));
            return 0;
        case ID_OK:
            ClosePreferences(window, TRUE);
            return 0;
        case ID_CANCEL:
            ClosePreferences(window, FALSE);
            return 0;
        }
        break;
    case WM_CLOSE:
        ClosePreferences(window, FALSE);
        return 0;
    case WM_NCDESTROY:
        g_preferencesWindow = NULL;
        if (g_mainWindow != NULL && IsWindow(g_mainWindow)) {
            EnableWindow(g_mainWindow, TRUE);
            SetForegroundWindow(g_mainWindow);
        }
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

static void OpenPreferences(HWND owner)
{
    if (g_preferencesWindow != NULL) {
        SetForegroundWindow(g_preferencesWindow);
        return;
    }
    g_preferencesDraft = g_settings;
    g_preferencesWindow = CreateWindowExW(
        WS_EX_DLGMODALFRAME, PREFS_CLASS, L"Brian's Theme Preferences",
        WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 440, 420,
        owner, NULL, GetModuleHandleW(NULL), NULL);
    if (g_preferencesWindow == NULL) {
        MessageBoxW(owner, L"Could not open Preferences.", APP_TITLE, MB_OK | MB_ICONERROR);
        return;
    }
    EnableWindow(owner, FALSE);
    ShowWindow(g_preferencesWindow, SW_SHOW);
    UpdateWindow(g_preferencesWindow);
}

static void StartAnimation(HWND window)
{
    g_showTitle = FALSE;
    g_animating = TRUE;
    StartPattern();
    if (SetTimer(window, TIMER_ID, (UINT)(g_settings.segmentDelayMs > 0
               ? g_settings.segmentDelayMs : 1), NULL) == 0) {
        g_animating = FALSE;
        g_showTitle = TRUE;
        MessageBoxW(window, L"Could not start the animation timer.", APP_TITLE,
                    MB_OK | MB_ICONERROR);
    }
    InvalidateRect(window, NULL, FALSE);
}

static void StopAnimation(HWND window)
{
    KillTimer(window, TIMER_ID);
    g_animating = FALSE;
    g_showTitle = TRUE;
    g_segmentsDrawn = 0;
    InvalidateRect(window, NULL, FALSE);
}

static HMENU CreateMainMenu(void)
{
    HMENU menu = CreateMenu();
    HMENU settingsMenu = CreatePopupMenu();
    HMENU helpMenu = CreatePopupMenu();
    if (menu == NULL || settingsMenu == NULL || helpMenu == NULL)
        return NULL;
    AppendMenuW(settingsMenu, MF_STRING, IDM_PREFERENCES, L"Preferences...");
    AppendMenuW(settingsMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(settingsMenu, MF_STRING, IDM_EXIT, L"Exit");
    AppendMenuW(helpMenu, MF_STRING, IDM_ABOUT, L"About");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)settingsMenu, L"Settings");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)helpMenu, L"Help");
    return menu;
}

static LRESULT CALLBACK MainWindowProc(HWND window, UINT message,
                                       WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_KEYDOWN:
        if (g_showTitle && wParam == VK_RETURN) {
            StartAnimation(window);
            return 0;
        }
        if (!g_showTitle && wParam == VK_ESCAPE) {
            StopAnimation(window);
            return 0;
        }
        break;
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDM_PREFERENCES:
            OpenPreferences(window);
            return 0;
        case IDM_EXIT:
            DestroyWindow(window);
            return 0;
        case IDM_ABOUT:
            MessageBoxW(window,
                        L"Brian's Theme\n\nA small demo application.\n\nAuthor: Brian Howard\n"
                        L"Copyright 1979, Apple Computer Inc.\nNative C + Win32 edition",
                        APP_TITLE, MB_OK | MB_ICONINFORMATION);
            return 0;
        }
        break;
    case WM_TIMER:
        if (wParam == TIMER_ID && g_animating) {
            if (g_segmentsDrawn < g_segmentCount) {
                ++g_segmentsDrawn;
                if (g_segmentsDrawn == g_segmentCount)
                    g_patternFinishedAt = GetTickCount64();
                InvalidateRect(window, NULL, FALSE);
            } else if (GetTickCount64() - g_patternFinishedAt >=
                       (ULONGLONG)g_settings.patternPauseMs) {
                StartPattern();
            }
            return 0;
        }
        break;
    case WM_SETTINGCHANGE:
        if (g_settings.followSystemTheme) {
            g_settings.lightTheme = ReadSystemTheme();
            InvalidateRect(window, NULL, FALSE);
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
    {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        PaintMainWindow(window, dc);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        if (g_preferencesWindow != NULL)
            DestroyWindow(g_preferencesWindow);
        KillTimer(window, TIMER_ID);
        if (!SaveSettings())
            MessageBoxW(window, L"Could not save preferences to the application settings file.",
                        APP_TITLE, MB_OK | MB_ICONWARNING);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previousInstance,
                    PWSTR commandLine, int showCommand)
{
    WNDCLASSEXW mainClass;
    WNDCLASSEXW preferencesClass;
    HWND window;
    MSG message;
    HMENU menu;
    int messageResult;
    (void)previousInstance;
    (void)commandLine;

    srand((unsigned int)GetTickCount());
    LoadSettings();

    ZeroMemory(&mainClass, sizeof(mainClass));
    mainClass.cbSize = sizeof(mainClass);
    mainClass.lpfnWndProc = MainWindowProc;
    mainClass.hInstance = instance;
    mainClass.hCursor = LoadCursorW(NULL, IDC_ARROW);
    mainClass.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    mainClass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    mainClass.lpszClassName = MAIN_CLASS;
    if (!RegisterClassExW(&mainClass)) {
        MessageBoxW(NULL, L"Could not register the main window class.", APP_TITLE,
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    ZeroMemory(&preferencesClass, sizeof(preferencesClass));
    preferencesClass.cbSize = sizeof(preferencesClass);
    preferencesClass.lpfnWndProc = PreferencesWindowProc;
    preferencesClass.hInstance = instance;
    preferencesClass.hCursor = LoadCursorW(NULL, IDC_ARROW);
    preferencesClass.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    preferencesClass.lpszClassName = PREFS_CLASS;
    if (!RegisterClassExW(&preferencesClass)) {
        MessageBoxW(NULL, L"Could not register the Preferences window class.", APP_TITLE,
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    menu = CreateMainMenu();
    if (menu == NULL) {
        MessageBoxW(NULL, L"Could not create the application menu.", APP_TITLE,
                    MB_OK | MB_ICONERROR);
        return 1;
    }
    window = CreateWindowExW(0, MAIN_CLASS, APP_TITLE, WS_OVERLAPPEDWINDOW,
                            CW_USEDEFAULT, CW_USEDEFAULT, 900, 680,
                            NULL, menu, instance, NULL);
    if (window == NULL) {
        DestroyMenu(menu);
        MessageBoxW(NULL, L"Could not create the application window.", APP_TITLE,
                    MB_OK | MB_ICONERROR);
        return 1;
    }
    g_mainWindow = window;
    ShowWindow(window, showCommand);
    UpdateWindow(window);

    while ((messageResult = (int)GetMessageW(&message, NULL, 0, 0)) > 0) {
        if (g_preferencesWindow == NULL ||
            !IsDialogMessageW(g_preferencesWindow, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (messageResult == -1)
        return 1;
    return (int)message.wParam;
}
