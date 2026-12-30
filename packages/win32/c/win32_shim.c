#include "shim.h"

#include <commdlg.h>
#include <wincrypt.h>
#include <wincred.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <objbase.h>
#include <tlhelp32.h>

wchar_t* jm_wide(const uint8_t* src, size_t len) {
    if (len == 0) {
        wchar_t* empty = (wchar_t*)malloc(sizeof(wchar_t));
        if (empty) empty[0] = L'\0';
        return empty;
    }
    int needed = MultiByteToWideChar(CP_UTF8, 0, (const char*)src, (int)len, NULL, 0);
    if (needed <= 0) return NULL;
    wchar_t* buf = (wchar_t*)malloc(((size_t)needed + 1) * sizeof(wchar_t));
    if (!buf) return NULL;
    int written = MultiByteToWideChar(CP_UTF8, 0, (const char*)src, (int)len, buf, needed);
    if (written <= 0) {
        free(buf);
        return NULL;
    }
    buf[written] = L'\0';
    return buf;
}

int32_t jm_utf8(const wchar_t* src, int wlen, uint8_t* out, size_t out_cap, uint64_t* out_len) {
    if (wlen == 0) {
        *out_len = 0;
        return 0;
    }
    int needed = WideCharToMultiByte(CP_UTF8, 0, src, wlen, NULL, 0, NULL, NULL);
    if (needed < 0) return -1;
    *out_len = (uint64_t)needed;
    if (out_cap < (size_t)needed) {
        return 1;
    }
    if (needed > 0) {
        int written = WideCharToMultiByte(CP_UTF8, 0, src, wlen, (char*)out, (int)out_cap, NULL, NULL);
        if (written <= 0) return -1;
        *out_len = (uint64_t)written;
    }
    return 0;
}

static wchar_t* wide_dirname(const wchar_t* path) {
    DWORD full_len = GetFullPathNameW(path, 0, NULL, NULL);
    if (full_len == 0) return NULL;
    wchar_t* full = (wchar_t*)malloc(((size_t)full_len + 1) * sizeof(wchar_t));
    if (!full) return NULL;
    if (GetFullPathNameW(path, full_len, full, NULL) == 0) {
        free(full);
        return NULL;
    }
    wchar_t* last_slash = wcsrchr(full, L'\\');
    wchar_t* last_fwd = wcsrchr(full, L'/');
    wchar_t* sep = last_slash > last_fwd ? last_slash : last_fwd;
    if (sep) {
        if (sep == full || (sep == full + 2 && full[1] == L':')) {
            sep[1] = L'\0';
        } else {
            *sep = L'\0';
        }
    } else {
        full[0] = L'\0';
    }
    return full;
}

int32_t jm_win32_ping(void) {
    return 1;
}

static const char JM_VAULT_ENTROPY[] = "JagexManager.Vault.v1";

int32_t jm_win32_dpapi_protect(
    const uint8_t* data, size_t data_len,
    uint8_t* out, size_t out_cap,
    uint64_t* out_len
) {
    DATA_BLOB in_blob;
    in_blob.pbData = (BYTE*)data;
    in_blob.cbData = (DWORD)data_len;

    DATA_BLOB entropy;
    entropy.pbData = (BYTE*)JM_VAULT_ENTROPY;
    entropy.cbData = (DWORD)(sizeof(JM_VAULT_ENTROPY) - 1);

    DATA_BLOB out_blob;
    memset(&out_blob, 0, sizeof(out_blob));

    if (!CryptProtectData(&in_blob, NULL, &entropy, NULL, NULL, 0, &out_blob)) {
        *out_len = 0;
        return -1;
    }

    *out_len = (uint64_t)out_blob.cbData;
    int32_t status = 0;
    if (out_cap < (size_t)out_blob.cbData) {
        status = 1;
    } else if (out_blob.cbData > 0) {
        memcpy(out, out_blob.pbData, out_blob.cbData);
    }

    LocalFree(out_blob.pbData);
    return status;
}

int32_t jm_win32_dpapi_unprotect(
    const uint8_t* data, size_t data_len,
    uint8_t* out, size_t out_cap,
    uint64_t* out_len
) {
    DATA_BLOB in_blob;
    in_blob.pbData = (BYTE*)data;
    in_blob.cbData = (DWORD)data_len;

    DATA_BLOB entropy;
    entropy.pbData = (BYTE*)JM_VAULT_ENTROPY;
    entropy.cbData = (DWORD)(sizeof(JM_VAULT_ENTROPY) - 1);

    DATA_BLOB out_blob;
    memset(&out_blob, 0, sizeof(out_blob));

    if (!CryptUnprotectData(&in_blob, NULL, &entropy, NULL, NULL, 0, &out_blob)) {
        *out_len = 0;
        return -1;
    }

    *out_len = (uint64_t)out_blob.cbData;
    int32_t status = 0;
    if (out_cap < (size_t)out_blob.cbData) {
        status = 1;
    } else if (out_blob.cbData > 0) {
        memcpy(out, out_blob.pbData, out_blob.cbData);
    }

    LocalFree(out_blob.pbData);
    return status;
}

int32_t jm_win32_cred_read_jagex(
    uint8_t* out, size_t out_cap,
    uint64_t* out_len
) {
    PCREDENTIALW cred = NULL;
    if (!CredReadW(L"Jagex Safe Storage", CRED_TYPE_GENERIC, 0, &cred)) {
        DWORD err = GetLastError();
        *out_len = 0;
        return (err == ERROR_NOT_FOUND) ? -2 : -1;
    }

    *out_len = (uint64_t)cred->CredentialBlobSize;
    int32_t status = 0;
    if (out_cap < (size_t)cred->CredentialBlobSize) {
        status = 1;
    } else if (cred->CredentialBlobSize > 0) {
        memcpy(out, cred->CredentialBlob, cred->CredentialBlobSize);
    }

    CredFree(cred);
    return status;
}

