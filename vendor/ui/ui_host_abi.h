#pragma once
#include "mac/ui_types.h"
#include "ui_host_abi_gen.h"

#define UI_WINDOW_STANDARD        0u
#define UI_WINDOW_FLOATING_PANEL  1u
#define UI_WINDOW_OVERLAY_HUD     2u
#define UI_WINDOW_KIND_MASK       0x7Fu
#define UI_WINDOW_START_HIDDEN    0x80u
#define UI_WINDOW_HEADLESS_DAEMON 0x100u
#define UI_WINDOW_NO_KEY          0x200u
#define UI_WINDOW_IGNORES_MOUSE   0x400u
#define UI_WINDOW_ACTIVATING      0x800u
#define UI_WINDOW_UNIFIED_TOOLBAR 0x1000u
#define UI_WINDOW_SCALE_1X        0x2000u
#define UI_WINDOW_LIGHT           0x4000u
#define UI_WINDOW_TABBED          0x8000u

#ifndef UI_MAX_WINDOWS
#define UI_MAX_WINDOWS            16u
#endif

#define UI_WINDOW_LEVEL_NORMAL       0u
#define UI_WINDOW_LEVEL_FLOATING     1u
#define UI_WINDOW_LEVEL_STATUS       2u
#define UI_WINDOW_LEVEL_POPUP        3u
#define UI_WINDOW_LEVEL_SCREEN_SAVER 4u

#define UI_CURSOR_DEFAULT   0u
#define UI_CURSOR_POINTER   1u
#define UI_CURSOR_TEXT      2u
#define UI_CURSOR_RESIZE_EW 3u
#define UI_CURSOR_RESIZE_NS 4u

#ifndef UI_PRESENT_SYNC_TX
#define UI_PRESENT_SYNC_TX        0x10u
#endif
#ifndef UI_PRESENT_OFFSCREEN
#define UI_PRESENT_OFFSCREEN      0x8u
#endif

#define UI_OVERLAY_HIT_CAP        16384u

#define UI_EV_HOTKEY      11u
#define UI_EV_BLUR        12u
#define UI_EV_FOCUS       13u
#define UI_EV_MODS        14u
#define UI_EV_PREEDIT     15u
#define UI_EV_COMMIT      16u
#define UI_EV_A11Y_ACTION 17u
#define UI_EV_KEY_UP      18u

#define UI_EV_REOPEN      19u

#define UI_EV_HIDDEN      20u

#define UI_COMMIT_COMPOSED 1u

#define UI_QUIT_APP       1u

#define UI_KEY_TAB        9
#define UI_KEY_ENTER      13
#define UI_KEY_ESCAPE     27
#define UI_KEY_SPACE      32
#define UI_KEY_BACKSPACE  127
#define UI_KEY_UP         0xF700
#define UI_KEY_DOWN       0xF701
#define UI_KEY_LEFT       0xF702
#define UI_KEY_RIGHT      0xF703
#define UI_KEY_F1         0xF704
#define UI_KEY_F2         0xF705
#define UI_KEY_F3         0xF706
#define UI_KEY_F4         0xF707
#define UI_KEY_F5         0xF708
#define UI_KEY_F6         0xF709
#define UI_KEY_F7         0xF70A
#define UI_KEY_F8         0xF70B
#define UI_KEY_F9         0xF70C
#define UI_KEY_F10        0xF70D
#define UI_KEY_F11        0xF70E
#define UI_KEY_F12        0xF70F
#define UI_KEY_INSERT     0xF727
#define UI_KEY_DELETE     0xF728
#define UI_KEY_HOME       0xF729
#define UI_KEY_END        0xF72B
#define UI_KEY_PAGE_UP    0xF72C
#define UI_KEY_PAGE_DOWN  0xF72D

#define UI_A11Y_ACT_PRESS 1u
#define UI_A11Y_ACT_FOCUS 2u
#define UI_A11Y_ACT_VOICE 3u

