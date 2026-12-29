// truecap out.bmp x y w h : captures the screen in its real (16-bit float) colour mode
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <cmath>
#include <cstdio>
#include <vector>
#include <DirectXPackedVector.h>
using Microsoft::WRL::ComPtr;
static BYTE enc(float v) { v = v < 0 ? 0 : v > 1 ? 1 : v; v = v <= .0031308f ? v * 12.92f : 1.055f * powf(v, 1 / 2.4f) - .055f; return BYTE(v * 255 + .5f); }
int wmain(int n, wchar_t** a) {
    if (n < 6) return 1; SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); int X = _wtoi(a[2]), Y = _wtoi(a[3]), W = _wtoi(a[4]), H = _wtoi(a[5]);
    ComPtr<IDXGIFactory1> f; CreateDXGIFactory1(IID_PPV_ARGS(&f)); ComPtr<IDXGIAdapter1> ad; ComPtr<IDXGIOutput> o; for (UINT i = 0; f->EnumAdapters1(i, &ad) == S_OK; i++) if (ad->EnumOutputs(0, &o) == S_OK) break; if (!o) { puts("no output"); return 2; }
    ComPtr<IDXGIOutput6> o6; o.As(&o6); DXGI_OUTPUT_DESC1 od; o6->GetDesc1(&od); ComPtr<ID3D11Device> d; ComPtr<ID3D11DeviceContext> c; HRESULT h = D3D11CreateDevice(ad.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &d, nullptr, &c); if (FAILED(h)) { printf("device %lx\n", h); return 3; }
    DXGI_FORMAT want = DXGI_FORMAT_R16G16B16A16_FLOAT; ComPtr<IDXGIOutputDuplication> u; h = o6->DuplicateOutput1(d.Get(), 0, 1, &want, &u); if (FAILED(h)) { printf("duplicate %lx\n", h); return 4; }
    ComPtr<IDXGIResource> r; DXGI_OUTDUPL_FRAME_INFO fi; ComPtr<ID3D11Texture2D> best; for (int k = 0; k < 12; k++) { h = u->AcquireNextFrame(250, &fi, &r); if (h == DXGI_ERROR_WAIT_TIMEOUT) { if (best) break; continue; } if (FAILED(h)) { printf("acquire %lx\n", h); return 5; }
        ComPtr<ID3D11Texture2D> t; r.As(&t); D3D11_TEXTURE2D_DESC q; t->GetDesc(&q); if (!best) { q.Usage = D3D11_USAGE_STAGING; q.BindFlags = 0; q.MiscFlags = 0; q.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d->CreateTexture2D(&q, nullptr, &best); } c->CopyResource(best.Get(), t.Get()); r.Reset(); u->ReleaseFrame(); if (k > 3) break; }
    if (!best) { puts("no frame"); return 6; } D3D11_TEXTURE2D_DESC q; best->GetDesc(&q); D3D11_MAPPED_SUBRESOURCE m; c->Map(best.Get(), 0, D3D11_MAP_READ, 0, &m); printf("format %d colour space %d %ux%u\n", q.Format, od.ColorSpace, q.Width, q.Height);
    if (q.Format != DXGI_FORMAT_R16G16B16A16_FLOAT) { puts("not float"); return 7; } std::vector<BYTE> b(size_t(W) * H * 4); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { if (x + X < 0 || y + Y < 0 || x + X >= int(q.Width) || y + Y >= int(q.Height)) continue; auto p = reinterpret_cast<uint16_t*>(static_cast<BYTE*>(m.pData) + size_t(y + Y) * m.RowPitch) + size_t(x + X) * 4; BYTE* z = &b[(size_t(y) * W + x) * 4]; for (int k = 0; k < 3; k++) z[2 - k] = enc(DirectX::PackedVector::XMConvertHalfToFloat(p[k])); z[3] = 255; }
    BITMAPFILEHEADER bf{0x4D42, DWORD(54 + b.size()), 0, 0, 54}; BITMAPINFOHEADER bi{40, W, -H, 1, 32}; FILE* o2; _wfopen_s(&o2, a[1], L"wb"); fwrite(&bf, 14, 1, o2); fwrite(&bi, 40, 1, o2); fwrite(b.data(), b.size(), 1, o2); fclose(o2); return 0;
}