#define JM_MAX_JOB_PIDS 64
#define JM_STANDARD_DPI 96
#define JM_MIN_GAME_WIDTH 640
#define JM_MIN_GAME_HEIGHT 400

typedef struct {
    DWORD pid;
    HANDLE handle;
} JmTrackedProc;

typedef struct {
    HANDLE job;
    JmTrackedProc* procs;
    size_t proc_count;
    size_t proc_cap;
} JmClient;

static void client_track_proc(JmClient* c, DWORD pid, HANDLE h) {
    for (size_t i = 0; i < c->proc_count; i++) {
        if (c->procs[i].pid == pid) {
            CloseHandle(h);
            return;
        }
    }
    if (c->proc_count == c->proc_cap) {
        size_t new_cap = c->proc_cap == 0 ? 8 : c->proc_cap * 2;
        JmTrackedProc* next = (JmTrackedProc*)realloc(c->procs, new_cap * sizeof(JmTrackedProc));
        if (!next) {
            CloseHandle(h);
            return;
        }
        c->procs = next;
        c->proc_cap = new_cap;
    }
    c->procs[c->proc_count].pid = pid;
    c->procs[c->proc_count].handle = h;
    c->proc_count++;
}

static size_t client_job_pids(JmClient* c, DWORD* out_pids, size_t max_pids) {
    if (!c || !c->job) return 0;
    size_t buf_size = sizeof(JOBOBJECT_BASIC_PROCESS_ID_LIST) + (JM_MAX_JOB_PIDS * sizeof(ULONG_PTR));
    JOBOBJECT_BASIC_PROCESS_ID_LIST* list = (JOBOBJECT_BASIC_PROCESS_ID_LIST*)malloc(buf_size);
    if (!list) return 0;
    memset(list, 0, buf_size);

    size_t count = 0;
    if (QueryInformationJobObject(c->job, JobObjectBasicProcessIdList, list, (DWORD)buf_size, NULL)) {
        DWORD n = list->NumberOfProcessIdsInList;
        if (n > JM_MAX_JOB_PIDS) n = JM_MAX_JOB_PIDS;
        if (n > (DWORD)max_pids) n = (DWORD)max_pids;
        for (DWORD i = 0; i < n; i++) {
            out_pids[i] = (DWORD)list->ProcessIdList[i];
        }
        count = (size_t)n;
    }
    free(list);
    return count;
}

static int pid_in_list(DWORD pid, const DWORD* pids, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (pids[i] == pid) return 1;
    }
    return 0;
}

static wchar_t* build_jx_env_block(
    const wchar_t* session_id,
    const wchar_t* char_id,
    const wchar_t* display_name
) {
    LPWCH cur_env = GetEnvironmentStringsW();
    if (!cur_env) return NULL;

    size_t total = 0;
    const wchar_t* p = cur_env;
    while (*p != L'\0') {
        size_t slen = wcslen(p);
        if (_wcsnicmp(p, L"JX_", 3) != 0) {
            total += slen + 1;
        }
        p += slen + 1;
    }

    size_t s1 = wcslen(L"JX_SESSION_ID=") + wcslen(session_id) + 1;
    size_t s2 = wcslen(L"JX_CHARACTER_ID=") + wcslen(char_id) + 1;
    size_t s3 = wcslen(L"JX_DISPLAY_NAME=") + wcslen(display_name) + 1;
    total += s1 + s2 + s3 + 1;

    wchar_t* block = (wchar_t*)malloc(total * sizeof(wchar_t));
    if (!block) {
        FreeEnvironmentStringsW(cur_env);
        return NULL;
    }

    wchar_t* dst = block;
    p = cur_env;
    while (*p != L'\0') {
        size_t slen = wcslen(p);
        if (_wcsnicmp(p, L"JX_", 3) != 0) {
            memcpy(dst, p, (slen + 1) * sizeof(wchar_t));
            dst += slen + 1;
        }
        p += slen + 1;
    }
    FreeEnvironmentStringsW(cur_env);

    wcscpy(dst, L"JX_SESSION_ID=");
    wcscat(dst, session_id);
    dst += s1;

    wcscpy(dst, L"JX_CHARACTER_ID=");
    wcscat(dst, char_id);
    dst += s2;

    wcscpy(dst, L"JX_DISPLAY_NAME=");
    wcscat(dst, display_name);
    dst += s3;

    *dst = L'\0';
    return block;
}

