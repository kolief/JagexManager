#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <unknwn.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum DWRITE_FACTORY_TYPE {
    DWRITE_FACTORY_TYPE_SHARED = 0,
    DWRITE_FACTORY_TYPE_ISOLATED = 1
} DWRITE_FACTORY_TYPE;

typedef enum DWRITE_FONT_WEIGHT {
    DWRITE_FONT_WEIGHT_THIN = 100,
    DWRITE_FONT_WEIGHT_EXTRA_LIGHT = 200,
    DWRITE_FONT_WEIGHT_LIGHT = 300,
    DWRITE_FONT_WEIGHT_SEMI_LIGHT = 350,
    DWRITE_FONT_WEIGHT_NORMAL = 400,
    DWRITE_FONT_WEIGHT_REGULAR = 400,
    DWRITE_FONT_WEIGHT_MEDIUM = 500,
    DWRITE_FONT_WEIGHT_SEMI_BOLD = 600,
    DWRITE_FONT_WEIGHT_BOLD = 700,
    DWRITE_FONT_WEIGHT_EXTRA_BOLD = 800,
    DWRITE_FONT_WEIGHT_BLACK = 900
} DWRITE_FONT_WEIGHT;

typedef enum DWRITE_FONT_STRETCH {
    DWRITE_FONT_STRETCH_UNDEFINED = 0,
    DWRITE_FONT_STRETCH_NORMAL = 5
} DWRITE_FONT_STRETCH;

typedef enum DWRITE_FONT_STYLE {
    DWRITE_FONT_STYLE_NORMAL = 0,
    DWRITE_FONT_STYLE_OBLIQUE = 1,
    DWRITE_FONT_STYLE_ITALIC = 2
} DWRITE_FONT_STYLE;

typedef enum DWRITE_FONT_SIMULATIONS {
    DWRITE_FONT_SIMULATIONS_NONE = 0x0000,
    DWRITE_FONT_SIMULATIONS_BOLD = 0x0001,
    DWRITE_FONT_SIMULATIONS_OBLIQUE = 0x0002
} DWRITE_FONT_SIMULATIONS;

typedef UINT32 DWRITE_FONT_AXIS_TAG;
#define DWRITE_FONT_AXIS_TAG_WEIGHT       0x74686777u
#define DWRITE_FONT_AXIS_TAG_OPTICAL_SIZE 0x7A73706Fu

typedef enum DWRITE_FONT_AXIS_ATTRIBUTES {
    DWRITE_FONT_AXIS_ATTRIBUTES_NONE = 0x0000,
    DWRITE_FONT_AXIS_ATTRIBUTES_VARIABLE = 0x0001,
    DWRITE_FONT_AXIS_ATTRIBUTES_HIDDEN = 0x0002
} DWRITE_FONT_AXIS_ATTRIBUTES;

typedef struct DWRITE_FONT_AXIS_VALUE {
    DWRITE_FONT_AXIS_TAG axisTag;
    FLOAT                value;
} DWRITE_FONT_AXIS_VALUE;
_Static_assert(sizeof(DWRITE_FONT_AXIS_VALUE) == 8, "DWRITE_FONT_AXIS_VALUE size");

typedef struct DWRITE_FONT_AXIS_RANGE {
    DWRITE_FONT_AXIS_TAG axisTag;
    FLOAT                minValue;
    FLOAT                maxValue;
} DWRITE_FONT_AXIS_RANGE;
_Static_assert(sizeof(DWRITE_FONT_AXIS_RANGE) == 12, "DWRITE_FONT_AXIS_RANGE size");

#define DWRITE_INFORMATIONAL_STRING_POSTSCRIPT_NAME 17u

typedef enum DWRITE_MEASURING_MODE {
    DWRITE_MEASURING_MODE_NATURAL = 0,
    DWRITE_MEASURING_MODE_GDI_CLASSIC = 1,
    DWRITE_MEASURING_MODE_GDI_NATURAL = 2
} DWRITE_MEASURING_MODE;

typedef enum DWRITE_RENDERING_MODE1 {
    DWRITE_RENDERING_MODE1_DEFAULT = 0,
    DWRITE_RENDERING_MODE1_ALIASED = 1,
    DWRITE_RENDERING_MODE1_GDI_CLASSIC = 2,
    DWRITE_RENDERING_MODE1_GDI_NATURAL = 3,
    DWRITE_RENDERING_MODE1_NATURAL = 4,
    DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC = 5,
    DWRITE_RENDERING_MODE1_OUTLINE = 6,
    DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC_DOWNSAMPLED = 7
} DWRITE_RENDERING_MODE1;

