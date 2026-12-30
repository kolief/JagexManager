#include "shim.h"

#include <objbase.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <propkey.h>
#include <propvarutil.h>

typedef struct {
    const wchar_t* category;
    const wchar_t* title;
    const wchar_t* arguments;
    IShellLinkW* link;
} Jump;

static wchar_t* link_key(IShellLinkW* link) {
    wchar_t path[MAX_PATH] = L"";
    wchar_t arguments[INFOTIPSIZE] = L"";
    IPropertyStore* store = NULL;
    PROPVARIANT title;
    PropVariantInit(&title);
    IShellLinkW_GetPath(link, path, MAX_PATH, NULL, SLGP_RAWPATH);
    IShellLinkW_GetArguments(link, arguments, INFOTIPSIZE);
    if (SUCCEEDED(IShellLinkW_QueryInterface(link, &IID_IPropertyStore, (void**)&store))) {
        IPropertyStore_GetValue(store, &PKEY_Title, &title);
        IPropertyStore_Release(store);
    }
    const wchar_t* name = title.vt == VT_LPWSTR && title.pwszVal ? title.pwszVal : L"";
    size_t head = wcslen(path) + wcslen(name);
    wchar_t* key = (wchar_t*)malloc((head + wcslen(arguments) + 1) * sizeof(wchar_t));
    if (key) {
        wcscpy(key, path);
        wcscat(key, name);
        CharUpperBuffW(key, (DWORD)head);
        wcscat(key, arguments);
    }
    PropVariantClear(&title);
    return key;
}

static int link_removed(IObjectArray* removed, IShellLinkW* link) {
    UINT count = 0;
    int found = 0;
    if (!removed || FAILED(IObjectArray_GetCount(removed, &count)) || count == 0) return 0;
    wchar_t* key = link_key(link);
    for (UINT i = 0; key && !found && i < count; i++) {
        IShellLinkW* other = NULL;
        if (FAILED(IObjectArray_GetAt(removed, i, &IID_IShellLinkW, (void**)&other))) continue;
        wchar_t* other_key = link_key(other);
        found = other_key && wcscmp(key, other_key) == 0;
        free(other_key);
        IShellLinkW_Release(other);
    }
    free(key);
    return found;
}

static IShellLinkW* jump_link(const wchar_t* program, const Jump* jump) {
    if (jump->title[0] == L'\0' || wcslen(program) >= MAX_PATH) return NULL;
    IShellLinkW* link = NULL;
    IPropertyStore* store = NULL;
    PROPVARIANT title;
    PropVariantInit(&title);
    HRESULT hr = CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void**)&link);
    if (SUCCEEDED(hr)) hr = IShellLinkW_SetPath(link, program);
    if (SUCCEEDED(hr) && jump->arguments[0]) hr = IShellLinkW_SetArguments(link, jump->arguments);
    if (SUCCEEDED(hr)) hr = IShellLinkW_SetIconLocation(link, program, 0);
    if (SUCCEEDED(hr)) hr = IShellLinkW_QueryInterface(link, &IID_IPropertyStore, (void**)&store);
    if (SUCCEEDED(hr)) {
        size_t size = (wcslen(jump->title) + 1) * sizeof(wchar_t);
        title.pwszVal = (LPWSTR)CoTaskMemAlloc(size);
        if (title.pwszVal) {
            memcpy(title.pwszVal, jump->title, size);
            title.vt = VT_LPWSTR;
            hr = IPropertyStore_SetValue(store, &PKEY_Title, &title);
        } else {
            hr = E_OUTOFMEMORY;
        }
    }
    if (SUCCEEDED(hr)) hr = IPropertyStore_Commit(store);
    PropVariantClear(&title);
    if (store) IPropertyStore_Release(store);
    if (FAILED(hr) && link) {
        IShellLinkW_Release(link);
        link = NULL;
    }
    return link;
}