uint64_t jm_win32_client_start(
    const uint8_t* path, size_t path_len,
    const uint8_t* args, size_t args_len,
    const uint8_t* session_id, size_t session_id_len,
    const uint8_t* char_id, size_t char_id_len,
    const uint8_t* display_name, size_t display_name_len,
    int32_t* step, uint32_t* error
) {
    wchar_t* wpath = jm_wide(path, path_len);
    wchar_t* wargs = jm_wide(args, args_len);
    wchar_t* wsession = jm_wide(session_id, session_id_len);
    wchar_t* wchar_id = jm_wide(char_id, char_id_len);
    wchar_t* wdisplay = jm_wide(display_name, display_name_len);
    wchar_t* workdir = NULL;
    wchar_t* cmdline = NULL;
    wchar_t* env_block = NULL;
    HANDLE job = NULL;
    uint64_t result = 0;
    *step = 3;
    *error = ERROR_NOT_ENOUGH_MEMORY;

    if (!wpath || !wargs || !wsession || !wchar_id || !wdisplay) goto cleanup;

    DWORD attrs = GetFileAttributesW(wpath);
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        *step = 1;
        goto cleanup;
    }

    workdir = wide_dirname(wpath);
    size_t path_wlen = wcslen(wpath);
    size_t args_wlen = wcslen(wargs);
    size_t cmd_cap = path_wlen + 3 + (args_wlen > 0 ? args_wlen + 1 : 0);
    cmdline = (wchar_t*)malloc(cmd_cap * sizeof(wchar_t));
    if (!cmdline) goto cleanup;

    cmdline[0] = L'"';
    memcpy(cmdline + 1, wpath, path_wlen * sizeof(wchar_t));
    cmdline[1 + path_wlen] = L'"';
    if (args_wlen > 0) {
        cmdline[2 + path_wlen] = L' ';
        memcpy(cmdline + 3 + path_wlen, wargs, (args_wlen + 1) * sizeof(wchar_t));
    } else {
        cmdline[2 + path_wlen] = L'\0';
    }

    env_block = build_jx_env_block(wsession, wchar_id, wdisplay);
    if (!env_block) goto cleanup;

    job = CreateJobObjectW(NULL, NULL);
    if (!job) {
        *error = GetLastError();
        goto cleanup;
    }

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);

    BOOL ok = CreateProcessW(
        NULL,
        cmdline,
        NULL,
        NULL,
        FALSE,
        CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED,
        env_block,
        (workdir && workdir[0] != L'\0') ? workdir : NULL,
        &si,
        &pi
    );
    if (!ok) {
        *step = 2;
        *error = GetLastError();
        goto cleanup;
    }

    if (!AssignProcessToJobObject(job, pi.hProcess)) {
        *error = GetLastError();
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        goto cleanup;
    }

    JmClient* client = (JmClient*)calloc(1, sizeof(JmClient));
    if (!client) {
        TerminateJobObject(job, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        goto cleanup;
    }

    client->job = job;
    job = NULL;
    client_track_proc(client, pi.dwProcessId, pi.hProcess);

    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);

    result = (uint64_t)(uintptr_t)client;

cleanup:
    if (job) CloseHandle(job);
    free(env_block);
    free(cmdline);
    free(workdir);
    free(wdisplay);
    free(wchar_id);
    free(wsession);
    free(wargs);
    free(wpath);
    return result;
}

int32_t jm_win32_client_running(uint64_t handle) {
    JmClient* c = (JmClient*)(uintptr_t)handle;
    if (!c || !c->job) return 0;
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info;
    memset(&info, 0, sizeof(info));
    if (!QueryInformationJobObject(c->job, JobObjectBasicAccountingInformation, &info, sizeof(info), NULL)) {
        return 0;
    }
    return info.ActiveProcesses > 0 ? 1 : 0;
}

int32_t jm_win32_client_watch_and_crashed(uint64_t handle) {
    JmClient* c = (JmClient*)(uintptr_t)handle;
    if (!c || !c->job) return 0;

    DWORD pids[JM_MAX_JOB_PIDS];
    size_t count = client_job_pids(c, pids, JM_MAX_JOB_PIDS);
    for (size_t i = 0; i < count; i++) {
        int known = 0;
        for (size_t j = 0; j < c->proc_count; j++) {
            if (c->procs[j].pid == pids[i]) {
                known = 1;
                break;
            }
        }
        if (known) continue;
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pids[i]);
        if (h) {
            BOOL in_job = FALSE;
            if (IsProcessInJob(h, c->job, &in_job) && in_job) {
                client_track_proc(c, pids[i], h);
            } else {
                CloseHandle(h);
            }
        }
    }

    int has_last = 0;
    uint64_t last_exited = 0;
    DWORD last_code = 0;

    for (size_t i = 0; i < c->proc_count; i++) {
        DWORD code = 0;
        if (!GetExitCodeProcess(c->procs[i].handle, &code) || code == STILL_ACTIVE) {
            continue;
        }
        FILETIME created, exited, kernel, user;
        if (!GetProcessTimes(c->procs[i].handle, &created, &exited, &kernel, &user)) {
            continue;
        }
        ULARGE_INTEGER uli;
        uli.LowPart = exited.dwLowDateTime;
        uli.HighPart = exited.dwHighDateTime;
        if (!has_last || uli.QuadPart > last_exited) {
            has_last = 1;
            last_exited = uli.QuadPart;
            last_code = code;
        }
    }

    return (has_last && last_code != 0) ? 1 : 0;
}

int32_t jm_win32_client_stop(uint64_t handle) {
    JmClient* c = (JmClient*)(uintptr_t)handle;
    if (!c || !c->job) return 0;
    return TerminateJobObject(c->job, 0) ? 1 : 0;
}

void jm_win32_client_close(uint64_t handle) {
    JmClient* c = (JmClient*)(uintptr_t)handle;
    if (!c) return;
    if (c->job) CloseHandle(c->job);
    for (size_t i = 0; i < c->proc_count; i++) {
        if (c->procs[i].handle) CloseHandle(c->procs[i].handle);
    }
    free(c->procs);
    free(c);
}

typedef struct {
    const DWORD* pids;
    size_t pid_count;
    HWND windows[64];
    size_t win_count;
} JmEnumWinCtx;

static BOOL CALLBACK enum_client_windows_cb(HWND hwnd, LPARAM lparam) {
    JmEnumWinCtx* ctx = (JmEnumWinCtx*)lparam;
    if (ctx->win_count >= 64) return FALSE;
    DWORD pid = 0;
    if (GetWindowThreadProcessId(hwnd, &pid) != 0
        && pid_in_list(pid, ctx->pids, ctx->pid_count)
        && IsWindowVisible(hwnd)
        && GetWindow(hwnd, GW_OWNER) == NULL
        && GetWindowTextLengthW(hwnd) > 0) {
        ctx->windows[ctx->win_count++] = hwnd;
    }
    return TRUE;
}

