// Linux build of the native renderer: declarations of the few DXGI
// interfaces and functions its shared code names. There is no DXGI on Linux;
// CreateDXGIFactory* return DXGI_ERROR_UNSUPPORTED (d3d12_unavailable.cpp),
// so no object of these types ever exists there. Method order follows the
// Windows SDK for the methods listed; later methods of each interface are
// left out.
#pragma once

#include <d3d12.h>
#include <dxgicommon.h>
#include <dxgiformat.h>

#ifndef DXGI_ERROR_UNSUPPORTED
#define DXGI_ERROR_UNSUPPORTED ((HRESULT)0x887A0004L)
#endif
#ifndef DXGI_ERROR_NOT_FOUND
#define DXGI_ERROR_NOT_FOUND ((HRESULT)0x887A0002L)
#endif
#define DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING 2048u
#define DXGI_PRESENT_ALLOW_TEARING 0x00000200u

typedef struct DXGI_ADAPTER_DESC1 {
  WCHAR Description[128];
  UINT VendorId;
  UINT DeviceId;
  UINT SubSysId;
  UINT Revision;
  SIZE_T DedicatedVideoMemory;
  SIZE_T DedicatedSystemMemory;
  SIZE_T SharedSystemMemory;
  LUID AdapterLuid;
  UINT Flags;
} DXGI_ADAPTER_DESC1;

typedef enum DXGI_MEMORY_SEGMENT_GROUP {
  DXGI_MEMORY_SEGMENT_GROUP_LOCAL = 0,
  DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL = 1
} DXGI_MEMORY_SEGMENT_GROUP;

typedef struct DXGI_QUERY_VIDEO_MEMORY_INFO {
  UINT64 Budget;
  UINT64 CurrentUsage;
  UINT64 AvailableForReservation;
  UINT64 CurrentReservation;
} DXGI_QUERY_VIDEO_MEMORY_INFO;

struct IDXGIObject : public IUnknown {
  virtual HRESULT STDMETHODCALLTYPE SetPrivateData(REFGUID, UINT, const void*) = 0;
  virtual HRESULT STDMETHODCALLTYPE SetPrivateDataInterface(REFGUID, const IUnknown*) = 0;
  virtual HRESULT STDMETHODCALLTYPE GetPrivateData(REFGUID, UINT*, void*) = 0;
  virtual HRESULT STDMETHODCALLTYPE GetParent(REFIID, void**) = 0;
};
struct IDXGIAdapter : public IDXGIObject {
  virtual HRESULT STDMETHODCALLTYPE EnumOutputs(UINT, IUnknown**) = 0;
  virtual HRESULT STDMETHODCALLTYPE GetDesc(void*) = 0;
  virtual HRESULT STDMETHODCALLTYPE CheckInterfaceSupport(REFGUID, LARGE_INTEGER*) = 0;
};
struct IDXGIAdapter1 : public IDXGIAdapter {
  virtual HRESULT STDMETHODCALLTYPE GetDesc1(DXGI_ADAPTER_DESC1*) = 0;
};
struct IDXGIAdapter2 : public IDXGIAdapter1 {
  virtual HRESULT STDMETHODCALLTYPE GetDesc2(void*) = 0;
};
struct IDXGIAdapter3 : public IDXGIAdapter2 {
  virtual HRESULT STDMETHODCALLTYPE RegisterHardwareContentProtectionTeardownStatusEvent(HANDLE, DWORD*) = 0;
  virtual void STDMETHODCALLTYPE UnregisterHardwareContentProtectionTeardownStatus(DWORD) = 0;
  virtual HRESULT STDMETHODCALLTYPE QueryVideoMemoryInfo(UINT, DXGI_MEMORY_SEGMENT_GROUP,
                                                         DXGI_QUERY_VIDEO_MEMORY_INFO*) = 0;
};
struct IDXGIFactory : public IDXGIObject {
  virtual HRESULT STDMETHODCALLTYPE EnumAdapters(UINT, IDXGIAdapter**) = 0;
  virtual HRESULT STDMETHODCALLTYPE MakeWindowAssociation(HWND, UINT) = 0;
  virtual HRESULT STDMETHODCALLTYPE GetWindowAssociation(HWND*) = 0;
  virtual HRESULT STDMETHODCALLTYPE CreateSwapChain(IUnknown*, void*, IUnknown**) = 0;
  virtual HRESULT STDMETHODCALLTYPE CreateSoftwareAdapter(HMODULE, IDXGIAdapter**) = 0;
};
struct IDXGIFactory1 : public IDXGIFactory {
  virtual HRESULT STDMETHODCALLTYPE EnumAdapters1(UINT, IDXGIAdapter1**) = 0;
  virtual BOOL STDMETHODCALLTYPE IsCurrent() = 0;
};
struct IDXGIFactory2 : public IDXGIFactory1 {};
struct IDXGIFactory3 : public IDXGIFactory2 {};
struct IDXGIFactory4 : public IDXGIFactory3 {
  // In the Windows SDK EnumAdapterByLuid follows the IDXGIFactory2/3 methods.
  virtual HRESULT STDMETHODCALLTYPE EnumAdapterByLuid(LUID, REFIID, void**) = 0;
  virtual HRESULT STDMETHODCALLTYPE EnumWarpAdapter(REFIID, void**) = 0;
};
struct IDXGIFactory5 : public IDXGIFactory4 {};
struct IDXGIFactory6 : public IDXGIFactory5 {};
struct IDXGISwapChain : public IDXGIObject {};
struct IDXGISwapChain1 : public IDXGISwapChain {};
struct IDXGISwapChain2 : public IDXGISwapChain1 {};
struct IDXGISwapChain3 : public IDXGISwapChain2 {};
struct IDXGISwapChain4 : public IDXGISwapChain3 {};
struct IDXGIDebug : public IUnknown {};
struct IDXGIDebug1 : public IDXGIDebug {};
struct IDXGIInfoQueue : public IUnknown {};

