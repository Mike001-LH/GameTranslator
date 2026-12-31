/*
 * gt_font.dll — GameTranslator 字体加载器
 *
 * 用途：让"字体名和字符集写死在 exe 里、只认 Shift-JIS(cp932)"的老游戏显示中文。
 * 做法（只在游戏进程的内存里生效，不改任何文件）：
 *   1. 读同目录的 gt_fontmap.bin：借位码(cp932 空闲码位) -> 真正的 Unicode 字
 *   2. 接管游戏 exe 导入表里的 Windows 字体/画字接口（A 版）：
 *        建字体  -> 换成中文字体（gt_font.ini 里设，默认 Microsoft YaHei）
 *        画字/量字 -> 把 cp932 字节解码成 Unicode（借位码查表），改调 W 版接口
 *   3. 诊断日志 gt_font.log：游戏调了哪些接口、要的什么字体、画了哪些字
 * 不需要也不做任何针对具体游戏 exe 的逆向或修改。
 */
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <stdarg.h>

/* ---------------- 纯 Win32 轻量辅助（零 CRT 依赖，兼容 XP~Win11 且不触发 DllMain CRT 锁） ---------------- */
static void *gt_alloc(size_t n) { return HeapAlloc(GetProcessHeap(), 0, n ? n : 1); }
static void  gt_free(void *p)   { if (p) HeapFree(GetProcessHeap(), 0, p); }
static void  gt_zero(void *dst, size_t n) { BYTE *b = (BYTE *)dst; while (n--) *b++ = 0; }
static int   gt_memeq(const void *a, const void *b, size_t n) {
    const BYTE *x = (const BYTE *)a, *y = (const BYTE *)b;
    while (n--) if (*x++ != *y++) return 0;
    return 1;
}
static WCHAR *gt_wcsrchr(WCHAR *s, WCHAR c) {
    WCHAR *last = NULL;
    for (; *s; s++) if (*s == c) last = s;
    return last;
}
static int gt_wcsnicmp(const WCHAR *a, const WCHAR *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        WCHAR x = a[i], y = b[i];
        if (x >= L'A' && x <= L'Z') x += 32;
        if (y >= L'A' && y <= L'Z') y += 32;
        if (x != y) return (int)x - (int)y;
        if (!x) return 0;
    }
    return 0;
}

/* ---------------- 配置与状态 ---------------- */
static WCHAR g_map[65536];                 /* 借位码 -> Unicode；0 = 没借 */
static int   g_mapcount = 0;
static WCHAR g_face[LF_FACESIZE] = L"SimHei";
static WCHAR g_face_cfg[256] = L"SimHei,Noto Sans CJK SC";
static volatile LONG g_face_ready = 0;
static int   g_replace = 1;                 /* 1 = 把游戏要的字体换成 g_face */
static int   g_charset = DEFAULT_CHARSET;
static int   g_hscale = 100;        /* 字高百分比：100=不变 */
static int   g_wscale = 100;        /* 字宽百分比：100=不变（0 宽代表自动，保持不动） */
static int   g_weight_add = 0;      /* 粗细增减 */
static int   g_quality = -1;        /* -1=保持游戏原设置；3=NONANTIALIASED(老 DirectDraw 锐利像素)；4=ANTIALIASED；5=CLEARTYPE */
static int   g_inline = 1;          /* 1 = 同时对 gdi32/user32 安装内联钩子（兼容 SafeDisc/UPX 等加壳游戏） */
static int   g_log = 1;
static int   g_logmax = 400;
static WCHAR g_dir[MAX_PATH];
static HANDLE g_logf = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION g_cs;
static volatile LONG g_lines = 0;

enum { C_CREATEFONT, C_CREATEFONTIND, C_GLYPH, C_TEXTOUT, C_EXTTEXTOUT, C_EXTENT32,
       C_EXTENT, C_EXTENTEX, C_CHARWIDTH32, C_CHARWIDTH, C_CHARABC, C_DRAWTEXT, C_DRAWTEXTEX, C_GPA, C__N };
static const char *C_NAMES[C__N] = { "CreateFontA", "CreateFontIndirectA", "GetGlyphOutlineA",
    "TextOutA", "ExtTextOutA", "GetTextExtentPoint32A", "GetTextExtentPointA",
    "GetTextExtentExPointA", "GetCharWidth32A", "GetCharWidthA", "GetCharABCWidthsA",
    "DrawTextA", "DrawTextExA", "GetProcAddress(接管)" };
static volatile LONG g_count[C__N];

/* ---------------- 日志 ---------------- */
static void logw(const char *fmt, ...)
{
    if (!g_log || g_logf == INVALID_HANDLE_VALUE) return;
    if (InterlockedIncrement(&g_lines) > g_logmax + 200) return;
    char buf[1028];
    va_list ap; va_start(ap, fmt);
    int n = wvsprintfA(buf, fmt, ap);
    va_end(ap);
    if (n < 0) n = 0;
    if (n > 1024) n = 1024;
    buf[n++] = '\r';
    buf[n++] = '\n';
    DWORD written = 0;
    EnterCriticalSection(&g_cs);
    if (g_logf != INVALID_HANDLE_VALUE) WriteFile(g_logf, buf, (DWORD)n, &written, NULL);
    LeaveCriticalSection(&g_cs);
}

static void w2u8(const WCHAR *w, int n, char *out, int cap)
{
    int k = WideCharToMultiByte(CP_UTF8, 0, w, n, out, cap - 1, NULL, NULL);
    if (k < 0) k = 0;
    out[k] = 0;
}

static int want_log(int c)
{
    LONG n = InterlockedIncrement(&g_count[c]);
    return n <= 30;                         /* 每种接口只详细记前 30 次 */
}