typedef enum DWRITE_GRID_FIT_MODE {
    DWRITE_GRID_FIT_MODE_DEFAULT = 0,
    DWRITE_GRID_FIT_MODE_DISABLED = 1,
    DWRITE_GRID_FIT_MODE_ENABLED = 2
} DWRITE_GRID_FIT_MODE;

typedef enum DWRITE_TEXT_ANTIALIAS_MODE {
    DWRITE_TEXT_ANTIALIAS_MODE_CLEARTYPE = 0,
    DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE = 1
} DWRITE_TEXT_ANTIALIAS_MODE;

typedef enum DWRITE_TEXTURE_TYPE {
    DWRITE_TEXTURE_ALIASED_1x1 = 0,
    DWRITE_TEXTURE_CLEARTYPE_3x1 = 1
} DWRITE_TEXTURE_TYPE;

typedef enum DWRITE_READING_DIRECTION {
    DWRITE_READING_DIRECTION_LEFT_TO_RIGHT = 0,
    DWRITE_READING_DIRECTION_RIGHT_TO_LEFT = 1
} DWRITE_READING_DIRECTION;

typedef enum DWRITE_SCRIPT_SHAPES {
    DWRITE_SCRIPT_SHAPES_DEFAULT = 0,
    DWRITE_SCRIPT_SHAPES_NO_VISUAL = 1
} DWRITE_SCRIPT_SHAPES;

typedef struct DWRITE_FONT_METRICS {
    UINT16 designUnitsPerEm;
    UINT16 ascent;
    UINT16 descent;
    INT16  lineGap;
    UINT16 capHeight;
    UINT16 xHeight;
    INT16  underlinePosition;
    UINT16 underlineThickness;
    INT16  strikethroughPosition;
    UINT16 strikethroughThickness;
} DWRITE_FONT_METRICS;
_Static_assert(sizeof(DWRITE_FONT_METRICS) == 20, "DWRITE_FONT_METRICS size");

typedef struct DWRITE_GLYPH_OFFSET {
    FLOAT advanceOffset;
    FLOAT ascenderOffset;
} DWRITE_GLYPH_OFFSET;
_Static_assert(sizeof(DWRITE_GLYPH_OFFSET) == 8, "DWRITE_GLYPH_OFFSET size");

typedef struct DWRITE_MATRIX {
    FLOAT m11;
    FLOAT m12;
    FLOAT m21;
    FLOAT m22;
    FLOAT dx;
    FLOAT dy;
} DWRITE_MATRIX;
_Static_assert(sizeof(DWRITE_MATRIX) == 24, "DWRITE_MATRIX size");

typedef struct DWRITE_SCRIPT_ANALYSIS {
    UINT16               script;
    DWRITE_SCRIPT_SHAPES shapes;
} DWRITE_SCRIPT_ANALYSIS;
_Static_assert(sizeof(DWRITE_SCRIPT_ANALYSIS) == 8, "DWRITE_SCRIPT_ANALYSIS size");

typedef struct DWRITE_SHAPING_TEXT_PROPERTIES {
    UINT16 bits;
} DWRITE_SHAPING_TEXT_PROPERTIES;
_Static_assert(sizeof(DWRITE_SHAPING_TEXT_PROPERTIES) == 2, "DWRITE_SHAPING_TEXT_PROPERTIES size");

typedef struct DWRITE_SHAPING_GLYPH_PROPERTIES {
    UINT16 bits;
} DWRITE_SHAPING_GLYPH_PROPERTIES;
_Static_assert(sizeof(DWRITE_SHAPING_GLYPH_PROPERTIES) == 2, "DWRITE_SHAPING_GLYPH_PROPERTIES size");

typedef struct DWRITE_GLYPH_METRICS {
    INT32  leftSideBearing;
    UINT32 advanceWidth;
    INT32  rightSideBearing;
    INT32  topSideBearing;
    UINT32 advanceHeight;
    INT32  bottomSideBearing;
    INT32  verticalOriginY;
} DWRITE_GLYPH_METRICS;
_Static_assert(sizeof(DWRITE_GLYPH_METRICS) == 28, "DWRITE_GLYPH_METRICS size");

