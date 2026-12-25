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
  // The game submits each four-row bubble as an independent caption.
  CHECK(wcsstr(spoken(163217714u, '4'), L"物崎半治"));
  CHECK(!wcscmp(spoken(645995315u, '!'), L"四龙级！"));
  CHECK(wcsstr(spoken(537056935u, '.'), L"工厂领班"));
  CHECK(wcsstr(spoken(1667660353u, '.'), L"合理的解释"));
  CHECK(wcsstr(spoken(3400921098u, 'd'), L"艾萨克·达夫纳"));
  CHECK(wcsstr(spoken(1861420856u, '.'), L"水落石出"));
  CHECK(!wcscmp(find(1071839543u), L"失踪的朋友"));
  CHECK(wcsstr(spoken(1071839543u, '.'), L"怎么失踪"));
  CHECK(bookLabel(1008, 0, 1680873630u));
  CHECK(bookLabel(1008, 0, 2160836613u));
  CHECK(bookLabel(900, 0, 1445619740u));
  CHECK(!bookLabel(1008, -125, 2734312619u));
  CHECK(!bookLabel(980, 0, 2160836613u));
  CHECK(fabsf(captionSize(103) - 72.1f) < .01f);
  CHECK(occurrences(find(1624825953u), L'\n') == 4);
  CHECK(occurrences(find(810658116u), L'\n') == 6);
  install();
  // The typewriter puzzle needs the original spelling on both halves
  // of the board. The same person is translated in the notebook.
  {
    const char text[] = "isaacdavner";
    UV uv[4 * (sizeof text - 1)] = {0};
    for (int i = 0; i < sizeof text - 1; i++) {
      int j = 0;
      while (j < COUNT(glyphs) && (glyphs[j][0] != 676 ||
                                    glyphs[j][3] != text[i]))
        j++;
      CHECK(j < COUNT(glyphs));
      uv[4*i] = (UV){glyphs[j][1]/512.f, glyphs[j][2]/676.f};
    }
    Caption word = identify(676, NULL, uv, sizeof text - 1, sizeof text - 1, 0);
    CHECK(word.key == 3429828742u && !word.zh);
    CHECK(!wcscmp(find(word.key), L"艾萨克·达夫纳"));
    CHECK(!wcscmp(spoken(word.key, '.'), L"艾萨克·达夫纳。"));
  }
  CHECK(textDensity(1024, 768) == 1);
  CHECK(textDensity(1280, 720) == 1);
  CHECK(textDensity(1920, 1080) == 2);
  CHECK(textDensity(2560, 1440) == 2);
  CHECK(textDensity(3840, 2160) == 3);
  density = 3;
  CHECK(maskDensity(288, 90) == 3);
  CHECK(maskDensity(1800, 420) == 1);
  density = 1;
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
    unsigned bubbles[] = {163217714u, 645995315u, 537056935u, 1667660353u,
                          3400921098u, 1861420856u, 1227478061u, 248063261u,
                          1679745862u, 3514507318u, 310586065u, 1575877799u};
    for (int i = 0; i < COUNT(bubbles); ++i) {
      id = bubbles[i];
      const wchar_t *z = find(id);
      CHECK(z);
      int n = wcslen(z), adv[1025] = {0}, fit;
      SIZE sz;
      CHECK(GetTextExtentExPointW(dc, z, n, INT_MAX, &fit, adv + 1, &sz));
      LineBox b[96];
      int m = captionLines(z, n, adv, 48, b);
      CHECK(m >= 1 && m <= 4 && b[m - 1].to == n);
      if (id == 1679745862u || id == 1667660353u)
        CHECK(m == 1);
      for (int j = 0; j < m; j++) {
        CHECK(b[j].width * captionSize(103) / 48 <= 800);
        CHECK(!disallowStart(z[b[j].from]));
      }
    }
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