/* ---------------- cp932 + 借位 解码 ---------------- */
static int is_sjis_lead(unsigned char b)
{
    return (b >= 0x81 && b <= 0x9F) || (b >= 0xE0 && b <= 0xFC);
}

static WCHAR dec_code(UINT code)
{
    WCHAR w = 0;
    if (code > 0xFF) {
        w = g_map[code & 0xFFFF];
        if (!w) {
            char b[2] = { (char)(code >> 8), (char)(code & 0xFF) };
            if (!MultiByteToWideChar(932, MB_ERR_INVALID_CHARS, b, 2, &w, 1)) w = L'?';
        }
    } else {
        char b = (char)code;
        if (!MultiByteToWideChar(932, 0, &b, 1, &w, 1)) w = (WCHAR)code;
    }
    return w;
}

/* s/len -> out；pos[i] 记第 i 个宽字符对应源串的字节下标（可为 NULL）。返回宽字符数 */
static int decode(LPCSTR s, int len, WCHAR *out, int cap, int *pos)
{
    int i = 0, n = 0;
    if (!s) return 0;
    if (len < 0) len = lstrlenA(s);
    while (i < len && n < cap) {
        unsigned char b = (unsigned char)s[i];
        if (pos) pos[n] = i;
        if (is_sjis_lead(b) && i + 1 < len) {
            out[n++] = dec_code(((UINT)b << 8) | (unsigned char)s[i + 1]);
            i += 2;
        } else {
            out[n++] = dec_code(b);
            i += 1;
        }
    }
    return n;
}

/* 借位字、对不上的双字节码：单独记（不受“每种接口前 30 次”限制，最多 500 行），方便查“哪些字没显示” */
static LONG g_bcount = 0;
static void log_borrowed(const char *who, LPCSTR s, int len)
{
    if (!s || g_bcount > 500) return;
    if (len < 0) len = lstrlenA(s);
    for (int i = 0; i + 1 < len; ) {
        unsigned char b = (unsigned char)s[i];
        if (!is_sjis_lead(b)) { i++; continue; }
        UINT code = ((UINT)b << 8) | (unsigned char)s[i + 1];
        WCHAR w = g_map[code];
        if (w) {
            if (InterlockedIncrement(&g_bcount) <= 500) {
                char u[8]; w2u8(&w, 1, u, sizeof u);
                logw("[借位] %s 码=%04X -> \"%s\"", who, code, u);
            }
        } else {
            char bb[2] = { (char)b, s[i + 1] }; WCHAR t;
            if (!MultiByteToWideChar(932, MB_ERR_INVALID_CHARS, bb, 2, &t, 1) && InterlockedIncrement(&g_bcount) <= 500)
                logw("[对不上] %s 码=%04X 不在对照表里，也不是日文字（会显示成 ? 或空白）", who, code);
        }
        i += 2;
    }
}

/* ---------------- 原函数指针 ---------------- */
typedef HFONT (WINAPI *pCreateFontA)(int,int,int,int,int,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,LPCSTR);
typedef HFONT (WINAPI *pCreateFontIndirectA)(const LOGFONTA*);
typedef DWORD (WINAPI *pGetGlyphOutlineA)(HDC,UINT,UINT,LPGLYPHMETRICS,DWORD,LPVOID,const MAT2*);
typedef BOOL  (WINAPI *pTextOutA)(HDC,int,int,LPCSTR,int);
typedef BOOL  (WINAPI *pExtTextOutA)(HDC,int,int,UINT,const RECT*,LPCSTR,UINT,const INT*);
typedef BOOL  (WINAPI *pGetTextExtentPoint32A)(HDC,LPCSTR,int,LPSIZE);
typedef BOOL  (WINAPI *pGetTextExtentPointA)(HDC,LPCSTR,int,LPSIZE);
typedef int   (WINAPI *pDrawTextA)(HDC,LPCSTR,int,LPRECT,UINT);
typedef int   (WINAPI *pDrawTextExA)(HDC,LPSTR,int,LPRECT,UINT,LPDRAWTEXTPARAMS);
typedef FARPROC (WINAPI *pGetProcAddress)(HMODULE,LPCSTR);

static pGetGlyphOutlineA     o_GetGlyphOutlineA;
static pExtTextOutA          o_ExtTextOutA;
static pGetProcAddress       o_GetProcAddress;

/* ---------------- 建字体 ---------------- */
static void ensure_face_resolved(void);