typedef struct IDWriteLocalizedStrings  IDWriteLocalizedStrings;
typedef struct IDWriteFontFile          IDWriteFontFile;
typedef struct IDWriteFontFace          IDWriteFontFace;
typedef struct IDWriteFontFace5         IDWriteFontFace5;
typedef struct IDWriteFontResource      IDWriteFontResource;
typedef struct IDWriteFont              IDWriteFont;
typedef struct IDWriteFontFamily        IDWriteFontFamily;
typedef struct IDWriteFontCollection    IDWriteFontCollection;
typedef struct IDWriteFontCollection1   IDWriteFontCollection1;
typedef struct IDWriteFontSet           IDWriteFontSet;
typedef struct IDWriteFontSetBuilder    IDWriteFontSetBuilder;
typedef struct IDWriteFontSetBuilder1   IDWriteFontSetBuilder1;
typedef struct IDWriteFontFallback      IDWriteFontFallback;
typedef struct IDWriteGlyphRunAnalysis  IDWriteGlyphRunAnalysis;
typedef struct IDWriteTextAnalysisSource IDWriteTextAnalysisSource;
typedef struct IDWriteTextAnalysisSink  IDWriteTextAnalysisSink;
typedef struct IDWriteTextAnalyzer      IDWriteTextAnalyzer;
typedef struct IDWriteFactory3          IDWriteFactory3;

typedef struct DWRITE_GLYPH_RUN {
    IDWriteFontFace           *fontFace;
    FLOAT                      fontEmSize;
    UINT32                     glyphCount;
    const UINT16              *glyphIndices;
    const FLOAT               *glyphAdvances;
    const DWRITE_GLYPH_OFFSET *glyphOffsets;
    BOOL                       isSideways;
    UINT32                     bidiLevel;
} DWRITE_GLYPH_RUN;
_Static_assert(sizeof(DWRITE_GLYPH_RUN) == 48, "DWRITE_GLYPH_RUN size");
_Static_assert(offsetof(DWRITE_GLYPH_RUN, glyphIndices) == 16, "DWRITE_GLYPH_RUN.glyphIndices");
_Static_assert(offsetof(DWRITE_GLYPH_RUN, isSideways) == 40, "DWRITE_GLYPH_RUN.isSideways");

static const GUID UI_IID_IDWriteFactory3 = {
    0x9A1B41C3, 0xD3BB, 0x466A, { 0x87, 0xFC, 0xFE, 0x67, 0x55, 0x6A, 0x3B, 0x65 }
};
static const GUID UI_IID_IDWriteFontSetBuilder1 = {
    0x3FF7715F, 0x3CDC, 0x4DC6, { 0x9B, 0x72, 0xEC, 0x56, 0x21, 0xDC, 0xCA, 0xFD }
};
static const GUID UI_IID_IDWriteFontFace5 = {
    0x98EFF3A5, 0xB667, 0x479A, { 0xB1, 0x45, 0xE2, 0xFA, 0x5B, 0x9F, 0xDC, 0x29 }
};
static const GUID UI_IID_IDWriteTextAnalysisSource = {
    0x688E1A58, 0x5094, 0x47C8, { 0xAD, 0xC8, 0xFB, 0xCE, 0xA6, 0x0A, 0xE9, 0x2B }
};
static const GUID UI_IID_IDWriteTextAnalysisSink = {
    0x5810CD44, 0x0CA0, 0x4701, { 0xB3, 0xFA, 0xBE, 0xC5, 0x18, 0x2A, 0xE4, 0xF6 }
};

#define DW_IUNKNOWN_VTBL(T) \
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(T *This, REFIID riid, void **ppv); \
    ULONG   (STDMETHODCALLTYPE *AddRef)(T *This); \
    ULONG   (STDMETHODCALLTYPE *Release)(T *This)

typedef struct IDWriteFontFileVtbl { DW_IUNKNOWN_VTBL(IDWriteFontFile); } IDWriteFontFileVtbl;
struct IDWriteFontFile { const IDWriteFontFileVtbl *lpVtbl; };

typedef struct IDWriteFontSetVtbl { DW_IUNKNOWN_VTBL(IDWriteFontSet); } IDWriteFontSetVtbl;
struct IDWriteFontSet { const IDWriteFontSetVtbl *lpVtbl; };

