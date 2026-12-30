#include "shim.h"

#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>

static HWND volatile wake_window;

wchar_t* jm_copy(const wchar_t* text) {
    size_t size = (wcslen(text) + 1) * sizeof(wchar_t);
    wchar_t* copy = (wchar_t*)malloc(size);
    if (copy) memcpy(copy, text, size);
    return copy;
}

void jm_wipe(wchar_t* text) {
    if (!text) return;
    SecureZeroMemory(text, wcslen(text) * sizeof(wchar_t));
    free(text);
}

void jm_wake(void) {
    HWND window = wake_window;
    if (window) PostMessageW(window, WM_NULL, 0, 0);
}

void jm_win32_wake_window(uint64_t window) {
    wake_window = (HWND)(uintptr_t)window;
}

void jm_error_text(DWORD code, wchar_t* out, size_t cap) {
    DWORD len = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, code, 0, out, (DWORD)cap, NULL);
    while (len > 0 && out[len - 1] <= L' ') len--;
    out[len] = L'\0';
    if (len == 0) _snwprintf(out, cap, L"Unknown error (0x%lx)", (unsigned long)code);
}

int32_t jm_win32_error_text(uint32_t code, uint8_t* out, size_t out_cap, uint64_t* out_len) {
    wchar_t text[1024];
    jm_error_text(code, text, 1024);
    return jm_utf8(text, (int)wcslen(text), out, out_cap, out_len);
}

static BOOL delete_at(const wchar_t* path) {
    DWORD kind = GetFileAttributesW(path);
    if (kind == INVALID_FILE_ATTRIBUTES) {
        DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
    }
    if (!(kind & FILE_ATTRIBUTE_DIRECTORY)) return DeleteFileW(path);
    if (kind & FILE_ATTRIBUTE_REPARSE_POINT) return RemoveDirectoryW(path);

    size_t len = wcslen(path);
    size_t cap = len + MAX_PATH + 2;
    wchar_t* child = (wchar_t*)malloc(cap * sizeof(wchar_t));
    if (!child) return FALSE;
    memcpy(child, path, len * sizeof(wchar_t));
    wcscpy(child + len, L"\\*");
    BOOL gone = TRUE;
    WIN32_FIND_DATAW found;
    HANDLE search = FindFirstFileW(child, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(found.cFileName, L".") == 0 || wcscmp(found.cFileName, L"..") == 0) continue;
            wcscpy(child + len + 1, found.cFileName);
            gone = delete_at(child);
        } while (gone && FindNextFileW(search, &found));
        FindClose(search);
    }
    free(child);
    return gone && RemoveDirectoryW(path);
}

BOOL jm_delete_tree(const wchar_t* folder) {
    DWORD len = GetFullPathNameW(folder, 0, NULL, NULL);
    if (len == 0) return FALSE;
    wchar_t* path = (wchar_t*)malloc(((size_t)len + 5) * sizeof(wchar_t));
    if (!path) return FALSE;
    wchar_t* full = path;
    if (wcsncmp(folder, L"\\\\", 2) != 0) {
        wcscpy(path, L"\\\\?\\");
        full = path + 4;
    }
    BOOL gone = GetFullPathNameW(folder, len, full, NULL) > 0 && delete_at(path);
    free(path);
    return gone;
}

void jm_win32_clear_profiles(const uint8_t* data, size_t data_len) {
    wchar_t* folder = jm_wide(data, data_len);
    if (!folder) return;
    size_t len = wcslen(folder);
    wchar_t* path = (wchar_t*)malloc((len + MAX_PATH + 2) * sizeof(wchar_t));
    if (path) {
        wcscpy(path, folder);
        wcscpy(path + len, L"\\login-*");
        WIN32_FIND_DATAW found;
        HANDLE search = FindFirstFileW(path, &found);
        if (search != INVALID_HANDLE_VALUE) {
            do {
                if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
                wcscpy(path + len + 1, found.cFileName);
                jm_delete_tree(path);
            } while (FindNextFileW(search, &found));
            FindClose(search);
        }
        free(path);
    }
    free(folder);
}

int32_t jm_win32_file_exists(const uint8_t* path, size_t path_len) {
    wchar_t* wpath = jm_wide(path, path_len);
    if (!wpath) return 0;
    DWORD kind = wpath[0] ? GetFileAttributesW(wpath) : INVALID_FILE_ATTRIBUTES;
    free(wpath);
    return kind != INVALID_FILE_ATTRIBUTES && !(kind & FILE_ATTRIBUTE_DIRECTORY);
}

uint32_t jm_win32_delete_file(const uint8_t* path, size_t path_len) {
    wchar_t* wpath = jm_wide(path, path_len);
    if (!wpath) return ERROR_NOT_ENOUGH_MEMORY;
    DWORD error = DeleteFileW(wpath) ? ERROR_SUCCESS : GetLastError();
    free(wpath);
    return error;
}

int32_t jm_win32_message_box(uint64_t owner, const uint8_t* text, size_t text_len, const uint8_t* title, size_t title_len, uint32_t style) {
    wchar_t* wtext = jm_wide(text, text_len);
    wchar_t* wtitle = jm_wide(title, title_len);
    HWND parent = (HWND)(uintptr_t)owner;
    int32_t answer = wtext && wtitle ? MessageBoxW(parent ? parent : GetActiveWindow(), wtext, wtitle, style) : 0;
    free(wtitle);
    free(wtext);
    return answer;
}