static HFONT make_font(const LOGFONTA *a, const char *who)
{
    if (g_replace) ensure_face_resolved();
    LOGFONTW w;
    gt_zero(&w, sizeof w);
    w.lfHeight = a->lfHeight; w.lfWidth = a->lfWidth; w.lfEscapement = a->lfEscapement;
    if (g_replace) {
        /* 换中文字体后按比例微调，解决“字偏扁/偏宽”——不换字体时一律不动 */
        if (g_hscale != 100 && w.lfHeight) w.lfHeight = (LONG)((LONGLONG)w.lfHeight * g_hscale / 100);
        if (g_wscale != 100 && w.lfWidth)  w.lfWidth  = (LONG)((LONGLONG)w.lfWidth  * g_wscale / 100);
    }
    w.lfOrientation = a->lfOrientation;
    w.lfWeight = a->lfWeight + (g_replace ? g_weight_add : 0);
    if (w.lfWeight < 100) w.lfWeight = 100;
    if (w.lfWeight > 900) w.lfWeight = 900;
    w.lfItalic = a->lfItalic;
    w.lfUnderline = a->lfUnderline; w.lfStrikeOut = a->lfStrikeOut; w.lfOutPrecision = a->lfOutPrecision;
    w.lfClipPrecision = a->lfClipPrecision; w.lfQuality = a->lfQuality;
    w.lfPitchAndFamily = a->lfPitchAndFamily;
    WCHAR orig[LF_FACESIZE];
    orig[0] = 0;
    MultiByteToWideChar(932, 0, a->lfFaceName, -1, orig, LF_FACESIZE);
    orig[LF_FACESIZE - 1] = 0;
    if (g_replace) {
        lstrcpynW(w.lfFaceName, g_face, LF_FACESIZE);
        w.lfCharSet = (BYTE)g_charset;
        /* 去掉 FIXED_PITCH 限制，避免 GDI 拒绝非等宽中文字体（如思源黑体） */
        w.lfPitchAndFamily = (BYTE)((a->lfPitchAndFamily & 0xF0) | DEFAULT_PITCH);
        if (g_quality >= 0 && g_quality <= 6) w.lfQuality = (BYTE)g_quality;
        /* 思源黑体 OTF 的 usWinAscent+usWinDescent = 1.45*em，正数 lfHeight 会把字压小到 69%；
           若实际回退到了 Noto Sans CJK SC 且用户未手动改 HeightScale，适当补偿高度防字太小 */
        if (g_hscale == 100 && w.lfHeight > 0 && gt_wcsnicmp(g_face, L"Noto Sans CJK", 13) == 0)
            w.lfHeight = (LONG)((LONGLONG)w.lfHeight * 122 / 100);
    } else {
        lstrcpynW(w.lfFaceName, orig, LF_FACESIZE);
        w.lfCharSet = a->lfCharSet;
    }
    int c = (who[10] == 'I') ? C_CREATEFONTIND : C_CREATEFONT;
    InterlockedIncrement(&g_count[c]);
    char of[128], nf[128];
    w2u8(orig, -1, of, sizeof of); w2u8(w.lfFaceName, -1, nf, sizeof nf);
    logw("[%s] 游戏要: \"%s\" 高=%ld 宽=%ld 粗=%ld 字符集=%d -> 实际用: \"%s\" 字符集=%d",
         who, of, (long)a->lfHeight, (long)a->lfWidth, (long)a->lfWeight, a->lfCharSet, nf, w.lfCharSet);
    return CreateFontIndirectW(&w);
}

static HFONT WINAPI h_CreateFontIndirectA(const LOGFONTA *lf)
{
    if (!lf) return NULL;
    return make_font(lf, "CreateFontIndirectA");
}

static HFONT WINAPI h_CreateFontA(int h, int wd, int esc, int ori, int wt, DWORD it, DWORD ul, DWORD so,
                                  DWORD cs, DWORD op, DWORD cp, DWORD q, DWORD pf, LPCSTR face)
{
    LOGFONTA a;
    gt_zero(&a, sizeof a);
    a.lfHeight = h; a.lfWidth = wd; a.lfEscapement = esc; a.lfOrientation = ori; a.lfWeight = wt;
    a.lfItalic = (BYTE)it; a.lfUnderline = (BYTE)ul; a.lfStrikeOut = (BYTE)so; a.lfCharSet = (BYTE)cs;
    a.lfOutPrecision = (BYTE)op; a.lfClipPrecision = (BYTE)cp; a.lfQuality = (BYTE)q;
    a.lfPitchAndFamily = (BYTE)pf;
    if (face) lstrcpynA(a.lfFaceName, face, LF_FACESIZE);
    return make_font(&a, "CreateFontA");
}

/* ---------------- 画字 / 量字 ---------------- */
static DWORD WINAPI h_GetGlyphOutlineA(HDC hdc, UINT ch, UINT fmt, LPGLYPHMETRICS gm, DWORD cb,
                                       LPVOID buf, const MAT2 *m)
{
    if (fmt & GGO_GLYPH_INDEX)
        return o_GetGlyphOutlineA ? o_GetGlyphOutlineA(hdc, ch, fmt, gm, cb, buf, m)
                                  : GetGlyphOutlineW(hdc, ch, fmt, gm, cb, buf, m);
    WCHAR w = dec_code(ch);
    if (ch > 0xFF) { char two[2] = { (char)(ch >> 8), (char)(ch & 0xFF) }; log_borrowed("GetGlyphOutlineA", two, 2); }
    if (want_log(C_GLYPH)) {
        char u[8]; w2u8(&w, 1, u, sizeof u);
        logw("[GetGlyphOutlineA] 码=%04X -> U+%04X \"%s\"%s", ch, w, u, (ch > 0xFF && g_map[ch & 0xFFFF]) ? " (借位)" : "");
    }
    return GetGlyphOutlineW(hdc, w, fmt, gm, cb, buf, m);
}

#define STACKN 256
static WCHAR *wbuf(int need, WCHAR *stack)
{
    return need <= STACKN ? stack : (WCHAR *)gt_alloc(sizeof(WCHAR) * (size_t)need);
}

static void log_text(int c, const WCHAR *w, int n)
{
    if (!want_log(c)) return;
    char u[600];
    w2u8(w, n > 150 ? 150 : n, u, sizeof u);
    logw("[%s] \"%s\"", C_NAMES[c], u);
}

static BOOL WINAPI h_TextOutA(HDC hdc, int x, int y, LPCSTR s, int len)
{
    log_borrowed("TextOutA", s, (int)len);
    if (len < 0) len = s ? lstrlenA(s) : 0;
    WCHAR st[STACKN], *w = wbuf(len + 1, st);
    int n = decode(s, len, w, len + 1, NULL);
    log_text(C_TEXTOUT, w, n);
    BOOL r = TextOutW(hdc, x, y, w, n);
    if (w != st) gt_free(w);
    return r;
}

