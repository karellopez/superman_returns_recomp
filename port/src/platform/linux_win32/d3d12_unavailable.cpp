// Linux build of the native renderer: Direct3D 12 / DXGI entry points that the
// shared capture front end names but that do not exist on Linux. The Vulkan
// packet sink is the only back end there, so none of these is expected to
// run; if one is reached it fails cleanly (no factory, no provider, no root
// signature) and the caller reports the error.
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <rex/ui/d3d12/d3d12_provider.h>

#ifndef _WIN32

HRESULT CreateDXGIFactory1(REFIID, void** factory) {
  if (factory) *factory = nullptr;
  return DXGI_ERROR_UNSUPPORTED;
}

HRESULT CreateDXGIFactory2(UINT, REFIID, void** factory) {
  if (factory) *factory = nullptr;
  return DXGI_ERROR_UNSUPPORTED;
}

extern "C" HRESULT WINAPI D3D12SerializeRootSignature(const D3D12_ROOT_SIGNATURE_DESC*,
                                                      D3D_ROOT_SIGNATURE_VERSION, ID3DBlob** blob,
                                                      ID3DBlob** error_blob) {
  if (blob) *blob = nullptr;
  if (error_blob) *error_blob = nullptr;
  return E_NOTIMPL;
}

extern "C" HRESULT WINAPI D3D12SerializeVersionedRootSignature(
    const D3D12_VERSIONED_ROOT_SIGNATURE_DESC*, ID3DBlob** blob, ID3DBlob** error_blob) {
  if (blob) *blob = nullptr;
  if (error_blob) *error_blob = nullptr;
  return E_NOTIMPL;
}

// The SDK's D3D12 provider is not in the Linux SDK: no D3D12 device here, so
// the native renderer reports "unable to create the D3D12 provider".
std::unique_ptr<rex::ui::d3d12::D3D12Provider> rex::ui::d3d12::D3D12Provider::Create() {
  return nullptr;
}

#endif  // !_WIN32