static void append_category(ICustomDestinationList* list, Jump* jumps, size_t count, size_t from) {
    IObjectCollection* links = NULL;
    IObjectArray* array = NULL;
    if (FAILED(CoCreateInstance(&CLSID_EnumerableObjectCollection, NULL, CLSCTX_INPROC_SERVER, &IID_IObjectCollection, (void**)&links))) return;
    for (size_t i = from; i < count; i++) {
        if (jumps[i].link && wcscmp(jumps[i].category, jumps[from].category) == 0) {
            IObjectCollection_AddObject(links, (IUnknown*)jumps[i].link);
        }
    }
    if (SUCCEEDED(IObjectCollection_QueryInterface(links, &IID_IObjectArray, (void**)&array))) {
        ICustomDestinationList_AppendCategory(list, jumps[from].category, array);
        IObjectArray_Release(array);
    }
    IObjectCollection_Release(links);
}

int32_t jm_win32_jumps_show(const uint8_t* program, size_t program_len, const uint8_t* entries, size_t entries_len) {
    wchar_t* wprogram = jm_wide(program, program_len);
    wchar_t* text = jm_wide(entries, entries_len);
    Jump* jumps = NULL;
    size_t count = 0;
    int32_t shown = 0;
    if (!wprogram || !text) goto cleanup;

    for (const wchar_t* c = text; *c; c++) {
        if (*c == L'\n') count++;
    }
    jumps = (Jump*)calloc(count + 1, sizeof(Jump));
    if (!jumps) goto cleanup;
    wchar_t* at = text;
    for (size_t i = 0; i < count; i++) {
        wchar_t* end = wcschr(at, L'\n');
        *end = L'\0';
        wchar_t* title = wcschr(at, L'\t');
        wchar_t* arguments = title ? wcschr(title + 1, L'\t') : NULL;
        if (!arguments) goto cleanup;
        *title = L'\0';
        *arguments = L'\0';
        jumps[i].category = at;
        jumps[i].title = title + 1;
        jumps[i].arguments = arguments + 1;
        at = end + 1;
    }

    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(com) && com != RPC_E_CHANGED_MODE) goto cleanup;
    ICustomDestinationList* list = NULL;
    IObjectArray* removed = NULL;
    UINT slots = 0;
    HRESULT hr = CoCreateInstance(&CLSID_DestinationList, NULL, CLSCTX_INPROC_SERVER, &IID_ICustomDestinationList, (void**)&list);
    if (SUCCEEDED(hr)) {
        PWSTR app = NULL;
        if (SUCCEEDED(GetCurrentProcessExplicitAppUserModelID(&app)) && app) {
            hr = ICustomDestinationList_SetAppID(list, app);
            CoTaskMemFree(app);
        }
    }
    if (SUCCEEDED(hr)) hr = ICustomDestinationList_BeginList(list, &slots, &IID_IObjectArray, (void**)&removed);
    if (SUCCEEDED(hr)) {
        for (size_t i = 0; i < count; i++) {
            jumps[i].link = jump_link(wprogram, &jumps[i]);
            if (jumps[i].link && link_removed(removed, jumps[i].link)) {
                IShellLinkW_Release(jumps[i].link);
                jumps[i].link = NULL;
            }
        }
        for (size_t i = count; i-- > 0;) {
            int first = jumps[i].link != NULL;
            for (size_t j = 0; first && j < i; j++) {
                if (jumps[j].link && wcscmp(jumps[j].category, jumps[i].category) == 0) first = 0;
            }
            if (first) append_category(list, jumps, count, i);
        }
        hr = ICustomDestinationList_CommitList(list);
        shown = SUCCEEDED(hr);
    }
    for (size_t i = 0; i < count; i++) {
        if (jumps[i].link) IShellLinkW_Release(jumps[i].link);
    }
    if (removed) IObjectArray_Release(removed);
    if (list) ICustomDestinationList_Release(list);
    if (SUCCEEDED(com)) CoUninitialize();

cleanup:
    free(jumps);
    free(text);
    free(wprogram);
    return shown;
}
