#include <windows.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wc23-extensions"

static const uint8_t inter[] = {
#embed "../fonts/Inter-Regular.ttf"
};
static const uint8_t inter_medium[] = {
#embed "../fonts/Inter-Medium.ttf"
};
static const uint8_t inter_italic[] = {
#embed "../fonts/Inter-Italic.ttf"
};
static const uint8_t cinzel[] = {
#embed "../fonts/Cinzel-Bold.ttf"
};

#define UNIT 64

typedef struct {
    uint8_t *data;
    size_t len;
    size_t cap;
    bool failed;
} Bytes;

static void put(Bytes *b, const void *src, size_t n) {
    if (b->failed) return;
    if (b->len + n > b->cap) {
        size_t cap = b->cap ? b->cap * 2 : 4096;
        while (cap < b->len + n) cap *= 2;
        uint8_t *grown = realloc(b->data, cap);
        if (!grown) {
            b->failed = true;
            return;
        }
        b->data = grown;
        b->cap = cap;
    }
    if (n) memcpy(b->data + b->len, src, n);
    b->len += n;
}

static void put8(Bytes *b, int v) {
    uint8_t c = (uint8_t)v;
    put(b, &c, 1);
}

static void put16(Bytes *b, int v) {
    uint8_t c[2] = { (uint8_t)(v >> 8), (uint8_t)v };
    put(b, c, 2);
}

static void put32(Bytes *b, uint32_t v) {
    put16(b, (int)(v >> 16));
    put16(b, (int)(v & 0xFFFF));
}

static void pad4(Bytes *b) {
    while (b->len & 3 && !b->failed) put8(b, 0);
}

static wchar_t *wide(const char *text, size_t len) {
    int n = MultiByteToWideChar(CP_UTF8, 0, text, (int)len, NULL, 0);
    wchar_t *out = calloc((size_t)n + 1, sizeof(wchar_t));
    if (out) MultiByteToWideChar(CP_UTF8, 0, text, (int)len, out, n);
    return out;
}

static bool save(const wchar_t *path, const uint8_t *data, size_t len) {
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (GetFileAttributesExW(path, GetFileExInfoStandard, &info) && info.nFileSizeHigh == 0 && info.nFileSizeLow == len) {
        uint8_t *old = malloc(len ? len : 1);
        HANDLE f = old ? CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL) : INVALID_HANDLE_VALUE;
        DWORD got = 0;
        bool same = f != INVALID_HANDLE_VALUE && ReadFile(f, old, (DWORD)len, &got, NULL) && got == len && memcmp(old, data, len) == 0;
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        free(old);
        if (same) return true;
    }
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD wrote = 0;
    bool ok = WriteFile(f, data, (DWORD)len, &wrote, NULL) && wrote == len;
    CloseHandle(f);
    return ok;
}

uint32_t jm_app_unpack_font(const char *path, size_t path_len, uint32_t which) {
    const uint8_t *data[] = { inter, inter_medium, inter_italic, cinzel };
    const size_t size[] = { sizeof inter, sizeof inter_medium, sizeof inter_italic, sizeof cinzel };
    if (which >= 4) return 0;
    wchar_t *file = wide(path, path_len);
    bool ok = file && save(file, data[which], size[which]);
    free(file);
    return ok;
}

typedef struct {
    int left, top, right, bottom;
} Cell;

