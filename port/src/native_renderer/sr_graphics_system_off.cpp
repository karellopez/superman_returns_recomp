// Builds without the in-process Xenos trace GPU (SR_HAS_TRACE_GPU=0, e.g. the
// Linux Vulkan build): there is no Xenos command processor, so no swap is ever
// observed and there is no Xenos gamma ramp to read.
#include "sr_graphics_system.h"

void SetSrXenosSwapObserver(SrXenosSwapObserver) {}

bool GetSrXenosGammaRamp256(uint32_t*) { return false; }

// No in-process Xenos back ends to fall back to or compare with.
std::unique_ptr<rex::system::IGraphicsSystem> CreateSrXenosGraphicsSystem() { return nullptr; }

std::unique_ptr<rex::system::IGraphicsSystem> CreateSrAbGraphicsSystem() { return nullptr; }