static size_t client_find_windows(JmClient* c, HWND* out, size_t max_out) {
    DWORD pids[JM_MAX_JOB_PIDS];
    size_t pid_count = client_job_pids(c, pids, JM_MAX_JOB_PIDS);
    if (pid_count == 0) return 0;

    JmEnumWinCtx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.pids = pids;
    ctx.pid_count = pid_count;
    EnumWindows(enum_client_windows_cb, (LPARAM)&ctx);

    size_t n = ctx.win_count < max_out ? ctx.win_count : max_out;
    for (size_t i = 0; i < n; i++) out[i] = ctx.windows[i];
    return n;
}

static int client_find_game_window(JmClient* c, HWND* out_hwnd, WINDOWPLACEMENT* out_wp) {
    HWND wins[64];
    size_t count = client_find_windows(c, wins, 64);
    int found = 0;
    int64_t largest_size = 0;

    for (size_t i = 0; i < count; i++) {
        WINDOWPLACEMENT wp;
        memset(&wp, 0, sizeof(wp));
        wp.length = sizeof(WINDOWPLACEMENT);
        if (!GetWindowPlacement(wins[i], &wp)) continue;

        int64_t w = (int64_t)(wp.rcNormalPosition.right - wp.rcNormalPosition.left);
        int64_t h = (int64_t)(wp.rcNormalPosition.bottom - wp.rcNormalPosition.top);
        UINT dpi_u = GetDpiForWindow(wins[i]);
        int64_t dpi = dpi_u > 0 ? (int64_t)dpi_u : JM_STANDARD_DPI;

        if (w * JM_STANDARD_DPI < JM_MIN_GAME_WIDTH * dpi || h * JM_STANDARD_DPI < JM_MIN_GAME_HEIGHT * dpi) {
            continue;
        }
        int64_t area = w * h;
        if (area > largest_size) {
            largest_size = area;
            *out_hwnd = wins[i];
            *out_wp = wp;
            found = 1;
        }
    }
    return found;
}

int32_t jm_win32_client_has_window(uint64_t handle) {
    JmClient* c = (JmClient*)(uintptr_t)handle;
    if (!c) return 0;
    HWND hwnd = NULL;
    WINDOWPLACEMENT wp;
    return client_find_game_window(c, &hwnd, &wp) ? 1 : 0;
}

int32_t jm_win32_client_active(uint64_t handle) {
    JmClient* c = (JmClient*)(uintptr_t)handle;
    if (!c) return 0;
    HWND fg = GetForegroundWindow();
    if (!fg) return 0;
    DWORD pid = 0;
    if (GetWindowThreadProcessId(fg, &pid) == 0) return 0;
    DWORD pids[JM_MAX_JOB_PIDS];
    size_t count = client_job_pids(c, pids, JM_MAX_JOB_PIDS);
    return pid_in_list(pid, pids, count) ? 1 : 0;
}

int32_t jm_win32_client_focus(uint64_t handle) {
    JmClient* c = (JmClient*)(uintptr_t)handle;
    if (!c) return 0;
    HWND hwnd = NULL;
    WINDOWPLACEMENT wp;
    if (!client_find_game_window(c, &hwnd, &wp)) {
        HWND wins[64];
        size_t count = client_find_windows(c, wins, 64);
        int64_t best = -1;
        for (size_t i = 0; i < count; i++) {
            RECT r;
            int64_t sz = 0;
            if (GetWindowRect(wins[i], &r)) {
                sz = (int64_t)(r.right - r.left) * (int64_t)(r.bottom - r.top);
            }
            if (sz > best) {
                best = sz;
                hwnd = wins[i];
            }
        }
    }
    if (!hwnd) return 0;
    if (IsIconic(hwnd)) {
        ShowWindowAsync(hwnd, SW_RESTORE);
    }
    return SetForegroundWindow(hwnd) ? 1 : 0;
}

int32_t jm_win32_client_locate(
    uint64_t handle,
    int32_t* out_left, int32_t* out_top,
    int32_t* out_width, int32_t* out_height,
    int32_t* out_maximised
) {
    JmClient* c = (JmClient*)(uintptr_t)handle;
    if (!c) return 0;
    HWND hwnd = NULL;
    WINDOWPLACEMENT wp;
    if (!client_find_game_window(c, &hwnd, &wp)) return 0;

    *out_left = wp.rcNormalPosition.left;
    *out_top = wp.rcNormalPosition.top;
    *out_width = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
    *out_height = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
    *out_maximised = (wp.showCmd == SW_SHOWMAXIMIZED
        || (wp.showCmd == SW_SHOWMINIMIZED && (wp.flags & WPF_RESTORETOMAXIMIZED) != 0)) ? 1 : 0;
    return 1;
}

int32_t jm_win32_client_place(
    uint64_t handle,
    int32_t left, int32_t top, int32_t width, int32_t height,
    int32_t maximised
) {
    JmClient* c = (JmClient*)(uintptr_t)handle;
    if (!c) return 0;
    HWND hwnd = NULL;
    WINDOWPLACEMENT wp;
    if (!client_find_game_window(c, &hwnd, &wp)) return 0;

    wp.flags = WPF_ASYNCWINDOWPLACEMENT;
    wp.showCmd = maximised ? SW_SHOWMAXIMIZED : SW_SHOWNOACTIVATE;
    wp.rcNormalPosition.left = left;
    wp.rcNormalPosition.top = top;
    wp.rcNormalPosition.right = left + width;
    wp.rcNormalPosition.bottom = top + height;
    return SetWindowPlacement(hwnd, &wp) ? 1 : 0;
}

int32_t jm_win32_client_normalise(uint64_t handle) {
    JmClient* c = (JmClient*)(uintptr_t)handle;
    if (!c) return 0;
    HWND hwnd = NULL;
    WINDOWPLACEMENT wp;
    if (!client_find_game_window(c, &hwnd, &wp)) return 0;
    if (!IsIconic(hwnd) && !IsZoomed(hwnd)) return 0;
    return ShowWindowAsync(hwnd, SW_RESTORE) ? 1 : 0;
}

