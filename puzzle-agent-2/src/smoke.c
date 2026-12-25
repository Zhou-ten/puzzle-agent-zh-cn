// Headless Direct3D integration test. The product only recognizes this
// executable name.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include "glyphs.h"
#include <d3d9.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#define ok(call)                                                               \
  do {                                                                         \
    HRESULT hr = (call);                                                       \
    if (FAILED(hr)) {                                                          \
      printf("FAIL line %d HRESULT %lx\n", __LINE__, hr);                      \
      return 1;                                                                \
    }                                                                          \
  } while (0)
#define DEV(m, ...) d->lpVtbl->m(d, __VA_ARGS__)
#define call(obj, m, ...) obj->lpVtbl->m(obj, ##__VA_ARGS__)
int main() {
  HWND win = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, 512, 128, NULL, NULL,
                           NULL, NULL);
  HMODULE lib = LoadLibraryW(L".\\d3d9.dll");
  if (!lib || !win)
    return 2;
  IDirect3D9 *(WINAPI * fn)(UINT) =
      (void *)GetProcAddress(lib, "Direct3DCreate9");
  if (!fn)
    return 3;
  IDirect3D9 *api = fn(D3D_SDK_VERSION);
  if (!api)
    return 4;
  IDirect3DDevice9 *d = 0;
  D3DPRESENT_PARAMETERS pp = {0};
  pp.hDeviceWindow = win;
  pp.Windowed = 1;
  pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
  pp.BackBufferWidth = 512;
  pp.BackBufferHeight = 128;
  pp.BackBufferFormat = D3DFMT_X8R8G8B8;
  ok(call(api, CreateDevice, 0, D3DDEVTYPE_HAL, win,
          D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &d));
  D3DVERTEXELEMENT9 elements[] = {
      {0, 0, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_POSITION, 0},
      {1, 0, D3DDECLTYPE_FLOAT2, 0, D3DDECLUSAGE_TEXCOORD, 0},
      D3DDECL_END()};
  IDirect3DVertexDeclaration9 *decl;
  ok(DEV(CreateVertexDeclaration, elements, &decl));
  ok(DEV(SetVertexDeclaration, decl));
  IDirect3DVertexBuffer9 *p, *u;
  IDirect3DIndexBuffer9 *ib;
  ok(DEV(CreateVertexBuffer, 32768, 0, 0, D3DPOOL_MANAGED, &p, NULL));
  ok(DEV(CreateVertexBuffer, 32768, 0, 0, D3DPOOL_MANAGED, &u, NULL));
  ok(DEV(CreateIndexBuffer, 32768, 0, D3DFMT_INDEX16, D3DPOOL_MANAGED, &ib,
         NULL));
  WORD *idx;
  ok(call(ib, Lock, 0, 0, (void **)&idx, 0));
  for (int i = 0; i < 600; i++) {
    int a = i * 4;
    WORD tr[] = {a, a + 1, a + 2, a, a + 2, a + 3};
    memcpy(idx + 6 * i, tr, sizeof tr);
  }
  ok(call(ib, Unlock));
  ok(DEV(SetIndices, ib));
  IDirect3DTexture9 *blank;
  ok(DEV(CreateTexture, 512, 884, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
         &blank, NULL));
  D3DLOCKED_RECT r;
  ok(call(blank, LockRect, 0, &r, NULL, 0));
  memset(r.pBits, 0, r.Pitch * 884);
  ok(call(blank, UnlockRect, 0));
  ok(DEV(SetTexture, 0, (IDirect3DBaseTexture9 *)blank));
  ok(DEV(SetRenderState, D3DRS_LIGHTING, 0));
  ok(DEV(SetRenderState, D3DRS_CULLMODE, D3DCULL_NONE));
  ok(DEV(SetRenderState, D3DRS_ALPHABLENDENABLE, TRUE));
  ok(DEV(SetRenderState, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA));
  ok(DEV(SetRenderState, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA));
  D3DMATRIX m = {0};
  m._11 = 1.f / 520;
  m._22 = 1.f / 450;
  m._42 = .70;
  m._33 = m._44 = 1;
  ok(DEV(SetTransform, D3DTS_PROJECTION, &m));
  ok(DEV(SetStreamSource, 0, p, 0, 12));
  ok(DEV(SetStreamSource, 1, u, 0, 8));
  IDirect3DSurface9 *target, *sys;
  ok(DEV(GetRenderTarget, 0, &target));
  ok(DEV(CreateOffscreenPlainSurface, 512, 128, D3DFMT_X8R8G8B8,
         D3DPOOL_SYSTEMMEM, &sys, NULL));
