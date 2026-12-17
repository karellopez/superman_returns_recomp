# Shadows

How the game draws its sun shadows, why their edges were stair-stepped on Linux, what changed, and the SHADOW
QUALITY setting.

## How the game makes them

- The sun's shadows come from three cascades (near, middle, far). Each cascade is drawn into one 640x640 colour
  target of the Xbox 360 `k_16_16` format: the casters (buildings, Superman, people, cars, moving objects) write
  their distance from the sun, and a MIN blend keeps the nearest one (there is no depth buffer in this pass).
- Each cascade is copied into one slice of a stacked 640x640x4 texture. A full-screen pass (pixel shader
  `745E8B7904B90853`) then softens the slice: nine reads of the same point with texel offsets (0,0), (+-1,0),
  (0,+-1) and (+-1,+-1), weighted 0.196 / 0.124 / 0.077 (a 3x3 Gaussian), and the result is copied back.
- Every surface that receives shadows (37 pixel shaders in the game's data: buildings, streets, characters, cars)
  reads the three slices with filtered reads and turns the difference between its own distance and the stored one
  into shadow with a steep step (`saturate((receiver - stored) * k)`). So the softness of the edges comes from that
  3x3 blur; without it the outline follows the shadow map's texels.
- On the console the target is also rendered with 4x multisampling.

## What was wrong

The shader translator (XenosRecomp) passed the texel offsets of 2D texture reads to the translated shaders, but
dropped them for 3D reads. The blur pass reads the stacked cascades with 3D reads, so its nine reads all hit the
centre texel and the blur did nothing. The shadow maps kept their hard 640x640 texel steps, and with the steep step
of the receivers every shadow outline showed them as large stair steps (at a building's shadow on the street, one
shadow-map texel covers several screen pixels).

Measured in a frame dump (Midtown, cascade 0): with the old shaders the blur pass changed 83 of 409,600 texels and
the number of distinct depth values went down (584 -> 540); with the fix it changes 2,017 texels and makes new
in-between values (567 -> 777).

The Vulkan renderer also draws the shadow map with one sample, where the console uses four (the shadow map is the
only surface the game itself multisamples; the MSAA setting multisamples the 3D scene instead and leaves the shadow
maps at one sample, see [antialiasing.md](antialiasing.md)).

## What changed

1. The shader translator passes the offsets of 3D reads
   (`tools/shaders/xenosrecomp/patches/0035-tfetch3d-offsets.patch`). Only the blur pass has such reads, so every
   other shader is translated exactly as before. The game's own blur now works for every shadow type, because every
   shadow comes from the same three cascades. In the Direct3D 12 build the offsets are ignored unless
   `SR_TFETCH3D_OFFSETS` is defined, so its behaviour is unchanged.
2. SHADOW QUALITY (in the GRAPHICS OPTIONS screen, page 2): the shadow map target and its stacked cascades are kept
   2x or 4x larger on the host. Draws into the target get a scaled viewport and scissor (their shader constants stay
   in the game's units), clears and copies are scaled with it, and the game keeps reading the cascades with 0..1
   coordinates. The blur keeps the game's own width (its offsets stay in the game's texels), so the softness is the
   same and the outline follows the casters more closely.
3. At MEDIUM and HIGH the receivers' reads of the cascades use a smooth reconstruction (a cubic B-spline over the
   map's own texels, four filtered reads instead of one; patch `0036-vulkan-smooth-shadow-cascades.patch`), which
   removes the remaining one-texel steps of the larger maps. `SR_VULKAN_SHADOW_SMOOTH=0` turns it off (for
   comparisons).

| Level | Shadow map per cascade | Reads |
| --- | --- | --- |
| LOW | 640x640 (the game's own size) | as the game (the blur now works) |
| MEDIUM (default) | 1280x1280 | smooth reconstruction |
| HIGH | 2560x2560 | smooth reconstruction |

The setting is saved as `shadow_quality=1|2|4` in `userdata/settings.ini` and applies after a restart. The program
option is `--sr_native_shadow_quality` (1-4; the log says `native Vulkan: shadow quality N ...`).

## Cost

Measured on the Deck (16:10 with the Deck defaults: FPS limit 30, VSync, FXAA, 16x; GPU clocks on automatic;
silent test runs; two interleaved runs per level, none removed). "Street" = the tutorial street in a new game, the
game's own FPS between 36 and 58 s; "flyover" = the game's own benchmark (title-screen flyover, 60 s). GPU time =
the GPU's busy time per frame from the frame timeline (median), at whatever clock the GPU chose:

| Level | Street FPS | Street GPU ms | Flyover FPS | Flyover 1 % low | Flyover GPU ms |
| --- | --- | --- | --- | --- | --- |
| LOW | 28.6 / 29.4 | 26.0 / 23.7 | 29.9 / 29.9 | 18.8 / 18.3 | 15.1 / 14.7 |
| MEDIUM | 29.0 / 28.8 | 29.7 / 29.9 | 29.9 / 29.9 | 17.0 / 19.1 | 21.7 / 20.1 |
| HIGH | 23.8 / 23.6 | 40.4 / 40.9 | 28.1 / 28.1 | 15.7 / 16.4 | 33.8 / 34.0 |

MEDIUM without the smooth reads (`SR_VULKAN_SHADOW_SMOOTH=0`, one run each): street 28.9 FPS (GPU 29.0 ms), flyover
29.9 FPS (GPU 19.6 ms). So MEDIUM costs about 5 ms of GPU time per frame, most of it for the larger map (four times
the pixels in the shadow pass and the blur), and keeps the 30 limit as LOW does; it is the default. HIGH makes the
GPU the limit on the Deck (about 24 FPS in the street), so it is offered but not recommended there.

## The references

**A real Xbox 360.** A video recorded from a real console with a capture device shows the tutorial street at night
at the same spot as the scripted test route: Superman's shadow on the sidewalk has soft edges there. Before the fix
the same shadow in this port had stair steps along its edge; with the blur fixed (LOW) the steps are rounded; with
MEDIUM it looks like the console's. (The recording is not part of this repository.)

**The runtime's Xbox GPU emulator.** The port's own Xbox GPU emulator (the runtime's "Xenos" back end, `-DSR_NATIVE=OFF`) was built on Linux and run on
the same routes. It is not a usable reference for these shadows: it draws streets, plazas and facades that are in
sunlight in the native renderer completely in shadow, with or without `--snorm16_render_target_full_range=true`.
That matches the range problem the original project fixed in its native renderer in October 2026: the casters write
32 times their distance into the `k_16_16` target, and a target that keeps only -1..1 loses those values
([note](../upstream-notes/shadow-fixed16-normalization-2026-10-30.md)). In the
tutorial street it also leaves out Superman's own shadow, which the console recording shows. So the shapes and the
softness were checked against the game's own shader code (above) and the console recording, and the emulator's
pictures are kept only as a record.

Known difference that remains: on the console the copy into the shadow texture clamps negative values to zero
(an unsigned destination with an exponent bias of -5); the native renderer keeps them. It only matters for casters
very close to the sun's near plane and does not change the outlines.

## What was checked

Silent test runs with the game's own test pad, the same seconds of the same scripted routes at every level: Midtown
from the air in daylight (a loaded save: the plaza and street in front of a tower, the buildings' shadows on the
ground and on other buildings), the tutorial street at night (Superman and passers-by), Superman lying on a ledge in a
building's shadow, and back-to-back pictures while flying. The pictures are kept with the project's notes, not in
the repository. Not checked: missions, in-engine cutscenes, per-frame shimmer while the camera moves (the screen grabs
are 0.6-1 s apart), and HIGH on a TV.