int32_t jm_win32_client_move(
    uint64_t handle,
    int32_t left, int32_t top, int32_t width, int32_t height
) {
    JmClient* c = (JmClient*)(uintptr_t)handle;
    if (!c) return 0;
    HWND hwnd = NULL;
    WINDOWPLACEMENT wp;
    if (!client_find_game_window(c, &hwnd, &wp)) return 0;

    RECT outer;
    if (!GetWindowRect(hwnd, &outer)) return 0;

    RECT visible;
    RECT frame = outer;
    if (DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &visible, sizeof(visible)) == S_OK) {
        frame = visible;
    }

    int32_t dl = frame.left - outer.left;
    int32_t dt = frame.top - outer.top;
    int32_t dr = outer.right - frame.right;
    int32_t db = outer.bottom - frame.bottom;

    return SetWindowPos(
        hwnd,
        NULL,
        left - dl,
        top - dt,
        width + dl + dr,
        height + dt + db,
        SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS
    ) ? 1 : 0;
}

typedef struct {
    int32_t left;
    int32_t top;
    int32_t width;
    int32_t height;
    int32_t primary;
} JmMonitorEntry;

typedef struct {
    JmMonitorEntry items[64];
    size_t count;
} JmMonitorList;

static BOOL CALLBACK enum_monitors_cb(HMONITOR hmon, HDC hdc, LPRECT rect, LPARAM lparam) {
    (void)hdc;
    (void)rect;
    JmMonitorList* list = (JmMonitorList*)lparam;
    if (list->count >= 64) return FALSE;
    MONITORINFO mi;
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hmon, &mi)) {
        JmMonitorEntry* e = &list->items[list->count++];
        e->left = mi.rcWork.left;
        e->top = mi.rcWork.top;
        e->width = mi.rcWork.right - mi.rcWork.left;
        e->height = mi.rcWork.bottom - mi.rcWork.top;
        e->primary = (mi.dwFlags & MONITORINFOF_PRIMARY) ? 1 : 0;
    }
    return TRUE;
}

static int cmp_monitor_entry(const void* a, const void* b) {
    const JmMonitorEntry* ma = (const JmMonitorEntry*)a;
    const JmMonitorEntry* mb = (const JmMonitorEntry*)b;
    if (ma->primary != mb->primary) return mb->primary - ma->primary;
    if (ma->left != mb->left) return (ma->left < mb->left) ? -1 : 1;
    if (ma->top != mb->top) return (ma->top < mb->top) ? -1 : 1;
    return 0;
}

int32_t jm_win32_screens_work_areas(int32_t* out_ints, size_t out_ints_len) {
    JmMonitorList list;
    memset(&list, 0, sizeof(list));
    EnumDisplayMonitors(NULL, NULL, enum_monitors_cb, (LPARAM)&list);

    if (list.count > 1) {
        qsort(list.items, list.count, sizeof(JmMonitorEntry), cmp_monitor_entry);
    }

    size_t max_quads = out_ints_len / 4;
    size_t to_write = list.count < max_quads ? list.count : max_quads;
    for (size_t i = 0; i < to_write; i++) {
        out_ints[i * 4 + 0] = list.items[i].left;
        out_ints[i * 4 + 1] = list.items[i].top;
        out_ints[i * 4 + 2] = list.items[i].width;
        out_ints[i * 4 + 3] = list.items[i].height;
    }
    return (int32_t)to_write;
}

int32_t jm_win32_autostart_get(
    const uint8_t* key_path, size_t key_path_len,
    uint8_t* out, size_t out_cap,
    uint64_t* out_len
) {
    wchar_t* wkey = jm_wide(key_path, key_path_len);
    if (!wkey) return -1;

    HKEY hkey = NULL;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER, wkey, 0, KEY_READ, &hkey);
    free(wkey);
    if (rc == ERROR_FILE_NOT_FOUND) {
        *out_len = 0;
        return -2;
    }
    if (rc != ERROR_SUCCESS) {
        *out_len = 0;
        return -1;
    }

    DWORD cb = 0;
    rc = RegGetValueW(hkey, NULL, L"JagexManager", RRF_RT_REG_SZ, NULL, NULL, &cb);
    if (rc == ERROR_FILE_NOT_FOUND) {
        RegCloseKey(hkey);
        *out_len = 0;
        return -2;
    }
    if (rc != ERROR_SUCCESS || cb == 0) {
        RegCloseKey(hkey);
        *out_len = 0;
        return -1;
    }

    wchar_t* wval = (wchar_t*)malloc(cb + sizeof(wchar_t));
    if (!wval) {
        RegCloseKey(hkey);
        return -1;
    }
    rc = RegGetValueW(hkey, NULL, L"JagexManager", RRF_RT_REG_SZ, NULL, wval, &cb);
    RegCloseKey(hkey);
    if (rc != ERROR_SUCCESS) {
        free(wval);
        *out_len = 0;
        return -1;
    }

    int wlen = (int)wcslen(wval);
    int32_t status = jm_utf8(wval, wlen, out, out_cap, out_len);
    free(wval);
    return status;
}

int32_t jm_win32_autostart_set(
    const uint8_t* key_path, size_t key_path_len,
    const uint8_t* command, size_t command_len
) {
    wchar_t* wkey = jm_wide(key_path, key_path_len);
    wchar_t* wcmd = jm_wide(command, command_len);
    if (!wkey || !wcmd) {
        free(wkey);
        free(wcmd);
        return -1;
    }

    HKEY hkey = NULL;
    LONG rc = RegCreateKeyExW(HKEY_CURRENT_USER, wkey, 0, NULL, 0, KEY_SET_VALUE, NULL, &hkey, NULL);
    free(wkey);
    if (rc != ERROR_SUCCESS) {
        free(wcmd);
        return -1;
    }

    DWORD cb = (DWORD)((wcslen(wcmd) + 1) * sizeof(wchar_t));
    rc = RegSetValueExW(hkey, L"JagexManager", 0, REG_SZ, (const BYTE*)wcmd, cb);
    RegCloseKey(hkey);
    free(wcmd);
    return (rc == ERROR_SUCCESS) ? 0 : -1;
}