#ifdef QA_LONG
#include "cases.h"
#else
  const char *tests[] = {
      "PlayGame", "MoonFocus", "StacksofFlyers", "FindingVacancy",
      "LanderCircuitry", "SuperRobotHero", "KingSChallenge", "MissingPersons", "unusedABC"};
#endif
  int last = sizeof tests / sizeof *tests - 1;
  // Use the harness's own invisible window. A complete tap between frames
  // must switch once. Repeats while held must not flip the language again.
  for (int k = 0; k <= last + 5; k++) {
    int phase = k - last;
    if (phase == 1 || phase == 2 || phase == 4 || phase == 5)
      SendMessageW(win, WM_KEYDOWN, VK_F8, 1);
    if (phase == 3)
      SendMessageW(win, WM_KEYDOWN, VK_F8, 1 | (1L << 30));
    if (phase == 1 || phase == 3 || phase == 5)
      SendMessageW(win, WM_KEYUP, VK_F8, 1 | (3UL << 30));
    if (phase == 4)
      SendMessageW(win, WM_KILLFOCUS, 0, 0);
    const char *txt = tests[phase > 0 ? 0 : k];
    int n = strlen(txt);
    float *pos, *uv;
    ok(call(p, Lock, 0, 0, (void **)&pos, 0));
    ok(call(u, Lock, 0, 0, (void **)&uv, 0));
    for (int j = 0; j < n; j++) {
      for (int i = 0; i < 4; i++) {
        *pos++ = ((j % 40) + (i >= 2) - (n < 40 ? n : 40) * .5f) * 25;
        *pos++ = 31 - 62 * (j / 40 + (i == 1 || i == 2));
        *pos++ = .5;
        for (int z = 0; z < sizeof glyphs / sizeof(*glyphs); z++)
          if (glyphs[z][0] == 884 && glyphs[z][3] == txt[j]) {
            *uv++ = glyphs[z][1] / 512.f;
            *uv++ = glyphs[z][2] / 884.f;
            break;
          }
      }
    }
    ok(call(p, Unlock));
    ok(call(u, Unlock));
    ok(DEV(Clear, 0, NULL, D3DCLEAR_TARGET, 0, 1, 0));
    ok(call(d, BeginScene));
    ok(DEV(DrawIndexedPrimitive, D3DPT_TRIANGLELIST, 0, 0, n * 4, 0, n * 2));
    ok(call(d, EndScene));
    ok(DEV(GetRenderTargetData, target, sys));
    ok(call(sys, LockRect, &r, NULL, D3DLOCK_READONLY));
    unsigned count = 0;
    for (int y = 0; y < 128; y++)
      for (int x = 0; x < 512; x++)
        if (((BYTE *)r.pBits)[y * r.Pitch + 4 * x] > 90)
          count++;
    ok(call(sys, UnlockRect));
    printf("sample %d pixels=%u\n", k, count);
    int translated = phase < 0 || phase == 2 || phase == 3 || phase == 5;
    if (translated ? count < 100 : count != 0)
      return 5;
  }
  // Use black ink on a light background. The same label must have exactly
  // the same silhouette after a scene switches blending off, and the next
  // draw must see the game's state and original streams again.
  {
    BYTE reference[128][512];
    int n = strlen(tests[0]);
    ok(DEV(SetTextureStageState, 0, D3DTSS_COLORARG1, D3DTA_TFACTOR));
    ok(DEV(SetRenderState, D3DRS_TEXTUREFACTOR, 0xff000000));
    for (int pass = 0; pass < 3; pass++) {
      DWORD blend = pass != 1;
      DWORD src = blend ? D3DBLEND_SRCALPHA : D3DBLEND_ONE;
      DWORD dst = blend ? D3DBLEND_INVSRCALPHA : D3DBLEND_ZERO;
      ok(DEV(SetRenderState, D3DRS_ALPHABLENDENABLE, blend));
      ok(DEV(SetRenderState, D3DRS_SRCBLEND, src));
      ok(DEV(SetRenderState, D3DRS_DESTBLEND, dst));
      ok(DEV(Clear, 0, NULL, D3DCLEAR_TARGET, 0xffeeeeee, 1, 0));
      ok(call(d, BeginScene));
      ok(DEV(DrawIndexedPrimitive, D3DPT_TRIANGLELIST, 0, 0, n * 4, 0, n * 2));
      ok(call(d, EndScene));
      DWORD value;
      ok(DEV(GetRenderState, D3DRS_ALPHABLENDENABLE, &value));
      if (value != blend) return 15;
      ok(DEV(GetRenderState, D3DRS_SRCBLEND, &value));
      if (value != src) return 15;
      ok(DEV(GetRenderState, D3DRS_DESTBLEND, &value));
      if (value != dst) return 15;
      IDirect3DBaseTexture9 *active;
      ok(DEV(GetTexture, 0, &active));
      if (active != (IDirect3DBaseTexture9 *)blank) return 15;
      call(active, Release);
      for (int j = 0; j < 2; j++) {
        IDirect3DVertexBuffer9 *stream;
        UINT offset, stride;
        ok(DEV(GetStreamSource, j, &stream, &offset, &stride));
        if (stream != (j ? u : p) || offset || stride != (j ? 8 : 12))
          return 15;
        call(stream, Release);
      }
      ok(DEV(GetRenderTargetData, target, sys));
      ok(call(sys, LockRect, &r, NULL, D3DLOCK_READONLY));
      unsigned ink = 0;
      for (int y = 0; y < 128; y++)
        for (int x = 0; x < 512; x++) {
          BYTE px = ((BYTE *)r.pBits)[y * r.Pitch + x * 4];
          if (pass && reference[y][x] != px) return 16;
          reference[y][x] = px;
          ink += px < 170;
        }
      ok(call(sys, UnlockRect));
      if (!ink) return 17;
    }
    ok(DEV(SetTextureStageState, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE));
    printf("Black ink and state restoration passed\n");
  }
  // A bubble reserves the entire vertex buffer. A second group holds
  // lowercase x, y and z, even when they occur in the middle of the text.
  const char *captions[] = {
      "Jim?", "Nope.", "Glori?", "Tethers.", "VegetableCrimes",
      "Goodbye.", "Nelson?", "Ofcourse!", "Really?!", "HiddenPeople",
#ifdef QA_DIALOGUE
#include "dialogues.h"
#endif
  };
  const char *titles[] = {
#ifdef QA_TITLES
#include "archive_cases.h"
#else
      "Moon Focus", "Missing Persons", "Finding Vacancy", "Robot Hero",
      "Stacks of Flyers", "Earth, Sun, & Moon", "Super Robot Hero"
#endif
  };
  // The first three English bounds come from one notebook page. Short and
  // long translations must share the same origin, independent of those bounds.
  const struct {
    const char *text;
    float width;
  } topics[] = {
#ifdef QA_TOPICS
#include "topic_cases.h"
#else
      {"Vegetable Crimes", 331.f}, {"Gum", 85.f}, {"Goodbye", 149.7f},
      {"Isaac Davner", 275.f}, {"Darrel", 137.f}, {"Jim Ingraham", 275.f},
#endif
  };
  unsigned frames = 0, added = 0, cards = 0, titleFrames = 0, growth = 0;
  // Heavyweight uses 76-unit rows and the same 512x1004 texture size as
  // Score Board. Replay the actual English bounds with the two menu scales.
  const struct {
    const char *text;
    float width;
    int chars;
  } menuRows[] = {
      {"PlayGame", 291.1f, 4}, {"Settings", 235.5f, 2}, {"Quit", 113.1f, 2},
      {"NewGame", 269.2f, 3}, {"DeleteGame", 338.8f, 4},
      {"Sound", 164.6f, 2}, {"Music", 156.2f, 2}, {"Voice", 143.2f, 2},
      {"SoundSettings", 430.1f, 4}, {"GraphicsSettings", 510.f, 4},
      {"Resolution", 294.6f, 3}, {"FullScreen", 325.9f, 2}
  };
  int minX = 512, maxX = 0, misaligned = 0;
  for (int pass = 0; pass < 5; pass++) {
    int archive = pass == 2, notebook = pass == 3, menu = pass == 4;
    int height = menu ? 1004 : pass ? 980 : 936;
    IDirect3DTexture9 *font;
    ok(DEV(CreateTexture, 512, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED,
           &font, NULL));
    ok(call(font, LockRect, 0, &r, NULL, 0));
    memset(r.pBits, 0, r.Pitch * height);
    ok(call(font, UnlockRect, 0));
    ok(DEV(SetTexture, 0, (IDirect3DBaseTexture9 *)font));
    int limit = menu      ? sizeof menuRows / sizeof *menuRows
                : notebook  ? sizeof topics / sizeof *topics
                : archive ? sizeof titles / sizeof *titles
                : pass    ? last
                          : sizeof captions / sizeof *captions;
    for (int k = 0; k < limit; k++) {
      const char *txt = menu      ? menuRows[k].text
                        : notebook  ? topics[k].text
                        : archive ? titles[k]
                        : pass    ? tests[k]
                                  : captions[k];
      int n = strlen(txt), cap = n + (pass ? 0 : 4), mainCount = 0;
      // The report reserves space for blanks, but draws only non-space quads.
      char compact[64];
      if (archive || notebook) {
        cap = strlen(txt);
        if (cap >= sizeof compact)
          return 6;
        n = 0;
        for (int j = 0; j < cap; j++)
          if (txt[j] != ' ')
            compact[n++] = txt[j];
        compact[n] = 0;
        txt = compact;
      }
      float *pos, *uv;
      if (cap > 600)
        return 6;
      ok(call(p, Lock, 0, 0, (void **)&pos, 0));
      ok(call(u, Lock, 0, 0, (void **)&uv, 0));
      memset(pos, 0, cap * 4 * 12);
      memset(uv, 0, cap * 4 * 8);
      for (int page = 0; page <= 1; page++) {
        for (int j = 0; j < n; j++) {
          if ((!pass && strchr("xyz", txt[j]) != NULL) != page)
            continue;
          mainCount += page == 0;
          int z = 0;
          while (z < sizeof glyphs / sizeof *glyphs &&
                 (glyphs[z][0] != (menu ? 1005 : height) || glyphs[z][3] != txt[j]))
            z++;
          if (z >= sizeof glyphs / sizeof *glyphs)
            return 7;
          for (int i = 0; i < 4; i++) {
            *pos++ =
                ((j % 40) + (i >= 2) - (pass ? 0 : (n < 40 ? n : 40) * .5f)) *
                (menu ? menuRows[k].width / n : notebook ? topics[k].width / n : 25);
            *pos++ = (menu ? -76 : archive || notebook ? -69 : -62) *
                     (j / 40 + (i == 1 || i == 2));
            *pos++ = .5f;
            *uv++ = glyphs[z][1] / 512.f;
            *uv++ = glyphs[z][2] / (float)height;
          }
        }
      }
      ok(call(p, Unlock));
      ok(call(u, Unlock));
      m._41 = pass ? -.95f : 0;
      m._22 = archive ? 1.f / 90
              : pass  ? 1.f / 450
                      : 1.f / (95 + 44 * ((n - 1) / 40));
      m._42 = archive ? .5f : pass ? .9f : .5f;
      if (menu) {
        m._11 = (k ? .62f : .8f) / 256;
        m._22 = (k ? .55f : .72f) / 64;
        m._41 = -.75f;
        m._42 = .5f;
      } else if (notebook) {
        // One world unit per pixel. The ruled column starts at screen x=64.
        m._11 = 1.f / 256;
        m._22 = 1.f / 64;
        m._41 = -.75f;
        m._42 = .5f;
      }
      ok(DEV(SetTransform, D3DTS_PROJECTION, &m));
      BYTE before[128][512] = {0};
      unsigned prior = 0, increases = 0;
      for (int step = (pass == 1 || notebook || menu) ? mainCount : 1;
           step <= mainCount + archive; step++) {
        // Switch the translation off and back on at the same mid-animation
        // frame. Repeat the final frame with the unused slots removed.
        int mid = archive && step == mainCount / 2;
        for (int repeat = 0; repeat < (mid ? 3 : 1); repeat++) {
          if (repeat) {
            SendMessageW(win, WM_KEYDOWN, VK_F8, 1);
            SendMessageW(win, WM_KEYUP, VK_F8, 1 | (3UL << 30));
          }
          int full = step > mainCount;
          ok(DEV(Clear, 0, NULL, D3DCLEAR_TARGET, 0, 1, 0));
          ok(call(d, BeginScene));
          ok(DEV(DrawIndexedPrimitive, D3DPT_TRIANGLELIST, 0, 0,
                 (full ? n : cap) * 4, 0, (full ? n : step) * 2));
          if (n > mainCount)
            ok(DEV(DrawIndexedPrimitive, D3DPT_TRIANGLELIST, 0, 0, cap * 4,
                   mainCount * 6, 2 * (n - mainCount)));
          ok(call(d, EndScene));
          ok(DEV(GetRenderTargetData, target, sys));
          ok(call(sys, LockRect, &r, NULL, D3DLOCK_READONLY));
          unsigned count = 0, lost = 0;
          int first = 512, lastX = -1, firstY = 128, lastY = -1;
          for (int y = 0; y < 128; y++)
            for (int x = 0; x < 512; x++) {
              BYTE ink = ((BYTE *)r.pBits)[y * r.Pitch + 4 * x] > 90;
              lost += before[y][x] && !ink;
              count += ink;
              if ((notebook || menu) && ink) {
                first = min(first, x);
                lastX = max(lastX, x);
                firstY = min(firstY, y);
                lastY = max(lastY, y);
              }
              if (repeat != 1)
                before[y][x] = ink;
            }
          ok(call(sys, UnlockRect));
          if (repeat == 1) {
            if (count)
              return 10;
            continue;
          }
          if (!count || lost || ((repeat == 2 || full) && count != prior)) {
            printf("FAIL height=%d case=%d step=%d ink=%u lost=%u\n", height, k,
                   step, count, lost);
            return 8;
          }
          if (menu) {
            int w = lastX - first + 1, h = lastY - firstY + 1;
            float aspect = w / (float)(menuRows[k].chars * h);
            if (first < 63 || first > 70 || h < (k ? 28 : 37) ||
                lastY > (k ? 66 : 75) || aspect < .86f || aspect > 1.10f) {
              printf("Menu %s ink x=%d..%d y=%d..%d aspect=%.2f\n",
                     txt, first, lastX, firstY, lastY, aspect);
              return 14;
            }
          } else if (notebook) {
            minX = min(minX, first);
            maxX = max(maxX, first);
            // Allow a small font side bearing and keep clear of the page edge.
            if (first < 63 || first > 74 || lastX > 370 || firstY < 33 ||
                lastY > 81) {
              printf("Notebook case=%d ink bounds x=%d..%d y=%d..%d\n", k,
                     first, lastX, firstY, lastY);
              misaligned++;
            }
          } else if (archive) {
            if (!repeat && !full)
              titleFrames++;
            if (prior && count > prior)
              increases++;
            if (step == mainCount && count == prior)
              return 11;
          } else if (pass)
            cards++;
          else {
            if (prior && count > prior)
              added++;
            frames++;
          }
          prior = count;
        }
      }
      if (archive && !increases)
        return 12;
      growth += increases;
    }
    call(font, Release);
  }
  printf("Menu labels=%u height, aspect and left edge passed\n",
         (unsigned)(sizeof menuRows / sizeof *menuRows));
  printf("Notebook choices=%u first ink x=%d..%d misaligned=%d\n",
         (unsigned)(sizeof topics / sizeof *topics), minX, maxX, misaligned);
  if (misaligned)
    return 13;
  if (added < 8)
    return 9;
  printf("Stable reveal frames=%u ink increases=%u cards=%u\n", frames, added,
         cards);
  printf("Archive titles=%u frames=%u ink increases=%u, F8 and final layout "
         "passed\n",
         (unsigned)(sizeof titles / sizeof *titles), titleFrames, growth);
  printf("D3D9 pass\n");
  return 0;
}