typedef struct IDWriteFontFaceVtbl {
    DW_IUNKNOWN_VTBL(IDWriteFontFace);
    UINT32  (STDMETHODCALLTYPE *GetType)(IDWriteFontFace *This);
    HRESULT (STDMETHODCALLTYPE *GetFiles)(IDWriteFontFace *This, UINT32 *n, IDWriteFontFile **f);
    UINT32  (STDMETHODCALLTYPE *GetIndex)(IDWriteFontFace *This);
    UINT32  (STDMETHODCALLTYPE *GetSimulations)(IDWriteFontFace *This);
    BOOL    (STDMETHODCALLTYPE *IsSymbolFont)(IDWriteFontFace *This);
    void    (STDMETHODCALLTYPE *GetMetrics)(IDWriteFontFace *This, DWRITE_FONT_METRICS *m);
    UINT16  (STDMETHODCALLTYPE *GetGlyphCount)(IDWriteFontFace *This);
    HRESULT (STDMETHODCALLTYPE *GetDesignGlyphMetrics)(IDWriteFontFace *This, const UINT16 *g, UINT32 n, DWRITE_GLYPH_METRICS *m, BOOL sideways);
    HRESULT (STDMETHODCALLTYPE *GetGlyphIndices)(IDWriteFontFace *This, const UINT32 *cps, UINT32 n, UINT16 *out);
} IDWriteFontFaceVtbl;
struct IDWriteFontFace { const IDWriteFontFaceVtbl *lpVtbl; };

typedef struct IDWriteFontResourceVtbl {
    DW_IUNKNOWN_VTBL(IDWriteFontResource);
    void   *GetFontFile_reserved;
    void   *GetFontFaceIndex_reserved;
    UINT32  (STDMETHODCALLTYPE *GetFontAxisCount)(IDWriteFontResource *This);
    HRESULT (STDMETHODCALLTYPE *GetDefaultFontAxisValues)(IDWriteFontResource *This, DWRITE_FONT_AXIS_VALUE *values, UINT32 count);
    HRESULT (STDMETHODCALLTYPE *GetFontAxisRanges)(IDWriteFontResource *This, DWRITE_FONT_AXIS_RANGE *ranges, UINT32 count);
    DWRITE_FONT_AXIS_ATTRIBUTES (STDMETHODCALLTYPE *GetFontAxisAttributes)(IDWriteFontResource *This, UINT32 axis_index);
    void   *GetAxisNames_reserved;
    void   *GetAxisValueNameCount_reserved;
    void   *GetAxisValueNames_reserved;
    BOOL    (STDMETHODCALLTYPE *HasVariations)(IDWriteFontResource *This);
    HRESULT (STDMETHODCALLTYPE *CreateFontFace)(
        IDWriteFontResource *This, DWRITE_FONT_SIMULATIONS simulations,
        const DWRITE_FONT_AXIS_VALUE *axis_values, UINT32 axis_value_count,
        IDWriteFontFace5 **out
    );
} IDWriteFontResourceVtbl;
struct IDWriteFontResource { const IDWriteFontResourceVtbl *lpVtbl; };
_Static_assert(offsetof(IDWriteFontResourceVtbl, GetFontAxisCount) == 5u * sizeof(void *), "IDWriteFontResource::GetFontAxisCount slot");
_Static_assert(offsetof(IDWriteFontResourceVtbl, GetDefaultFontAxisValues) == 6u * sizeof(void *), "IDWriteFontResource::GetDefaultFontAxisValues slot");
_Static_assert(offsetof(IDWriteFontResourceVtbl, GetFontAxisRanges) == 7u * sizeof(void *), "IDWriteFontResource::GetFontAxisRanges slot");
_Static_assert(offsetof(IDWriteFontResourceVtbl, GetFontAxisAttributes) == 8u * sizeof(void *), "IDWriteFontResource::GetFontAxisAttributes slot");
_Static_assert(offsetof(IDWriteFontResourceVtbl, HasVariations) == 12u * sizeof(void *), "IDWriteFontResource::HasVariations slot");
_Static_assert(offsetof(IDWriteFontResourceVtbl, CreateFontFace) == 13u * sizeof(void *), "IDWriteFontResource::CreateFontFace slot");