static BOOL WINAPI h_ExtTextOutA(HDC hdc, int x, int y, UINT opt, const RECT *rc, LPCSTR s, UINT len, const INT *dx)
{
    if (!s || len == 0)
        return ExtTextOutW(hdc, x, y, opt, rc, NULL, 0, NULL);
    if ((opt & ETO_GLYPH_INDEX) || (opt & ETO_PDY)) {
        if (o_ExtTextOutA) return o_ExtTextOutA(hdc, x, y, opt, rc, s, len, dx);
        if (opt & ETO_GLYPH_INDEX) return ExtTextOutW(hdc, x, y, opt, rc, (LPCWSTR)s, len, dx);
    }
    log_borrowed("ExtTextOutA", s, (int)len);
    WCHAR st[STACKN], *w = wbuf((int)len + 1, st);
    int pst[STACKN], *pos = ((int)len + 1 <= STACKN) ? pst : (int *)gt_alloc(sizeof(int) * ((size_t)len + 1));
    int n = decode(s, (int)len, w, (int)len + 1, pos);
    INT dst[STACKN], *wdx = NULL;
    if (dx) {
        wdx = (n <= STACKN) ? dst : (INT *)gt_alloc(sizeof(INT) * ((size_t)n + 1));
        for (int i = 0; i < n; i++) {
            int a = pos[i], b = (i + 1 < n) ? pos[i + 1] : (int)len;
            int sum = 0;
            for (int k = a; k < b; k++) sum += dx[k];   /* 双字节字：前后两个字节的间距合并 */
            wdx[i] = sum;
        }
    }
    log_text(C_EXTTEXTOUT, w, n);
    BOOL r = ExtTextOutW(hdc, x, y, opt, rc, w, (UINT)n, wdx);
    if (wdx && wdx != dst) gt_free(wdx);
    if (pos != pst) gt_free(pos);
    if (w != st) gt_free(w);
    return r;
}

static BOOL WINAPI h_GetTextExtentPoint32A(HDC hdc, LPCSTR s, int len, LPSIZE sz)
{
    if (len < 0) len = s ? lstrlenA(s) : 0;
    WCHAR st[STACKN], *w = wbuf(len + 1, st);
    int n = decode(s, len, w, len + 1, NULL);
    log_text(C_EXTENT32, w, n);
    BOOL r = GetTextExtentPoint32W(hdc, w, n, sz);
    if (w != st) gt_free(w);
    return r;
}

static BOOL WINAPI h_GetTextExtentPointA(HDC hdc, LPCSTR s, int len, LPSIZE sz)
{
    if (len < 0) len = s ? lstrlenA(s) : 0;
    WCHAR st[STACKN], *w = wbuf(len + 1, st);
    int n = decode(s, len, w, len + 1, NULL);
    log_text(C_EXTENT, w, n);
    BOOL r = GetTextExtentPoint32W(hdc, w, n, sz);
    if (w != st) gt_free(w);
    return r;
}

static BOOL WINAPI h_GetTextExtentExPointA(HDC hdc, LPCSTR s, int len, int maxExt, LPINT lpnFit, LPINT alpDx, LPSIZE sz)
{
    if (len < 0) len = s ? lstrlenA(s) : 0;
    WCHAR st[STACKN], *w = wbuf(len + 1, st);
    int pst[STACKN], *pos = (len + 1 <= STACKN) ? pst : (int *)gt_alloc(sizeof(int) * ((size_t)len + 1));
    int n = decode(s, len, w, len + 1, pos);
    INT dst[STACKN], *wdx = alpDx ? ((n <= STACKN) ? dst : (INT *)gt_alloc(sizeof(INT) * ((size_t)n + 1))) : NULL;
    INT wfit = 0;
    log_text(C_EXTENTEX, w, n);
    BOOL r = GetTextExtentExPointW(hdc, w, n, maxExt, lpnFit ? &wfit : NULL, wdx, sz);
    if (r) {
        if (lpnFit) *lpnFit = (wfit >= n) ? len : pos[wfit];
        if (alpDx && wdx) {
            for (int i = 0; i < n; i++) {
                int a = pos[i], b = (i + 1 < n) ? pos[i + 1] : len;
                for (int k = a; k < b; k++) alpDx[k] = wdx[i];
            }
        }
    }
    if (wdx && wdx != dst) gt_free(wdx);
    if (pos != pst) gt_free(pos);
    if (w != st) gt_free(w);
    return r;
}

static BOOL WINAPI h_GetCharWidth32A(HDC hdc, UINT first, UINT last, LPINT lpBuffer)
{
    if (!lpBuffer || last < first || last - first > 0x10000) return FALSE;
    if (want_log(C_CHARWIDTH32)) logw("[GetCharWidth32A] %04X..%04X", first, last);
    for (UINT c = first; c <= last; c++) {
        WCHAR w = dec_code(c);
        if (!GetCharWidth32W(hdc, w, w, &lpBuffer[c - first])) return FALSE;
    }
    return TRUE;
}

static BOOL WINAPI h_GetCharWidthA(HDC hdc, UINT first, UINT last, LPINT lpBuffer)
{
    if (!lpBuffer || last < first || last - first > 0x10000) return FALSE;
    if (want_log(C_CHARWIDTH)) logw("[GetCharWidthA] %04X..%04X", first, last);
    for (UINT c = first; c <= last; c++) {
        WCHAR w = dec_code(c);
        if (!GetCharWidth32W(hdc, w, w, &lpBuffer[c - first])) return FALSE;
    }
    return TRUE;
}