#define UI_A11Y_ROLE_GROUP       0u
#define UI_A11Y_ROLE_GRID        1u
#define UI_A11Y_ROLE_SCROLL_VIEW 2u
#define UI_A11Y_ROLE_LIST        3u
#define UI_A11Y_ROLE_LIST_ITEM   4u
#define UI_A11Y_ROLE_HEADING     5u
#define UI_A11Y_ROLE_LABEL       6u
#define UI_A11Y_ROLE_BUTTON      7u
#define UI_A11Y_ROLE_TEXT_FIELD  8u
#define UI_A11Y_ROLE_SWITCH      9u
#define UI_A11Y_ROLE_DIALOG      10u
#define UI_A11Y_ROLE_EMBED        11u
#define UI_A11Y_ROLE_RADIO_BUTTON 12u
#define UI_A11Y_ROLE_IMAGE        13u

#define UI_A11Y_FLAG_CHECKED  1u
#define UI_A11Y_FLAG_EXPANDED 2u
#define UI_A11Y_FLAG_SELECTED 4u
#define UI_A11Y_FLAG_DISABLED 8u
#define UI_A11Y_FLAG_SELECTABLE 16u
#define UI_A11Y_FLAG_READ_ONLY 32u

#define UI_MOD_CMD   1u
#define UI_MOD_SHIFT 2u
#define UI_MOD_OPT   4u
#define UI_MOD_CTRL  8u

#define UI_MOD_REPEAT 16u

#define UI_BUTTON_LEFT    0u
#define UI_BUTTON_RIGHT   1u
#define UI_BUTTON_MIDDLE  2u
#define UI_BUTTON_SHIFT   16u
#define UI_BUTTON_MASK    0x00030000u

#define UI_CLOSE_WRONG_THREAD 1uLL

#define UI_WHEEL_PHASE_NONE       0u
#define UI_WHEEL_PHASE_MAY_BEGIN  1u
#define UI_WHEEL_PHASE_BEGAN      2u
#define UI_WHEEL_PHASE_CHANGED    3u
#define UI_WHEEL_PHASE_STATIONARY 4u
#define UI_WHEEL_PHASE_ENDED      5u
#define UI_WHEEL_PHASE_CANCELLED  6u
#define UI_WHEEL_PHASE_SHIFT      16u
#define UI_WHEEL_MOMENTUM_SHIFT   19u
#define UI_WHEEL_PHASE_MASK       (0x7u << UI_WHEEL_PHASE_SHIFT)
#define UI_WHEEL_MOMENTUM_MASK    (0x7u << UI_WHEEL_MOMENTUM_SHIFT)
#define UI_WHEEL_PRECISE          (1u << 22)

#define UI_ICON_SYMBOL     0u
#define UI_ICON_FILE       1u
#define UI_ICON_EMOJI      2u
#define UI_ICON_PREWARM    3u
#define UI_ICON_OVERLAY    0x80u
#define UI_ICON_MULTICOLOR 0x08u

#define UI_HAPTIC_ALIGNMENT    0u
#define UI_HAPTIC_LEVEL_CHANGE 1u
#define UI_HAPTIC_GENERIC      2u

#define UI_IMAGE_EXTERNAL 0x80000000u
#define UI_MAX_EXTERNAL   64u

#define UI_DISPLAY_HAS_NOTCH       1u
#define UI_DISPLAY_IS_PRIMARY      2u
#define UI_DISPLAY_TOP_LEFT_ORIGIN 4u

#ifndef UI_CAP_DEFINES
#define UI_CAP_DEFINES
#define UI_CAP_TRIS              (1uLL << 0)
#define UI_CAP_ICONS             (1uLL << 1)
#define UI_CAP_GLASS             (1uLL << 2)
#define UI_CAP_HAPTICS           (1uLL << 3)
#define UI_CAP_HOTKEYS           (1uLL << 4)
#define UI_CAP_EXTERNAL_TEX      (1uLL << 5)
#define UI_CAP_SHADER_RELOAD     (1uLL << 6)
#define UI_CAP_UI_SCALE          (1uLL << 7)
#define UI_CAP_PANEL_ORIGIN      (1uLL << 8)
#define UI_CAP_LAYER_OVERLAY     (1uLL << 9)
#define UI_CAP_SCREEN_SHARE_PRIV (1uLL << 10)
#define UI_CAP_DOCK_ICON         (1uLL << 11)
#define UI_CAP_HIDE_TO_APP       (1uLL << 12)
#define UI_CAP_A11Y              (1uLL << 13)
#define UI_CAP_IME               (1uLL << 14)

#define UI_CAP_QUAD_FROST        (1uLL << 18)
#endif