typedef struct IDWriteFontFace5Vtbl {
    DW_IUNKNOWN_VTBL(IDWriteFontFace5);
    void   *reserved_03_36[34];
    DWRITE_FONT_WEIGHT (STDMETHODCALLTYPE *GetWeight)(IDWriteFontFace5 *This);
    void   *reserved_38_52[15];
    UINT32  (STDMETHODCALLTYPE *GetFontAxisValueCount)(IDWriteFontFace5 *This);
    HRESULT (STDMETHODCALLTYPE *GetFontAxisValues)(IDWriteFontFace5 *This, DWRITE_FONT_AXIS_VALUE *values, UINT32 count);
    BOOL    (STDMETHODCALLTYPE *HasVariations)(IDWriteFontFace5 *This);
    HRESULT (STDMETHODCALLTYPE *GetFontResource)(IDWriteFontFace5 *This, IDWriteFontResource **out);
    BOOL    (STDMETHODCALLTYPE *Equals)(IDWriteFontFace5 *This, IDWriteFontFace *other);
} IDWriteFontFace5Vtbl;
struct IDWriteFontFace5 { const IDWriteFontFace5Vtbl *lpVtbl; };
_Static_assert(offsetof(IDWriteFontFace5Vtbl, GetWeight) == 37u * sizeof(void *), "IDWriteFontFace5::GetWeight slot");
_Static_assert(offsetof(IDWriteFontFace5Vtbl, GetFontAxisValueCount) == 53u * sizeof(void *), "IDWriteFontFace5::GetFontAxisValueCount slot");
_Static_assert(offsetof(IDWriteFontFace5Vtbl, GetFontAxisValues) == 54u * sizeof(void *), "IDWriteFontFace5::GetFontAxisValues slot");
_Static_assert(offsetof(IDWriteFontFace5Vtbl, HasVariations) == 55u * sizeof(void *), "IDWriteFontFace5::HasVariations slot");
_Static_assert(offsetof(IDWriteFontFace5Vtbl, GetFontResource) == 56u * sizeof(void *), "IDWriteFontFace5::GetFontResource slot");
_Static_assert(offsetof(IDWriteFontFace5Vtbl, Equals) == 57u * sizeof(void *), "IDWriteFontFace5::Equals slot");

typedef struct IDWriteFontVtbl {
    DW_IUNKNOWN_VTBL(IDWriteFont);
    HRESULT (STDMETHODCALLTYPE *GetFontFamily)(IDWriteFont *This, IDWriteFontFamily **out);
    DWRITE_FONT_WEIGHT (STDMETHODCALLTYPE *GetWeight)(IDWriteFont *This);
    DWRITE_FONT_STRETCH (STDMETHODCALLTYPE *GetStretch)(IDWriteFont *This);
    DWRITE_FONT_STYLE (STDMETHODCALLTYPE *GetStyle)(IDWriteFont *This);
    BOOL    (STDMETHODCALLTYPE *IsSymbolFont)(IDWriteFont *This);
    void   *GetFaceNames_reserved;
    HRESULT (STDMETHODCALLTYPE *GetInformationalStrings)(IDWriteFont *This, UINT32 id, IDWriteLocalizedStrings **strings, BOOL *exists);
    UINT32  (STDMETHODCALLTYPE *GetSimulations)(IDWriteFont *This);
    void    (STDMETHODCALLTYPE *GetMetrics)(IDWriteFont *This, DWRITE_FONT_METRICS *m);
    HRESULT (STDMETHODCALLTYPE *HasCharacter)(IDWriteFont *This, UINT32 cp, BOOL *exists);
    HRESULT (STDMETHODCALLTYPE *CreateFontFace)(IDWriteFont *This, IDWriteFontFace **out);
} IDWriteFontVtbl;
struct IDWriteFont { const IDWriteFontVtbl *lpVtbl; };
_Static_assert(offsetof(IDWriteFontVtbl, GetInformationalStrings) == 9u * sizeof(void *), "IDWriteFont::GetInformationalStrings slot");
_Static_assert(offsetof(IDWriteFontVtbl, CreateFontFace) == 13u * sizeof(void *), "IDWriteFont::CreateFontFace slot");

typedef struct IDWriteLocalizedStringsVtbl {
    DW_IUNKNOWN_VTBL(IDWriteLocalizedStrings);
    UINT32  (STDMETHODCALLTYPE *GetCount)(IDWriteLocalizedStrings *This);
    HRESULT (STDMETHODCALLTYPE *FindLocaleName)(IDWriteLocalizedStrings *This, const WCHAR *locale, UINT32 *index, BOOL *exists);
    HRESULT (STDMETHODCALLTYPE *GetLocaleNameLength)(IDWriteLocalizedStrings *This, UINT32 index, UINT32 *length);
    HRESULT (STDMETHODCALLTYPE *GetLocaleName)(IDWriteLocalizedStrings *This, UINT32 index, WCHAR *buf, UINT32 size);
    HRESULT (STDMETHODCALLTYPE *GetStringLength)(IDWriteLocalizedStrings *This, UINT32 index, UINT32 *length);
    HRESULT (STDMETHODCALLTYPE *GetString)(IDWriteLocalizedStrings *This, UINT32 index, WCHAR *buf, UINT32 size);
} IDWriteLocalizedStringsVtbl;
struct IDWriteLocalizedStrings { const IDWriteLocalizedStringsVtbl *lpVtbl; };

