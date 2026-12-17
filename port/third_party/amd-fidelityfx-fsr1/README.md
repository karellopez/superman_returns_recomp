# AMD FidelityFX Super Resolution 1 (FSR 1)

`ffx_a.h` and `ffx_fsr1.h` are AMD's FidelityFX FSR 1 headers, unchanged, from
https://github.com/GPUOpen-Effects/FidelityFX-FSR (folder `ffx-fsr/`, release v1.0.2,
commit a21ffb8f6c13233ba336352bdff293894c706575). Copyright (c) 2021 Advanced Micro Devices, Inc.,
MIT license: see `LICENSE.txt` (AMD's `license.txt`).

The Linux Vulkan renderer uses them for the AMD FSR 1 upscaler of the render scale setting:
EASU (edge-adaptive upscaling) and RCAS (sharpening), compiled into the renderer's own helper
shaders (`port/src/graphics/vulkan/shaders/upscale.hlsl`).
