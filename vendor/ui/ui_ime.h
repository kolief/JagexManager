#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifndef UI_IME_INLINE_CAP
#define UI_IME_INLINE_CAP 64u
#endif
#ifndef UI_IME_COMMIT_INLINE
#define UI_IME_COMMIT_INLINE 16u
#endif

_Static_assert(UI_IME_INLINE_CAP >= 5u, "UI_IME_INLINE_CAP must hold a 4-byte scalar + NUL");
_Static_assert(UI_IME_COMMIT_INLINE >= 1u, "UI_IME_COMMIT_INLINE must be positive");

static inline size_t ui_utf8_clamp(const uint8_t *buf, size_t len, size_t max_len) {
    if (!buf || len == 0u || max_len == 0u) return 0u;
    size_t limit = len < max_len ? len : max_len;
    size_t i = 0u;
    while (i < limit) {
        uint8_t b0 = buf[i];
        if (b0 < 0x80u) {
            i += 1u;
        } else if (b0 >= 0xC2u && b0 <= 0xDFu) {
            if (limit - i < 2u || (buf[i + 1u] & 0xC0u) != 0x80u) break;
            i += 2u;
        } else if (b0 >= 0xE0u && b0 <= 0xEFu) {
            if (limit - i < 3u) break;
            uint8_t b1 = buf[i + 1u];
            uint8_t b2 = buf[i + 2u];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) break;
            if ((b0 == 0xE0u && b1 < 0xA0u) || (b0 == 0xEDu && b1 >= 0xA0u)) break;
            i += 3u;
        } else if (b0 >= 0xF0u && b0 <= 0xF4u) {
            if (limit - i < 4u) break;
            uint8_t b1 = buf[i + 1u];
            uint8_t b2 = buf[i + 2u];
            uint8_t b3 = buf[i + 3u];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u) break;
            if ((b0 == 0xF0u && b1 < 0x90u) || (b0 == 0xF4u && b1 >= 0x90u)) break;
            i += 4u;
        } else {
            break;
        }
    }
    return i;
}

static inline uint32_t ui_utf8_first_scalar(const uint8_t *buf, size_t len) {
    size_t valid = ui_utf8_clamp(buf, len, len < 4u ? len : 4u);
    if (valid == 0u) return 0u;
    uint8_t b0 = buf[0];
    if (b0 < 0x80u) return (uint32_t)b0;
    if (b0 <= 0xDFu) return (((uint32_t)(b0 & 0x1Fu)) << 6) | (uint32_t)(buf[1] & 0x3Fu);
    if (b0 <= 0xEFu) {
        return (((uint32_t)(b0 & 0x0Fu)) << 12)
             | (((uint32_t)(buf[1] & 0x3Fu)) << 6)
             | (uint32_t)(buf[2] & 0x3Fu);
    }
    return (((uint32_t)(b0 & 0x07u)) << 18)
         | (((uint32_t)(buf[1] & 0x3Fu)) << 12)
         | (((uint32_t)(buf[2] & 0x3Fu)) << 6)
         | (uint32_t)(buf[3] & 0x3Fu);
}

static inline uint32_t ui_utf8_scalar_at(const uint8_t *s, size_t len, size_t i) {
    if (!s || i >= len) return 0u;
    uint32_t cp = ui_utf8_first_scalar(s + i, len - i);
    return (cp != 0u || s[i] == 0u) ? cp : 0xFFFDu;
}

typedef struct UiImeBuf {
    char    *heap;
    uint32_t len;
    uint32_t cap;
    char     inl[UI_IME_INLINE_CAP];
} UiImeBuf;

static inline const char *ui_ime_buf_data(const UiImeBuf *b) {
    return b->heap ? b->heap : b->inl;
}

static inline void ui_ime_buf_clear(UiImeBuf *b) {
    if (!b) return;
    if (b->heap && b->cap > 4096u) {
        free(b->heap);
        b->heap = NULL;
        b->cap = 0u;
    }
    b->len = 0u;
    if (b->heap) b->heap[0] = '\0';
    else b->inl[0] = '\0';
}

static inline void ui_ime_buf_free(UiImeBuf *b) {
    if (!b) return;
    free(b->heap);
    b->heap = NULL;
    b->len = 0u;
    b->cap = 0u;
    b->inl[0] = '\0';
}

static inline bool ui_ime_buf_set(UiImeBuf *b, const uint8_t *src, size_t len) {
    if (!b) return false;
    if (!src || len == 0u) {
        ui_ime_buf_clear(b);
        return true;
    }
    size_t n = ui_utf8_clamp(src, len, len);
    if (n > (size_t)INT32_MAX) return false;
    if (n == 0u) {
        ui_ime_buf_clear(b);
        return true;
    }
    size_t need = n + 1u;
    char *dst = NULL;
    if (!b->heap && need <= (size_t)UI_IME_INLINE_CAP) {
        dst = b->inl;
        memmove(dst, src, n);
    } else if (b->heap && need <= (size_t)b->cap) {
        dst = b->heap;
        memmove(dst, src, n);
    } else {
        size_t max_cap = (size_t)INT32_MAX + 1u;
        size_t new_cap = (b->heap && b->cap >= 256u) ? (size_t)b->cap : 256u;
        while (new_cap < need) {
            if (new_cap > max_cap / 2u) {
                new_cap = max_cap;
                break;
            }
            new_cap *= 2u;
        }
        char *next = (char *)malloc(new_cap);
        if (!next) return false;
        memcpy(next, src, n);
        free(b->heap);
        b->heap = next;
        b->cap = (uint32_t)new_cap;
        dst = next;
    }
    dst[n] = '\0';
    b->len = (uint32_t)n;
    return true;
}