typedef struct IDWriteFontFamilyVtbl {
    DW_IUNKNOWN_VTBL(IDWriteFontFamily);
    HRESULT (STDMETHODCALLTYPE *GetFontCollection)(IDWriteFontFamily *This, IDWriteFontCollection **out);
    UINT32  (STDMETHODCALLTYPE *GetFontCount)(IDWriteFontFamily *This);
    HRESULT (STDMETHODCALLTYPE *GetFont)(IDWriteFontFamily *This, UINT32 index, IDWriteFont **out);
    HRESULT (STDMETHODCALLTYPE *GetFamilyNames)(IDWriteFontFamily *This, IDWriteLocalizedStrings **names);
    HRESULT (STDMETHODCALLTYPE *GetFirstMatchingFont)(
        IDWriteFontFamily *This, DWRITE_FONT_WEIGHT w, DWRITE_FONT_STRETCH s, DWRITE_FONT_STYLE st, IDWriteFont **out
    );
} IDWriteFontFamilyVtbl;
struct IDWriteFontFamily { const IDWriteFontFamilyVtbl *lpVtbl; };

typedef struct IDWriteFontCollectionVtbl {
    DW_IUNKNOWN_VTBL(IDWriteFontCollection);
    UINT32  (STDMETHODCALLTYPE *GetFontFamilyCount)(IDWriteFontCollection *This);
    HRESULT (STDMETHODCALLTYPE *GetFontFamily)(IDWriteFontCollection *This, UINT32 index, IDWriteFontFamily **out);
    HRESULT (STDMETHODCALLTYPE *FindFamilyName)(IDWriteFontCollection *This, const WCHAR *name, UINT32 *index, BOOL *exists);
    HRESULT (STDMETHODCALLTYPE *GetFontFromFontFace)(IDWriteFontCollection *This, IDWriteFontFace *face, IDWriteFont **out);
} IDWriteFontCollectionVtbl;
struct IDWriteFontCollection { const IDWriteFontCollectionVtbl *lpVtbl; };

struct IDWriteFontCollection1 { const IDWriteFontCollectionVtbl *lpVtbl; };

typedef struct IDWriteFontSetBuilderVtbl {
    DW_IUNKNOWN_VTBL(IDWriteFontSetBuilder);
    void   *AddFontFaceReference_0;
    void   *AddFontFaceReference_1;
    void   *AddFontSet_reserved;
    HRESULT (STDMETHODCALLTYPE *CreateFontSet)(IDWriteFontSetBuilder *This, IDWriteFontSet **out);
} IDWriteFontSetBuilderVtbl;
struct IDWriteFontSetBuilder { const IDWriteFontSetBuilderVtbl *lpVtbl; };

typedef struct IDWriteFontSetBuilder1Vtbl {
    DW_IUNKNOWN_VTBL(IDWriteFontSetBuilder1);
    void   *AddFontFaceReference_0;
    void   *AddFontFaceReference_1;
    void   *AddFontSet_reserved;
    HRESULT (STDMETHODCALLTYPE *CreateFontSet)(IDWriteFontSetBuilder1 *This, IDWriteFontSet **out);
    HRESULT (STDMETHODCALLTYPE *AddFontFile)(IDWriteFontSetBuilder1 *This, IDWriteFontFile *file);
} IDWriteFontSetBuilder1Vtbl;
struct IDWriteFontSetBuilder1 { const IDWriteFontSetBuilder1Vtbl *lpVtbl; };

typedef struct IDWriteGlyphRunAnalysisVtbl {
    DW_IUNKNOWN_VTBL(IDWriteGlyphRunAnalysis);
    HRESULT (STDMETHODCALLTYPE *GetAlphaTextureBounds)(IDWriteGlyphRunAnalysis *This, DWRITE_TEXTURE_TYPE tt, RECT *bounds);
    HRESULT (STDMETHODCALLTYPE *CreateAlphaTexture)(IDWriteGlyphRunAnalysis *This, DWRITE_TEXTURE_TYPE tt, const RECT *bounds, BYTE *buf, UINT32 size);
} IDWriteGlyphRunAnalysisVtbl;
struct IDWriteGlyphRunAnalysis { const IDWriteGlyphRunAnalysisVtbl *lpVtbl; };

