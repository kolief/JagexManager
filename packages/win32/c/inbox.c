#include "shim.h"

#include <shellapi.h>

#define INBOX_TRAY 0x8001
#define INBOX_SHOW (WM_APP + 10)
#define INBOX_HIDE (WM_APP + 11)
#define INBOX_TELL (WM_APP + 12)
#define INBOX_KEYS (WM_APP + 13)
#define INBOX_FREE (WM_APP + 14)
#define INBOX_QUIT (WM_APP + 15)
#define BALLOON_CLICK 0x0405
#define NOTE_CAP 64
#define KEY_COUNT 10

enum { NOTE_OPEN = 1, NOTE_MENU = 2, NOTE_BALLOON = 3, NOTE_KEY = 4, NOTE_LOOK = 5 };

typedef struct {
    int32_t kind;
    int32_t x;
    int32_t y;
} Note;

typedef struct {
    const wchar_t* title;
    const wchar_t* text;
} Balloon;

typedef struct {
    HWND window;
    HANDLE thread;
    HANDLE ready;
    CRITICAL_SECTION lock;
    Note notes[NOTE_CAP];
    int first;
    int count;
    HICON icon;
    UINT rebuilt;
    int wanted;
    int shown;
    int keys;
} Inbox;

static void inbox_push(Inbox* b, int kind, int x, int y) {
    EnterCriticalSection(&b->lock);
    if (b->count < NOTE_CAP) {
        Note* note = &b->notes[(b->first + b->count) % NOTE_CAP];
        note->kind = kind;
        note->x = x;
        note->y = y;
        b->count++;
    }
    LeaveCriticalSection(&b->lock);
    jm_wake();
}

static void tray_data(Inbox* b, NOTIFYICONDATAW* data) {
    memset(data, 0, sizeof(*data));
    data->cbSize = sizeof(*data);
    data->hWnd = b->window;
    data->uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data->uCallbackMessage = INBOX_TRAY;
    data->hIcon = b->icon;
    wcscpy(data->szTip, L"JagexManager");
}

static int tray_show(Inbox* b) {
    NOTIFYICONDATAW data;
    tray_data(b, &data);
    b->wanted = 1;
    if (!b->shown) b->shown = Shell_NotifyIconW(NIM_ADD, &data) || Shell_NotifyIconW(NIM_MODIFY, &data);
    return b->shown;
}

static int tray_hide(Inbox* b) {
    NOTIFYICONDATAW data;
    tray_data(b, &data);
    b->wanted = 0;
    b->shown = 0;
    Shell_NotifyIconW(NIM_DELETE, &data);
    return 1;
}

static int tray_tell(Inbox* b, const Balloon* balloon) {
    if (!b->shown) return 0;
    NOTIFYICONDATAW data;
    tray_data(b, &data);
    data.uFlags |= NIF_INFO;
    data.dwInfoFlags = NIIF_INFO;
    wcsncpy(data.szInfoTitle, balloon->title, 63);
    wcsncpy(data.szInfo, balloon->text, 255);
    return Shell_NotifyIconW(NIM_MODIFY, &data) != 0;
}

static int keys_take(Inbox* b) {
    int taken = 0;
    if (b->keys) return 0;
    b->keys = 1;
    for (int number = 0; number < KEY_COUNT; number++) {
        if (!RegisterHotKey(b->window, number + 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, (UINT)('0' + number))) {
            taken |= 1 << number;
        }
    }
    return taken;
}

static int keys_free(Inbox* b) {
    if (!b->keys) return 0;
    b->keys = 0;
    for (int number = 0; number < KEY_COUNT; number++) UnregisterHotKey(b->window, number + 1);
    return 1;
}

