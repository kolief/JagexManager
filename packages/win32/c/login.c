#include "shim.h"

#include <objbase.h>
#include <ole2.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <initguid.h>
#include <oleacc.h>
#include "WebView2.h"

#define LOGIN_VISIT (WM_APP + 1)
#define LOGIN_DROP (WM_APP + 2)
#define LOGIN_TIMER 1
#define LOGIN_PATIENCE 10000

typedef struct {
    volatile LONG refs;
    CRITICAL_SECTION lock;
    HANDLE gone;
    HWND owner;
    HWND window;
    HWND address;
    HFONT font;
    HBRUSH brush;
    wchar_t* folder;
    wchar_t* url;
    wchar_t* redirects;
    wchar_t* caught;
    wchar_t* error;
    int busy;
    int stop;
    int closed;
    int told;
    int leaving;
    int pending;
    int disabled;
    int dark;
    COLORREF back;
    COLORREF text;
    COLORREF line;
    int strip;
    ICoreWebView2Environment* env;
    ICoreWebView2Controller* controller;
    ICoreWebView2* view;
} Login;

typedef struct Handler Handler;

typedef struct {
    HRESULT(STDMETHODCALLTYPE* query)(Handler*, REFIID, void**);
    ULONG(STDMETHODCALLTYPE* add)(Handler*);
    ULONG(STDMETHODCALLTYPE* release)(Handler*);
    HRESULT(STDMETHODCALLTYPE* invoke)(Handler*, void*, void*);
} HandlerTable;

struct Handler {
    const HandlerTable* table;
    volatile LONG refs;
    const IID* iid;
    Login* login;
    HandlerTable own;
};