static BOOL WINAPI h_GetCharABCWidthsA(HDC hdc, UINT first, UINT last, LPABC lpabc)
{
    if (!lpabc || last < first || last - first > 0x10000) return FALSE;
    if (want_log(C_CHARABC)) logw("[GetCharABCWidthsA] %04X..%04X", first, last);
    for (UINT c = first; c <= last; c++) {
        WCHAR w = dec_code(c);
        if (!GetCharABCWidthsW(hdc, w, w, &lpabc[c - first])) return FALSE;
    }
    return TRUE;
}

static int WINAPI h_DrawTextA(HDC hdc, LPCSTR s, int len, LPRECT rc, UINT fmt)
{
    log_borrowed("DrawTextA", s, (int)len);
    if (len < 0) len = s ? lstrlenA(s) : 0;
    WCHAR st[STACKN], *w = wbuf(len + 1, st);
    int n = decode(s, len, w, len + 1, NULL);
    w[n] = 0;
    log_text(C_DRAWTEXT, w, n);
    int r = DrawTextW(hdc, w, n, rc, fmt & ~DT_MODIFYSTRING);
    if (w != st) gt_free(w);
    return r;
}

static int WINAPI h_DrawTextExA(HDC hdc, LPSTR s, int len, LPRECT rc, UINT fmt, LPDRAWTEXTPARAMS p)
{
    log_borrowed("DrawTextExA", s, (int)len);
    if (len < 0) len = s ? lstrlenA(s) : 0;
    WCHAR st[STACKN], *w = wbuf(len + 1, st);
    int n = decode(s, len, w, len + 1, NULL);
    w[n] = 0;
    log_text(C_DRAWTEXTEX, w, n);
    int r = DrawTextExW(hdc, w, n, rc, fmt & ~DT_MODIFYSTRING, p);
    if (w != st) gt_free(w);
    return r;
}

/* ---------------- 接管表 ---------------- */
typedef struct { const char *dll; const char *name; void *hook; void **orig; int need_orig; } Hook;
static Hook HOOKS[] = {
    { "gdi32.dll",  "CreateFontA",           (void *)h_CreateFontA,          NULL,                       0 },
    { "gdi32.dll",  "CreateFontIndirectA",   (void *)h_CreateFontIndirectA,  NULL,                       0 },
    { "gdi32.dll",  "GetGlyphOutlineA",      (void *)h_GetGlyphOutlineA,     (void **)&o_GetGlyphOutlineA, 0 },
    { "gdi32.dll",  "TextOutA",              (void *)h_TextOutA,             NULL,                       0 },
    { "gdi32.dll",  "ExtTextOutA",           (void *)h_ExtTextOutA,          (void **)&o_ExtTextOutA,    1 },
    { "gdi32.dll",  "GetTextExtentPoint32A", (void *)h_GetTextExtentPoint32A, NULL,                      0 },
    { "gdi32.dll",  "GetTextExtentPointA",   (void *)h_GetTextExtentPointA,  NULL,                       0 },
    { "gdi32.dll",  "GetTextExtentExPointA", (void *)h_GetTextExtentExPointA, NULL,                      0 },
    { "gdi32.dll",  "GetCharWidth32A",       (void *)h_GetCharWidth32A,      NULL,                       0 },
    { "gdi32.dll",  "GetCharWidthA",         (void *)h_GetCharWidthA,        NULL,                       0 },
    { "gdi32.dll",  "GetCharABCWidthsA",     (void *)h_GetCharABCWidthsA,    NULL,                       0 },
    { "user32.dll", "DrawTextA",             (void *)h_DrawTextA,            NULL,                       0 },
    { "user32.dll", "DrawTextExA",           (void *)h_DrawTextExA,          NULL,                       0 },
};
#define NHOOK (sizeof HOOKS / sizeof HOOKS[0])

/* ---------------- 内联钩子（兼容 SafeDisc / SecuROM / UPX 等加壳/动态解析游戏） ---------------- */
static int is_readable(const void *addr, size_t n)
{
    MEMORY_BASIC_INFORMATION mbi;
    if (!addr || !VirtualQuery(addr, &mbi, sizeof mbi)) return 0;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return 0;
    const BYTE *end = (const BYTE *)mbi.BaseAddress + mbi.RegionSize;
    return (const BYTE *)addr + n <= end;
}

#ifndef _WIN64
static int is_pad_byte(BYTE b) { return b == 0x90 || b == 0xCC; }

static int can_read_prev5(BYTE *p)
{
    if ((((ULONG_PTR)p) & 0xFFF) >= 5) return 1;
    return is_readable(p - 5, 5);
}
#endif

#ifdef _WIN64
/* 在 target 附近 ±1.5GB 内分配 14 字节绝对跳转中继（FF 25 00 00 00 00 <abs64>），确保入口只需改 5 字节 */
static BYTE *g_relay_page = NULL;
static size_t g_relay_used = 0;

