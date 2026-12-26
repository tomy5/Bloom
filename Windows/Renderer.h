#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include "../Core/Core.h"
#include "../Core/Reference.h"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <stdexcept>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
inline void check(HRESULT result) {
  if (FAILED(result))
    throw std::runtime_error("Direct3D 11 failure");
}
inline ComPtr<ID3DBlob> compile(const wchar_t *path, const char *entry,
                                const char *profile) {
  ComPtr<ID3DBlob> shader, errors;
  auto status =
      D3DCompileFromFile(path, nullptr, nullptr, entry, profile,
                         D3DCOMPILE_OPTIMIZATION_LEVEL2, 0, &shader, &errors);
  if (FAILED(status) && errors)
    throw std::runtime_error((const char *)errors->GetBufferPointer());
  check(status);
  return shader;
}
struct Renderer {
  ComPtr<ID3D11Device> device;
  ComPtr<ID3D11DeviceContext> context;
  ComPtr<IDXGISwapChain> swap;
  ComPtr<ID3D11VertexShader> vs;
  ComPtr<ID3D11PixelShader> ps;
  ComPtr<ID3D11Buffer> params, path;
  float anchor = -1;
  ComPtr<ID3D11SamplerState> sampler;
  ComPtr<ID3D11Texture2D> data, still, back;
  ComPtr<ID3D11ShaderResourceView> input, prior;
  ComPtr<ID3D11RenderTargetView> output;
  unsigned width = 0, height = 0;
  int resolution = 0;
  float fade = 1;
  struct Frame {
    float bounds[4], options[4], color[3][4];
  };
  Renderer(HWND window, ID3DBlob *vertex, ID3DBlob *pixel) {
    DXGI_SWAP_CHAIN_DESC d = {};
    d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 2;
    d.OutputWindow = window;
    d.Windowed = TRUE;
    d.SwapEffect = DXGI_SWAP_EFFECT_SEQUENTIAL;
    D3D_FEATURE_LEVEL target = D3D_FEATURE_LEVEL_11_0;
    check(D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, &target, 1,
        D3D11_SDK_VERSION, &d, &swap, &device, nullptr, &context));
    check(device->CreateVertexShader(vertex->GetBufferPointer(),
                                     vertex->GetBufferSize(), nullptr, &vs));
    check(device->CreatePixelShader(pixel->GetBufferPointer(),
                                    pixel->GetBufferSize(), nullptr, &ps));
    D3D11_BUFFER_DESC b = {};
    b.ByteWidth = sizeof(Frame);
    b.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    check(device->CreateBuffer(&b, nullptr, &params));
    b.ByteWidth = sizeof(Reference::orbit);
    check(device->CreateBuffer(&b, nullptr, &path));
    D3D11_SAMPLER_DESC s = {};
    s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    s.MaxLOD = D3D11_FLOAT32_MAX;
    s.ComparisonFunc = D3D11_COMPARISON_NEVER;
    check(device->CreateSamplerState(&s, &sampler));
  }
  void resize(unsigned w, unsigned h) {
    if (width == w && height == h)
      return;
    context->ClearState();
    back.Reset();
    output.Reset();
    check(swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0));
    check(swap->GetBuffer(0, IID_PPV_ARGS(&back)));
    check(device->CreateRenderTargetView(back.Get(), nullptr, &output));
    width = w;
    height = h;
  }
  void draw(int w, int h, Scene scene, float age, float dt, World *world,
            bool changing, int theme, float light) {
    if (changing && back) {
      D3D11_TEXTURE2D_DESC d;
      back->GetDesc(&d);
      d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
      prior.Reset();
      still.Reset();
      check(device->CreateTexture2D(&d, nullptr, &still));
      context->CopyResource(still.Get(), back.Get());
      check(device->CreateShaderResourceView(still.Get(), nullptr, &prior));
      fade = 0;
    }
    resize(w, h);
    if (world) {
      int n = worldSize(scene.kind);
      if (n != resolution) {
        data.Reset();
        input.Reset();
        D3D11_TEXTURE2D_DESC t = {};
        t.Width = t.Height = n;
        t.MipLevels = t.ArraySize = t.SampleDesc.Count = 1;
        t.Format = DXGI_FORMAT_R8_UNORM;
        t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        check(device->CreateTexture2D(&t, nullptr, &data));
        check(device->CreateShaderResourceView(data.Get(), nullptr, &input));
        resolution = n;
      }
      context->UpdateSubresource(data.Get(), 0, nullptr, worldStep(world, dt),
                                 n, 0);
    }
    fade = std::min(1.f, fade + dt / 6);
    if (fade == 1) {
      prior.Reset();
      still.Reset();
    }
    float grid =
        world ? (scene.kind == 15 || scene.kind == 17 ? 2.f : 1.f) : 0.f;
    Frame f = {{1.f / w, 1.f / h, float(scene.kind), age},
               {scene.seed, fade, light, grid},
               {}};
    float t = age / 95 + scene.seed * 6;
    int index = theme ? theme - 1 : int(t) % 6;
    float mix = theme ? 0 : 0.5f - 0.5f * cosf(3.14159265f * (t - floorf(t)));
    for (int i = 0; i < 9; i++)
      f.color[i / 3][i % 3] =
          paletteAt(index)[i] * (1 - mix) + paletteAt(index + 1)[i] * mix;
    context->UpdateSubresource(params.Get(), 0, nullptr, &f, 0, 0);
    D3D11_VIEWPORT vp = {0, 0, float(w), float(h), 0, 1};
    context->RSSetViewports(1, &vp);
    context->OMSetRenderTargets(1, output.GetAddressOf(), nullptr);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(vs.Get(), nullptr, 0);
    context->PSSetShader(ps.Get(), nullptr, 0);
    context->PSSetConstantBuffers(0, 1, params.GetAddressOf());
    if (scene.kind == 0 && anchor != scene.seed) {
      Reference reference(scene.seed);
      context->UpdateSubresource(path.Get(), 0, nullptr, reference.orbit, 0, 0);
      anchor = scene.seed;
    }
    context->PSSetConstantBuffers(1, 1, path.GetAddressOf());
    context->PSSetSamplers(0, 1, sampler.GetAddressOf());
    ID3D11ShaderResourceView *textures[] = {input.Get(), prior.Get()};
    context->PSSetShaderResources(0, 2, textures);
    context->Draw(3, 0);
    check(swap->Present(0, 0));
  }
};