static HRESULT STDMETHODCALLTYPE handler_query(Handler* h, REFIID iid, void** out) {
    if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, h->iid)) {
        InterlockedIncrement(&h->refs);
        *out = h;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE handler_add(Handler* h) {
    return (ULONG)InterlockedIncrement(&h->refs);
}

static ULONG STDMETHODCALLTYPE handler_release(Handler* h) {
    LONG left = InterlockedDecrement(&h->refs);
    if (left == 0) free(h);
    return (ULONG)left;
}

static Handler* handler_new(Login* l, const IID* iid, HRESULT(STDMETHODCALLTYPE* invoke)(Handler*, void*, void*)) {
    Handler* h = (Handler*)calloc(1, sizeof(Handler));
    if (!h) return NULL;
    h->own.query = handler_query;
    h->own.add = handler_add;
    h->own.release = handler_release;
    h->own.invoke = invoke;
    h->table = &h->own;
    h->refs = 1;
    h->iid = iid;
    h->login = l;
    return h;
}

static void login_release(Login* l) {
    if (InterlockedDecrement(&l->refs) != 0) return;
    jm_wipe(l->url);
    jm_wipe(l->caught);
    jm_wipe(l->redirects);
    free(l->folder);
    free(l->error);
    CloseHandle(l->gone);
    DeleteCriticalSection(&l->lock);
    free(l);
}

static int same_page(const wchar_t* url, const wchar_t* page, size_t page_len) {
    const wchar_t* sep = wcsstr(url, L"://");
    if (!sep) return 0;
    const wchar_t* host = sep + 3;
    size_t end = wcscspn(host, L"/?#");
    const wchar_t* path = host + end;
    for (const wchar_t* c = host; c < path; c++) {
        if (*c == L'@') host = c + 1;
    }
    size_t path_len = wcscspn(path, L"?#");

    const wchar_t* page_host = wcsstr(page, L"://");
    if (!page_host || page_host >= page + page_len) return 0;
    page_host += 3;
    size_t page_left = page_len - (size_t)(page_host - page);
    size_t page_end = 0;
    while (page_end < page_left && page_host[page_end] != L'/') page_end++;

    if ((size_t)(page_host - page) != (size_t)(sep + 3 - url)) return 0;
    if (_wcsnicmp(url, page, (size_t)(page_host - page)) != 0) return 0;

    size_t host_len = (size_t)(path - host);
    const wchar_t* port = _wcsnicmp(url, L"https:", 6) == 0 ? L":443" : L":80";
    size_t port_len = wcslen(port);
    if (host_len > port_len && wcsncmp(host + host_len - port_len, port, port_len) == 0) host_len -= port_len;
    if (host_len != page_end || _wcsnicmp(host, page_host, page_end) != 0) return 0;

    const wchar_t* want = page_host + page_end;
    size_t want_len = page_left - page_end;
    if (want_len == 0) {
        want = L"/";
        want_len = 1;
    }
    if (path_len == 0) {
        path = L"/";
        path_len = 1;
    }
    return path_len == want_len && wcsncmp(path, want, want_len) == 0;
}

static int is_redirect(const wchar_t* url, const wchar_t* redirects) {
    const wchar_t* at = redirects;
    while (at && *at) {
        size_t len = wcscspn(at, L"\n");
        if (len > 0) {
            if (at[len - 1] == L':') {
                if (_wcsnicmp(url, at, len) == 0) return 1;
            } else if (same_page(url, at, len)) {
                return 1;
            }
        }
        at += len;
        if (*at) at++;
    }
    return 0;
}

static wchar_t* page_address(const wchar_t* url) {
    size_t scheme = wcscspn(url, L":/?#");
    if (scheme == 0 || url[scheme] != L':') return jm_copy(L"");
    const wchar_t* host = url + scheme + 1;
    size_t host_len = 0;
    if (host[0] == L'/' && host[1] == L'/') {
        host += 2;
        const wchar_t* end = host + wcscspn(host, L"/?#");
        for (const wchar_t* c = host; c < end; c++) {
            if (*c == L'@') host = c + 1;
        }
        const wchar_t* stop = *host == L'[' ? wcschr(host, L']') : wcschr(host, L':');
        if (stop && *host == L'[') stop++;
        if (!stop || stop > end) stop = end;
        host_len = (size_t)(stop - host);
    }
    wchar_t* out = (wchar_t*)malloc((scheme + 3 + host_len + 1) * sizeof(wchar_t));
    if (!out) return NULL;
    memcpy(out, url, scheme * sizeof(wchar_t));
    memcpy(out + scheme, L"://", 3 * sizeof(wchar_t));
    memcpy(out + scheme + 3, host, host_len * sizeof(wchar_t));
    out[scheme + 3 + host_len] = L'\0';
    return out;
}

int32_t jm_win32_is_redirect(const uint8_t* url, size_t url_len, const uint8_t* redirects, size_t redirects_len) {
    wchar_t* wurl = jm_wide(url, url_len);
    wchar_t* wredirects = jm_wide(redirects, redirects_len);
    int found = wurl && wredirects && is_redirect(wurl, wredirects);
    jm_wipe(wurl);
    free(wredirects);
    return found;
}

int32_t jm_win32_page_address(const uint8_t* url, size_t url_len, uint8_t* out, size_t out_cap, uint64_t* out_len) {
    *out_len = 0;
    wchar_t* wurl = jm_wide(url, url_len);
    wchar_t* address = wurl ? page_address(wurl) : NULL;
    int32_t status = address ? jm_utf8(address, (int)wcslen(address), out, out_cap, out_len) : -1;
    free(address);
    jm_wipe(wurl);
    return status;
}

static void login_fail(Login* l, const wchar_t* text) {
    if (l->leaving) return;
    if (!l->error) l->error = jm_copy(text);
    PostMessageW(l->window, WM_CLOSE, 0, 0);
}

static void login_broken(Login* l, HRESULT hr) {
    if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) {
        login_fail(l, L"Signing in needs the Microsoft Edge WebView2 Runtime. Install it from https://developer.microsoft.com/microsoft-edge/webview2 and try again.");
        return;
    }
    wchar_t reason[512];
    wchar_t text[640];
    jm_error_text((DWORD)hr, reason, 512);
    _snwprintf(text, 640, L"The sign-in browser could not start: %ls (0x%08lX)", reason, (unsigned long)hr);
    text[639] = L'\0';
    login_fail(l, text);
}

static void login_drop(Login* l) {
    l->pending = 0;
    PostMessageW(l->window, LOGIN_DROP, 0, 0);
}

static void login_leave(Login* l) {
    if (l->leaving) return;
    l->leaving = 1;
    int front = GetForegroundWindow() == l->window;
    if (l->disabled) {
        EnableWindow(l->owner, TRUE);
        l->disabled = 0;
    }
    ShowWindow(l->window, SW_HIDE);
    if (front && l->owner && IsWindowVisible(l->owner)) SetForegroundWindow(l->owner);

    EnterCriticalSection(&l->lock);
    jm_wipe(l->caught);
    l->caught = NULL;
    l->closed = 1;
    LeaveCriticalSection(&l->lock);
    SetEvent(l->gone);
    jm_wake();
}

