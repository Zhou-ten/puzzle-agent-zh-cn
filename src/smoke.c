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
      "PlayGame",           "CrackedCrossword",  "GnegativeGnomes",
      "ArmWrestlingRedux",  "FindtheFuse",       "WranglingWatchmen",
      "GricklebackBaffler", "HydraulicHeadache", "unusedABC"};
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
  printf("D3D9 pass\n");
  return 0;
}
