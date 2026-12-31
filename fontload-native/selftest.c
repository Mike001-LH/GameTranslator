/* 自测程序：模拟一个"只认 Shift-JIS"的游戏，验证 gt_font.dll 的接管与借位还原。
 * 流程：LoadLibrary 加载加载器(等同注入) -> 建日文字体 -> 用借位码/日文码画字、量字
 * -> 检查 gt_font.log 能看到被还原成中文的记录。 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>

int main(void)
{
    if (!LoadLibraryA("gt_font.dll")) { printf("加载 gt_font.dll 失败\n"); return 2; }

    HDC hdc = CreateCompatibleDC(NULL);
    HBITMAP bmp = CreateCompatibleBitmap(GetDC(NULL), 256, 64);
    SelectObject(hdc, bmp);

    /* 游戏风格：建一个 Shift-JIS 的日文字体（"ＭＳ ゴシック" 的 cp932 字节） */
    char face[] = { (char)0x82, (char)0x6c, (char)0x82, (char)0x72, ' ',
                    (char)0x83, (char)0x53, (char)0x83, (char)0x56, (char)0x83, (char)0x62, (char)0x83, (char)0x4e, 0 };
    HFONT f = CreateFontA(24, 0, 0, 0, FW_NORMAL, 0, 0, 0, SHIFTJIS_CHARSET,
                          OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, 0, face);
    SelectObject(hdc, f);

    /* 一串字节：日文汉字(cp932) + 两个借位码(0xF040、0xF041) */
    unsigned char s[] = { 0x93, 0xfa, 0x96, 0x7b,       /* 日本 */
                          0xF0, 0x40, 0xF0, 0x41, 0 };   /* 借位 -> 应还原成对照表里的字 */
    SIZE sz;
    GetTextExtentPoint32A(hdc, (char*)s, 8, &sz);
    TextOutA(hdc, 0, 0, (char*)s, 8);
    ExtTextOutA(hdc, 0, 30, 0, NULL, (char*)s, 8, NULL);

    /* 逐字取字形轮廓（借位码） */
    GLYPHMETRICS gm; MAT2 m = {{0,1},{0,0},{0,0},{0,1}};
    GetGlyphOutlineA(hdc, 0xF040, GGO_METRICS, &gm, 0, NULL, &m);

    printf("自测跑完，宽=%ld\n", (long)sz.cx);
    return 0;
}
