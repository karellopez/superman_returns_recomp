# Render scale and AMD FSR 1

The RENDER SCALE setting draws the game's 3D picture smaller or larger than the screen and then brings it to the
screen's size. Below 100 % the GPU has fewer pixels to draw (faster), and AMD FidelityFX Super Resolution 1 (FSR 1)
or a plain bilinear filter makes the picture full size again. Above 100 % the picture is drawn larger and scaled
down with a proper filter (supersampling: smoother edges, more GPU time). The HUD, the menus, the text and the videos
are always drawn at the full output size, so they stay sharp at every setting.

## The settings

Page 3 of GRAPHICS OPTIONS ([settings-menu.md](settings-menu.md)); all three apply at once.

| Line | Values | Default | settings.ini | Program option |
| --- | --- | --- | --- | --- |
| RENDER SCALE | 50 %, 67 %, 75 %, 85 %, 100 %, 125 %, 150 %, 200 % | 100 % | `render_scale=75` | `--sr_native_render_scale=0.75` |
| UPSCALER | AMD FSR 1, bilinear (only used below 100 %) | AMD FSR 1 | `upscaler=fsr1` / `bilinear` | `--sr_native_upscaler=fsr1` / `bilinear` |
| FSR 1 SHARPNESS | off, 20 %, 40 %, 60 %, 80 %, 100 % | 80 % | `fsr_sharpness=80` | `--sr_native_fsr_sharpness=80` |

The percentage is the size of each side: at 75 % on the Deck's 1280x800 screen the 3D picture is 960x600 (56 % of
the pixels), at 50 % 640x400 (25 %), at 150 % 1920x1200 (225 %).

- **AMD FSR 1** = EASU (edge-adaptive spatial upsampling: keeps edges straight and sharp while it enlarges) followed by
  RCAS (robust contrast-adaptive sharpening). FSR 1 SHARPNESS sets RCAS: 100 % is AMD's maximum (0 stops), every
  20 % less is 0.4 stops softer, off skips the RCAS pass.
- **Bilinear** is a plain enlargement (softer).
- **Above 100 %** the upscaler is not used: every screen pixel is the average of the larger picture's pixels it
  covers (a box filter: 3 x 3 filtered reads spread over those pixels at 125 % and 150 %, 4 x 4 at 200 %). FXAA
  still works, on the larger picture before it is scaled down.

## How it works (Vulkan renderer)

The game draws its 3D world into 1280-wide "screen-shaped" surfaces (1280x720, or 1280x800 in 16:10): the 3D colour
surface and its depth, and copies of them that its post effects read. Its last 3D step, the **scene filter** (colour
grading, glow), writes the finished 3D picture onto the **composite**, the 8-bit surface on which the game then draws
the HUD, the menus and the videos.

With a render scale other than 100 %:

1. Every screen-shaped surface (colour and depth) is kept at the scaled size on the host. Draws, clears and the
   game's copies (resolves) of those surfaces are scaled with them: viewports and scissors in guest pixels are
   multiplied, copied textures are made at the scaled size. The composite is scaled only up to and including the
   frame's scene filter.
2. The game's shaders keep working in the console's pixel units: texture coordinates are 0 to 1 anyway; texel offsets
   and filter weights of a scaled texture use the texture's guest size (the `TEX_SCALE` field of the texture index,
   which the shader translator already supports); pixel positions use `g_PixelPosScale`.
3. Right after the scene filter (and FXAA, which therefore works at the render scale, where it is cheaper and FSR 1
   gets an antialiased input) the scaled picture is brought to the output size into a full-size composite
   (`port/src/graphics/vulkan/upscale.cpp`, shaders in `port/src/graphics/vulkan/shaders/upscale.hlsl`).
4. Everything after it (HUD, menus, the game's own full-screen copies for the pause darkening and the speed blur,
   videos, the 16:10 HUD placement) is drawn at the output size as before.

At 100 % none of this runs: the frame is drawn exactly as before (same surfaces, same draws).

Small surfaces (the shadow maps, which have their own SHADOW QUALITY, the 640x360 and smaller glow and blur targets,
the light measurement) keep their sizes; the game reads them with 0-to-1 coordinates, so they cover the whole picture
at any scale.

The scale is read once per frame, so a change in the menu takes effect at the next frame. The log names the size in
use when it changes: `render scale: 75 % (960x600 -> 1280x800), AMD FSR 1 (EASU + RCAS sharpness 80 %)`.

## AMD FidelityFX FSR 1

The FSR 1 code is AMD's own: `ffx_a.h` and `ffx_fsr1.h` from
[GPUOpen-Effects/FidelityFX-FSR](https://github.com/GPUOpen-Effects/FidelityFX-FSR) (v1.0.2), unchanged, in
`port/third_party/amd-fidelityfx-fsr1/` with AMD's MIT license. They are compiled into the renderer's helper shaders
at build time by the same DXC as the other helper shaders (with `-HV 2018`, the HLSL language version AMD's headers
are written for). FSR 1 runs on the 8-bit picture after the game's own tone mapping, where AMD recommends it, and
before the HUD.

Copyright (c) 2021 Advanced Micro Devices, Inc. FidelityFX and FSR are AMD's trademarks; this port is not made or
endorsed by AMD.

## Cost and look on the Steam Deck

Compared on pictures taken at the same second of the same scripted route (Midtown in daylight, the tutorial street
at night, the title flyover; 16:10, FXAA on, MEDIUM shadows):

- **75 % with FSR 1** keeps building edges and window grids close to 100 % and a little crisper (the sharpening),
  with slightly less fine detail far away. **75 % bilinear** is visibly softer. **50 % with FSR 1** has clean edges
  but loses fine detail. **150 %** has the calmest edges (fewer stair steps on roofs and window frames).
- The HUD, the radar, text and menus are the same at every setting (their pixels differ from 100 % only where the 3D
  picture shows through), and the full-screen effects (pause darkening, the speed blur, the tutorial's "vision"
  effect) cover the whole 16:10 screen at every scale.
- Measured edge energy of the 3D picture (mean difference between neighbouring pixels; Midtown / street): 100 %
  3.22 / 2.40, 75 % FSR 1 3.76 / 2.71, 75 % bilinear 2.53 / 1.87, 50 % FSR 1 3.00 / 2.39, 150 % 3.06 / 2.17.

Speed: on the Deck today a lower scale does not raise the frame rate (the CPU side of the game is the limit), but
it lowers the GPU's work per picture by about a fifth (75 %) to a quarter (50 %) with MEDIUM shadows;
supersampling costs frame rate (150 %: about 26 FPS in the tutorial street instead of about 29). The full numbers:
[performance.md](performance.md#render-scale-and-amd-fsr-1).

## Limits

- **MSAA** is not available on Vulkan yet (the line stays "coming soon"). It needs multisampled colour and depth
  targets for the 3D scene, pipelines that know the sample count, a resolve of colour and depth before the game's
  first copy of them (the depth copy reads one sample), and the EDRAM alias copies between multisampled and plain
  targets. The renderer's resolve code already has the colour resolve step; the rest is not done.
- The Direct3D 12 renderer (Windows) is unchanged: it has its own render scale (`--sr_native_render_scale`), which
  scales everything including the HUD, and no FSR 1.
- With the global descriptor mode (a development option) the render scale is not used (always 100 %).
- Co-op split screen was not tried with a render scale.