int32_t jm_win32_autostart_clear(const uint8_t* key_path, size_t key_path_len) {
    wchar_t* wkey = jm_wide(key_path, key_path_len);
    if (!wkey) return -1;

    HKEY hkey = NULL;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER, wkey, 0, KEY_SET_VALUE, &hkey);
    free(wkey);
    if (rc == ERROR_FILE_NOT_FOUND) return 0;
    if (rc != ERROR_SUCCESS) return -1;

    rc = RegDeleteValueW(hkey, L"JagexManager");
    RegCloseKey(hkey);
    return (rc == ERROR_SUCCESS || rc == ERROR_FILE_NOT_FOUND) ? 0 : -1;
}

static const GUID JM_CLSID_ShellLink =
    { 0x00021401, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
static const GUID JM_IID_IShellLinkW =
    { 0x000214F9, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
static const GUID JM_IID_IPersistFile =
    { 0x0000010B, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };

int32_t jm_win32_shortcut_create(
    const uint8_t* lnk_path, size_t lnk_path_len,
    const uint8_t* target, size_t target_len,
    const uint8_t* args, size_t args_len,
    const uint8_t* desc, size_t desc_len,
    const uint8_t* work_dir, size_t work_dir_len
) {
    wchar_t* wlnk = jm_wide(lnk_path, lnk_path_len);
    wchar_t* wtarget = jm_wide(target, target_len);
    wchar_t* wargs = jm_wide(args, args_len);
    wchar_t* wdesc = jm_wide(desc, desc_len);
    wchar_t* wdir = jm_wide(work_dir, work_dir_len);
    int32_t result = -1;

    if (!wlnk || !wtarget || !wargs || !wdesc || !wdir) goto cleanup;

    HRESULT com_hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    int did_init = SUCCEEDED(com_hr);
    if (!did_init && com_hr != RPC_E_CHANGED_MODE) goto cleanup;

    IShellLinkW* psl = NULL;
    HRESULT hr = CoCreateInstance(&JM_CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &JM_IID_IShellLinkW, (void**)&psl);
    if (SUCCEEDED(hr) && psl) {
        hr = psl->lpVtbl->SetPath(psl, wtarget);
        if (SUCCEEDED(hr)) hr = psl->lpVtbl->SetArguments(psl, wargs);
        if (SUCCEEDED(hr)) hr = psl->lpVtbl->SetDescription(psl, wdesc);
        if (SUCCEEDED(hr)) hr = psl->lpVtbl->SetIconLocation(psl, wtarget, 0);
        if (SUCCEEDED(hr)) hr = psl->lpVtbl->SetWorkingDirectory(psl, wdir);

        IPersistFile* ppf = NULL;
        if (SUCCEEDED(hr)) hr = psl->lpVtbl->QueryInterface(psl, &JM_IID_IPersistFile, (void**)&ppf);
        if (SUCCEEDED(hr) && ppf) {
            hr = ppf->lpVtbl->Save(ppf, wlnk, TRUE);
            if (SUCCEEDED(hr)) {
                result = 0;
            }
            ppf->lpVtbl->Release(ppf);
        }
        psl->lpVtbl->Release(psl);
    }

    if (did_init) CoUninitialize();

cleanup:
    free(wdir);
    free(wdesc);
    free(wargs);
    free(wtarget);
    free(wlnk);
    return result;
}

static void set_clipboard_dword_flag(const wchar_t* format_name, DWORD value) {
    UINT fmt = RegisterClipboardFormatW(format_name);
    if (fmt == 0) return;
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
    if (!h) return;
    void* p = GlobalLock(h);
    if (p) {
        memcpy(p, &value, sizeof(DWORD));
        GlobalUnlock(h);
        if (!SetClipboardData(fmt, h)) {
            GlobalFree(h);
        }
    } else {
        GlobalFree(h);
    }
}

int32_t jm_win32_clipboard_set_private(const uint8_t* text, size_t text_len) {
    wchar_t* wtext = jm_wide(text, text_len);
    if (!wtext) return -1;

    BOOL opened = FALSE;
    for (int attempt = 0; attempt < 10; attempt++) {
        if (OpenClipboard(NULL)) {
            opened = TRUE;
            break;
        }
        if (attempt < 9) Sleep(100);
    }
    if (!opened) {
        free(wtext);
        return -1;
    }

    EmptyClipboard();

    size_t bytes = (wcslen(wtext) + 1) * sizeof(wchar_t);
    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    int32_t status = -1;
    if (hmem) {
        void* p = GlobalLock(hmem);
        if (p) {
            memcpy(p, wtext, bytes);
            GlobalUnlock(hmem);
            if (SetClipboardData(CF_UNICODETEXT, hmem)) {
                status = 0;
            } else {
                GlobalFree(hmem);
            }
        } else {
            GlobalFree(hmem);
        }
    }

    if (status == 0) {
        set_clipboard_dword_flag(L"ExcludeClipboardContentFromMonitorProcessing", 0);
        set_clipboard_dword_flag(L"CanIncludeInClipboardHistory", 0);
        set_clipboard_dword_flag(L"CanUploadToCloudClipboard", 0);
    }

    CloseClipboard();
    free(wtext);
    return status;
}

uint64_t jm_win32_mutex_acquire(const uint8_t* name, size_t name_len) {
    wchar_t* wname = jm_wide(name, name_len);
    if (!wname) return 0;

    HANDLE h = CreateMutexW(NULL, TRUE, wname);
    DWORD err = GetLastError();
    free(wname);

    if (!h) return 0;
    if (err == ERROR_ALREADY_EXISTS) {
        CloseHandle(h);
        return 0;
    }
    return (uint64_t)(uintptr_t)h;
}

void jm_win32_mutex_release(uint64_t handle) {
    HANDLE h = (HANDLE)(uintptr_t)handle;
    if (!h) return;
    ReleaseMutex(h);
    CloseHandle(h);
}

void jm_win32_trim_working_set(void) {
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
}

void jm_win32_sleep_ms(uint32_t ms) {
    Sleep(ms);
}

int32_t jm_win32_exe_path(uint8_t* out, size_t out_cap, uint64_t* out_len) {
    wchar_t wbuf[32768];
    DWORD len = GetModuleFileNameW(NULL, wbuf, 32768);
    if (len == 0 || len >= 32768) {
        *out_len = 0;
        return -1;
    }
    return jm_utf8(wbuf, (int)len, out, out_cap, out_len);
}

int32_t jm_win32_launcher_running(void) {
    DWORD my_session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &my_session);

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    int32_t found = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"JagexLauncher.exe") == 0) {
                DWORD sess = 0;
                if (ProcessIdToSessionId(pe.th32ProcessID, &sess) && sess == my_session) {
                    found = 1;
                    break;
                }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

typedef struct {
    DWORD pid;
    HWND window;
} JmMainWindow;

static BOOL CALLBACK main_window_cb(HWND hwnd, LPARAM lparam) {
    JmMainWindow* main = (JmMainWindow*)lparam;
    DWORD pid = 0;
    if (GetWindowThreadProcessId(hwnd, &pid) != 0 && pid == main->pid
        && GetWindow(hwnd, GW_OWNER) == NULL && IsWindowVisible(hwnd)) {
        main->window = hwnd;
        return FALSE;
    }
    return TRUE;
}

static int ask_close(DWORD pid) {
    JmMainWindow main = { pid, NULL };
    EnumWindows(main_window_cb, (LPARAM)&main);
    if (!main.window || (GetWindowLongW(main.window, GWL_STYLE) & WS_DISABLED)) return 0;
    PostMessageW(main.window, WM_CLOSE, 0, 0);
    return 1;
}

int32_t jm_win32_launcher_close(const uint8_t* install_path, size_t install_path_len) {
    wchar_t* winstall = jm_wide(install_path, install_path_len);
    if (!winstall) return 0;

    DWORD my_session = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &my_session);

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        free(winstall);
        return 0;
    }

    HANDLE handles[64];
    DWORD pids[64];
    DWORD count = 0;

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (count >= 64) break;
            if (_wcsicmp(pe.szExeFile, L"JagexLauncher.exe") != 0) continue;
            DWORD sess = 0;
            if (!ProcessIdToSessionId(pe.th32ProcessID, &sess) || sess != my_session) continue;

            HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pe.th32ProcessID);
            if (!h) continue;

            wchar_t img[32768];
            DWORD img_len = 32768;
            if (QueryFullProcessImageNameW(h, 0, img, &img_len) && _wcsicmp(img, winstall) == 0) {
                handles[count] = h;
                pids[count] = pe.th32ProcessID;
                count++;
            } else {
                CloseHandle(h);
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    free(winstall);

    int asked = 0;
    for (DWORD i = 0; i < count; i++) {
        if (ask_close(pids[i])) asked = 1;
    }

    if (asked && count > 0) {
        WaitForMultipleObjects(count, handles, TRUE, 5000);
    }

    for (DWORD i = 0; i < count; i++) {
        if (WaitForSingleObject(handles[i], 0) != WAIT_OBJECT_0) TerminateProcess(handles[i], (UINT)-1);
    }

    if (count > 0) {
        WaitForMultipleObjects(count, handles, TRUE, 10000);
        for (DWORD i = 0; i < count; i++) CloseHandle(handles[i]);
    }

    return jm_win32_launcher_running() ? 0 : 1;
}

