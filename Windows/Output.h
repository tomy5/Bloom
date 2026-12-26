#pragma once
#include <windows.h>
#include <vector>
#include <string>
#include <algorithm>
#include "Renderer.h"
#include <commdlg.h>
#include <wincodec.h>

struct Capture {
  unsigned width, height;
  std::vector<unsigned char> rgba;
  Capture(Renderer &r)
      : width(r.width), height(r.height), rgba(width * height * 4) {
    D3D11_TEXTURE2D_DESC d = {};
    r.back->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    d.MiscFlags = 0;
    ComPtr<ID3D11Texture2D> cpu;
    check(r.device->CreateTexture2D(&d, nullptr, &cpu));
    r.context->CopyResource(cpu.Get(), r.back.Get());
    D3D11_MAPPED_SUBRESOURCE map;
    check(r.context->Map(cpu.Get(), 0, D3D11_MAP_READ, 0, &map));
    for (unsigned i = 0; i < height; i++)
      memcpy(rgba.data() + width * i * 4,
             static_cast<unsigned char *>(map.pData) + map.RowPitch * i,
             width * 4);
    r.context->Unmap(cpu.Get(), 0);
  }
  void save(HWND owner) {
    WCHAR path[MAX_PATH] = L"Bloom.png";
    OPENFILENAMEW file = {};
    file.lStructSize = sizeof file;
    file.hwndOwner = owner;
    file.lpstrFile = path;
    file.nMaxFile = MAX_PATH;
    file.lpstrFilter = L"PNG\0*.png\0";
    file.lpstrDefExt = L"png";
    file.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&file))
      return;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    check(CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                           CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
    check(factory->CreateStream(&stream));
    check(stream->InitializeFromFilename(path, GENERIC_WRITE));
    check(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder));
    check(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache));
    check(encoder->CreateNewFrame(&frame, nullptr));
    check(frame->Initialize(nullptr));
    check(frame->SetSize(width, height));
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppRGBA;
    check(frame->SetPixelFormat(&format));
    if (format != GUID_WICPixelFormat32bppRGBA)
      throw std::runtime_error("RGBA unsupported");
    check(
        frame->WritePixels(height, width * 4, UINT(rgba.size()), rgba.data()));
    check(frame->Commit());
    check(encoder->Commit());
  }
  void preview(const std::wstring &title) {
    static HWND prior = nullptr;
    if (IsWindow(prior))
      DestroyWindow(prior);
    for (size_t i = 0; i < rgba.size(); i += 4)
      std::swap(rgba[i], rgba[i + 2]);
    WNDCLASSW cls = {};
    cls.lpszClassName = L"Bloom.Preview";
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    cls.lpfnWndProc = [](HWND h, UINT m, WPARAM w, LPARAM l) -> LRESULT {
      if (m == WM_NCCREATE)
        SetWindowLongPtrW(
            h, GWLP_USERDATA,
            LONG_PTR(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams));
      auto *p =
          reinterpret_cast<Capture *>(GetWindowLongPtrW(h, GWLP_USERDATA));
      if (m == WM_NCDESTROY)
        delete p;
      if (m == WM_PAINT && p) {
        PAINTSTRUCT paint;
        auto dc = BeginPaint(h, &paint);
        RECT rect;
        GetClientRect(h, &rect);
        BITMAPINFO b = {};
        b.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        b.bmiHeader.biWidth = p->width;
        b.bmiHeader.biHeight = -int(p->height);
        b.bmiHeader.biPlanes = 1;
        b.bmiHeader.biBitCount = 32;
        SetStretchBltMode(dc, HALFTONE);
        StretchDIBits(dc, 0, 0, rect.right, rect.bottom, 0, 0, p->width,
                      p->height, p->rgba.data(), &b, DIB_RGB_COLORS, SRCCOPY);
        EndPaint(h, &paint);
        return 0;
      }
      return DefWindowProcW(h, m, w, l);
    };
    RegisterClassW(&cls);
    float ratio = 900.f / std::max(width, height);
    prior = CreateWindowW(cls.lpszClassName, title.c_str(),
                          WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT,
                          CW_USEDEFAULT, int(width * ratio),
                          int(height * ratio) + 40, nullptr, nullptr,
                          cls.hInstance, new Capture(std::move(*this)));
  }
};
