// Linux build: D3DCompiler is Windows-only. ID3DBlob comes from d3dcommon.h
// (DirectX-Headers); the compiler entry points are not available.
#pragma once
#include <d3d12.h>
#include <d3dcommon.h>
typedef HRESULT(WINAPI* pD3DDisassemble)(LPCVOID src_data, SIZE_T src_data_size, UINT flags,
                                         LPCSTR comments, ID3DBlob** disassembly);