static void login_layout(Login* l) {
    RECT area;
    GetClientRect(l->window, &area);
    int dpi = (int)GetDpiForWindow(l->window);
    int side = MulDiv(12, dpi, 96);
    int gap = MulDiv(6, dpi, 96);
    int rule = MulDiv(1, dpi, 96);
    int text = l->strip - gap * 2 - rule;
    int width = area.right - side * 2;
    MoveWindow(l->address, side, gap, width > 0 ? width : 0, text, TRUE);
    if (l->controller) {
        RECT page = { 0, l->strip, area.right, area.bottom };
        if (page.bottom < page.top) page.bottom = page.top;
        ICoreWebView2Controller_put_Bounds(l->controller, page);
    }
}

static void login_font(Login* l) {
    UINT dpi = GetDpiForWindow(l->window);
    HFONT font = CreateFontW(-MulDiv(12, (int)dpi, 96), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    int height = MulDiv(16, (int)dpi, 96);
    HDC dc = GetDC(l->window);
    if (dc && font) {
        HGDIOBJ old = SelectObject(dc, font);
        TEXTMETRICW metrics;
        if (GetTextMetricsW(dc, &metrics)) height = metrics.tmHeight;
        SelectObject(dc, old);
    }
    if (dc) ReleaseDC(l->window, dc);
    l->strip = height + MulDiv(6, (int)dpi, 96) * 2 + MulDiv(1, (int)dpi, 96);
    SendMessageW(l->address, WM_SETFONT, (WPARAM)font, TRUE);
    if (l->font) DeleteObject(l->font);
    l->font = font;
}

static HRESULT STDMETHODCALLTYPE on_navigating(Handler* h, void* sender, void* raw) {
    (void)sender;
    Login* l = h->login;
    ICoreWebView2NavigationStartingEventArgs* args = (ICoreWebView2NavigationStartingEventArgs*)raw;
    LPWSTR url = NULL;
    if (FAILED(ICoreWebView2NavigationStartingEventArgs_get_Uri(args, &url)) || !url) {
        ICoreWebView2NavigationStartingEventArgs_put_Cancel(args, TRUE);
        return S_OK;
    }

    int caught = 0;
    EnterCriticalSection(&l->lock);
    if (is_redirect(url, l->redirects)) {
        ICoreWebView2NavigationStartingEventArgs_put_Cancel(args, TRUE);
        if (!l->busy && !l->leaving) {
            l->busy = 1;
            l->caught = jm_copy(url);
            caught = 1;
        }
    }
    LeaveCriticalSection(&l->lock);
    SecureZeroMemory(url, wcslen(url) * sizeof(wchar_t));
    CoTaskMemFree(url);

    if (caught) {
        SetWindowTextW(l->address, L"Signing in\u2026");
        jm_wake();
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE on_source(Handler* h, void* sender, void* args) {
    (void)args;
    LPWSTR url = NULL;
    if (SUCCEEDED(ICoreWebView2_get_Source((ICoreWebView2*)sender, &url)) && url) {
        wchar_t* address = page_address(url);
        if (address) SetWindowTextW(h->login->address, address);
        free(address);
        CoTaskMemFree(url);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE on_popup(Handler* h, void* sender, void* raw) {
    (void)h;
    ICoreWebView2NewWindowRequestedEventArgs* args = (ICoreWebView2NewWindowRequestedEventArgs*)raw;
    ICoreWebView2NewWindowRequestedEventArgs_put_Handled(args, TRUE);
    LPWSTR url = NULL;
    if (SUCCEEDED(ICoreWebView2NewWindowRequestedEventArgs_get_Uri(args, &url)) && url) {
        if (_wcsnicmp(url, L"https://", 8) == 0) ICoreWebView2_Navigate((ICoreWebView2*)sender, url);
        CoTaskMemFree(url);
    }
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE on_permission(Handler* h, void* sender, void* args) {
    (void)h;
    (void)sender;
    return ICoreWebView2PermissionRequestedEventArgs_put_State(
        (ICoreWebView2PermissionRequestedEventArgs*)args, COREWEBVIEW2_PERMISSION_STATE_DENY);
}

static HRESULT STDMETHODCALLTYPE on_download(Handler* h, void* sender, void* args) {
    (void)h;
    (void)sender;
    return ICoreWebView2DownloadStartingEventArgs_put_Cancel((ICoreWebView2DownloadStartingEventArgs*)args, TRUE);
}

static HRESULT STDMETHODCALLTYPE on_scheme(Handler* h, void* sender, void* args) {
    (void)h;
    (void)sender;
    return ICoreWebView2LaunchingExternalUriSchemeEventArgs_put_Cancel(
        (ICoreWebView2LaunchingExternalUriSchemeEventArgs*)args, TRUE);
}

static HRESULT STDMETHODCALLTYPE on_certificate(Handler* h, void* sender, void* args) {
    (void)h;
    (void)sender;
    return ICoreWebView2ServerCertificateErrorDetectedEventArgs_put_Action(
        (ICoreWebView2ServerCertificateErrorDetectedEventArgs*)args, COREWEBVIEW2_SERVER_CERTIFICATE_ERROR_ACTION_CANCEL);
}

static HRESULT login_settings(ICoreWebView2* view) {
    ICoreWebView2Settings* settings = NULL;
    ICoreWebView2Settings4* saving = NULL;
    ICoreWebView2Settings8* checking = NULL;
    HRESULT hr = ICoreWebView2_get_Settings(view, &settings);
    if (FAILED(hr)) return hr;
    if (SUCCEEDED(hr)) hr = ICoreWebView2Settings_put_AreDevToolsEnabled(settings, FALSE);
    if (SUCCEEDED(hr)) hr = ICoreWebView2Settings_put_AreDefaultContextMenusEnabled(settings, FALSE);
    if (SUCCEEDED(hr)) hr = ICoreWebView2Settings_put_AreHostObjectsAllowed(settings, FALSE);
    if (SUCCEEDED(hr)) hr = ICoreWebView2Settings_put_IsWebMessageEnabled(settings, FALSE);
    if (SUCCEEDED(hr)) hr = ICoreWebView2Settings_put_IsStatusBarEnabled(settings, FALSE);
    if (SUCCEEDED(hr)) hr = ICoreWebView2Settings_QueryInterface(settings, &IID_ICoreWebView2Settings4, (void**)&saving);
    if (SUCCEEDED(hr)) hr = ICoreWebView2Settings4_put_IsPasswordAutosaveEnabled(saving, FALSE);
    if (SUCCEEDED(hr)) hr = ICoreWebView2Settings4_put_IsGeneralAutofillEnabled(saving, FALSE);
    if (SUCCEEDED(hr)) hr = ICoreWebView2Settings_QueryInterface(settings, &IID_ICoreWebView2Settings8, (void**)&checking);
    if (SUCCEEDED(hr)) hr = ICoreWebView2Settings8_put_IsReputationCheckingRequired(checking, FALSE);
    if (checking) ICoreWebView2Settings8_Release(checking);
    if (saving) ICoreWebView2Settings4_Release(saving);
    ICoreWebView2Settings_Release(settings);
    return hr;
}

#define LISTEN(type, target, event, iid, invoke)                                        \
    do {                                                                                \
        Handler* h = SUCCEEDED(hr) ? handler_new(l, &iid, invoke) : NULL;               \
        if (SUCCEEDED(hr)) hr = h ? type##_add_##event(target, (void*)h, &token) : E_OUTOFMEMORY; \
        if (h) handler_release(h);                                                      \
    } while (0)

static HRESULT login_events(Login* l) {
    ICoreWebView2* view = l->view;
    ICoreWebView2_4* downloads = NULL;
    ICoreWebView2_14* certificates = NULL;
    ICoreWebView2_18* schemes = NULL;
    EventRegistrationToken token;
    HRESULT hr = ICoreWebView2_QueryInterface(view, &IID_ICoreWebView2_4, (void**)&downloads);
    if (SUCCEEDED(hr)) hr = ICoreWebView2_QueryInterface(view, &IID_ICoreWebView2_14, (void**)&certificates);
    if (SUCCEEDED(hr)) hr = ICoreWebView2_QueryInterface(view, &IID_ICoreWebView2_18, (void**)&schemes);

    LISTEN(ICoreWebView2, view, NavigationStarting, IID_ICoreWebView2NavigationStartingEventHandler, on_navigating);
    LISTEN(ICoreWebView2, view, SourceChanged, IID_ICoreWebView2SourceChangedEventHandler, on_source);
    LISTEN(ICoreWebView2, view, NewWindowRequested, IID_ICoreWebView2NewWindowRequestedEventHandler, on_popup);
    LISTEN(ICoreWebView2, view, PermissionRequested, IID_ICoreWebView2PermissionRequestedEventHandler, on_permission);
    LISTEN(ICoreWebView2_4, downloads, DownloadStarting, IID_ICoreWebView2DownloadStartingEventHandler, on_download);
    LISTEN(ICoreWebView2_18, schemes, LaunchingExternalUriScheme, IID_ICoreWebView2LaunchingExternalUriSchemeEventHandler, on_scheme);
    LISTEN(ICoreWebView2_14, certificates, ServerCertificateErrorDetected, IID_ICoreWebView2ServerCertificateErrorDetectedEventHandler, on_certificate);

    if (schemes) ICoreWebView2_18_Release(schemes);
    if (certificates) ICoreWebView2_14_Release(certificates);
    if (downloads) ICoreWebView2_4_Release(downloads);
    return hr;
}

static HRESULT STDMETHODCALLTYPE on_controller(Handler* h, void* status, void* raw) {
    Login* l = h->login;
    HRESULT hr = (HRESULT)(intptr_t)status;
    ICoreWebView2Controller* controller = (ICoreWebView2Controller*)raw;
    if (l->leaving) {
        if (SUCCEEDED(hr) && controller) ICoreWebView2Controller_Close(controller);
        login_drop(l);
        return S_OK;
    }
    l->pending = 0;
    if (SUCCEEDED(hr) && controller) {
        l->controller = controller;
        ICoreWebView2Controller_AddRef(controller);
        hr = ICoreWebView2Controller_get_CoreWebView2(controller, &l->view);
        if (SUCCEEDED(hr)) hr = login_settings(l->view);
        if (SUCCEEDED(hr)) hr = login_events(l);
        if (SUCCEEDED(hr)) {
            login_layout(l);
            if (GetFocus() == l->window) {
                ICoreWebView2Controller_MoveFocus(controller, COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
            }
            hr = ICoreWebView2_Navigate(l->view, l->url);
        }
    } else if (SUCCEEDED(hr)) {
        hr = E_FAIL;
    }
    if (FAILED(hr)) login_broken(l, hr);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE on_environment(Handler* h, void* status, void* raw) {
    Login* l = h->login;
    HRESULT hr = (HRESULT)(intptr_t)status;
    if (l->leaving) {
        login_drop(l);
        return S_OK;
    }
    if (SUCCEEDED(hr) && !raw) hr = E_FAIL;
    if (SUCCEEDED(hr)) {
        l->env = (ICoreWebView2Environment*)raw;
        ICoreWebView2Environment_AddRef(l->env);
        ICoreWebView2Environment10* maker = NULL;
        ICoreWebView2ControllerOptions* options = NULL;
        hr = ICoreWebView2Environment_QueryInterface(l->env, &IID_ICoreWebView2Environment10, (void**)&maker);
        if (SUCCEEDED(hr)) hr = ICoreWebView2Environment10_CreateCoreWebView2ControllerOptions(maker, &options);
        if (SUCCEEDED(hr)) hr = ICoreWebView2ControllerOptions_put_IsInPrivateModeEnabled(options, TRUE);
        if (SUCCEEDED(hr)) {
            Handler* made = handler_new(l, &IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, on_controller);
            hr = made ? ICoreWebView2Environment10_CreateCoreWebView2ControllerWithOptions(maker, l->window, options, (void*)made) : E_OUTOFMEMORY;
            if (made) handler_release(made);
        }
        if (options) ICoreWebView2ControllerOptions_Release(options);
        if (maker) ICoreWebView2Environment10_Release(maker);
    }
    if (FAILED(hr)) {
        l->pending = 0;
        login_broken(l, hr);
    }
    return S_OK;
}

static void login_start(Login* l) {
    Handler* made = handler_new(l, &IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, on_environment);
    l->pending = 1;
    HRESULT hr = made ? CreateCoreWebView2EnvironmentWithOptions(NULL, l->folder, NULL, (void*)made) : E_OUTOFMEMORY;
    if (made) handler_release(made);
    if (FAILED(hr)) {
        l->pending = 0;
        login_broken(l, hr);
    }
}

static void login_visit(Login* l) {
    EnterCriticalSection(&l->lock);
    wchar_t* url = l->url;
    l->url = NULL;
    LeaveCriticalSection(&l->lock);
    if (url && l->view && !l->leaving) ICoreWebView2_Navigate(l->view, url);
    jm_wipe(url);
}

static LRESULT CALLBACK login_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    Login* l = (Login*)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (message == WM_NCCREATE) {
        l = (Login*)((CREATESTRUCTW*)lparam)->lpCreateParams;
        l->window = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)l);
    }
    if (!l) return DefWindowProcW(window, message, wparam, lparam);

    switch (message) {
    case WM_GETMINMAXINFO: {
        int dpi = (int)GetDpiForWindow(window);
        MINMAXINFO* limits = (MINMAXINFO*)lparam;
        limits->ptMinTrackSize.x = MulDiv(400, dpi, 96);
        limits->ptMinTrackSize.y = MulDiv(500, dpi, 96);
        return 0;
    }
    case WM_SIZE:
        if (l->address && wparam != SIZE_MINIMIZED) login_layout(l);
        return 0;
    case WM_MOVE:
        if (l->controller) ICoreWebView2Controller_NotifyParentWindowPositionChanged(l->controller);
        return 0;
    case WM_DPICHANGED: {
        const RECT* next = (const RECT*)lparam;
        login_font(l);
        SetWindowPos(window, NULL, next->left, next->top, next->right - next->left, next->bottom - next->top, SWP_NOZORDER | SWP_NOACTIVATE);
        login_layout(l);
        InvalidateRect(window, NULL, TRUE);
        return 0;
    }
    case WM_SETFOCUS:
        if (l->controller) ICoreWebView2Controller_MoveFocus(l->controller, COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
        return 0;
    case WM_ERASEBKGND: {
        RECT area;
        GetClientRect(window, &area);
        FillRect((HDC)wparam, &area, l->brush);
        return 1;
    }
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        RECT area;
        GetClientRect(window, &area);
        RECT rule = { 0, l->strip - MulDiv(1, (int)GetDpiForWindow(window), 96), area.right, l->strip };
        HBRUSH brush = CreateSolidBrush(l->line);
        FillRect(dc, &rule, brush);
        DeleteObject(brush);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wparam, l->text);
        SetBkColor((HDC)wparam, l->back);
        return (LRESULT)l->brush;
    case LOGIN_VISIT:
        login_visit(l);
        return 0;
    case WM_CLOSE:
        login_leave(l);
        if (l->pending) SetTimer(window, LOGIN_TIMER, LOGIN_PATIENCE, NULL);
        else DestroyWindow(window);
        return 0;
    case WM_TIMER:
    case LOGIN_DROP:
        if (l->leaving) DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        login_leave(l);
        if (l->view) {
            ICoreWebView2_Release(l->view);
            l->view = NULL;
        }
        if (l->controller) {
            ICoreWebView2Controller_Close(l->controller);
            ICoreWebView2Controller_Release(l->controller);
            l->controller = NULL;
        }
        if (l->env) {
            ICoreWebView2Environment_Release(l->env);
            l->env = NULL;
        }
        EnterCriticalSection(&l->lock);
        l->window = NULL;
        LeaveCriticalSection(&l->lock);
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

static void login_centre(Login* l) {
    int dpi = (int)GetDpiForWindow(l->window);
    int width = MulDiv(520, dpi, 96);
    int height = MulDiv(760, dpi, 96);
    MONITORINFO screen;
    memset(&screen, 0, sizeof(screen));
    screen.cbSize = sizeof(screen);
    GetMonitorInfoW(MonitorFromWindow(l->owner ? l->owner : l->window, MONITOR_DEFAULTTONEAREST), &screen);
    RECT around = screen.rcWork;
    int normal = l->owner && !IsIconic(l->owner) && !IsZoomed(l->owner);
    if (normal) GetWindowRect(l->owner, &around);
    int left = around.left + ((around.right - around.left) - width) / 2;
    int top = around.top + ((around.bottom - around.top) - height) / 2;
    if (normal) {
        if (left > screen.rcWork.right - width) left = screen.rcWork.right - width;
        if (left < screen.rcWork.left) left = screen.rcWork.left;
        if (top > screen.rcWork.bottom - height) top = screen.rcWork.bottom - height;
        if (top < screen.rcWork.top) top = screen.rcWork.top;
    }
    SetWindowPos(l->window, NULL, left, top, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

static void login_name(HWND address) {
    IAccPropServices* names = NULL;
    if (SUCCEEDED(CoCreateInstance(&CLSID_AccPropServices, NULL, CLSCTX_INPROC_SERVER, &IID_IAccPropServices, (void**)&names)) && names) {
        IAccPropServices_SetHwndPropStr(names, address, (DWORD)OBJID_CLIENT, CHILDID_SELF, PROPID_ACC_NAME, L"Page address");
        IAccPropServices_Release(names);
    }
}

static int login_show(Login* l) {
    HINSTANCE self = GetModuleHandleW(NULL);
    WNDCLASSEXW kind;
    memset(&kind, 0, sizeof(kind));
    kind.cbSize = sizeof(kind);
    kind.lpfnWndProc = login_proc;
    kind.hInstance = self;
    kind.hCursor = LoadCursorW(NULL, IDC_ARROW);
    kind.lpszClassName = L"JagexManager.Login";
    WNDCLASSEXW known;
    memset(&known, 0, sizeof(known));
    known.cbSize = sizeof(known);
    int fresh = !GetClassInfoExW(self, kind.lpszClassName, &known);
    wchar_t* exe = fresh ? (wchar_t*)calloc(32768, sizeof(wchar_t)) : NULL;
    if (exe && GetModuleFileNameW(NULL, exe, 32768) > 0) ExtractIconExW(exe, 0, &kind.hIcon, &kind.hIconSm, 1);
    free(exe);
    if (fresh) RegisterClassExW(&kind);

    RECT near_owner = { CW_USEDEFAULT, CW_USEDEFAULT, 0, 0 };
    if (l->owner) GetWindowRect(l->owner, &near_owner);
    l->brush = CreateSolidBrush(l->back);
    if (!CreateWindowExW(0, L"JagexManager.Login", L"Sign in", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
            near_owner.left, near_owner.top, 520, 760, l->owner, NULL, self, l)) {
        return 0;
    }
    l->address = CreateWindowExW(0, L"STATIC", L"Connecting\u2026", WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX | SS_ENDELLIPSIS,
        0, 0, 0, 0, l->window, NULL, self, NULL);
    login_name(l->address);
    login_font(l);
    BOOL dark = l->dark ? TRUE : FALSE;
    DwmSetWindowAttribute(l->window, 20, &dark, sizeof(dark));
    login_centre(l);
    login_layout(l);

    if (l->owner && IsWindowEnabled(l->owner)) {
        EnableWindow(l->owner, FALSE);
        l->disabled = 1;
    }
    ShowWindow(l->window, SW_SHOWNORMAL);
    SetForegroundWindow(l->window);
    return 1;
}

static DWORD WINAPI login_run(void* state) {
    Login* l = (Login*)state;
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HRESULT ole = OleInitialize(NULL);
    if (login_show(l)) {
        EnterCriticalSection(&l->lock);
        int stop = l->stop;
        LeaveCriticalSection(&l->lock);
        if (stop) PostMessageW(l->window, WM_CLOSE, 0, 0);
        else login_start(l);
        MSG message;
        while (GetMessageW(&message, NULL, 0, 0) > 0) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    } else {
        EnterCriticalSection(&l->lock);
        l->error = jm_copy(L"The sign-in browser could not start: The sign-in window could not be opened.");
        l->closed = 1;
        LeaveCriticalSection(&l->lock);
        SetEvent(l->gone);
        jm_wake();
    }
    if (l->font) DeleteObject(l->font);
    if (l->brush) DeleteObject(l->brush);
    if (SUCCEEDED(ole)) OleUninitialize();

    for (int attempt = 0; attempt < 10 && !jm_delete_tree(l->folder); attempt++) Sleep(500);
    login_release(l);
    return 0;
}

static COLORREF colour(uint32_t rgb) {
    return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

uint64_t jm_win32_login_open(
    uint64_t owner,
    const uint8_t* data, size_t data_len,
    const uint8_t* url, size_t url_len,
    const uint8_t* redirects, size_t redirects_len,
    int32_t dark, uint32_t back, uint32_t text, uint32_t line
) {
    Login* l = (Login*)calloc(1, sizeof(Login));
    if (!l) return 0;
    InitializeCriticalSection(&l->lock);
    l->gone = CreateEventW(NULL, TRUE, FALSE, NULL);
    l->refs = 1;
    HWND parent = (HWND)(uintptr_t)owner;
    l->owner = parent && IsWindow(parent) ? parent : NULL;
    l->url = jm_wide(url, url_len);
    l->redirects = jm_wide(redirects, redirects_len);
    l->dark = dark;
    l->back = colour(back);
    l->text = colour(text);
    l->line = colour(line);

    wchar_t* folder = jm_wide(data, data_len);
    GUID id;
    if (folder && SUCCEEDED(CoCreateGuid(&id))) {
        size_t cap = wcslen(folder) + 48;
        l->folder = (wchar_t*)malloc(cap * sizeof(wchar_t));
        if (l->folder) {
            _snwprintf(l->folder, cap, L"%ls\\login-%08lx%04x%04x%02x%02x%02x%02x%02x%02x%02x%02x", folder,
                (unsigned long)id.Data1, id.Data2, id.Data3, id.Data4[0], id.Data4[1], id.Data4[2], id.Data4[3],
                id.Data4[4], id.Data4[5], id.Data4[6], id.Data4[7]);
        }
    }
    free(folder);

    if (l->gone && l->url && l->redirects && l->folder) {
        l->refs = 2;
        HANDLE thread = CreateThread(NULL, 0, login_run, l, 0, NULL);
        if (thread) {
            CloseHandle(thread);
            return (uint64_t)(uintptr_t)l;
        }
        l->refs = 1;
    }
    login_release(l);
    return 0;
}

int32_t jm_win32_login_poll(uint64_t handle, uint8_t* out, size_t out_cap, uint64_t* out_len) {
    Login* l = (Login*)(uintptr_t)handle;
    *out_len = 0;
    int32_t result = 0;
    EnterCriticalSection(&l->lock);
    if (l->caught) {
        int32_t rc = jm_utf8(l->caught, (int)wcslen(l->caught), out, out_cap, out_len);
        result = rc == 1 ? 4 : 1;
        if (rc != 1) {
            jm_wipe(l->caught);
            l->caught = NULL;
        }
    } else if (l->closed && !l->told) {
        if (l->error) {
            int32_t rc = jm_utf8(l->error, (int)wcslen(l->error), out, out_cap, out_len);
            result = rc == 1 ? 4 : 3;
        } else {
            result = 2;
        }
        if (result != 4) l->told = 1;
    }
    LeaveCriticalSection(&l->lock);
    return result;
}

void jm_win32_login_visit(uint64_t handle, const uint8_t* url, size_t url_len, const uint8_t* redirects, size_t redirects_len) {
    Login* l = (Login*)(uintptr_t)handle;
    wchar_t* wurl = jm_wide(url, url_len);
    wchar_t* wredirects = jm_wide(redirects, redirects_len);
    EnterCriticalSection(&l->lock);
    if (wurl && wredirects && l->window) {
        jm_wipe(l->url);
        jm_wipe(l->redirects);
        l->url = wurl;
        l->redirects = wredirects;
        l->busy = 0;
        wurl = NULL;
        wredirects = NULL;
        PostMessageW(l->window, LOGIN_VISIT, 0, 0);
    }
    LeaveCriticalSection(&l->lock);
    jm_wipe(wurl);
    jm_wipe(wredirects);
}

void jm_win32_login_close(uint64_t handle) {
    Login* l = (Login*)(uintptr_t)handle;
    EnterCriticalSection(&l->lock);
    l->stop = 1;
    if (l->window) PostMessageW(l->window, WM_CLOSE, 0, 0);
    LeaveCriticalSection(&l->lock);

    ULONGLONG until = GetTickCount64() + 5000;
    while (GetTickCount64() < until) {
        DWORD woke = MsgWaitForMultipleObjects(1, &l->gone, FALSE, (DWORD)(until - GetTickCount64()), QS_SENDMESSAGE);
        if (woke != WAIT_OBJECT_0 + 1) break;
        MSG message;
        PeekMessageW(&message, NULL, 0, 0, PM_NOREMOVE | (QS_SENDMESSAGE << 16));
    }
    login_release(l);
}
