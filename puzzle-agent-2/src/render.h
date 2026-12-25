#include "dict.h"
#include "glyphs.h"
#include <commctrl.h>
#include <math.h>
#define COUNT(x) (sizeof(x) / sizeof(*x))
typedef IDirect3DVertexBuffer9 VB;
typedef IDirect3DTexture9 Tex;
typedef struct {
  float x, y, z;
} Pos;
typedef struct {
  float u, v;
} UV;
typedef struct {
  unsigned hash, age;
  unsigned bytes;
  int step, detail;
  Tex *tex;
  VB *vb, *uv;
} Label;
static Label cache[96];
// Budget the managed texture copies, including partially revealed lines.
// The 32-bit game also needs address space when loading the next scene.
#define MASK_BUDGET (8u * 1024 * 1024)
static int compactMask;
static unsigned tick;
static int enabled = 1, held;
static HWND window;
static unsigned char byUV[12][1024][512];
static int known[1025];
static const wchar_t *find(unsigned key) {
  int a = 0, b = COUNT(dict);
  while (a < b) {
    int m = (a + b) / 2;
    if (dict[m].hash < key)
      a = m + 1;
    else
      b = m;
  }
  return a < COUNT(dict) && dict[a].hash == key ? dict[a].zh : NULL;
}
static void clear(Label *l) {
  if (l->tex)
    l->tex->lpVtbl->Release(l->tex);
  if (l->vb)
    l->vb->lpVtbl->Release(l->vb);
  if (l->uv)
    l->uv->lpVtbl->Release(l->uv);
  memset(l, 0, sizeof(*l));
}
static VB *buffer(Dev *d, const void *data, int bytes) {
  VB *v = NULL;
  void *p;
  if (FAILED(orig.CreateVertexBuffer(d, bytes, D3DUSAGE_WRITEONLY, 0,
                                     D3DPOOL_MANAGED, &v, NULL)))
    return NULL;
  if (FAILED(v->lpVtbl->Lock(v, 0, bytes, &p, 0))) {
    v->lpVtbl->Release(v);
    return NULL;
  }
  memcpy(p, data, bytes);
  v->lpVtbl->Unlock(v);
  return v;
}
// Keep the original line boxes in game units. Increase only the sampling
// density of the glyphs, so a resolution change cannot reflow the caption.
static int density = 1;
static int textDensity(UINT width, UINT height) {
  UINT lines = min(height, width * 9 / 16);
  return lines >= 1800 ? 3 : lines >= 1000 ? 2 : 1;
}
static void readResolution(Dev *d) {
  IDirect3DSurface9 *back = NULL;
  D3DSURFACE_DESC desc;
  if (SUCCEEDED(orig.GetBackBuffer(d, 0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) {
    if (SUCCEEDED(back->lpVtbl->GetDesc(back, &desc)))
      density = textDensity(desc.Width, desc.Height);
    back->lpVtbl->Release(back);
  }
}
static HRESULT WINAPI resizeDisplay(Dev *d, D3DPRESENT_PARAMETERS *pp) {
  for (int j = 0; j < COUNT(cache); j++)
    clear(cache + j);
  HRESULT hr = orig.Reset(d, pp);
  if (SUCCEEDED(hr))
    readResolution(d);
  return hr;
}
static int maskDensity(int w, int h) {
  int s = compactMask ? 1 : density;
  while (s > 1 && (w * s > 2048 || h * s > 2048 || w * h * s * s > 1250000))
    s--;
  return s;
}
static void scaleInk(HDC dc, int s) {
  if (s > 1) {
    SetMapMode(dc, MM_ANISOTROPIC);
    SetWindowExtEx(dc, 1, 1, NULL);
    SetViewportExtEx(dc, s, s, NULL);
  }
}
#include "pencil.h"
static void trimMasks(unsigned incoming, Label *keep) {
  for (;;) {
    unsigned used = incoming;
    Label *oldest = NULL;
    for (int j = 0; j < COUNT(cache); j++) {
      Label *item = cache + j;
      if (item == keep || !item->tex)
        continue;
      used += item->bytes;
      if (!oldest || item->age < oldest->age)
        oldest = item;
    }
    if (!oldest || used <= MASK_BUDGET)
      return;
    clear(oldest);
  }
}
static int inkMask(Dev *d, Label *l, DWORD *bits, int W, int H) {
  Tex *t = l->tex;
  D3DLOCKED_RECT r;
  unsigned bytes = W * H * 4u;
  if (t) {
    D3DSURFACE_DESC desc;
    if (FAILED(t->lpVtbl->GetLevelDesc(t, 0, &desc)) ||
        desc.Width != W || desc.Height != H)
      return 0;
  } else {
    trimMasks(bytes, l);
    if (FAILED(orig.CreateTexture(d, W, H, 1, 0, D3DFMT_A8R8G8B8,
                                  D3DPOOL_MANAGED, &t, NULL)))
      return 0;
  }
  if (FAILED(t->lpVtbl->LockRect(t, 0, &r, NULL, 0))) {
    if (!l->tex) t->lpVtbl->Release(t);
    return 0;
  }
  for (int y = 0; y < H; y++) {
    DWORD *dst = (DWORD *)((char *)r.pBits + y * r.Pitch);
    for (int x = 0; x < W; x++)
      dst[x] = 0xffffff | (bits[y * W + x] << 24);
  }
  if (FAILED(t->lpVtbl->UnlockRect(t, 0))) {
    if (!l->tex) t->lpVtbl->Release(t);
    return 0;
  }
  l->tex = t;
  l->bytes = bytes;
  return 1;
}
// The book and puzzle tab start at x=0. Centered buttons in these same
// fonts have a negative origin. The 980px evaluation sheet is independent.
static int bookLabel(int height, float left, unsigned key) {
  if (fabsf(left) >= 1.f)
    return 0;
  if (height == 1008)
    return 1;
  if (height == 900)
    return key == 1445619740u || key == 70895119u || key == 3314007148u ||
           key == 2340731072u;
  return height == 884 && (key == 1130985855u || key == 3767032180u ||
                            key == 1860839910u || key == 1134322901u);
}
// Render a white alpha mask, retaining the game shader for fades, shadows and
// color.
static int raster(Dev *d, Label *l, const wchar_t *zh, Pos *p, int n,
                  int height, int step, unsigned key) {
  float left = p->x, right = left, top = p->y, bottom = top;
  for (int j = 1; j < 4 * n; j++) {
    left = fminf(left, p[j].x);
    right = fmaxf(right, p[j].x);
    top = fmaxf(top, p[j].y);
    bottom = fminf(bottom, p[j].y);
  }
  float line = fabsf(p[1].y - p[0].y), w = right - left, h = top - bottom;
  if (line < 1 || w < 1 || h < 1 || line > 256 || w > 20000 || h > 10000)
    return 0;
  if (height == 936 || height == 980 || wcschr(zh, L'\n') ||
      wcspbrk(zh, L"①②③④⑤⑥")) {
    int notebook = height == 980 && fabsf(left) < 1 && fabsf(top) < 1 &&
                   h < line * 1.5f && notebookTopic(key);
    return card(d, l, zh, step, height, left, top, w, h, line, p->z, notebook);
  }
  int count = wcslen(zh), rows = max(1, (int)roundf(h / line));
  float size = line * .64f;
  if (count > 4 && rows == 1 && w > line * 9)
    rows = max(1, (int)ceilf(count * size / (w * 1.12f)));
  int cols = (count + rows - 1) / rows;
  if (cols < 1)
    return 0;
  rows = (count + cols - 1) / cols;
  float avail = fmaxf(w * 1.07f, line * (count <= 3 ? 1.64f : 2.4f));
  size = fminf(size, fminf(avail / cols, h * 1.10f / (rows * 1.13f)));
  int fs = min(64, min(2032 / (cols + 1), 1776 / rows));
  if (fs < 12)
    return 0;
  // Heavyweight menu labels share a line with a hand-drawn underline.
  // Keep their layout independent of puzzle buttons and the Score Board.
  int menu = height == 1005 && rows == 1;
  int book = bookLabel(height, left, key);
  int tracking = menu ? fs / 16 : 0;
  for (int i = 0; tracking && i < count; i++)
    if (zh[i] < 0x4e00 || zh[i] > 0x9fff)
      tracking = 0;
  int W = fs * (cols + (rows > 1)) + 8, H = (int)(fs * 1.14 * rows) + 8;
  W += tracking * (cols - 1);
  int detail = maskDensity(W, H);
  HDC dc = CreateCompatibleDC(NULL);
  if (!dc)
    return 0;
  BITMAPINFO bi = {0};
  bi.bmiHeader =
      (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER), W * detail, -H * detail, 1, 32, BI_RGB};
  DWORD *bits = NULL;
  HBITMAP bm =
      CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
  HFONT font =
      CreateFontW(-fs, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                  0, 0, ANTIALIASED_QUALITY, 0, L"Microsoft YaHei");
  if (!bits || !font) {
    DeleteDC(dc);
    DeleteObject(bm);
    DeleteObject(font);
    return 0;
  }
  SelectObject(dc, bm);
  scaleInk(dc, detail);
  SelectObject(dc, font);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, 0xffffff);
  memset(bits, 0, W * H * 4 * detail * detail);
  int offset = 0;
  for (int k = 0; k < rows; k++) {
    int take = min(cols, count - offset);
    if (!take)
      break;
    // Keep closing punctuation on the preceding line when there is room.
    if (offset + take < count && wcschr(L"，。、？！：）”", zh[offset + take]))
      take++;
    RECT box = {1, 4 + (int)(k * fs * 1.14), W - 1,
                4 + (int)((k + 1) * fs * 1.14)};
    UINT flags = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP;
    if (book) {
      // Digits and spaces occupy less than one CJK cell. Do not center
      // their ink inside the wider, conservatively sized backing bitmap.
      flags = (flags & ~DT_CENTER) | DT_LEFT;
      box.left = 4;
    }
    if (tracking) {
      // Give adjacent bold strokes a little air at small resolutions.
      for (int i = 0; i < take; i++) {
        box.left = 4 + i * (fs + tracking);
        box.right = box.left + fs;
        DrawTextW(dc, zh + offset + i, 1, &box, flags);
      }
    } else {
      DrawTextW(dc, zh + offset, take, &box, flags);
    }
    offset += take;
  }
  GdiFlush();
  int uploaded = inkMask(d, l, bits, W * detail, H * detail);
  DeleteDC(dc);
  DeleteObject(bm);
  DeleteObject(font);
  if (!uploaded)
    return 0;
  if (l->vb && l->uv)
    return 1;
  float X = (left + right) * .5f, Y = (top + bottom) * .5f + line * .065f,
        A = .5f * W * size / fs, B = .5f * H * size / fs, Z = p->z;
  if (menu) {
    // Restore the tall, condensed silhouette before anchoring the left edge.
    A *= .98f;
    B *= 1.18f;
  }
  if (book) {
    X = left + A - 4 * size / fs;
  } else if ((line == 89 || height == 1005) && fabsf(left) < 1.f && rows == 1) {
    X = left + A;
    Y += .08f * line;
  }
  Pos rect[] = {{X - A, Y + B, Z},
                {X - A, Y - B, Z},
                {X + A, Y - B, Z},
                {X + A, Y + B, Z}};
  UV uv[] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};
  l->vb = buffer(d, rect, sizeof rect);
  l->uv = buffer(d, uv, sizeof uv);
  if (!l->vb || !l->uv) {
    clear(l);
    return 0;
  }
  return 1;
}
// The entire caption occupies one quad. A pass without alpha blending or
// testing would paint its transparent margins as a solid tinted rectangle.
static int drawMask(Dev *d) {
  DWORD blend, test, src, dst, op;
  if (FAILED(orig.GetRenderState(d, D3DRS_ALPHABLENDENABLE, &blend)) ||
      FAILED(orig.GetRenderState(d, D3DRS_ALPHATESTENABLE, &test)))
    return 0;
  if (blend || test)
    return SUCCEEDED(orig.DrawIndexedPrimitive(
        d, D3DPT_TRIANGLELIST, 0, 0, 4, 0, 2));
  if (FAILED(orig.GetRenderState(d, D3DRS_SRCBLEND, &src)) ||
      FAILED(orig.GetRenderState(d, D3DRS_DESTBLEND, &dst)) ||
      FAILED(orig.GetRenderState(d, D3DRS_BLENDOP, &op)))
    return 0;
  int ok = SUCCEEDED(orig.SetRenderState(d, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA)) &&
           SUCCEEDED(orig.SetRenderState(d, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA)) &&
           SUCCEEDED(orig.SetRenderState(d, D3DRS_BLENDOP, D3DBLENDOP_ADD)) &&
           SUCCEEDED(orig.SetRenderState(d, D3DRS_ALPHABLENDENABLE, TRUE)) &&
           SUCCEEDED(orig.DrawIndexedPrimitive(
               d, D3DPT_TRIANGLELIST, 0, 0, 4, 0, 2));
  orig.SetRenderState(d, D3DRS_ALPHABLENDENABLE, blend);
  orig.SetRenderState(d, D3DRS_BLENDOP, op);
  orig.SetRenderState(d, D3DRS_DESTBLEND, dst);
  orig.SetRenderState(d, D3DRS_SRCBLEND, src);
  return ok;
}
// Position and UV streams contain one four-vertex quad per English glyph.
static int translate(Dev *d, int height, int n, UINT start, UINT nv) {
  VB *v = 0, *u = 0;
  UINT o, s, q, t;
  int done = 0;
  if (FAILED(orig.GetStreamSource(d, 0, &v, &o, &s)) || !v)
    return 0;
  if (s != 12 || FAILED(orig.GetStreamSource(d, 1, &u, &q, &t)) || !u || t != 8)
    goto exit;
  UV *uv;
  Pos *pos;
  int cap = n;
  if ((height == 936 || (height == 980 && !start)) && nv % 4 == 0 &&
      nv / 4 >= n && nv / 4 <= 2048)
    cap = nv / 4;
  if (FAILED(
          u->lpVtbl->Lock(u, q, cap * 4 * t, (void **)&uv, D3DLOCK_READONLY)))
    goto exit;
  if (FAILED(v->lpVtbl->Lock(v, o, cap * 4 * s, (void **)&pos,
                             D3DLOCK_READONLY))) {
    u->lpVtbl->Unlock(u);
    goto exit;
  }
  // Heavyweight and Score Board have the same bitmap dimensions.
  // Slot 1005 stores the alternate UV map at the original 1004px scale.
  if (height == 1004) {
    int score = 0;
    for (int j = 0; j < n; j++)
      score += !!glyphAt(uv[4*j], 1005) - !!glyphAt(uv[4*j], 1004);
    if (score > 0) height = 1005;
  }
  Caption a = identify(height, pos, uv, cap, n, start / 6);
  u->lpVtbl->Unlock(u);
  const wchar_t *zh = a.zh;
  if (!zh || !a.total) {
    v->lpVtbl->Unlock(v);
    goto exit;
  }
  if (height == 936 && start > 0) {
    // A translated first page already carries the entire caption.
    v->lpVtbl->Unlock(v);
    done = 1;
    goto exit;
  }
  n = a.total;
  int len = (int)wcslen(zh);
  int step = (a.visible * len + n - 1) / n;
  // On the evaluation sheet, write the first and last characters in sync
  // with their English counterparts. Keep the bubble timing independent.
  if (height == 980 && a.visible < n)
    step = 1 + (a.visible - 1) * (len - 1) / (n - 1);
  if (height == 936 && a.visible >= n - 1)
    step = len;
  if (step < 1)
    step = 1;
  // Only the alpha mask changes during reveal. Keep one texture and one
  // pair of vertex buffers per layout, even across a language switch.
  unsigned id = (a.key * 31 + height) * 31 + a.last;
  for (int j = 0; j < len; j++)
    id = id * 33 + zh[j];
  for (int j = 0; j < 4 * n; j++) {
    id = id * 33 + (int)(pos[j].x * 8);
    id = id * 33 + (int)(pos[j].y * 8);
    id = id * 33 + (int)(pos[j].z * 4096);
  }
  Label *l = cache;
  for (int j = 0; j < COUNT(cache) / density; j++) {
    if (cache[j].hash == id && cache[j].tex) {
      l = cache + j;
      break;
    }
    if (cache[j].age < l->age)
      l = cache + j;
  }
  if (l->hash != id)
    clear(l);
  if (!l->tex || l->step != step) {
    compactMask = l->detail == 1;
    int made = raster(d, l, zh, pos, n, height, step, a.key);
    if (!made) {
      // Reclaim idle masks and retry at the same game-space font size.
      clear(l);
      trimMasks(MASK_BUDGET, NULL);
      compactMask = 1;
      made = raster(d, l, zh, pos, n, height, step, a.key);
    }
    if (made) {
      l->hash = id;
      l->step = step;
      l->detail = compactMask ? 1 : density;
    } else {
      clear(l);
    }
    compactMask = 0;
  }
  v->lpVtbl->Unlock(v);
  if (!l->tex)
    goto exit;
  l->age = ++tick;
  IDirect3DBaseTexture9 *old = 0;
  if (FAILED(orig.GetTexture(d, 0, &old)))
    goto exit;
  if (SUCCEEDED(orig.SetTexture(d, 0, (void *)l->tex)) &&
      SUCCEEDED(orig.SetStreamSource(d, 0, l->vb, 0, 12)) &&
      SUCCEEDED(orig.SetStreamSource(d, 1, l->uv, 0, 8)))
    done = drawMask(d);
  orig.SetStreamSource(d, 0, v, o, s);
  orig.SetStreamSource(d, 1, u, q, t);
  orig.SetTexture(d, 0, old);
  if (old)
    old->lpVtbl->Release(old);
exit:
  v->lpVtbl->Release(v);
  if (u)
    u->lpVtbl->Release(u);
  return done;
}
static HRESULT WINAPI draw(Dev *d, D3DPRIMITIVETYPE t, INT base, UINT m,
                           UINT nv, UINT i, UINT n) {
  if (enabled && t == D3DPT_TRIANGLELIST && n >= 2 && n <= 4096 && n % 2 == 0 &&
      base + m == 0) {
    IDirect3DBaseTexture9 *tx = NULL;
    if (SUCCEEDED(orig.GetTexture(d, 0, &tx)) && tx) {
      D3DSURFACE_DESC a = {0};
      if (tx->lpVtbl->GetType(tx) == D3DRTYPE_TEXTURE) {
        Tex *b = (void *)tx;
        b->lpVtbl->GetLevelDesc(b, 0, &a);
      }
      tx->lpVtbl->Release(tx);
      if (a.Width == 512 && a.Height < COUNT(known) && known[a.Height] &&
          translate(d, a.Height, n / 2, i, nv))
        return D3D_OK;
    }
  }
  return orig.DrawIndexedPrimitive(d, t, base, m, nv, i, n);
}
static void toggle(int down) {
  if (down && !held)
    enabled = !enabled;
  held = down;
}
// A short tap can start and finish between two frames. Use the game's
// own key messages, ignoring repeats and clearing state on focus loss.
static BOOL listening;
static LRESULT CALLBACK languageKey(HWND w, UINT message, WPARAM vk,
                                    LPARAM info, UINT_PTR id, DWORD_PTR data) {
  if (message == WM_KEYDOWN && vk == VK_F8 && !(info & (1L << 30)))
    toggle(1);
  if ((message == WM_KEYUP && vk == VK_F8) || message == WM_KILLFOCUS)
    toggle(0);
  if (message == WM_NCDESTROY) {
    RemoveWindowSubclass(w, languageKey, id);
    listening = FALSE;
    window = NULL;
  }
  return DefSubclassProc(w, message, vk, info);
}
static HRESULT WINAPI end(Dev *d) {
  if (!listening && window)
    toggle(GetForegroundWindow() == window &&
           (GetAsyncKeyState(VK_F8) & 0x8000));
  return orig.EndScene(d);
}
static void install(void) {
  int slot = 0;
  for (int j = 0; j < COUNT(glyphs); j++) {
    const unsigned short *g = glyphs[j];
    if (!known[g[0]])
      known[g[0]] = ++slot;
    byUV[known[g[0]]][g[2]][g[1]] = g[3];
  }
  if (window)
    listening = SetWindowSubclass(window, languageKey, 1, 0);
  hooks.DrawIndexedPrimitive = draw;
  hooks.EndScene = end;
  hooks.Reset = resizeDisplay;
}