typedef struct IDWriteTextAnalysisSourceVtbl {
    DW_IUNKNOWN_VTBL(IDWriteTextAnalysisSource);
    HRESULT (STDMETHODCALLTYPE *GetTextAtPosition)(IDWriteTextAnalysisSource *This, UINT32 pos, const WCHAR **str, UINT32 *len);
    HRESULT (STDMETHODCALLTYPE *GetTextBeforePosition)(IDWriteTextAnalysisSource *This, UINT32 pos, const WCHAR **str, UINT32 *len);
    DWRITE_READING_DIRECTION (STDMETHODCALLTYPE *GetParagraphReadingDirection)(IDWriteTextAnalysisSource *This);
    HRESULT (STDMETHODCALLTYPE *GetLocaleName)(IDWriteTextAnalysisSource *This, UINT32 pos, UINT32 *len, const WCHAR **locale);
    HRESULT (STDMETHODCALLTYPE *GetNumberSubstitution)(IDWriteTextAnalysisSource *This, UINT32 pos, UINT32 *len, void **sub);
} IDWriteTextAnalysisSourceVtbl;
struct IDWriteTextAnalysisSource { const IDWriteTextAnalysisSourceVtbl *lpVtbl; };

typedef struct IDWriteTextAnalysisSinkVtbl {
    DW_IUNKNOWN_VTBL(IDWriteTextAnalysisSink);
    HRESULT (STDMETHODCALLTYPE *SetScriptAnalysis)(IDWriteTextAnalysisSink *This, UINT32 pos, UINT32 len, const DWRITE_SCRIPT_ANALYSIS *sa);
    HRESULT (STDMETHODCALLTYPE *SetLineBreakpoints)(IDWriteTextAnalysisSink *This, UINT32 pos, UINT32 len, const void *bp);
    HRESULT (STDMETHODCALLTYPE *SetBidiLevel)(IDWriteTextAnalysisSink *This, UINT32 pos, UINT32 len, UINT8 expl, UINT8 res);
    HRESULT (STDMETHODCALLTYPE *SetNumberSubstitution)(IDWriteTextAnalysisSink *This, UINT32 pos, UINT32 len, void *sub);
} IDWriteTextAnalysisSinkVtbl;
struct IDWriteTextAnalysisSink { const IDWriteTextAnalysisSinkVtbl *lpVtbl; };

typedef struct IDWriteTextAnalyzerVtbl {
    DW_IUNKNOWN_VTBL(IDWriteTextAnalyzer);
    HRESULT (STDMETHODCALLTYPE *AnalyzeScript)(IDWriteTextAnalyzer *This, IDWriteTextAnalysisSource *src, UINT32 pos, UINT32 len, IDWriteTextAnalysisSink *sink);
    void   *AnalyzeBidi_reserved;
    void   *AnalyzeNumberSubstitution_reserved;
    void   *AnalyzeLineBreakpoints_reserved;
    HRESULT (STDMETHODCALLTYPE *GetGlyphs)(
        IDWriteTextAnalyzer *This, const WCHAR *text, UINT32 text_len, IDWriteFontFace *face,
        BOOL is_sideways, BOOL is_rtl, const DWRITE_SCRIPT_ANALYSIS *sa, const WCHAR *locale,
        void *num_sub, const void **features, const UINT32 *feat_lens, UINT32 feat_ranges,
        UINT32 max_glyphs, UINT16 *cluster_map, DWRITE_SHAPING_TEXT_PROPERTIES *text_props,
        UINT16 *glyph_indices, DWRITE_SHAPING_GLYPH_PROPERTIES *glyph_props, UINT32 *actual_glyphs
    );
    HRESULT (STDMETHODCALLTYPE *GetGlyphPlacements)(
        IDWriteTextAnalyzer *This, const WCHAR *text, const UINT16 *cluster_map,
        DWRITE_SHAPING_TEXT_PROPERTIES *text_props, UINT32 text_len, const UINT16 *glyph_indices,
        const DWRITE_SHAPING_GLYPH_PROPERTIES *glyph_props, UINT32 glyph_count, IDWriteFontFace *face,
        FLOAT font_em_size, BOOL is_sideways, BOOL is_rtl, const DWRITE_SCRIPT_ANALYSIS *sa,
        const WCHAR *locale, const void **features, const UINT32 *feat_lens, UINT32 feat_ranges,
        FLOAT *glyph_advances, DWRITE_GLYPH_OFFSET *glyph_offsets
    );
} IDWriteTextAnalyzerVtbl;
struct IDWriteTextAnalyzer { const IDWriteTextAnalyzerVtbl *lpVtbl; };