static bool trace(HDC dc, wchar_t ch, Bytes *glyf, int *advance, int *bearing, int *points, int *contours) {
    static const MAT2 same = { { 0, 1 }, { 0, 0 }, { 0, 0 }, { 0, 1 } };
    GLYPHMETRICS gm = { 0 };
    DWORD size = GetGlyphOutlineW(dc, ch, GGO_BITMAP, &gm, 0, NULL, &same);
    if (size == GDI_ERROR) return false;
    *advance = gm.gmCellIncX;
    *bearing = 0;
    *points = *contours = 0;
    if (size == 0) return true;
    uint8_t *bits = calloc(1, size);
    int w = (int)gm.gmBlackBoxX, h = (int)gm.gmBlackBoxY, stride = ((w + 31) / 32) * 4;
    Cell *cells = calloc((size_t)(w + 1) * (size_t)h, sizeof(Cell));
    if (!bits || !cells || GetGlyphOutlineW(dc, ch, GGO_BITMAP, &gm, size, bits, &same) == GDI_ERROR) {
        free(bits);
        free(cells);
        return false;
    }
    int n = 0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w;) {
            if (!(bits[y * stride + x / 8] >> (7 - x % 8) & 1)) {
                x++;
                continue;
            }
            int from = x;
            while (x < w && bits[y * stride + x / 8] >> (7 - x % 8) & 1) x++;
            int left = gm.gmptGlyphOrigin.x + from, right = gm.gmptGlyphOrigin.x + x, top = gm.gmptGlyphOrigin.y - y;
            bool joined = false;
            for (int i = 0; i < n && !joined; i++) {
                if (cells[i].left == left && cells[i].right == right && cells[i].bottom == top) {
                    cells[i].bottom = top - 1;
                    joined = true;
                }
            }
            if (!joined) cells[n++] = (Cell){ left, top, right, top - 1 };
        }
    }
    free(bits);
    if (n == 0) {
        free(cells);
        return true;
    }
    Cell box = cells[0];
    for (int i = 1; i < n; i++) {
        if (cells[i].left < box.left) box.left = cells[i].left;
        if (cells[i].right > box.right) box.right = cells[i].right;
        if (cells[i].top > box.top) box.top = cells[i].top;
        if (cells[i].bottom < box.bottom) box.bottom = cells[i].bottom;
    }
    *bearing = box.left;
    *points = n * 4;
    *contours = n;
    put16(glyf, n);
    put16(glyf, box.left * UNIT);
    put16(glyf, box.bottom * UNIT);
    put16(glyf, box.right * UNIT);
    put16(glyf, box.top * UNIT);
    for (int i = 0; i < n; i++) put16(glyf, i * 4 + 3);
    put16(glyf, 0);
    for (int i = 0; i < n * 4; i++) put8(glyf, 1);
    int px = 0;
    for (int i = 0; i < n; i++) {
        int xs[] = { cells[i].left, cells[i].left, cells[i].right, cells[i].right };
        for (int k = 0; k < 4; k++) {
            put16(glyf, (xs[k] - px) * UNIT);
            px = xs[k];
        }
    }
    int py = 0;
    for (int i = 0; i < n; i++) {
        int ys[] = { cells[i].bottom, cells[i].top, cells[i].top, cells[i].bottom };
        for (int k = 0; k < 4; k++) {
            put16(glyf, (ys[k] - py) * UNIT);
            py = ys[k];
        }
    }
    pad4(glyf);
    free(cells);
    return true;
}

static uint32_t sum(const uint8_t *p, size_t n) {
    uint32_t s = 0;
    for (size_t i = 0; i < n; i += 4) {
        uint32_t v = 0;
        for (size_t k = 0; k < 4; k++) v = v << 8 | (i + k < n ? p[i + k] : 0);
        s += v;
    }
    return s;
}

