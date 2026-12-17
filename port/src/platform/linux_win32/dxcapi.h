// Linux build: only the DxcCreateInstance function type that the SDK's
// D3D12Provider names. The D3D12 provider is never created on Linux.
#pragma once
#include <windows.h>
typedef HRESULT(STDMETHODCALLTYPE* DxcCreateInstanceProc)(REFCLSID rclsid, REFIID riid, LPVOID* ppv);