static BYTE *alloc_relay_near(BYTE *target, void *dest)
{
    LONGLONG diff = g_relay_page ? (LONGLONG)(g_relay_page - target) : 0;
    if (diff < 0) diff = -diff;
    if (!g_relay_page || g_relay_used + 16 > 4096 || diff > 0x70000000LL) {
        ULONG_PTR base = ((ULONG_PTR)target) & ~(ULONG_PTR)0xFFFF;
        BYTE *got = NULL;
        for (LONGLONG step = 0x10000; step < 0x60000000LL && !got; step += 0x100000) {
            got = (BYTE *)VirtualAlloc((void *)(base + (ULONG_PTR)step), 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (!got && base > (ULONG_PTR)step + 0x100000)
                got = (BYTE *)VirtualAlloc((void *)(base - (ULONG_PTR)step), 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        }
        if (!got) return NULL;
        g_relay_page = got;
        g_relay_used = 0;
    }
    BYTE *slot = g_relay_page + g_relay_used;
    g_relay_used += 16;
    slot[0] = 0xFF; slot[1] = 0x25;
    *(INT32 *)(slot + 2) = 0;
    *(void **)(slot + 6) = dest;
    FlushInstructionCache(GetCurrentProcess(), slot, 14);
    return slot;
}
#endif

static const char *install_inline_hook(void *fn, void *hook, void **orig, int need_orig)
{
    if (!fn || !hook || fn == hook) return "跳过";
    BYTE *p = (BYTE *)fn;

    /* 1. 穿透 Win10/11 gdi32.dll -> gdi32full.dll 转发桩 */
    for (int hop = 0; hop < 3; hop++) {
        if (!is_readable(p, 8)) return "不可读";
#ifdef _WIN64
        if (p[0] == 0x48 && p[1] == 0xFF && p[2] == 0x25) {
            INT32 disp = *(INT32 *)(p + 3);
            void **slot = (void **)(p + 7 + disp);
            if (is_readable(slot, sizeof(void *)) && *slot && *slot != p) { p = (BYTE *)*slot; continue; }
        } else if (p[0] == 0xFF && p[1] == 0x25) {
            INT32 disp = *(INT32 *)(p + 2);
            void **slot = (void **)(p + 6 + disp);
            if (is_readable(slot, sizeof(void *)) && *slot && *slot != p) { p = (BYTE *)*slot; continue; }
        }
#else
        if (p[0] == 0xFF && p[1] == 0x25) {
            void **slot = *(void ***)(p + 2);
            if (is_readable(slot, sizeof(void *)) && *slot && *slot != p) { p = (BYTE *)*slot; continue; }
        }
#endif
        break;
    }

#ifndef _WIN64
    /* 2. 32 位优先走微软标准热补丁头：前 5 字节全为 90/CC，入口 2 字节为 8B FF (mov edi, edi) */
    if (p[0] == 0x8B && p[1] == 0xFF && can_read_prev5(p) &&
        is_pad_byte(p[-5]) && is_pad_byte(p[-4]) && is_pad_byte(p[-3]) &&
        is_pad_byte(p[-2]) && is_pad_byte(p[-1])) {
        DWORD old;
        if (VirtualProtect(p - 5, 7, PAGE_EXECUTE_READWRITE, &old)) {
            p[-5] = 0xE9;
            *(INT32 *)(p - 4) = (INT32)((BYTE *)hook - p);
            *(WORD *)p = 0xF9EB;    /* jmp short -7 */
            FlushInstructionCache(GetCurrentProcess(), p - 5, 7);
            VirtualProtect(p - 5, 7, old, &old);
            if (orig) *orig = (void *)(p + 2);
            return "热补丁(hotpatch)";
        }
    }
    /* 3. 已被 Locale Emulator 等工具热补丁过（EB F9 + 前方 E9）-> 链式接管 */
    if (p[0] == 0xEB && p[1] == 0xF9 && can_read_prev5(p) && p[-5] == 0xE9) {
        BYTE *prev = p + *(INT32 *)(p - 4);
        if (prev == (BYTE *)hook) return "已接管";
        DWORD old;
        if (VirtualProtect(p - 5, 5, PAGE_EXECUTE_READWRITE, &old)) {
            if (orig) *orig = (void *)prev;
            *(INT32 *)(p - 4) = (INT32)((BYTE *)hook - p);
            FlushInstructionCache(GetCurrentProcess(), p - 5, 5);
            VirtualProtect(p - 5, 5, old, &old);
            return "链式热补丁";
        }
    }
    /* 4. 已被其它工具写入 5 字节 E9 跳转 -> 链式接管 */
    if (p[0] == 0xE9) {
        BYTE *prev = p + 5 + *(INT32 *)(p + 1);
        if (prev == (BYTE *)hook) return "已接管";
        DWORD old;
        if (VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) {
            if (orig) *orig = (void *)prev;
            *(INT32 *)(p + 1) = (INT32)((BYTE *)hook - (p + 5));
            FlushInstructionCache(GetCurrentProcess(), p, 5);
            VirtualProtect(p, 5, old, &old);
            return "链式JMP";
        }
    }
    /* 5. 不需要回调用原函数的接口（全部转调 W 版）：直接 5 字节 JMP */
    if (!need_orig) {
        DWORD old;
        if (VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) {
            p[0] = 0xE9;
            *(INT32 *)(p + 1) = (INT32)((BYTE *)hook - (p + 5));
            FlushInstructionCache(GetCurrentProcess(), p, 5);
            VirtualProtect(p, 5, old, &old);
            return "直接JMP";
        }
    }
    return "未安装(仅IAT)";
#else
    /* 64 位：对转调 W 版（无需回调用原函数）的接口使用近距中继 5 字节 JMP */
    if (!need_orig) {
        BYTE *relay = alloc_relay_near(p, hook);
        if (relay) {
            DWORD old;
            if (VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) {
                p[0] = 0xE9;
                *(INT32 *)(p + 1) = (INT32)(relay - (p + 5));
                FlushInstructionCache(GetCurrentProcess(), p, 5);
                VirtualProtect(p, 5, old, &old);
                return "x64中继JMP";
            }
        }
    }
    return "未安装(仅IAT)";
#endif
}

/* 游戏用 GetProcAddress 动态取函数时，也给它我们的版本 */
static FARPROC WINAPI h_GetProcAddress(HMODULE m, LPCSTR name)
{
    if (name && HIWORD((ULONG_PTR)name)) {
        for (size_t i = 0; i < NHOOK; i++)
            if (!lstrcmpA(name, HOOKS[i].name)) {
                if (want_log(C_GPA)) logw("[GetProcAddress] 游戏动态取 %s -> 已接管", name);
                return (FARPROC)HOOKS[i].hook;
            }
    }
    return o_GetProcAddress(m, name);
}

/* 改一个模块的导入表：值等于 target 的项换成 repl。返回改了几处 */
static int patch_iat(HMODULE mod, void *target, void *repl)
{
    if (!mod || !target) return 0;
    BYTE *base = (BYTE *)mod;
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return 0;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + dos->e_lfanew);
    IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return 0;
    int n = 0;
    for (IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(base + dir.VirtualAddress); d->Name; d++) {
        for (IMAGE_THUNK_DATA *t = (IMAGE_THUNK_DATA *)(base + d->FirstThunk); t->u1.Function; t++) {
            if ((void *)t->u1.Function == target) {
                DWORD old;
                if (VirtualProtect(&t->u1.Function, sizeof(void *), PAGE_READWRITE, &old)) {
                    t->u1.Function = (ULONG_PTR)repl;
                    VirtualProtect(&t->u1.Function, sizeof(void *), old, &old);
                    n++;
                }
            }
        }
    }
    return n;
}

static int in_game_dir(const WCHAR *path)
{
    size_t k = (size_t)lstrlenW(g_dir);
    return gt_wcsnicmp(path, g_dir, k) == 0;
}

static void install_hooks(HMODULE self)
{
    /* 一次性保护：winmm 代理和 GT_Launcher 都可能装 gt_font，防止重复安装钩子 */
    static LONG s_done = 0;
    if (InterlockedExchange(&s_done, 1)) { logw("已安装过钩子，跳过"); return; }
    /* 要接管的模块：游戏 exe + 游戏目录里的其它 DLL（不含我们自己） */
    HMODULE mods[64]; int nm = 0;
    mods[nm++] = GetModuleHandleW(NULL);
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W me; me.dwSize = sizeof me;
        if (Module32FirstW(snap, &me)) do {
            if (me.hModule != self && me.hModule != mods[0] && in_game_dir(me.szExePath) && nm < 64)
                mods[nm++] = me.hModule;
        } while (Module32NextW(snap, &me));
        CloseHandle(snap);
    }
    for (size_t i = 0; i < NHOOK; i++) {
        HMODULE dll = GetModuleHandleA(HOOKS[i].dll);
        if (!dll) dll = LoadLibraryA(HOOKS[i].dll);
        void *real = dll ? (void *)GetProcAddress(dll, HOOKS[i].name) : NULL;
        if (HOOKS[i].orig) *HOOKS[i].orig = real;
        int total = 0;
        for (int k = 0; k < nm; k++) total += patch_iat(mods[k], real, HOOKS[i].hook);
        const char *imode = g_inline ? install_inline_hook(real, HOOKS[i].hook, HOOKS[i].orig, HOOKS[i].need_orig) : "已关闭";
        logw("接管 %-24s 导入表命中 %d 处 | 内联: %s", HOOKS[i].name, total, imode);
    }
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    o_GetProcAddress = (pGetProcAddress)(void *)GetProcAddress(k32, "GetProcAddress");
    int total = 0;
    for (int k = 0; k < nm; k++) total += patch_iat(mods[k], (void *)o_GetProcAddress, (void *)h_GetProcAddress);
    logw("接管 %-24s 导入表命中 %d 处", "GetProcAddress", total);
}