static bool build(HDC dc, int px, const wchar_t *name, Bytes *out) {
    DWORD need = GetFontUnicodeRanges(dc, NULL);
    GLYPHSET *set = need ? calloc(1, need) : NULL;
    if (!set || !GetFontUnicodeRanges(dc, set)) {
        free(set);
        return false;
    }
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);

    Bytes glyf = { 0 }, loca = { 0 }, hmtx = { 0 }, chars = { 0 };
    int count = 1, most_points = 0, most_contours = 0, widest = 0;
    put32(&loca, 0);
    put16(&hmtx, px * UNIT / 2);
    put16(&hmtx, 0);
    for (DWORD r = 0; r < set->cRanges; r++) {
        for (int i = 0; i < set->ranges[r].cGlyphs; i++) {
            wchar_t ch = (wchar_t)(set->ranges[r].wcLow + i);
            if (ch < 0x20 || ch == 0xFFFF) continue;
            size_t at = glyf.len;
            int advance, bearing, points, contours;
            if (!trace(dc, ch, &glyf, &advance, &bearing, &points, &contours)) {
                glyf.len = at;
                continue;
            }
            put32(&loca, (uint32_t)at);
            put16(&hmtx, advance * UNIT);
            put16(&hmtx, bearing * UNIT);
            put(&chars, &ch, sizeof ch);
            if (points > most_points) most_points = points;
            if (contours > most_contours) most_contours = contours;
            if (advance > widest) widest = advance;
            count++;
        }
    }
    put32(&loca, (uint32_t)glyf.len);
    free(set);

    const wchar_t *mapped = (const wchar_t *)chars.data;
    int segs = 1;
    for (int i = 0; i < count - 1; i++) segs += i == 0 || mapped[i] != mapped[i - 1] + 1;
    Bytes cmap = { 0 };
    put16(&cmap, 0);
    put16(&cmap, 1);
    put16(&cmap, 3);
    put16(&cmap, 1);
    put32(&cmap, 12);
    int pow = 1, log = 0;
    while (pow * 2 <= segs) {
        pow *= 2;
        log++;
    }
    put16(&cmap, 4);
    put16(&cmap, 16 + segs * 8);
    put16(&cmap, 0);
    put16(&cmap, segs * 2);
    put16(&cmap, pow * 2);
    put16(&cmap, log);
    put16(&cmap, (segs - pow) * 2);
    for (int i = 0; i < count - 1; i++) {
        if (i == count - 2 || mapped[i + 1] != mapped[i] + 1) put16(&cmap, mapped[i]);
    }
    put16(&cmap, 0xFFFF);
    put16(&cmap, 0);
    for (int i = 0; i < count - 1; i++) {
        if (i == 0 || mapped[i] != mapped[i - 1] + 1) put16(&cmap, mapped[i]);
    }
    put16(&cmap, 0xFFFF);
    for (int i = 0; i < count - 1; i++) {
        if (i == 0 || mapped[i] != mapped[i - 1] + 1) put16(&cmap, i + 1 - mapped[i]);
    }
    put16(&cmap, 1);
    for (int i = 0; i < segs; i++) put16(&cmap, 0);

    int ascent = tm.tmAscent * UNIT, descent = tm.tmDescent * UNIT;
    Bytes head = { 0 }, hhea = { 0 }, maxp = { 0 }, os2 = { 0 }, names = { 0 }, post = { 0 };
    put32(&head, 0x10000);
    put32(&head, 0x10000);
    put32(&head, 0);
    put32(&head, 0x5F0F3CF5);
    put16(&head, 3);
    put16(&head, px * UNIT);
    for (int i = 0; i < 4; i++) put32(&head, 0);
    put16(&head, 0);
    put16(&head, -descent);
    put16(&head, widest * UNIT);
    put16(&head, ascent);
    put16(&head, 0);
    put16(&head, 6);
    put16(&head, 2);
    put16(&head, 1);
    put16(&head, 0);

    put32(&hhea, 0x10000);
    put16(&hhea, ascent);
    put16(&hhea, -descent);
    put16(&hhea, 0);
    put16(&hhea, widest * UNIT);
    for (int i = 0; i < 11; i++) put16(&hhea, i == 3 ? 1 : 0);
    put16(&hhea, count);

    put32(&maxp, 0x10000);
    put16(&maxp, count);
    put16(&maxp, most_points);
    put16(&maxp, most_contours);
    put16(&maxp, 0);
    put16(&maxp, 0);
    put16(&maxp, 2);
    for (int i = 0; i < 8; i++) put16(&maxp, 0);

    put16(&os2, 4);
    put16(&os2, px * UNIT / 2);
    put16(&os2, 400);
    put16(&os2, 5);
    put16(&os2, 0);
    for (int i = 0; i < 10; i++) put16(&os2, 0);
    put16(&os2, 0);
    for (int i = 0; i < 10; i++) put8(&os2, 0);
    put32(&os2, 3);
    for (int i = 0; i < 3; i++) put32(&os2, 0);
    put(&os2, "NONE", 4);
    put16(&os2, 0x40);
    put16(&os2, count > 1 ? mapped[0] : 0);
    put16(&os2, count > 1 ? mapped[count - 2] : 0);
    put16(&os2, ascent);
    put16(&os2, -descent);
    put16(&os2, 0);
    put16(&os2, ascent);
    put16(&os2, descent);
    put32(&os2, 1);
    put32(&os2, 0);
    put16(&os2, ascent / 2);
    put16(&os2, ascent * 3 / 4);
    put16(&os2, 0);
    put16(&os2, 32);
    put16(&os2, 0);

    static const int ids[] = { 1, 2, 3, 4, 6 };
    int bytes = (int)wcslen(name) * 2;
    put16(&names, 0);
    put16(&names, 5);
    put16(&names, 6 + 5 * 12);
    for (int i = 0; i < 5; i++) {
        put16(&names, 3);
        put16(&names, 1);
        put16(&names, 0x409);
        put16(&names, ids[i]);
        put16(&names, ids[i] == 2 ? 14 : bytes);
        put16(&names, ids[i] == 2 ? bytes : 0);
    }
    for (const wchar_t *c = name; *c; c++) put16(&names, *c);
    for (const wchar_t *c = L"Regular"; *c; c++) put16(&names, *c);

    put32(&post, 0x30000);
    for (int i = 0; i < 7; i++) put32(&post, 0);

    struct {
        const char *tag;
        Bytes *b;
    } tables[] = {
        { "OS/2", &os2 }, { "cmap", &cmap }, { "glyf", &glyf }, { "head", &head }, { "hhea", &hhea },
        { "hmtx", &hmtx }, { "loca", &loca }, { "maxp", &maxp }, { "name", &names }, { "post", &post },
    };
    put32(out, 0x10000);
    put16(out, 10);
    put16(out, 128);
    put16(out, 3);
    put16(out, 32);
    uint32_t at = 12 + 10 * 16, head_at = 0;
    bool ok = !chars.failed && count > 1;
    for (int i = 0; i < 10; i++) {
        Bytes *b = tables[i].b;
        size_t len = b->len;
        pad4(b);
        ok = ok && !b->failed;
        put(out, tables[i].tag, 4);
        put32(out, b->failed ? 0 : sum(b->data, b->len));
        put32(out, at);
        put32(out, (uint32_t)len);
        if (i == 3) head_at = at;
        at += (uint32_t)b->len;
    }
    for (int i = 0; i < 10; i++) {
        put(out, tables[i].b->data, tables[i].b->len);
        free(tables[i].b->data);
    }
    free(chars.data);
    if (!ok || out->failed) return false;
    uint32_t adjust = 0xB1B0AFBAu - sum(out->data, out->len);
    for (int i = 0; i < 4; i++) out->data[head_at + 8 + i] = (uint8_t)(adjust >> (24 - i * 8));
    return true;
}