static LRESULT CALLBACK inbox_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    Inbox* b = (Inbox*)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (!b) return DefWindowProcW(window, message, wparam, lparam);
    if (message == b->rebuilt) {
        if (b->wanted) {
            b->shown = 0;
            tray_show(b);
        }
        return 0;
    }
    switch (message) {
    case INBOX_TRAY: {
        int kind = lparam == BALLOON_CLICK ? NOTE_BALLOON : lparam == WM_LBUTTONUP ? NOTE_OPEN : lparam == WM_RBUTTONUP ? NOTE_MENU : 0;
        if (kind) {
            POINT at = { 0, 0 };
            GetCursorPos(&at);
            inbox_push(b, kind, at.x, at.y);
        }
        return 0;
    }
    case WM_HOTKEY:
        if (wparam >= 1 && wparam <= KEY_COUNT) inbox_push(b, NOTE_KEY, (int)wparam - 1, 0);
        return 0;
    case WM_SETTINGCHANGE:
        if (wparam == SPI_SETHIGHCONTRAST || (lparam && wcscmp((const wchar_t*)lparam, L"ImmersiveColorSet") == 0)) {
            inbox_push(b, NOTE_LOOK, 0, 0);
        }
        return 0;
    case INBOX_SHOW:
        return tray_show(b);
    case INBOX_HIDE:
        return tray_hide(b);
    case INBOX_TELL:
        return tray_tell(b, (const Balloon*)lparam);
    case INBOX_KEYS:
        return keys_take(b);
    case INBOX_FREE:
        return keys_free(b);
    case INBOX_QUIT:
        keys_free(b);
        tray_hide(b);
        DestroyWindow(window);
        return 0;
    case WM_CLOSE:
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

static DWORD WINAPI inbox_run(void* state) {
    Inbox* b = (Inbox*)state;
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HINSTANCE self = GetModuleHandleW(NULL);
    WNDCLASSEXW kind;
    memset(&kind, 0, sizeof(kind));
    kind.cbSize = sizeof(kind);
    kind.lpfnWndProc = inbox_proc;
    kind.hInstance = self;
    kind.lpszClassName = L"JagexManager.Inbox";
    RegisterClassExW(&kind);
    b->rebuilt = RegisterWindowMessageW(L"TaskbarCreated");
    wchar_t* exe = (wchar_t*)calloc(32768, sizeof(wchar_t));
    if (exe && GetModuleFileNameW(NULL, exe, 32768) > 0) ExtractIconExW(exe, 0, NULL, &b->icon, 1);
    free(exe);

    b->window = CreateWindowExW(0, kind.lpszClassName, L"JagexManager tray", 0, 0, 0, 0, 0, NULL, NULL, self, NULL);
    if (b->window) SetWindowLongPtrW(b->window, GWLP_USERDATA, (LONG_PTR)b);
    SetEvent(b->ready);
    if (b->window) {
        MSG message;
        while (GetMessageW(&message, NULL, 0, 0) > 0) DispatchMessageW(&message);
    }
    if (b->icon) DestroyIcon(b->icon);
    return 0;
}

static void inbox_free(Inbox* b) {
    if (b->thread) CloseHandle(b->thread);
    if (b->ready) CloseHandle(b->ready);
    DeleteCriticalSection(&b->lock);
    free(b);
}

uint64_t jm_win32_inbox_open(void) {
    Inbox* b = (Inbox*)calloc(1, sizeof(Inbox));
    if (!b) return 0;
    InitializeCriticalSection(&b->lock);
    b->ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    b->thread = b->ready ? CreateThread(NULL, 0, inbox_run, b, 0, NULL) : NULL;
    if (b->thread) {
        WaitForSingleObject(b->ready, INFINITE);
        if (b->window) return (uint64_t)(uintptr_t)b;
        WaitForSingleObject(b->thread, INFINITE);
    }
    inbox_free(b);
    return 0;
}

int32_t jm_win32_inbox_poll(uint64_t handle, int32_t* x, int32_t* y) {
    Inbox* b = (Inbox*)(uintptr_t)handle;
    int32_t kind = 0;
    EnterCriticalSection(&b->lock);
    if (b->count > 0) {
        Note* note = &b->notes[b->first];
        kind = note->kind;
        *x = note->x;
        *y = note->y;
        b->first = (b->first + 1) % NOTE_CAP;
        b->count--;
    }
    LeaveCriticalSection(&b->lock);
    return kind;
}

uint64_t jm_win32_inbox_window(uint64_t handle) {
    return (uint64_t)(uintptr_t)((Inbox*)(uintptr_t)handle)->window;
}

static int32_t inbox_ask(uint64_t handle, UINT message, LPARAM lparam) {
    return (int32_t)SendMessageW(((Inbox*)(uintptr_t)handle)->window, message, 0, lparam);
}

int32_t jm_win32_tray_show(uint64_t handle) {
    return inbox_ask(handle, INBOX_SHOW, 0);
}

int32_t jm_win32_tray_hide(uint64_t handle) {
    return inbox_ask(handle, INBOX_HIDE, 0);
}

int32_t jm_win32_tray_tell(uint64_t handle, const uint8_t* title, size_t title_len, const uint8_t* text, size_t text_len) {
    Balloon balloon;
    wchar_t* wtitle = jm_wide(title, title_len);
    wchar_t* wtext = jm_wide(text, text_len);
    balloon.title = wtitle;
    balloon.text = wtext;
    int32_t told = wtitle && wtext ? inbox_ask(handle, INBOX_TELL, (LPARAM)&balloon) : 0;
    free(wtext);
    free(wtitle);
    return told;
}

int32_t jm_win32_keys_take(uint64_t handle) {
    return inbox_ask(handle, INBOX_KEYS, 0);
}

int32_t jm_win32_keys_free(uint64_t handle) {
    return inbox_ask(handle, INBOX_FREE, 0);
}

void jm_win32_inbox_close(uint64_t handle) {
    Inbox* b = (Inbox*)(uintptr_t)handle;
    SendMessageW(b->window, INBOX_QUIT, 0, 0);
    WaitForSingleObject(b->thread, INFINITE);
    inbox_free(b);
}