int32_t jm_win32_launcher_start(const uint8_t* install_path, size_t install_path_len, uint32_t* error) {
    *error = 0;
    wchar_t* wpath = jm_wide(install_path, install_path_len);
    if (!wpath) return 0;

    wchar_t* workdir = wide_dirname(wpath);
    size_t len = wcslen(wpath);
    wchar_t* cmdline = (wchar_t*)malloc((len + 3) * sizeof(wchar_t));
    if (!cmdline) {
        free(workdir);
        free(wpath);
        return 0;
    }
    _snwprintf(cmdline, len + 3, L"\"%ls\"", wpath);
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);

    BOOL ok = CreateProcessW(
        NULL,
        cmdline,
        NULL,
        NULL,
        FALSE,
        0,
        NULL,
        (workdir && workdir[0] != L'\0') ? workdir : NULL,
        &si,
        &pi
    );
    if (ok) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    } else {
        *error = GetLastError();
    }
    free(cmdline);
    free(workdir);
    free(wpath);
    return ok ? 1 : 0;
}

static wchar_t* build_file_filter(const wchar_t* desc, const wchar_t* ext) {
    if (!desc || !ext || desc[0] == L'\0' || ext[0] == L'\0') return NULL;
    size_t dlen = wcslen(desc);
    size_t elen = wcslen(ext);
    wchar_t* buf = (wchar_t*)malloc((dlen + 1 + elen + 2) * sizeof(wchar_t));
    if (!buf) return NULL;
    memcpy(buf, desc, (dlen + 1) * sizeof(wchar_t));
    memcpy(buf + dlen + 1, ext, (elen + 1) * sizeof(wchar_t));
    buf[dlen + 1 + elen + 1] = L'\0';
    return buf;
}