/* ---------------- 读配置与对照表 ---------------- */
static int CALLBACK enum_font_cb(const LOGFONTW *lf, const TEXTMETRICW *tm, DWORD type, LPARAM lParam)
{
    (void)lf; (void)tm; (void)type;
    *(int *)lParam = 1;
    return 0;   /* 找到即停 */
}

static int font_exists(HDC hdc, const WCHAR *name)
{
    if (!hdc || !name || !name[0]) return 0;
    LOGFONTW lf;
    gt_zero(&lf, sizeof lf);
    lf.lfCharSet = DEFAULT_CHARSET;
    lstrcpynW(lf.lfFaceName, name, LF_FACESIZE);
    int found = 0;
    EnumFontFamiliesExW(hdc, &lf, enum_font_cb, (LPARAM)&found, 0);
    return found;
}

/* 支持逗号分隔的字体候选列表（如 "SimHei,Noto Sans CJK SC"），在首次建字体时安全解析（不在 DllMain 锁内调 GetDC） */
static void ensure_face_resolved(void)
{
    if (InterlockedCompareExchange(&g_face_ready, 0, 0) == 2) return;
    EnterCriticalSection(&g_cs);
    if (g_face_ready != 2) {
        HDC hdc = GetDC(NULL);
        WCHAR first[LF_FACESIZE];
        first[0] = 0;
        const WCHAR *p = g_face_cfg;
        int matched = 0;
        while (*p) {
            while (*p == L' ' || *p == L'\t' || *p == L',') p++;
            if (!*p) break;
            const WCHAR *start = p;
            while (*p && *p != L',') p++;
            const WCHAR *end = p;
            while (end > start && (end[-1] == L' ' || end[-1] == L'\t')) end--;
            size_t len = (size_t)(end - start);
            if (len == 0) continue;
            if (len >= LF_FACESIZE) len = LF_FACESIZE - 1;
            WCHAR cand[LF_FACESIZE];
            for (size_t i = 0; i < len; i++) cand[i] = start[i];
            cand[len] = 0;
            if (!first[0]) lstrcpynW(first, cand, LF_FACESIZE);
            if (hdc && font_exists(hdc, cand)) {
                lstrcpynW(g_face, cand, LF_FACESIZE);
                matched = 1;
                break;
            }
        }
        if (hdc) ReleaseDC(NULL, hdc);
        if (!matched && first[0]) lstrcpynW(g_face, first, LF_FACESIZE);
        InterlockedExchange(&g_face_ready, 2);
        LeaveCriticalSection(&g_cs);
        char uf[128], ucfg[256];
        w2u8(g_face, -1, uf, sizeof uf);
        w2u8(g_face_cfg, -1, ucfg, sizeof ucfg);
        logw("[字体解析] 候选=\"%s\" -> 实际选用=\"%s\" (%s)", ucfg, uf, matched ? "本机/自带已就绪" : "默认首项");
        return;
    }
    LeaveCriticalSection(&g_cs);
}