static int32_t shell_open(const wchar_t* target) {
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    SHELLEXECUTEINFOW start;
    memset(&start, 0, sizeof(start));
    start.cbSize = sizeof(start);
    start.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
    start.lpFile = target;
    start.nShow = SW_SHOWNORMAL;
    int32_t opened = ShellExecuteExW(&start) != 0;
    if (SUCCEEDED(com)) CoUninitialize();
    return opened;
}

int32_t jm_win32_open_url(const uint8_t* url, size_t url_len) {
    wchar_t* target = jm_wide(url, url_len);
    int32_t opened = target ? shell_open(target) : 0;
    free(target);
    return opened;
}

int32_t jm_win32_open_folder(const uint8_t* path, size_t path_len) {
    wchar_t* folder = jm_wide(path, path_len);
    int32_t opened = 0;
    if (folder && folder[0]) {
        SHCreateDirectoryExW(NULL, folder, NULL);
        size_t len = wcslen(folder);
        wchar_t* target = (wchar_t*)malloc((len + 2) * sizeof(wchar_t));
        if (target) {
            wcscpy(target, folder);
            if (target[len - 1] != L'\\' && target[len - 1] != L'/') wcscpy(target + len, L"\\");
            opened = shell_open(target);
            free(target);
        }
    }
    free(folder);
    return opened;
}

int32_t jm_win32_show_window(uint64_t handle, int32_t show) {
    HWND window = (HWND)(uintptr_t)handle;
    if (!IsWindow(window)) return 0;
    if (!show) {
        ShowWindow(window, SW_HIDE);
        return 1;
    }
    if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
    else if (!IsWindowVisible(window)) ShowWindow(window, SW_SHOW);
    SetForegroundWindow(window);
    return 1;
}

int32_t jm_win32_minimise_window(uint64_t handle, int32_t activate) {
    HWND window = (HWND)(uintptr_t)handle;
    if (!IsWindow(window)) return 0;
    ShowWindow(window, activate ? SW_MINIMIZE : SW_SHOWMINNOACTIVE);
    return 1;
}

int32_t jm_win32_activate_window(uint64_t handle) {
    HWND window = (HWND)(uintptr_t)handle;
    return IsWindow(window) && SetForegroundWindow(window);
}

int32_t jm_win32_window_visible(uint64_t handle) {
    return IsWindowVisible((HWND)(uintptr_t)handle) != 0;
}

int32_t jm_win32_window_minimised(uint64_t handle) {
    return IsIconic((HWND)(uintptr_t)handle) != 0;
}

static void put_rect(const RECT* from, int32_t* out) {
    out[0] = from->left;
    out[1] = from->top;
    out[2] = from->right - from->left;
    out[3] = from->bottom - from->top;
}

int32_t jm_win32_window_area(uint64_t handle, int32_t* out, size_t out_len) {
    RECT area;
    if (out_len < 4 || !GetWindowRect((HWND)(uintptr_t)handle, &area)) return 0;
    put_rect(&area, out);
    return 1;
}

void jm_win32_cursor(int32_t* x, int32_t* y) {
    POINT at = { 0, 0 };
    GetCursorPos(&at);
    *x = at.x;
    *y = at.y;
}

int32_t jm_win32_screen_at(int32_t x, int32_t y, int32_t* out, size_t out_len) {
    POINT at = { x, y };
    MONITORINFO info;
    memset(&info, 0, sizeof(info));
    info.cbSize = sizeof(info);
    if (out_len < 8 || !GetMonitorInfoW(MonitorFromPoint(at, MONITOR_DEFAULTTONEAREST), &info)) return 0;
    put_rect(&info.rcMonitor, out);
    put_rect(&info.rcWork, out + 4);
    return 1;
}

int32_t jm_win32_high_contrast(void) {
    HIGHCONTRASTW look;
    memset(&look, 0, sizeof(look));
    look.cbSize = sizeof(look);
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(look), &look, 0) && (look.dwFlags & HCF_HIGHCONTRASTON);
}

int32_t jm_win32_utc_stamp(uint8_t* out, size_t out_cap, uint64_t* out_len) {
    SYSTEMTIME now;
    wchar_t text[32];
    GetSystemTime(&now);
    int len = _snwprintf(text, 32, L"%04u%02u%02u-%02u%02u%02u", now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);
    return jm_utf8(text, len, out, out_cap, out_len);
}

typedef struct {
    const wchar_t* title;
    HWND found;
} Search;

static BOOL CALLBACK match_window(HWND window, LPARAM state) {
    Search* search = (Search*)state;
    DWORD process = 0;
    GetWindowThreadProcessId(window, &process);
    if (process != GetCurrentProcessId() || GetWindow(window, GW_OWNER)) return TRUE;
    wchar_t title[256];
    GetWindowTextW(window, title, 256);
    if (wcscmp(title, search->title) != 0) return TRUE;
    search->found = window;
    return FALSE;
}

uint64_t jm_win32_find_window(const uint8_t* title, size_t title_len) {
    Search search = { jm_wide(title, title_len), NULL };
    if (search.title) EnumWindows(match_window, (LPARAM)&search);
    free((void*)search.title);
    return (uint64_t)(uintptr_t)search.found;
}
