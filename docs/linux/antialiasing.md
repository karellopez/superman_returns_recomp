# Antialiasing: FXAA, MSAA and supersampling

Three ways to smooth the stair steps along the edges of the 3D picture, all in the in-game GRAPHICS OPTIONS screen
([settings-menu.md](settings-menu.md)). They can be combined.

| Line | Values | Default | When it applies | settings.ini | Program option |
| --- | --- | --- | --- | --- | --- |
| FXAA | on, off | on | at once | `antialiasing=FXAA` / `Off` | `--sr_native_fxaa=true` / `false` |
| MSAA * | off, 2x, 4x | off | after a restart | `msaa=1` / `2` / `4` | `--sr_native_scene_msaa=1` / `2` / `4` |
| RENDER SCALE | 125 %, 150 %, 200 % = supersampling | 100 % | at once | `render_scale=150` | `--sr_native_render_scale=1.5` |

- **FXAA** (fast approximate antialiasing) looks at the finished 3D picture and blurs along the edges it finds. It is
  cheap and also softens edges inside textures (fences, leaves), but it slightly softens fine detail too.
- **MSAA** (multisample antialiasing) gives every pixel of the 3D picture 2 or 4 coverage samples while it is drawn,
  so the edges of polygons (building outlines against the sky, Superman's outline, roof lines, cars) get in-between
  colours. It does not touch the inside of textures, and edges that come from transparent parts of a texture
  (leaves, wire fences drawn as a texture) stay as they are. It costs GPU time and memory.
- **Supersampling** (RENDER SCALE above 100 %) draws the whole 3D picture larger and scales it down: smooths every
  edge, also inside textures, but it is the most expensive ([render-scale.md](render-scale.md)).

The HUD, the menus, the text and the videos are never antialiased by these settings: they are drawn after the 3D
picture, at the full output size, in one sample.

## What the game itself asks for

The Xbox 360 sets a multisample mode per render target (the MSAA bits of each surface's EDRAM info). A frame dump of
Midtown in daylight (`SR_VULKAN_DUMP_TRIGGER`; the dump now prints `/msaa2x` or `/msaa4x` after a multisampled
surface) shows:

- the sun's shadow map (the 640x640 `k_16_16` target the three shadow cascades are drawn into) is the only
  multisampled surface: 4x;
- the 3D colour surface, its depth, the composite the HUD is drawn on, the HUD's depth and the glow and blur targets
  are all single-sample.

So the console draws the 3D world without MSAA. The Direct3D 12
renderer's `--sr_native_msaa_samples` follows the game's request (it only ever changes the shadow map) and is off by
default; the Vulkan renderer draws the shadow map in one sample and makes its edges smooth with SHADOW QUALITY
instead ([shadows.md](shadows.md)). The new MSAA line is an addition of the port: multisampling of the 3D scene,
which the console never did.

## How MSAA works (Vulkan renderer)

Code: `port/src/graphics/vulkan/render_targets.cpp`, `game_pipeline.cpp`, `resolve.cpp`, `depth_resolve.cpp` and
`shaders/depth_resolve.hlsl`, `shaders/edram_alias_compute.hlsl`.

1. **Which surfaces**: the engine's 3D colour surface (1280 wide, 720 or 800 rows, its floating-point formats; at a
   render scale the same surface at the scaled size) is created with 2 or 4 samples, and so is every depth surface
   drawn together with it. A pass is multisampled when its colour target is that surface; a depth-only pass follows
   the depth surface drawn last with that description. Everything else keeps one sample: the composite (the 8-bit
   surface the scene filter writes and the HUD is drawn on), the HUD's depth, the shadow maps, the glow chain, the
   light measurement.
2. **Pipelines** of a multisampled pass are made with that sample count (it is part of the pipeline key and of the
   pipeline descriptions cache, so they are prepared at the next start like the others).
3. **The game's copies (resolves)**: when the game copies the 3D colour surface into a texture (before its post
   effects read it), the copy is a resolve: the samples of each pixel are averaged, which is what a Xenos resolve of
   a multisampled surface does. The game's copy of the depth surface (read by its post effects) takes **sample 0**
   of each pixel, depth and stencil together: a depth value cannot be averaged without making a depth that no
   surface has (at an outline that would place the pixel in the air between the building and the sky), and a Xenos
   resolve of a multisampled depth surface also copies one sample. Sample 0 is a real depth of one of the surfaces
   in that pixel, so fog, glow masks and the other depth-based effects stay as without MSAA, except for the edge
   pixels, which take one side.
4. **The game's full-screen passes that draw back onto the 3D surface** (after the first copy) draw into the
   multisampled surface: every sample gets the same value, and the next copy resolves it again.