int32_t jm_win32_open_file_dialog(
    uint64_t owner_hwnd,
    const uint8_t* title, size_t title_len,
    const uint8_t* filter_desc, size_t desc_len,
    const uint8_t* filter_ext, size_t ext_len,
    uint8_t* out_buf, size_t out_cap,
    uint64_t* out_len
) {
    *out_len = 0;
    wchar_t* wtitle = jm_wide(title, title_len);
    wchar_t* wdesc = jm_wide(filter_desc, desc_len);
    wchar_t* wext = jm_wide(filter_ext, ext_len);
    wchar_t* wfilter = build_file_filter(wdesc, wext);
    wchar_t* file_buf = (wchar_t*)calloc(32768, sizeof(wchar_t));
    int32_t result = -1;

    if (!file_buf) goto cleanup;

    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = (HWND)(uintptr_t)owner_hwnd;
    ofn.lpstrFilter = wfilter;
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = 32768;
    ofn.lpstrTitle = (wtitle && wtitle[0] != L'\0') ? wtitle : NULL;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;

    if (GetOpenFileNameW(&ofn)) {
        int32_t rc = jm_utf8(file_buf, (int)wcslen(file_buf), out_buf, out_cap, out_len);
        result = (rc == 0) ? 1 : -1;
    } else {
        DWORD err = CommDlgExtendedError();
        result = (err == 0) ? 0 : -1;
    }

cleanup:
    free(file_buf);
    free(wfilter);
    free(wext);
    free(wdesc);
    free(wtitle);
    return result;
}

int32_t jm_win32_save_file_dialog(
    uint64_t owner_hwnd,
    const uint8_t* title, size_t title_len,
    const uint8_t* filter_desc, size_t desc_len,
    const uint8_t* filter_ext, size_t ext_len,
    const uint8_t* default_name, size_t def_len,
    uint8_t* out_buf, size_t out_cap,
    uint64_t* out_len
) {
    *out_len = 0;
    wchar_t* wtitle = jm_wide(title, title_len);
    wchar_t* wdesc = jm_wide(filter_desc, desc_len);
    wchar_t* wext = jm_wide(filter_ext, ext_len);
    wchar_t* wdef = jm_wide(default_name, def_len);
    wchar_t* wfilter = build_file_filter(wdesc, wext);
    wchar_t* file_buf = (wchar_t*)calloc(32768, sizeof(wchar_t));
    int32_t result = -1;

    if (!file_buf) goto cleanup;

    if (wdef && wdef[0] != L'\0') {
        wcsncpy(file_buf, wdef, 32767);
        file_buf[32767] = L'\0';
    }

    const wchar_t* def_ext = NULL;
    if (wext && wext[0] == L'*' && wext[1] == L'.' && wext[2] != L'\0'
        && wcschr(wext + 2, L';') == NULL && wcschr(wext + 2, L'*') == NULL) {
        def_ext = wext + 2;
    }

    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = (HWND)(uintptr_t)owner_hwnd;
    ofn.lpstrFilter = wfilter;
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file_buf;
    ofn.nMaxFile = 32768;
    ofn.lpstrTitle = (wtitle && wtitle[0] != L'\0') ? wtitle : NULL;
    ofn.lpstrDefExt = def_ext;
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;

    if (GetSaveFileNameW(&ofn)) {
        int32_t rc = jm_utf8(file_buf, (int)wcslen(file_buf), out_buf, out_cap, out_len);
        result = (rc == 0) ? 1 : -1;
    } else {
        DWORD err = CommDlgExtendedError();
        result = (err == 0) ? 0 : -1;
    }

cleanup:
    free(file_buf);
    free(wfilter);
    free(wdef);
    free(wext);
    free(wdesc);
    free(wtitle);
    return result;
}

int32_t jm_win32_set_window_dark_mode(uint64_t hwnd, int32_t dark) {
    HWND h = (HWND)(uintptr_t)hwnd;
    if (!h) return 0;
    BOOL val = dark ? TRUE : FALSE;
    HRESULT hr = DwmSetWindowAttribute(h, 20, &val, sizeof(val));
    if (FAILED(hr)) {
        hr = DwmSetWindowAttribute(h, 19, &val, sizeof(val));
    }
    return SUCCEEDED(hr) ? 1 : 0;
}

int32_t jm_win32_system_is_dark(void) {
    static const wchar_t* const names[] = { L"AppsUseLightTheme", L"SystemUsesLightTheme" };
    for (int i = 0; i < 2; i++) {
        DWORD light = 0;
        DWORD size = sizeof(light);
        if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                names[i], RRF_RT_REG_DWORD, NULL, &light, &size) == ERROR_SUCCESS) {
            return light == 0;
        }
    }
    return 1;
}

int32_t jm_win32_first_day_of_week(void) {
    wchar_t buf[4];
    memset(buf, 0, sizeof(buf));
    int n = GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_IFIRSTDAYOFWEEK, buf, 4);
    if (n <= 0 || buf[0] < L'0' || buf[0] > L'6') {
        return 1;
    }
    int32_t win_day = (int32_t)(buf[0] - L'0');
    return (win_day + 1) % 7;
}

int64_t jm_win32_tz_offset_secs(void) {
    TIME_ZONE_INFORMATION tzi;
    memset(&tzi, 0, sizeof(tzi));
    DWORD state = GetTimeZoneInformation(&tzi);
    if (state == TIME_ZONE_ID_INVALID) {
        return 0;
    }
    int64_t total_bias = (int64_t)tzi.Bias + (int64_t)(state == TIME_ZONE_ID_DAYLIGHT ? tzi.DaylightBias : tzi.StandardBias);
    return -total_bias * 60;
}
