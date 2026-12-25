// Pencil Pete captions have the complete text in the two vertex streams.
// x, y and z are on page 2 and may be drawn separately from the other letters.
// Restore reading order before looking up a line. Zeroed quads reserve spaces.
typedef struct {
  float x, y;
  int index;
  unsigned char c;
} Letter;
static int glyphAt(UV uv, int height) {
  if (!(uv.u >= 0 && uv.u <= 1 && uv.v >= 0 && uv.v <= 1))
    return 0;
  unsigned x = (unsigned)(uv.u * 512 + .5f),
           y = (unsigned)(uv.v * (height == 1005 ? 1004 : height) + .5f);
  return x < 512 && y < 1024 ? byUV[known[height]][y][x] : 0;
}
static unsigned hashGlyph(unsigned hash, int c) {
  if (c >= 'A' && c <= 'Z')
    c += 32;
  return ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) ? hash * 33 + c
                                                            : hash;
}
static const wchar_t *spoken(unsigned key, int last) {
  // A dialogue response and a menu item can share a lookup key.
  switch (key) {
  case 2090551351u: return L"没有。";
  case 193512211u: return L"嗯。";
  case 2090866681u: return L"什么？";
  case 3643411204u: return L"特瑟斯。";
  case 193512214u: return L"是啊。";
  case 5863650u: return L"不。";
  case 261238937u: return last=='?' ? L"喂？" : L"你好。";
  case 260308034u: return L"格洛丽？";
  case 265770420u: return L"尼尔森？";
  case 421908974u: return last=='!' ? L"真的？！" : L"真的？";
  case 124507022u: return L"再见。";
  case 2090579609u: return L"噢，不……";
  case 708590086u: return L"宇航员？";
  case 2264678187u: return last=='.' ? L"那还用说。" : L"当然！";
  case 1071839543u: return last=='.' ? L"他朋友怎么失踪的。" : find(key);
  case 1908636473u: return last=='.' ? L"宇航员……" : find(key);
  case 193487696u: return L"可是……";
  case 2090863769u: return L"这个嘛……";
  case 262915622u: return L"艾萨克？";
  case 3429828742u: return L"艾萨克·达夫纳。";
  case 1499935414u: return L"隐秘之民？";
  }
  return find(key);
}
typedef struct {
  unsigned key;
  int total, visible, last;
  const wchar_t *zh;
} Caption;
static Caption identify(int height, Pos *p, UV *uv, int count, int drawn,
                        int start) {
  Caption a = {5381u, 0, 0, 0, NULL};
  // The second page is grouped at the end, not interleaved in the VB.
  if (height == 936) {
    Letter sorted[2048];
    for (int i = 0; i < count; i++) {
      Pos *q = p + 4 * i;
      if (!(fabsf(q[0].y - q[1].y) > .5f))
        break;
      Letter c = {q->x, q->y, i, (unsigned char)glyphAt(uv[4 * i], height)};
      int k = i;
      while (k > 0 && (sorted[k - 1].y < c.y ||
                       (sorted[k - 1].y == c.y && sorted[k - 1].x > c.x))) {
        sorted[k] = sorted[k - 1];
        k--;
      }
      sorted[k] = c;
      a.total++;
    }
    for (int i = 0; i < a.total; i++) {
      Letter c = sorted[i];
      a.key = hashGlyph(a.key, c.c);
      if (c.c)
        a.last = c.c;
      if (c.index >= start && c.index < start + drawn)
        a.visible = i + 1;
    }
    // Once the main page is complete, include a trailing run of x/y/z.
    if (!start && drawn < a.total) {
      int i = drawn;
      for (; i < a.total; i++) {
        int c = glyphAt(uv[4 * i], height);
        if (c != 'x' && c != 'y' && c != 'z')
          break;
      }
      if (i == a.total)
        a.visible = a.total;
    }
    if (a.total > 0 && a.key != 5381u)
      a.zh = spoken(a.key, a.last);
  } else {
    a.total = a.visible = drawn;
    // The evaluation sheet submits a prefix of a complete, single-page line.
    // Skip unused slots reserved for spaces. Looking up just the drawn letters
    // can match an unrelated label, e.g. "More" in "More Bugs in Boxes".
    if (height == 980 && !start) {
      while (a.total < count) {
        Pos *q = p + 4 * a.total;
        if (!(fabsf(q[0].y - q[1].y) > .5f))
          break;
        a.total++;
      }
    }
    for (int i = 0; i < a.total; i++)
      a.key = hashGlyph(a.key, glyphAt(uv[4 * i], height));
    if (a.key != 5381u)
      a.zh = find(a.key);
    // Missing Persons extracts letters from the draggable typewritten
    // names. The notebook and speech bubbles use the same name keys.
    if (height == 676 && (a.key == 3429828742u || a.key == 262915622u ||
                          a.key == 4164854303u))
      a.zh = NULL;
    if (height == 1008 && a.key == 2090866681u)
      a.zh = L"查看题目";
  }
  return a;
}