5. **EDRAM alias copies**: on the console several surfaces share the same EDRAM; the renderer copies or clears a
   surface when the game reuses that memory under another format. A copy *from* the multisampled 3D surface (to the
   composite at the same EDRAM address) averages the samples first. A copy *into* it cannot be done sample by
   sample: the composite's contents become the renderer's existing clear to black (as without MSAA), and any other
   such copy clears the surface and is logged once ("Scene MSAA: an EDRAM alias copy into a multisampled target
   cleared it instead"). That line was not seen in any test run; the game clears its 3D surface at the start of every
   frame anyway.
6. Frame dumps skip the multisampled targets themselves (their resolves are in the dump).

With MSAA off none of this runs: every surface has one sample and every pipeline key is the one of before.

The first start with a new sample count makes the multisampled pipelines while the game runs (short hitches the
first time a place is seen); they are then in the pipeline descriptions cache and are prepared at the next start
(in the test runs about 120 of them: the start-up prewarm went from 573 to 697 pipelines with MSAA 4x).

The log says at start: `native Vulkan: MSAA 4x for the 3D scene` (or `off`). If the GPU does not offer the sample
count for colour and depth targets, MSAA stays off with a warning.

### With the other settings

- **Render scale**: MSAA works at the scaled size (75 % + MSAA 4x = 960x600 with 4 samples, then AMD FSR 1); at 150
  % it multisamples the larger picture (very heavy).
- **FXAA** still runs on the scene filter's output when it is on; MSAA and FXAA together smooth both kinds of edges.
- **Shadow quality**: the shadow maps keep one sample at every level.
- **16:9 and 16:10**: both work; the 16:10 fills of the game's post effects and the HUD placement are unchanged.

## Pictures and cost

Checked on a Steam Deck in silent scripted runs: Midtown in daylight (a loaded save) and the tutorial street at night
with its pause menu, the "vision" effect (it reads the depth copy) and the take-off speed blur; every setting at the
same second of the same route; 16:9; 75 % AMD FSR 1 with MSAA 2x and 4x; 150 % with 4x; LOW and HIGH shadows with
4x; the settings screen (2X and 4X saved, the next start took 4x from the file).

- **How it looks**: with MSAA 2x and 4x the stair steps along building outlines against the sky, sloped roofs,
  Superman's outline and the thin traffic-light arms are gone; 4x is a little smoother than 2x. FXAA alone softens
  them less and smears thin lines. 150 % supersampling smooths everything, also inside textures. Window grids drawn
  in textures and the edges of shadows look the same with and without MSAA, as expected. The HUD is the same at
  every setting, and the effects look the same with MSAA in 16:10 and 16:9.
- **Measured on the pictures** (difference to a 200 % supersampled picture of the same moment, mean grey level of 255;
  lower = closer): a street-light arm at night: off 0.97, FXAA 1.05, MSAA 2x 0.67, MSAA 4x 0.75, 150 % 0.88 (pixels
  off by more than 8 levels: 82, 99, 1, 11, 31); a diagonal roof edge against the sky: largest error off 50, FXAA 50,
  2x 31, 4x 27, 150 % 39. The reference also has finer texture detail, so these numbers rank the settings rather
  than measure an absolute quality.
- **Cost** (MEDIUM shadows, 16:10, two runs each, GPU clock on automatic): at the default settings the Deck is held
  by the CPU side of the game, so MSAA changes little: the tutorial street at the 30 limit gives 28.6 / 28.4 FPS
  with FXAA, 28.4 / 28.2 with MSAA 2x, 27.8 / 27.9 with MSAA 4x, and 28.5 / 28.2 with 75 % FSR 1 + MSAA 4x; the
  uncapped city flyover lands between 45 and 53 FPS at every 100 % setting (two runs of one setting differ as much).
  Where the GPU is the limit, MSAA 4x costs about 5 %: the flyover at 150 % 43.9 / 47.6 FPS without and 41.8 / 45.1
  with 4x, the street with HIGH shadows 23.9 / 23.5 without and 23.1 / 23.0 with 4x, about 1.2-2.6 ms more GPU time
  per picture at the same clock. The shadow maps, the post effects and the HUD stay single-sample, so only part of
  the frame pays for it. Full numbers: [performance.md](performance.md#msaa).
- **Default**: off (nothing changes unless it is chosen). MSAA 2x is the cheap choice; 75 % FSR 1 + MSAA 4x keeps the
  default's speed with less GPU work but a slightly softer picture.

## Not available

- **SMAA** (subpixel morphological antialiasing, Jorge Jimenez et al., MIT licence) is not in the port. It would be a
  post antialiasing choice next to FXAA ("ANTIALIASING: OFF / FXAA / SMAA"): three full-screen passes on the scene
  filter's output (edge detection, blending weights with SMAA's precomputed area and search textures, neighbourhood
  blending), two small intermediate targets (edges RG8, weights RGBA8) and the two textures uploaded at start. The
  FXAA pass (`port/src/graphics/vulkan/fxaa.cpp`) is the model for where it runs.
- MSAA does not smooth the edges inside alpha-tested textures (no alpha-to-coverage) and does not run per sample
  (no sample shading): it is edge antialiasing of polygons only.
- The Direct3D 12 renderer (Windows) is unchanged: there `--sr_native_msaa_samples` still means the game's own
  multisampled surfaces (the shadow map).
