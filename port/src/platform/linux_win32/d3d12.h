// Linux build: Microsoft's DirectX-Headers d3d12.h plus the uuidof helpers
// that stand in for MSVC's __uuidof.
#pragma once
#include <windows.h>
#include_next <d3d12.h>
#include <dxguids/dxguids.h>