uint32_t jm_app_pixel_font(
    const char *source, size_t source_len, const char *family, size_t family_len,
    const char *target, size_t target_len, uint32_t px, uint32_t bold, uint32_t italic
) {
    wchar_t *from = wide(source, source_len), *face = wide(family, family_len), *to = wide(target, target_len);
    bool ok = false;
    if (from && face && to && px >= 6 && px <= 200 && AddFontResourceExW(from, FR_PRIVATE, NULL) > 0) {
        HDC dc = CreateCompatibleDC(NULL);
        HFONT font = CreateFontW(-(int)px, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, italic != 0, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY, DEFAULT_PITCH, face);
        if (dc && font) {
            HGDIOBJ old = SelectObject(dc, font);
            wchar_t name[64];
            wsprintfW(name, L"JagexManager Pixel %u%s%s", px, bold ? L"b" : L"", italic ? L"i" : L"");
            Bytes out = { 0 };
            ok = build(dc, (int)px, name, &out) && save(to, out.data, out.len);
            free(out.data);
            SelectObject(dc, old);
        }
        if (font) DeleteObject(font);
        if (dc) DeleteDC(dc);
        RemoveFontResourceExW(from, FR_PRIVATE, NULL);
    }
    free(from);
    free(face);
    free(to);
    return ok;
}

uint32_t jm_app_plain_text(void) {
    return SetEnvironmentVariableW(L"BLOOD_UI_CLEARTYPE", L"0") != 0;
}