// WINADAPTER_IID (dxguids.h) gives both uuidof<T>() and the __uuidof stand-in.
#define SR_DXGI_IID(T, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
  WINADAPTER_IID(T, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8);
SR_DXGI_IID(IDXGIObject, 0xaec22fb8, 0x76f3, 0x4639, 0x9b, 0xe0, 0x28, 0xeb, 0x43, 0xa6, 0x7a, 0x2e)
SR_DXGI_IID(IDXGIAdapter, 0x2411e7e1, 0x12ac, 0x4ccf, 0xbd, 0x14, 0x97, 0x98, 0xe8, 0x53, 0x4d, 0xc0)
SR_DXGI_IID(IDXGIAdapter1, 0x29038f61, 0x3839, 0x4626, 0x91, 0xfd, 0x08, 0x68, 0x79, 0x01, 0x1a, 0x05)
SR_DXGI_IID(IDXGIAdapter2, 0x0aa1ae0a, 0xfa0e, 0x4b84, 0x86, 0x44, 0xe0, 0x5f, 0xf8, 0xe5, 0xac, 0xb5)
SR_DXGI_IID(IDXGIAdapter3, 0x645967a4, 0x1392, 0x4310, 0xa7, 0x98, 0x80, 0x53, 0xce, 0x3e, 0x93, 0xfd)
SR_DXGI_IID(IDXGIFactory, 0x7b7166ec, 0x21c7, 0x44ae, 0xb2, 0x1a, 0xc9, 0xae, 0x32, 0x1a, 0xe3, 0x69)
SR_DXGI_IID(IDXGIFactory1, 0x770aae78, 0xf26f, 0x4dba, 0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87)
SR_DXGI_IID(IDXGIFactory2, 0x50c83a1c, 0xe072, 0x4c48, 0x87, 0xb0, 0x36, 0x30, 0xfa, 0x36, 0xa6, 0xd0)
SR_DXGI_IID(IDXGIFactory3, 0x25483823, 0xcd46, 0x4c7d, 0x86, 0xca, 0x47, 0xaa, 0x95, 0xb8, 0x37, 0xbd)
SR_DXGI_IID(IDXGIFactory4, 0x1bc6ea02, 0xef36, 0x464f, 0xbf, 0x0c, 0x21, 0xca, 0x39, 0xe5, 0x16, 0x8a)
SR_DXGI_IID(IDXGIFactory5, 0x7632e1f5, 0xee65, 0x4dca, 0x87, 0xfd, 0x84, 0xcd, 0x75, 0xf8, 0x83, 0x8d)
SR_DXGI_IID(IDXGIFactory6, 0xc1b6694f, 0xff09, 0x44a9, 0xb0, 0x3c, 0x77, 0x90, 0x0a, 0x0a, 0x1d, 0x17)
SR_DXGI_IID(IDXGISwapChain, 0x310d36a0, 0xd2e7, 0x4c0a, 0xaa, 0x04, 0x6a, 0x9d, 0x23, 0xb8, 0x88, 0x6a)
SR_DXGI_IID(IDXGISwapChain1, 0x790a45f7, 0x0d42, 0x4876, 0x98, 0x3a, 0x0a, 0x55, 0xcf, 0xe6, 0xf4, 0xaa)
SR_DXGI_IID(IDXGISwapChain2, 0xa8be2ac4, 0x199f, 0x4946, 0xb3, 0x31, 0x79, 0x59, 0x9f, 0xb9, 0x8d, 0xe7)
SR_DXGI_IID(IDXGISwapChain3, 0x94d99bdb, 0xf1f8, 0x4ab0, 0xb2, 0x36, 0x7d, 0xa0, 0x17, 0x0e, 0xda, 0xb1)
SR_DXGI_IID(IDXGISwapChain4, 0x3d585d5a, 0xbd4a, 0x489e, 0xb1, 0xf4, 0x3d, 0xbc, 0xb6, 0x45, 0x2f, 0xfb)
#undef SR_DXGI_IID

HRESULT CreateDXGIFactory1(REFIID riid, void** factory);
HRESULT CreateDXGIFactory2(UINT flags, REFIID riid, void** factory);
