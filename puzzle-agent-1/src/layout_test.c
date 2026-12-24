// Standalone layout and dialogue checks. No game files or device required.
#include "release.c"
#include <stdio.h>
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr,                                                          \
              "layout check failed at line %d, text ID %u, width %d: %s\n",    \
              __LINE__, id, cols, #x);                                         \
      return 1;                                                                \
    }                                                                          \
  } while (0)
static int occurrences(const wchar_t *text, wchar_t c) {
  int n = 0;
  if (text)
    while (*text)
      n += *text++ == c;
  return n;
}
int main(void) {
  unsigned id = 0;
  int cols = 0;
  CHECK(!wcscmp(find(193512211u), L"确定"));
  CHECK(!wcscmp(spoken(193512211u, '.'), L"嗯。"));
  CHECK(!wcscmp(find(2090551351u), L"取消"));
  spoken(2099924023u, '?');
  CHECK(!wcscmp(spoken(2090551351u, '.'), L"不能。"));
  spoken(2148782472u, '.');
  for (int repeat = 0; repeat < 10; repeat++)
    CHECK(!wcscmp(spoken(2090551351u, '.'), L"不是。"));
  CHECK(!wcscmp(spoken(2090551351u, '!'), L"没有！"));
  CHECK(!wcscmp(spoken(717345118u, '?'), L"巴格警长？"));
  CHECK(!wcscmp(spoken(717345118u, '.'), L"巴格警长。"));
  CHECK(!wcscmp(spoken(262915622u, '!'), L"艾萨克？！"));
  CHECK(!wcscmp(spoken(2445138409u, '?'), L"斯克拉夫曼先生？"));
  CHECK(!wcscmp(spoken(254306560u, '?'), L"比约恩？"));
  CHECK(!wcscmp(spoken(254306560u, '.'), L"比约恩。"));
  CHECK(!wcscmp(find(2090362677u), L"伊吉"));
  CHECK(occurrences(find(2215703098u), L'\n') == 3);
  CHECK(occurrences(find(3850632017u), L'\n') == 3);
  CHECK(occurrences(find(236315222u), L'④') == 1);
  CHECK(occurrences(find(991281158u), L'含') == 2);
  CHECK(occurrences(find(2866657072u), L'含') == 2);
  // One word, a longer known title and an unknown title share this prefix.
  // The number of live quads must decide which one is used, even if unused
  // texture coordinates are present after the last letter.
  install();
  const char title[] = "MoreBugsinBoxesQ";
  Pos pos[4 * sizeof title] = {0};
  UV uv[4 * sizeof title] = {0};
  int total = (int)sizeof title - 2;
  for (int i = 0; i <= total; i++) {
    for (int j = 0; j < COUNT(glyphs); j++) {
      const unsigned short *g = glyphs[j];
      if (g[0] == 980 && g[3] == title[i])
        uv[4 * i] = (UV){g[1] / 512.f, g[2] / 980.f};
    }
    CHECK(glyphAt(uv[4 * i], 980) == title[i]);
    if (i < total)
      pos[4 * i + 1].y = -69;
  }
  id = 4162484289u;
  for (int drawn = 1; drawn <= total; drawn++) {
    Caption a = identify(980, pos, uv, total + 2, drawn, 0);
    CHECK(a.key == id && a.total == total && a.visible == drawn);
    CHECK(a.zh && !wcscmp(a.zh, L"再框虫子"));
  }
  pos[4 * total + 1].y = -69;
  CHECK(!identify(980, pos, uv, total + 2, 4, 0).zh);
  pos[4 * 4 + 1].y = 0;
  Caption label = identify(980, pos, uv, total + 2, 4, 0);
  CHECK(label.total == 4 && label.zh && !wcscmp(label.zh, L"更多"));
  HDC dc = CreateCompatibleDC(NULL);
  CHECK(dc);
  const wchar_t *faces[] = {L"KaiTi", L"Microsoft YaHei"};
  int trials = 0;
  for (int f = 0; f < COUNT(faces); f++) {
    HFONT font =
        CreateFontW(-48, 0, 0, 0, f ? FW_BOLD : FW_NORMAL, 0, 0, 0,
                    DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, faces[f]);
    CHECK(font);
    HGDIOBJ old = SelectObject(dc, font);
    for (int i = 0; i < COUNT(dict); i++) {
      id = dict[i].hash;
      const wchar_t *z = dict[i].zh;
      int n = wcslen(z), adv[1025] = {0}, fit = 0;
      SIZE size;
      CHECK(n > 0 && n <= 1023);
      CHECK(GetTextExtentExPointW(dc, z, n, INT_MAX, &fit, adv + 1, &size) &&
            fit == n);
      for (cols = 10; cols <= 23; cols++) {
        LineBox lines[96];
        int width = cols * 48, at = 0;
        int m = wrapText(z, n, adv, width, 48, lines);
        CHECK(m > 0 && m <= 96);
        for (int j = 0; j < m; j++) {
          LineBox b = lines[j];
          CHECK(b.from == at && b.to > b.from && b.to <= n);
          CHECK(b.width + b.indent <= width);
          CHECK(b.paragraph == isNumber(z[b.from]));
          CHECK(!b.paragraph || (b.indent == 0 && b.to > b.from + 1));
          for (int t = b.from; t < b.to; t++) {
            CHECK(z[t] != L'\n');
            CHECK(t == b.from || !isNumber(z[t]));
          }
          at = b.to;
          if (at < n)
            CHECK(!wordBoundaryBlocked(z, n, at));
          if (at < n && z[at] == L'\n')
            at++;
        }
        CHECK(at == n);
        trials++;
      }
    }
    SelectObject(dc, old);
    DeleteObject(font);
  }
  DeleteDC(dc);
  printf("%u entries, %d layouts, dialogue cues and rule groups passed\n",
         (unsigned)COUNT(dict), trials);
  return 0;
}
