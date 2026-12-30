#pragma once
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct UiShellWake {
    atomic_bool pending;
} UiShellWake;

#define UI_SHELL_WAKE_INIT { false }

static inline void ui_shell_wake_init(UiShellWake *w) {
    if (w) atomic_init(&w->pending, false);
}

static inline bool ui_shell_wake_claim(UiShellWake *w) {
    return w && !atomic_exchange_explicit(&w->pending, true, memory_order_seq_cst);
}

static inline void ui_shell_wake_cancel(UiShellWake *w) {
    if (w) atomic_store_explicit(&w->pending, false, memory_order_seq_cst);
}

static inline void ui_shell_wake_clear(UiShellWake *w) {
    if (w) atomic_store_explicit(&w->pending, false, memory_order_seq_cst);
}

static inline bool ui_shell_wake_is_pending(const UiShellWake *w) {
    return w && atomic_load_explicit(&w->pending, memory_order_acquire);
}

typedef struct UiShellCore {
    atomic_bool   closing;
    UiShellWake   wake;
    _Atomic uint32_t live_poll_depth;
    atomic_bool   visible;
} UiShellCore;

static inline void ui_shell_core_init(UiShellCore *c, bool visible) {
    if (!c) return;
    atomic_init(&c->closing, false);
    ui_shell_wake_init(&c->wake);
    atomic_init(&c->live_poll_depth, 0u);
    atomic_init(&c->visible, visible);
}

static inline bool ui_shell_core_begin_close(UiShellCore *c) {
    return c && !atomic_exchange_explicit(&c->closing, true, memory_order_acq_rel);
}

static inline bool ui_shell_core_is_closing(const UiShellCore *c) {
    return c && atomic_load_explicit(&c->closing, memory_order_acquire);
}

static inline bool ui_shell_core_live_enter(UiShellCore *c) {
    if (!c) return false;
    uint32_t cur = atomic_load_explicit(&c->live_poll_depth, memory_order_relaxed);
    for (;;) {
        if (cur == UINT32_MAX) return false;
        if (atomic_compare_exchange_weak_explicit(&c->live_poll_depth, &cur, cur + 1u,
                                                  memory_order_acq_rel, memory_order_relaxed)) {
            return true;
        }
    }
}

static inline bool ui_shell_core_live_leave(UiShellCore *c) {
    if (!c) return false;
    uint32_t cur = atomic_load_explicit(&c->live_poll_depth, memory_order_relaxed);
    for (;;) {
        if (cur == 0u) return false;
        if (atomic_compare_exchange_weak_explicit(&c->live_poll_depth, &cur, cur - 1u,
                                                  memory_order_acq_rel, memory_order_relaxed)) {
            return true;
        }
    }
}

static inline uint32_t ui_shell_core_live_depth(const UiShellCore *c) {
    return c ? atomic_load_explicit(&c->live_poll_depth, memory_order_acquire) : 0u;
}

static inline bool ui_shell_core_live_active(const UiShellCore *c) {
    return ui_shell_core_live_depth(c) != 0u;
}

static inline void ui_shell_core_set_visible(UiShellCore *c, bool visible) {
    if (c) atomic_store_explicit(&c->visible, visible, memory_order_release);
}

static inline bool ui_shell_core_is_visible(const UiShellCore *c) {
    return c && atomic_load_explicit(&c->visible, memory_order_acquire);
}
