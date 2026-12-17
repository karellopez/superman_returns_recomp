// Render scale on the Vulkan renderer (upscale.cpp): the game's finished 3D picture (the scene filter's output, drawn
// at the render scale) is brought to the output size before the HUD is drawn over it.
// Bindings follow the game pipeline layout like fxaa.hlsl: the source is image 0 with sampler 0 (linear, clamp);
// the shared constants (bytes from 256) hold, as 32-bit words:
//   [64..65] source size in pixels (float), [66..67] output size in pixels (float), [68] taps per axis (resample),
//   [72..87] the four EASU constants (AMD FSR 1, FsrEasuCon), [88] the RCAS sharpness (FsrRcasCon, con.x).
[[vk::binding(0,1)]] Texture2D<float4> Images[32];
[[vk::binding(0,2)]] SamplerState Samplers[32];
[[vk::binding(2,0)]] StructuredBuffer<uint> Shared;
#define g_Source Images[0]
#define g_Linear Samplers[0]

float2 SourceSize() { return float2(asfloat(Shared[64]), asfloat(Shared[65])); }
float2 OutputSize() { return float2(asfloat(Shared[66]), asfloat(Shared[67])); }

// BILINEAR upscale (render scale below 100 %, taps = 1) and the downscale of supersampling (above 100 %): taps x taps
// bilinear reads spread evenly over the source pixels that this output pixel covers, averaged (a box filter over the
// pixel's footprint, a little widened by the bilinear reads; upscale.cpp asks for 3 x 3 reads at 125 % and 150 %,
// 4 x 4 at 200 %).
float4 PSResample(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {
  const uint taps = Shared[68];
  if (taps <= 1) return g_Source.SampleLevel(g_Linear, uv, 0.0);
  const float2 footprint = 1.0 / OutputSize();
  float4 sum = 0.0;
  for (uint y = 0; y < taps; ++y)
    for (uint x = 0; x < taps; ++x) {
      const float2 o = (float2(x, y) + 0.5) / float(taps) - 0.5;
      sum += g_Source.SampleLevel(g_Linear, uv + o * footprint, 0.0);
    }
  return sum / float(taps * taps);
}

// AMD FidelityFX FSR 1 (port/third_party/amd-fidelityfx-fsr1, MIT): EASU upscales, RCAS sharpens. The 32-bit paths.
#define A_GPU 1
#define A_HLSL 1
#include "ffx_a.h"
#define FSR_EASU_F 1
AF4 FsrEasuRF(AF2 p) { return g_Source.GatherRed(g_Linear, p); }
AF4 FsrEasuGF(AF2 p) { return g_Source.GatherGreen(g_Linear, p); }
AF4 FsrEasuBF(AF2 p) { return g_Source.GatherBlue(g_Linear, p); }
#define FSR_RCAS_F 1
AF4 FsrRcasLoadF(ASU2 p) {
  const int2 last = int2(SourceSize()) - 1;
  return g_Source.Load(int3(clamp(p, int2(0, 0), last), 0));
}
void FsrRcasInputF(inout AF1 r, inout AF1 g, inout AF1 b) {}
#include "ffx_fsr1.h"

float4 PSEasu(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {
  const AU4 con0 = AU4(Shared[72], Shared[73], Shared[74], Shared[75]);
  const AU4 con1 = AU4(Shared[76], Shared[77], Shared[78], Shared[79]);
  const AU4 con2 = AU4(Shared[80], Shared[81], Shared[82], Shared[83]);
  const AU4 con3 = AU4(Shared[84], Shared[85], Shared[86], Shared[87]);
  AF3 color;
  FsrEasuF(color, AU2(pos.xy), con0, con1, con2, con3);
  return float4(color, g_Source.SampleLevel(g_Linear, uv, 0.0).a);
}

float4 PSRcas(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target {
  const AU4 con = AU4(Shared[88], 0, 0, 0);
  AF1 r, g, b;
  FsrRcasF(r, g, b, AU2(pos.xy), con);
  return float4(r, g, b, FsrRcasLoadF(ASU2(pos.xy)).a);
}
