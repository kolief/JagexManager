#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "ui_host_abi.h"

#define UI_INBOX_EV_TICK   1u
#define UI_INBOX_EV_RESIZE 2u
#define UI_INBOX_EV_MOVE   3u
#define UI_INBOX_EV_DOWN   4u
#define UI_INBOX_EV_UP     5u
#define UI_INBOX_EV_SCROLL 6u
#define UI_INBOX_EV_KEY    7u
#define UI_INBOX_EV_TEXT   8u
#define UI_INBOX_EV_MENU   9u
#define UI_INBOX_EV_QUIT   10u

static inline bool ui_inbox_is_never_drop(uint32_t kind) {
    switch (kind) {
        case UI_INBOX_EV_UP:
        case UI_EV_KEY_UP:
        case UI_EV_COMMIT:
        case UI_EV_REOPEN:
        case UI_EV_HIDDEN:
        case UI_INBOX_EV_QUIT:
            return true;
        default:
            return false;
    }
}

static inline uint32_t ui_inbox_evict_rank(HostEvent ev) {
    switch (ev.kind) {
        case UI_INBOX_EV_UP:
        case UI_EV_KEY_UP:
        case UI_EV_COMMIT:
        case UI_INBOX_EV_QUIT:
        case UI_INBOX_EV_RESIZE:
        case UI_EV_REOPEN:
        case UI_EV_HIDDEN:
            return 0u;
        case UI_EV_PREEDIT:
            return ev.mods == 0u ? 0u : 1u;
        case UI_INBOX_EV_TICK:
        case UI_INBOX_EV_MOVE:
        case UI_INBOX_EV_SCROLL:
            return 1u;
        case UI_INBOX_EV_KEY:
        case UI_INBOX_EV_TEXT:
        case UI_INBOX_EV_DOWN:
        case UI_EV_HOTKEY:
        case UI_EV_A11Y_ACTION:
            return 2u;
        case UI_INBOX_EV_MENU:
        case UI_EV_BLUR:
        case UI_EV_FOCUS:
        case UI_EV_MODS:
            return 3u;
        default:
            return 0u;
    }
}

static inline bool ui_inbox_evict_one(HostEvent *ring, uint32_t cap, uint32_t head, uint32_t *tail_io) {
    if (!ring || !tail_io || cap < 2u || head >= cap || *tail_io >= cap || head == *tail_io) return false;
    uint32_t tail_slot = *tail_io;
    uint32_t scan = head;
    uint32_t victim = cap;
    uint32_t best_rank = 0u;
    while (scan != tail_slot) {
        uint32_t rank = ui_inbox_evict_rank(ring[scan]);
        if (rank != 0u && (best_rank == 0u || rank < best_rank)) {
            best_rank = rank;
            victim = scan;
            if (rank == 1u) break;
        }
        scan = (scan + 1u) % cap;
    }
    if (victim == cap) return false;
    uint32_t dst = victim;
    uint32_t src = (victim + 1u) % cap;
    while (src != tail_slot) {
        ring[dst] = ring[src];
        dst = src;
        src = (src + 1u) % cap;
    }
    *tail_io = tail_slot == 0u ? cap - 1u : tail_slot - 1u;
    return true;
}

static inline void ui_inbox_latch_quit(
    bool *pending, uint32_t *pending_mods, uint64_t *pending_ns,
    uint32_t mods, uint64_t ts
) {
    if (!pending || !pending_mods || !pending_ns) return;
    if (!*pending) {
        *pending_mods = mods;
        *pending_ns = ts;
        *pending = true;
    } else {
        *pending_mods |= mods;
        if (ts > *pending_ns) *pending_ns = ts;
    }
}

static inline uint64_t ui_inbox_finish_drain_quit(
    bool *pending, uint32_t *pending_mods, uint64_t *pending_ns,
    uint32_t head, uint32_t tail,
    HostEvent *ev_buf, uint64_t written, uint64_t ev_cap
) {
    if (pending && pending_mods && pending_ns && *pending && ev_buf && written < ev_cap && head == tail) {
        ev_buf[written] = (HostEvent){
            .kind = UI_INBOX_EV_QUIT, .mods = *pending_mods, .t_ns = *pending_ns
        };
        *pending = false;
        *pending_mods = 0u;
        *pending_ns = 0uLL;
        return written + 1uLL;
    }
    return written;
}
