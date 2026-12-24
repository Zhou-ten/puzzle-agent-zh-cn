// Puzzle Agent 2 (Grickle102.exe), Steam PC. Local Direct3D 9 text renderer.
// No edits to the executable, archives, saves, shaders or input bindings.
#define WIN32_LEAN_AND_MEAN
#include <d3d9.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
typedef IDirect3DDevice9 Dev;
static IDirect3D9Vtbl source;
static IDirect3DDevice9Vtbl orig;
// Retain the runtime's extended COM methods in addition to the public D3D9
// slots.
static struct {
  IDirect3D9Vtbl tab;
  void *extra[64];
} factory;
static struct {
  IDirect3DDevice9Vtbl tab;
  void *extra[64];
} device;
#define hooks device.tab
#include "render.h"

static void copyTable(void *dst, const void *src, SIZE_T bytes) {
  MEMORY_BASIC_INFORMATION info;
  if (VirtualQuery(src, &info, sizeof(info))) {
    SIZE_T remaining =
        (const char *)info.BaseAddress + info.RegionSize - (const char *)src;
    memcpy(dst, src, min(bytes, remaining));
  }
}
static HRESULT WINAPI create(IDirect3D9 *api, UINT adapter, D3DDEVTYPE type,
                             HWND wnd, DWORD flags, D3DPRESENT_PARAMETERS *pp,
                             Dev **out) {
  HRESULT hr = source.CreateDevice(api, adapter, type, wnd, flags, pp, out);
  if (SUCCEEDED(hr) && *out && (*out)->lpVtbl != &hooks &&
      !orig.DrawIndexedPrimitive) {
    orig = *(*out)->lpVtbl;
    copyTable(&device, (*out)->lpVtbl, sizeof device);
    hooks = orig;
    window = wnd ? wnd : pp->hDeviceWindow;
    readResolution(*out);
    install();
    (*out)->lpVtbl = &hooks;
  }
  return hr;
}
IDirect3D9 *WINAPI Direct3DCreate9(UINT sdk) {
  wchar_t path[MAX_PATH], exe[32768];
  UINT len = GetSystemDirectoryW(path, MAX_PATH);
  if (!len || len > MAX_PATH - 12)
    return NULL;
  wcscat(path, L"\\d3d9.dll");
  HMODULE runtime = LoadLibraryW(path);
  if (!runtime)
    return NULL;
  IDirect3D9 *(WINAPI * fn)(UINT) =
      (void *)GetProcAddress(runtime, "Direct3DCreate9");
  IDirect3D9 *api = fn ? fn(sdk) : NULL;
  DWORD count = GetModuleFileNameW(NULL, exe, COUNT(exe));
  if (!count || count >= COUNT(exe))
    return api;
  const wchar_t *name = wcsrchr(exe, L'\\');
  if (!name || _wcsicmp(name + 1, L"Grickle102.exe"))
    return api;
  if (api && api->lpVtbl != &factory.tab) {
    source = *api->lpVtbl;
    copyTable(&factory, api->lpVtbl, sizeof factory);
    factory.tab = source;
    factory.tab.CreateDevice = create;
    api->lpVtbl = &factory.tab;
  }
  return api;
}
