#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <stdint.h>

static HWND volatile listener;

void jm_app_listen(uint64_t window) {
    listener = (HWND)(uintptr_t)window;
}

void jm_app_wake(void) {
    HWND window = listener;
    if (window) PostMessageW(window, WM_NULL, 0, 0);
}

static LRESULT CALLBACK hold_size(HWND window, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR id, DWORD_PTR data) {
    if (message == WM_NCDESTROY) RemoveWindowSubclass(window, hold_size, id);
    LRESULT result = DefSubclassProc(window, message, wparam, lparam);
    if (message == WM_NCHITTEST && ((result >= HTLEFT && result <= HTBOTTOMRIGHT) || result == HTGROWBOX)) return HTBORDER;
    return result;
}

void jm_app_own(uint64_t child, uint64_t owner) {
    HWND window = (HWND)(uintptr_t)child;
    HWND parent = (HWND)(uintptr_t)owner;
    SetWindowLongPtrW(window, GWLP_HWNDPARENT, (LONG_PTR)parent);
    SetWindowLongPtrW(window, GWL_STYLE, GetWindowLongPtrW(window, GWL_STYLE) & ~(WS_MINIMIZEBOX | WS_MAXIMIZEBOX));
    SetWindowSubclass(window, hold_size, 1, 0);
    HMENU menu = GetSystemMenu(window, FALSE);
    DeleteMenu(menu, SC_SIZE, MF_BYCOMMAND);
    DeleteMenu(menu, SC_MINIMIZE, MF_BYCOMMAND);
    DeleteMenu(menu, SC_MAXIMIZE, MF_BYCOMMAND);
    DeleteMenu(menu, SC_RESTORE, MF_BYCOMMAND);
    RECT inner, outer, over;
    GetClientRect(window, &inner);
    GetWindowRect(window, &outer);
    GetWindowRect(parent, &over);
    int w = outer.right - outer.left, h = outer.bottom - outer.top;
    int x = over.left + (over.right - over.left - w) / 2;
    int y = over.top + (over.bottom - over.top - h) / 2;
    MONITORINFO info = { sizeof(info) };
    if (GetMonitorInfoW(MonitorFromWindow(parent, MONITOR_DEFAULTTONEAREST), &info)) {
        if (x + w > info.rcWork.right) x = info.rcWork.right - w;
        if (y + h > info.rcWork.bottom) y = info.rcWork.bottom - h;
        if (x < info.rcWork.left) x = info.rcWork.left;
        if (y < info.rcWork.top) y = info.rcWork.top;
    }
    SetWindowPos(window, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE);
    EnableWindow(parent, FALSE);
    SetForegroundWindow(window);
}

void jm_app_release(uint64_t owner) {
    HWND window = (HWND)(uintptr_t)owner;
    EnableWindow(window, TRUE);
    SetForegroundWindow(window);
}

void jm_app_edge(uint64_t handle, uint32_t color, uint32_t slight) {
    HWND window = (HWND)(uintptr_t)handle;
    DWM_WINDOW_CORNER_PREFERENCE corner = slight ? DWMWCP_ROUNDSMALL : DWMWCP_ROUND;
    COLORREF edge = RGB((color >> 16) & 255, (color >> 8) & 255, color & 255);
    DwmSetWindowAttribute(window, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
    DwmSetWindowAttribute(window, DWMWA_BORDER_COLOR, &edge, sizeof(edge));
}

uint32_t jm_app_accent(uint32_t step) {
    uint8_t shades[32];
    DWORD size = sizeof(shades);
    if (step > 7 || RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentPalette",
            RRF_RT_REG_BINARY, NULL, shades, &size) != ERROR_SUCCESS || size != sizeof(shades)) return 0;
    const uint8_t* shade = shades + step * 4;
    return 0xFF000000u | (uint32_t)shade[0] << 16 | (uint32_t)shade[1] << 8 | shade[2];
}

uint32_t jm_app_desktop(uint8_t* out, size_t cap) {
    PWSTR path = NULL;
    uint32_t len = 0;
    if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_Desktop, 0, NULL, &path)))
        len = (uint32_t)WideCharToMultiByte(CP_UTF8, 0, path, -1, (char*)out, (int)cap, NULL, NULL);
    CoTaskMemFree(path);
    return len ? len - 1 : 0;
}

void jm_app_leave(uint32_t code) {
    TerminateProcess(GetCurrentProcess(), code);
}

void jm_app_origin(uint64_t handle, int32_t* x, int32_t* y) {
    POINT at = { 0, 0 };
    ClientToScreen((HWND)(uintptr_t)handle, &at);
    *x = at.x;
    *y = at.y;
}
