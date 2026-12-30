#ifndef JM_SHIM_H
#define JM_SHIM_H

#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#define COBJMACROS

#include <windows.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

wchar_t* jm_wide(const uint8_t* src, size_t len);
int32_t jm_utf8(const wchar_t* src, int wlen, uint8_t* out, size_t out_cap, uint64_t* out_len);
wchar_t* jm_copy(const wchar_t* text);
void jm_wipe(wchar_t* text);
void jm_wake(void);
BOOL jm_delete_tree(const wchar_t* folder);
void jm_error_text(DWORD code, wchar_t* out, size_t cap);

#endif