// Layout the *complete* translated line once in the original coordinate space.
// The reveal step changes the ink only, never the baseline or the line breaks.
typedef struct {
  int from, to, indent, width, paragraph;
} LineBox;
static int isNumber(wchar_t c) { return c >= L'①' && c <= L'⑥'; }
static int disallowStart(wchar_t c) {
  return c && wcschr(L"，。、？！：；）】》”’…", c) != NULL;
}
static int softBreak(wchar_t c) {
  return c && wcschr(L"，。？！：；、", c) != NULL;
}
// A number, decimal fraction or English word should stay readable on one line.
static int latin(wchar_t c) {
  return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z');
}
static int numeral(wchar_t c) { return c >= L'0' && c <= L'9'; }
static int wordBoundaryBlocked(const wchar_t *s, int n, int i) {
  wchar_t a = s[i - 1], b = s[i];
  if (latin(a) && latin(b))
    return 1;
  if (numeral(a) && numeral(b))
    return 1;
  if (numeral(a) && b == L'.' && i + 1 < n && numeral(s[i + 1]))
    return 1;
  if (numeral(b) && a == L'.' && i >= 2 && numeral(s[i - 2]))
    return 1;
  return 0;
}
static int wrapText(const wchar_t *z, int n, const int *adv, int width, int pad,
                    LineBox *rows) {
  int at = 0, k = 0, numbered = 0;
  while (at < n) {
    if (k >= 96)
      return 0;
    int bullet = isNumber(z[at]);
    if (bullet)
      numbered = 1;
    int indent = numbered && !bullet ? pad : 0;
    int end = at + 1, soft = 0;
    while (end < n && !isNumber(z[end]) && z[end] != L'\n' &&
           adv[end + 1] - adv[at] + indent <= width) {
      if (softBreak(z[end - 1]) && adv[end] - adv[at] >= width * .60f)
        soft = end;
      end++;
    }
    if (end < n && !isNumber(z[end]) && z[end] != L'\n') {
      if (soft && end - soft < 5 && end - at >= 7)
        end = soft;
      int limit = end;
      while (end > at &&
             (disallowStart(z[end]) || wcschr(L"（【《“‘", z[end - 1]) ||
              wordBoundaryBlocked(z, n, end)))
        end--;
      if (end == at)
        end = limit;
      // Never leave just the marker on a row. Let the caller retry smaller.
      if (bullet && end == at + 1 && end < n && !isNumber(z[end]) &&
          z[end] != L'\n')
        return 0;
    }
    rows[k++] = (LineBox){at, end, indent, adv[end] - adv[at], bullet};
    at = end;
    if (at < n && z[at] == L'\n')
      at++;
  }
  return k;
}
// One page occupies the same bubble even when the English continuation
// is a single word. Use the full panel and the game's fixed line metric.
static float captionSize(float line) { return .70f * line; }
static int captionLines(const wchar_t *z, int n, const int *adv, int em,
                        LineBox *rows) {
  // At 103 units per English row, eleven fullwidth characters fit the
  // 800-unit panel. Prefer balanced lines and natural phrase boundaries.
  int best[1025], next[1025];
  int width = 11 * em;
  best[n] = 0;
  for (int i = n - 1; i >= 0; --i) {
    best[i] = INT_MAX;
    for (int j = i + 1; j <= n; ++j) {
      int w = adv[j] - adv[i];
      if (w > width || z[j - 1] == L'\n')
        break;
      int stop = j == n || z[j] == L'\n';
      if (!stop && (disallowStart(z[j]) || wcschr(L"（【《“‘", z[j - 1]) ||
                    wordBoundaryBlocked(z, n, j)))
        continue;
      int k = j + (j < n && z[j] == L'\n');
      if (best[k] == INT_MAX)
        continue;
      int cost = best[k] + (width - w) * (width - w) / (em * em);
      if (!stop && !softBreak(z[j - 1]))
        cost += 9;
      if (cost < best[i]) {
        best[i] = cost;
        next[i] = j;
      }
    }
  }
  if (best[0] == INT_MAX)
    return wrapText(z, n, adv, width, em, rows);
  int count = 0;
  for (int i = 0; i < n;) {
    if (count == 96)
      return 0;
    int j = next[i];
    rows[count++] = (LineBox){i, j, 0, adv[j] - adv[i], 0};
    i = j + (j < n && z[j] == L'\n');
  }
  return count;
}
static int inkMask(Dev *d, Label *l, DWORD *bits, int W, int H);
// Topic IDs from the dialogue choices. The evaluation sheet and the
// notebook share a font and an origin, so geometry alone cannot tell them
// apart.
static int notebookTopic(unsigned key) {
  switch (key) {
  case 4054092615u: // 探员
  case 708590086u: // 宇航员
  case 1908636473u: // 宇航员
  case 1412369627u: // 博·墨菲
  case 791668785u: // 生意
  case 146801971u: // 链锯
  case 1834598976u: // 阴谋
  case 4164854303u: // 达雷尔
  case 4207673115u: // 爱德华
  case 2723971679u: // 橡皮擦工厂
  case 4255833066u: // 传单
  case 124507022u: // 再见
  case 193493134u: // 口香糖
  case 3243150777u: // 拿枪威胁
  case 3875904923u: // 赫尔墨斯二号
  case 1499935414u: // 隐秘之民
  case 1421912024u: // 什锦焗菜
  case 3882641772u: // 我来帮你
  case 3429828742u: // 艾萨克·达夫纳
  case 1479417420u: // 吉姆·英格拉姆
  case 266333104u: // 会所
  case 1071839543u: // 失踪的朋友
  case 543162185u: // 失踪人口
  case 2090583543u: // 奥拉夫
  case 1649610345u: // 研究员
  case 1819945922u: // 斯科金斯镇
  case 396808454u: // 兄弟会
  case 3572275384u: // 擅闯办公室
  case 1754435370u: // 空房
  case 50882839u: // 蔬菜犯罪处
  case 2086787669u: // 访客
    return 1;
  default:
    return 0;
  }
}
static int card(Dev *d, Label *l, const wchar_t *zh, int step, int height,
                float left, float top, float w, float h, float line, float z,
                int notebook) {
  int n = (int)wcslen(zh);
  if (n < 1 || n > 1023)
    return 0;
  // Chinese fonts are supplied by Windows. Prefer brush strokes for pencil
  // text, while preserving the heavier original menu typography elsewhere.
  HDC dc = CreateCompatibleDC(NULL);
  if (!dc)
    return 0;
  int em = n > 120 ? 36 : 48;
  int handwritten = height == 980 || height == 936;
  HFONT font = CreateFontW(-em, 0, 0, 0, handwritten ? FW_NORMAL : FW_BOLD, 0,
                           0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
                           handwritten ? L"KaiTi" : L"Microsoft YaHei");
  if (!font) {
    DeleteDC(dc);
    return 0;
  }
  SelectObject(dc, font);
  wchar_t face[64] = {0};
  GetTextFaceW(dc, 64, face);
  if (handwritten && lstrcmpiW(face, L"KaiTi") && lstrcmpW(face, L"楷体")) {
    HFONT fallback =
        CreateFontW(-em, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                    ANTIALIASED_QUALITY, 0, L"Microsoft YaHei");
    if (fallback) {
      SelectObject(dc, fallback);
      DeleteObject(font);
      font = fallback;
    }
  }
  int adv[1025] = {0}, fit = 0;
  SIZE full;
  if (!GetTextExtentExPointW(dc, zh, n, INT_MAX, &fit, adv + 1, &full) ||
      fit != n) {
    DeleteDC(dc);
    DeleteObject(font);
    return 0;
  }
  int rules = 0;
  for (int i = 0; i < n; i++)
    rules += isNumber(zh[i]);
  int paper = height == 980 && fabsf(left) < 1 && (h > line * 1.5f || rules);
  int alignLeft = paper || rules > 1 || notebook;
  float width = fmaxf(w, line * (n <= 3 ? 1.62f : 2.38f));
  // The longest translated choice spans seven full-width characters.
  // Size every row against the same column, never the English word width.
  if (notebook)
    width = 4.5f * line;
  int dialogue = height == 936;
  float size = dialogue ? captionSize(line) : line * (paper && !rules ? .60f : .62f);
  float allowed = h * (paper ? 1.0f : 1.05f);
  LineBox rows[96];
  int count = 0, W = 0, H = 0, gap = 0, pitch = 0;
  for (int j = 0; j < 60; j++) {
    int span = min(2000, (int)(width * em / size));
    count = dialogue ? captionLines(zh, n, adv, em, rows)
                     : wrapText(zh, n, adv, span, em, rows);
    if (!count) {
      if (dialogue)
        break;
      size *= .94f;
      continue;
    }
    W = 0;
    for (int k = 0; k < count; k++)
      W = max(W, rows[k].width + rows[k].indent);
    pitch = (int)(em * (alignLeft ? (rules ? 1.39f : 1.29f) : 1.20f));
    gap = rules > 1 ? em / 4 : 0;
    H = pitch * count + gap * max(0, rules - 1);
    if (dialogue || (H * size / em <= allowed && W * size / em <= width + .1f))
      break;
    size *= .96f;
  }
  if (!count || !W || W > 2032 || H > 2032 || (!dialogue && H * size / em > allowed + 1)) {
    DeleteDC(dc);
    DeleteObject(font);
    return 0;
  }
  float scale = size / em;
  // Use the printed lines on the assignment sheet when there's room.
  if (paper && count > 1) {
    int extra = (int)((h / scale - H) / count);
    int add =
        max(0, min(extra,
                   (int)(line * (rules ? 1.f : .825f) / scale + .5f) - pitch));
    if (H + add * count <= 2032) {
      pitch += add;
      H += add * count;
    }
  }
  W += 12;
  H += 12;
  int detail = maskDensity(W, H);
  BITMAPINFO bi = {0};
  bi.bmiHeader =
      (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER), W * detail, -H * detail, 1, 32, BI_RGB};
  DWORD *bits = NULL;
  HBITMAP bm =
      CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
  int ok = 0;
  if (bits) {
    SelectObject(dc, bm);
    scaleInk(dc, detail);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, 0xffffff);
    memset(bits, 0, W * H * 4 * detail * detail);
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);
    int y = 6 + (pitch - tm.tmHeight) / 2;
    for (int k = 0; k < count; k++) {
      LineBox b = rows[k];
      if (b.paragraph && k)
        y += gap;
      int x = alignLeft ? 6 + b.indent : (W - b.width) / 2;
      int show = min(b.to, step) - b.from;
      if (show > 0 && b.paragraph) {
        // Keep the original decimal list markers in the rules panel.
        wchar_t number[2] = {L'1' + zh[b.from] - L'①', L'.'};
        TextOutW(dc, x, y, number, 2);
        x += adv[b.from + 1] - adv[b.from];
        b.from++;
        show--;
      }
      if (show > 0)
        TextOutW(dc, x, y, zh + b.from, show);
      y += pitch;
    }
    GdiFlush();
    ok = inkMask(d, l, bits, W * detail, H * detail);
  }
  DeleteDC(dc);
  DeleteObject(font);
  DeleteObject(bm);
  if (!ok)
    return 0;
  if (l->vb && l->uv)
    return 1;
  float dx = scale * W * .5f, dy = scale * H * .5f;
  float cx = alignLeft ? left + dx - 6 * scale : left + w * .5f;
  float cy = paper ? top - dy + (rules ? 6 : 9) * scale : top - h * .5f;
  // Paged captions keep the first page's top edge on subsequent pages.
  // The game places the bubble's center at local y=0 on every page.
  if (dialogue && top > 0 && fabsf(cx) < 1)
    cy = 0;
  // Place square Chinese characters above the notebook ruling, leaving
  // the space used by English descenders below the line.
  if (notebook)
    cy += .12f * line;
  Pos rect[] = {{cx - dx, cy + dy, z},
                {cx - dx, cy - dy, z},
                {cx + dx, cy - dy, z},
                {cx + dx, cy + dy, z}};
  UV uv[] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};
  l->vb = buffer(d, rect, sizeof rect);
  l->uv = buffer(d, uv, sizeof uv);
  if (!l->vb || !l->uv) {
    clear(l);
    return 0;
  }
  return 1;
}
