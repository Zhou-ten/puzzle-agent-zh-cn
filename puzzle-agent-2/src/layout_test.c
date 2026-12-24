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
  CHECK(!wcscmp(find(2090551351u), L"取消"));
  CHECK(!wcscmp(spoken(2090551351u, '.'), L"没有。"));
  CHECK(occurrences(find(1624825953u), L'\n') == 4);
  CHECK(occurrences(find(810658116u), L'\n') == 6);
  install();
  CHECK(!wcscmp(find(256358465u),L"达里尔"));
  CHECK(!wcscmp(find(4164854303u),L"达雷尔"));
  CHECK(wcsstr(find(1624825953u),L"达雷尔"));
  CHECK(!wcsstr(find(1624825953u),L"达里尔"));
  CHECK(wcsstr(find(1953496950u),L"达里尔"));
  CHECK(wcsstr(find(3836000996u),L"从内到外"));
  // Score Board and Heavyweight both use 512x1004. Match them by glyph UVs.
  CHECK(glyphAt((UV){228/512.f,154/1004.f},1005)=='A');
  CHECK(glyphAt((UV){296/512.f,154/1004.f},1004)=='A');
  CHECK(glyphAt((UV){228/512.f,154/1004.f},1004)!='A');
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
