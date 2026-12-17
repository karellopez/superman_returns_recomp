// Linux build: PIX programmable capture is Windows-only; declaration only.
#pragma once
#include <d3d12.h>
struct IDXGraphicsAnalysis : public IUnknown {
  virtual void STDMETHODCALLTYPE BeginCapture() = 0;
  virtual void STDMETHODCALLTYPE EndCapture() = 0;
};
WINADAPTER_IID(IDXGraphicsAnalysis, 0x9f251514, 0x9d4d, 0x4902, 0x9d, 0x60, 0x18, 0x98, 0x8a, 0xb7, 0xd4, 0xb5);