typedef struct IDWriteFontFallbackVtbl {
    DW_IUNKNOWN_VTBL(IDWriteFontFallback);
    HRESULT (STDMETHODCALLTYPE *MapCharacters)(
        IDWriteFontFallback *This, IDWriteTextAnalysisSource *src, UINT32 pos, UINT32 len,
        IDWriteFontCollection *base_col, const WCHAR *base_family, DWRITE_FONT_WEIGHT weight,
        DWRITE_FONT_STYLE style, DWRITE_FONT_STRETCH stretch, UINT32 *mapped_len,
        IDWriteFont **mapped_font, FLOAT *scale
    );
} IDWriteFontFallbackVtbl;
struct IDWriteFontFallback { const IDWriteFontFallbackVtbl *lpVtbl; };

typedef struct IDWriteFactory3Vtbl {
    DW_IUNKNOWN_VTBL(IDWriteFactory3);
    HRESULT (STDMETHODCALLTYPE *GetSystemFontCollection)(IDWriteFactory3 *This, IDWriteFontCollection **col, BOOL check_updates);
    void   *slot04_CreateCustomFontCollection;
    void   *slot05_RegisterFontCollectionLoader;
    void   *slot06_UnregisterFontCollectionLoader;
    HRESULT (STDMETHODCALLTYPE *CreateFontFileReference)(IDWriteFactory3 *This, const WCHAR *path, const FILETIME *last_write, IDWriteFontFile **out);
    void   *slot08_CreateCustomFontFileReference;
    void   *slot09_CreateFontFace;
    void   *slot10_CreateRenderingParams;
    void   *slot11_CreateMonitorRenderingParams;
    void   *slot12_CreateCustomRenderingParams;
    void   *slot13_RegisterFontFileLoader;
    void   *slot14_UnregisterFontFileLoader;
    void   *slot15_CreateTextFormat;
    void   *slot16_CreateTypography;
    void   *slot17_GetGdiInterop;
    void   *slot18_CreateTextLayout;
    void   *slot19_CreateGdiCompatibleTextLayout;
    void   *slot20_CreateEllipsisTrimmingSign;
    HRESULT (STDMETHODCALLTYPE *CreateTextAnalyzer)(IDWriteFactory3 *This, IDWriteTextAnalyzer **out);
    void   *slot22_CreateNumberSubstitution;
    void   *slot23_CreateGlyphRunAnalysis_F0;
    void   *slot24_GetEudcFontCollection;
    void   *slot25_CreateCustomRenderingParams_F1;
    HRESULT (STDMETHODCALLTYPE *GetSystemFontFallback)(IDWriteFactory3 *This, IDWriteFontFallback **out);
    void   *slot27_CreateFontFallbackBuilder;
    void   *slot28_TranslateColorGlyphRun;
    void   *slot29_CreateCustomRenderingParams_F2;
    void   *slot30_CreateGlyphRunAnalysis_F2;
    HRESULT (STDMETHODCALLTYPE *CreateGlyphRunAnalysis)(
        IDWriteFactory3 *This, const DWRITE_GLYPH_RUN *run, const DWRITE_MATRIX *transform,
        DWRITE_RENDERING_MODE1 rendering_mode, DWRITE_MEASURING_MODE measuring_mode,
        DWRITE_GRID_FIT_MODE grid_fit_mode, DWRITE_TEXT_ANTIALIAS_MODE antialias_mode,
        FLOAT baseline_x, FLOAT baseline_y, IDWriteGlyphRunAnalysis **out
    );
    void   *slot32_CreateCustomRenderingParams_F3;
    void   *slot33_CreateFontFaceReference_0;
    void   *slot34_CreateFontFaceReference_1;
    void   *slot35_GetSystemFontSet;
    HRESULT (STDMETHODCALLTYPE *CreateFontSetBuilder)(IDWriteFactory3 *This, IDWriteFontSetBuilder **out);
    HRESULT (STDMETHODCALLTYPE *CreateFontCollectionFromFontSet)(IDWriteFactory3 *This, IDWriteFontSet *set, IDWriteFontCollection1 **out);
} IDWriteFactory3Vtbl;
struct IDWriteFactory3 { const IDWriteFactory3Vtbl *lpVtbl; };

HRESULT WINAPI DWriteCreateFactory(DWRITE_FACTORY_TYPE factoryType, REFIID iid, IUnknown **factory);

#ifdef __cplusplus
}
#endif