static inline size_t ui_ime_buf_read(const UiImeBuf *b, uint8_t *out, size_t out_cap) {
    if (!b || b->len == 0u) return 0u;
    if (!out && out_cap > 0u) return 0u;
    const uint8_t *data = (const uint8_t *)ui_ime_buf_data(b);
    size_t valid = ui_utf8_clamp(data, (size_t)b->len, (size_t)b->len);
    if (out_cap < valid) return valid;
    if (valid > 0u) memcpy(out, data, valid);
    if (valid < out_cap) out[valid] = 0u;
    return valid;
}

typedef struct UiImeCommitQueue {
    UiImeBuf *heap;
    uint32_t  cap;
    uint32_t  head;
    uint32_t  tail;
    uint32_t  count;
    UiImeBuf  inl[UI_IME_COMMIT_INLINE];
} UiImeCommitQueue;

static inline uint32_t ui_ime_commit_queue_cap(const UiImeCommitQueue *q) {
    return q->heap ? q->cap : (uint32_t)UI_IME_COMMIT_INLINE;
}

static inline void ui_ime_commit_queue_shrink_if_empty(UiImeCommitQueue *q) {
    if (q->count == 0u && q->heap) {
        free(q->heap);
        q->heap = NULL;
        q->cap = 0u;
        q->head = 0u;
        q->tail = 0u;
    }
}

static inline uint32_t ui_ime_commit_queue_push(UiImeCommitQueue *q, const uint8_t *buf,
                                                size_t len) {
    if (!q || !buf || len == 0u) return 0u;
    size_t n = ui_utf8_clamp(buf, len, len);
    if (n == 0u || n > (size_t)INT32_MAX) return 0u;
    UiImeBuf staged = { 0 };
    if (!ui_ime_buf_set(&staged, buf, n)) return 0u;
    uint32_t active_cap = ui_ime_commit_queue_cap(q);
    UiImeBuf *slots = q->heap ? q->heap : q->inl;
    if (q->count == active_cap) {
        if (active_cap > UINT32_MAX / 2u) {
            ui_ime_buf_free(&staged);
            return 0u;
        }
        uint32_t new_cap = active_cap * 2u;
        if ((size_t)new_cap > SIZE_MAX / sizeof(UiImeBuf)) {
            ui_ime_buf_free(&staged);
            return 0u;
        }
        UiImeBuf *next = (UiImeBuf *)calloc((size_t)new_cap, sizeof(UiImeBuf));
        if (!next) {
            ui_ime_buf_free(&staged);
            return 0u;
        }
        for (uint32_t i = 0u; i < q->count; i++) {
            next[i] = slots[(q->head + i) % active_cap];
        }
        if (q->heap) free(q->heap);
        else memset(q->inl, 0, sizeof(q->inl));
        q->heap = next;
        q->cap = new_cap;
        q->head = 0u;
        q->tail = q->count;
        active_cap = new_cap;
        slots = next;
    }
    uint32_t slot = q->tail % active_cap;
    slots[slot] = staged;
    q->tail = (slot + 1u) % active_cap;
    q->count++;
    return (uint32_t)n;
}

static inline void ui_ime_commit_queue_unpush(UiImeCommitQueue *q) {
    if (!q || q->count == 0u) return;
    uint32_t active_cap = ui_ime_commit_queue_cap(q);
    UiImeBuf *slots = q->heap ? q->heap : q->inl;
    uint32_t slot = q->tail == 0u ? active_cap - 1u : (q->tail - 1u) % active_cap;
    ui_ime_buf_free(&slots[slot]);
    q->tail = slot;
    q->count--;
    ui_ime_commit_queue_shrink_if_empty(q);
}

static inline size_t ui_ime_commit_queue_pop(UiImeCommitQueue *q, uint8_t *out, size_t out_cap) {
    if (!q || q->count == 0u) return 0u;
    if (!out && out_cap > 0u) return 0u;
    uint32_t active_cap = ui_ime_commit_queue_cap(q);
    UiImeBuf *slots = q->heap ? q->heap : q->inl;
    uint32_t slot = q->head % active_cap;
    size_t valid = ui_ime_buf_read(&slots[slot], out, out_cap);
    if (out_cap < valid) return valid;
    ui_ime_buf_free(&slots[slot]);
    q->head = (slot + 1u) % active_cap;
    q->count--;
    ui_ime_commit_queue_shrink_if_empty(q);
    return valid;
}

static inline void ui_ime_commit_queue_free(UiImeCommitQueue *q) {
    if (!q) return;
    uint32_t active_cap = ui_ime_commit_queue_cap(q);
    UiImeBuf *slots = q->heap ? q->heap : q->inl;
    for (uint32_t i = 0u; i < active_cap; i++) {
        ui_ime_buf_free(&slots[i]);
    }
    free(q->heap);
    q->heap = NULL;
    q->cap = 0u;
    q->head = 0u;
    q->tail = 0u;
    q->count = 0u;
}
