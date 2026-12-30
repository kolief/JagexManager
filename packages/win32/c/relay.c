#include "shim.h"

#include <aclapi.h>
#include <sddl.h>

#define RELAY_LIMIT 1024
#define RELAY_PATIENCE 2000
#define RELAY_RETRY 1000

typedef struct Heard {
    struct Heard* next;
    size_t len;
    uint8_t text[RELAY_LIMIT];
} Heard;

typedef struct {
    wchar_t* name;
    HANDLE next;
    HANDLE stop;
    HANDLE ready;
    HANDLE thread;
    CRITICAL_SECTION lock;
    Heard* first;
    Heard* last;
} Relay;

static void* token_part(TOKEN_INFORMATION_CLASS part) {
    HANDLE token = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return NULL;
    DWORD size = 0;
    GetTokenInformation(token, part, NULL, 0, &size);
    void* data = size ? malloc(size) : NULL;
    if (data && !GetTokenInformation(token, part, data, size, &size)) {
        free(data);
        data = NULL;
    }
    CloseHandle(token);
    return data;
}

int32_t jm_win32_pipe_name(uint8_t* out, size_t out_cap, uint64_t* out_len) {
    *out_len = 0;
    TOKEN_USER* user = (TOKEN_USER*)token_part(TokenUser);
    LPWSTR sid = NULL;
    int32_t status = -1;
    if (user && ConvertSidToStringSidW(user->User.Sid, &sid)) {
        DWORD session = 0;
        wchar_t name[512];
        ProcessIdToSessionId(GetCurrentProcessId(), &session);
        int len = _snwprintf(name, 512, L"\\\\.\\pipe\\JagexManager.%ls.%lu", sid, (unsigned long)session);
        if (len > 0 && len < 512) status = jm_utf8(name, len, out, out_cap, out_len);
        LocalFree(sid);
    }
    free(user);
    return status;
}

static HANDLE relay_open(const wchar_t* name) {
    TOKEN_OWNER* owner = (TOKEN_OWNER*)token_part(TokenOwner);
    LPWSTR sid = NULL;
    PSECURITY_DESCRIPTOR guard = NULL;
    HANDLE pipe = INVALID_HANDLE_VALUE;
    if (owner && ConvertSidToStringSidW(owner->Owner, &sid)) {
        wchar_t rule[512];
        int len = _snwprintf(rule, 512, L"O:%lsD:(A;;FA;;;%ls)", sid, sid);
        if (len > 0 && len < 512 && ConvertStringSecurityDescriptorToSecurityDescriptorW(rule, SDDL_REVISION_1, &guard, NULL)) {
            SECURITY_ATTRIBUTES security = { sizeof(security), guard, FALSE };
            pipe = CreateNamedPipeW(name, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED,
                PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 2, 0, 0, 0, &security);
            LocalFree(guard);
        }
        LocalFree(sid);
    }
    free(owner);
    return pipe;
}

static int own_pipe(HANDLE pipe) {
    TOKEN_OWNER* owner = (TOKEN_OWNER*)token_part(TokenOwner);
    PSID remote = NULL;
    PSECURITY_DESCRIPTOR guard = NULL;
    int same = owner
        && GetSecurityInfo(pipe, SE_KERNEL_OBJECT, OWNER_SECURITY_INFORMATION, &remote, NULL, NULL, NULL, &guard) == ERROR_SUCCESS
        && remote && EqualSid(remote, owner->Owner);
    if (guard) LocalFree(guard);
    free(owner);
    return same;
}