static void load_config(void)
{
    WCHAR ini[MAX_PATH], v[MAX_PATH];
    lstrcpyW(ini, g_dir); lstrcatW(ini, L"gt_font.ini");
    GetPrivateProfileStringW(L"font", L"Face", L"SimHei,Noto Sans CJK SC", g_face_cfg, 256, ini);
    g_replace = GetPrivateProfileIntW(L"font", L"Replace", 1, ini);
    g_charset = GetPrivateProfileIntW(L"font", L"Charset", DEFAULT_CHARSET, ini);
    g_hscale = GetPrivateProfileIntW(L"font", L"HeightScale", 100, ini);
    g_wscale = GetPrivateProfileIntW(L"font", L"WidthScale", 100, ini);
    g_weight_add = GetPrivateProfileIntW(L"font", L"WeightAdd", 0, ini);
    g_quality = (int)GetPrivateProfileIntW(L"font", L"Quality", (UINT)-1, ini);
    if (g_hscale < 20) g_hscale = 20;
    if (g_hscale > 400) g_hscale = 400;
    if (g_wscale < 0) g_wscale = 0;
    if (g_wscale > 400) g_wscale = 400;
    g_inline = GetPrivateProfileIntW(L"font", L"InlineHook", 1, ini);
    g_log = GetPrivateProfileIntW(L"font", L"Log", 1, ini);
    g_logmax = GetPrivateProfileIntW(L"font", L"LogMax", 400, ini);
    /* 可选：游戏目录里自带的字体文件，只对本进程加载 */
    GetPrivateProfileStringW(L"font", L"FontFile", L"", v, MAX_PATH, ini);
    if (v[0]) {
        WCHAR p[MAX_PATH];
        lstrcpyW(p, g_dir); lstrcatW(p, v);
        AddFontResourceExW(p, FR_PRIVATE, 0);
    }
}

static void load_map(void)
{
    WCHAR p[MAX_PATH];
    lstrcpyW(p, g_dir); lstrcatW(p, L"gt_fontmap.bin");
    HANDLE f = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) { logw("没有 gt_fontmap.bin（只做诊断，不还原借位字）"); return; }
    BYTE hdr[12]; DWORD got = 0;
    if (ReadFile(f, hdr, 12, &got, NULL) && got == 12 && gt_memeq(hdr, "GTFM", 4)) {
        DWORD cnt = *(DWORD *)(hdr + 8);
        for (DWORD i = 0; i < cnt; i++) {
            BYTE e[8];
            if (!ReadFile(f, e, 8, &got, NULL) || got != 8) break;
            WORD code = *(WORD *)e;
            DWORD cp = *(DWORD *)(e + 4);
            if (cp && cp <= 0xFFFF) { g_map[code] = (WCHAR)cp; g_mapcount++; }
        }
    }
    CloseHandle(f);
    logw("对照表 gt_fontmap.bin：%d 个借位字", g_mapcount);
}

static void open_log(void)
{
    WCHAR p[MAX_PATH];
    lstrcpyW(p, g_dir); lstrcatW(p, L"gt_font.log");
    g_logf = CreateFileW(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (g_logf != INVALID_HANDLE_VALUE) {
        DWORD w = 0;
        WriteFile(g_logf, "\xEF\xBB\xBF", 3, &w, NULL);   /* UTF-8 BOM，记事本能直接看 */
    }
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID res)
{
    (void)res;
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        InitializeCriticalSection(&g_cs);
        GetModuleFileNameW(inst, g_dir, MAX_PATH);
        WCHAR *slash = gt_wcsrchr(g_dir, L'\\');
        if (slash) slash[1] = 0;
        load_config();
        if (g_log) open_log();
        WCHAR exe[MAX_PATH]; GetModuleFileNameW(NULL, exe, MAX_PATH);
        char ue[MAX_PATH * 3]; w2u8(exe, -1, ue, sizeof ue);
        char uf[256]; w2u8(g_face_cfg, -1, uf, sizeof uf);
        logw("GameTranslator 字体加载器 v2（%d 位）  游戏: %s", (int)(sizeof(void *) * 8), ue);
        logw("字体候选: \"%s\"  替换字体: %s  Quality: %d", uf, g_replace ? "是" : "否", g_quality);
        load_map();
        install_hooks(inst);
        logw("---- 以下是游戏运行时的调用记录（每种接口只记前 30 次）----");
    } else if (reason == DLL_PROCESS_DETACH) {
        logw("---- 调用次数汇总 ----");
        for (int c = 0; c < C__N; c++) logw("%-24s %ld", C_NAMES[c], (long)g_count[c]);
        if (g_logf != INVALID_HANDLE_VALUE) { CloseHandle(g_logf); g_logf = INVALID_HANDLE_VALUE; }
    }
    return TRUE;
}