int32_t jm_win32_relay_send(const uint8_t* pipe_name, size_t pipe_name_len, const uint8_t* message, size_t message_len) {
    wchar_t* name = jm_wide(pipe_name, pipe_name_len);
    if (!name) return 0;

    HANDLE pipe = INVALID_HANDLE_VALUE;
    ULONGLONG until = GetTickCount64() + RELAY_PATIENCE;
    for (;;) {
        pipe = CreateFileW(name, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (pipe != INVALID_HANDLE_VALUE) break;
        DWORD error = GetLastError();
        ULONGLONG now = GetTickCount64();
        if (now >= until || (error != ERROR_FILE_NOT_FOUND && error != ERROR_PIPE_BUSY)) break;
        if (error == ERROR_PIPE_BUSY) WaitNamedPipeW(name, (DWORD)(until - now));
        else Sleep(10);
    }
    free(name);
    if (pipe == INVALID_HANDLE_VALUE) return 0;

    int sent = 0;
    if (own_pipe(pipe)) {
        ULONG server = 0;
        if (GetNamedPipeServerProcessId(pipe, &server)) AllowSetForegroundWindow(server);
        DWORD written = 0;
        sent = WriteFile(pipe, message, (DWORD)message_len, &written, NULL) && written == (DWORD)message_len;
        if (sent) FlushFileBuffers(pipe);
    }
    CloseHandle(pipe);
    return sent;
}

static int relay_finish(Relay* r, HANDLE pipe, OVERLAPPED* work, DWORD patience, DWORD* moved) {
    HANDLE waits[2] = { r->stop, work->hEvent };
    if (WaitForMultipleObjects(2, waits, FALSE, patience) == WAIT_OBJECT_0 + 1) {
        return GetOverlappedResult(pipe, work, moved, FALSE);
    }
    CancelIoEx(pipe, work);
    GetOverlappedResult(pipe, work, moved, TRUE);
    SetLastError(ERROR_OPERATION_ABORTED);
    return 0;
}

static int relay_connect(Relay* r, HANDLE pipe) {
    OVERLAPPED work;
    memset(&work, 0, sizeof(work));
    work.hEvent = r->ready;
    ResetEvent(r->ready);
    if (ConnectNamedPipe(pipe, &work)) return 1;
    DWORD error = GetLastError();
    if (error == ERROR_PIPE_CONNECTED) return 1;
    DWORD moved = 0;
    return error == ERROR_IO_PENDING && relay_finish(r, pipe, &work, INFINITE, &moved);
}

static int relay_read(Relay* r, HANDLE pipe, Heard* heard) {
    ULONGLONG until = GetTickCount64() + RELAY_PATIENCE;
    while (heard->len < RELAY_LIMIT) {
        OVERLAPPED work;
        memset(&work, 0, sizeof(work));
        work.hEvent = r->ready;
        ResetEvent(r->ready);
        DWORD moved = 0;
        BOOL done = ReadFile(pipe, heard->text + heard->len, (DWORD)(RELAY_LIMIT - heard->len), NULL, &work);
        if (done) {
            done = GetOverlappedResult(pipe, &work, &moved, TRUE);
        } else if (GetLastError() == ERROR_IO_PENDING) {
            ULONGLONG now = GetTickCount64();
            done = relay_finish(r, pipe, &work, now < until ? (DWORD)(until - now) : 0, &moved);
        }
        if (!done) return GetLastError() == ERROR_BROKEN_PIPE;
        if (moved == 0) return 1;
        heard->len += moved;
    }
    return 1;
}

static DWORD WINAPI relay_run(void* state) {
    Relay* r = (Relay*)state;
    while (WaitForSingleObject(r->stop, 0) != WAIT_OBJECT_0) {
        if (r->next == INVALID_HANDLE_VALUE) r->next = relay_open(r->name);
        if (r->next == INVALID_HANDLE_VALUE || !relay_connect(r, r->next)) {
            if (r->next != INVALID_HANDLE_VALUE) CloseHandle(r->next);
            r->next = INVALID_HANDLE_VALUE;
            WaitForSingleObject(r->stop, RELAY_RETRY);
            continue;
        }
        HANDLE pipe = r->next;
        r->next = relay_open(r->name);
        if (r->next == INVALID_HANDLE_VALUE) {
            CloseHandle(pipe);
            WaitForSingleObject(r->stop, RELAY_RETRY);
            continue;
        }
        Heard* heard = (Heard*)calloc(1, sizeof(Heard));
        int kept = heard && relay_read(r, pipe, heard) && heard->len > 0;
        CloseHandle(pipe);
        if (!kept) {
            free(heard);
            continue;
        }
        EnterCriticalSection(&r->lock);
        if (r->last) r->last->next = heard;
        else r->first = heard;
        r->last = heard;
        LeaveCriticalSection(&r->lock);
        jm_wake();
    }
    if (r->next != INVALID_HANDLE_VALUE) CloseHandle(r->next);
    return 0;
}

static void relay_free(Relay* r) {
    while (r->first) {
        Heard* next = r->first->next;
        free(r->first);
        r->first = next;
    }
    if (r->thread) CloseHandle(r->thread);
    if (r->stop) CloseHandle(r->stop);
    if (r->ready) CloseHandle(r->ready);
    DeleteCriticalSection(&r->lock);
    free(r->name);
    free(r);
}

uint64_t jm_win32_relay_listen(const uint8_t* pipe_name, size_t pipe_name_len) {
    Relay* r = (Relay*)calloc(1, sizeof(Relay));
    if (!r) return 0;
    InitializeCriticalSection(&r->lock);
    r->name = jm_wide(pipe_name, pipe_name_len);
    r->stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    r->ready = CreateEventW(NULL, TRUE, FALSE, NULL);
    r->next = INVALID_HANDLE_VALUE;
    if (r->name && r->stop && r->ready) {
        r->next = relay_open(r->name);
        r->thread = CreateThread(NULL, 0, relay_run, r, 0, NULL);
        if (r->thread) return (uint64_t)(uintptr_t)r;
        if (r->next != INVALID_HANDLE_VALUE) CloseHandle(r->next);
    }
    relay_free(r);
    return 0;
}

int32_t jm_win32_relay_poll(uint64_t handle, uint8_t* out, size_t out_cap, uint64_t* out_len) {
    Relay* r = (Relay*)(uintptr_t)handle;
    *out_len = 0;
    EnterCriticalSection(&r->lock);
    Heard* heard = r->first;
    if (heard && heard->len <= out_cap) {
        r->first = heard->next;
        if (!r->first) r->last = NULL;
    } else {
        heard = NULL;
    }
    LeaveCriticalSection(&r->lock);
    if (!heard) return 0;
    memcpy(out, heard->text, heard->len);
    *out_len = (uint64_t)heard->len;
    free(heard);
    return 1;
}

void jm_win32_relay_close(uint64_t handle) {
    Relay* r = (Relay*)(uintptr_t)handle;
    SetEvent(r->stop);
    WaitForSingleObject(r->thread, INFINITE);
    relay_free(r);
}
