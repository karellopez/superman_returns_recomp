# Texture map of Superman's costumes (2026-10-28)

*English translation of [kingdom-come-texture-map-2026-10-28.md](kingdom-come-texture-map-2026-10-28.md), a note by the original author of the project (Portuguese). The original is the reference if they differ.*

Map of the costume textures (`docs/superpowers/plans/2026-10-28-texture-replacement-kingdom-come.md`, Task 4). Golden Age is the costume forced by `--sr_costume=2`; the Kingdom Come skin ended up painted over the movie costume (section below). No PNG from the game is in the repository: the keys below identify the texture in the game of whoever runs it, and Task 5 repaints those pixels in code.

## How it was gathered

- Two dumps (`--sr_texture_dump_dir`) over the same stretch of the game (title → opening cutscene → Metropolis), native D3D12:
  - without the swap: Superman in the movie costume (`logs/tex_dump_manual`);
  - with `--sr_costume=2`, Golden Age visible in gameplay (`logs/tex_dump_manual2`).
- `python tools/texture_mods/find_costume_textures.py logs/tex_dump_manual logs/tex_dump_manual2` lists 151 keys found only in the second dump. Most of them are city streaming. The costume ones are those the game loads together, right after the swap, and they were checked by opening the PNGs.
- The regions were measured by color component on a 4 px grid (the rectangles have that margin).

## Golden Age textures

| Key | Size | Format | What it is |
|---|---|---|---|
| `E4620603169D8112` | 512×512 | 8 | Body: blue suit fabric (torso, arms, legs) with the emblem in the top right corner |
| `540BE073775E9D42` | 512×512 | 11 | Body normal map |
| `96AE4603385ED3F2` | 512×512 | 8 | Cape, boots and belt |
| `CA4625C34C0811B4` | 512×512 | 11 | Cape/boots/belt normal map |
| `9629E67010AEB124` | 512×512 | 10 | Head: face, hair, ear, hand, eye |
| `2D6CE8B699D3D7D8` | 512×512 | 11 | Head normal map |

The normal maps do not change color, so the skin does not touch them.

### Regions (pixels, x0,y0 – x1,y1)

`E4620603169D8112` (body):
- Emblem: triangular shield with a black border at (336,0)–(496,132). The yellow of the background is at (356,8)–(480,108) and the red "S" at (384,16)–(448,88).
- The rest of the texture is the blue suit fabric; the background outside the UV islands is black.

`96AE4603385ED3F2` (cape, boots, belt):
- Red, curved piece on the left: (0,0)–(264,380).
- Red, tall piece on the right, with the cut-out line of the boot shaft around y≈185–215: (264,0)–(512,508).
- Yellow belt with the round buckle on the left: (16,436)–(320,512); buckle around (20–100, 440–500).
- Light grey block: (116,324)–(256,404). Wine-red block: (140,404)–(236,452).
- Which red piece is the cape and which is the boots/trunks is still a guess from the shape (the curved one on the left looks like the cape; the one on the right, with the shaft, the boots). Task 5 confirms it by painting each piece a different color in a game screenshot. The same goes for the grey and the wine-red.

`9629E67010AEB124` (head):
- Black hair: side/bangs (4,80)–(116,180), sideburn and nape (148,188)–(252,272), top (252,0)–(512,184) and back (256,348)–(408,512). Eyebrow at (188,32)–(236,40).
- Skin, ear and hand in the rest; iris at (400,396)–(512,512).

## Movie costume: base of the Kingdom Come skin

The skin was painted over the movie costume at the user's request (2026-10-29). The movie shield already has the wide shape of the Kingdom Come one, and the model has trunks, belt and boots. The game loads this set together:

| Key | Size | Format | What it is |
|---|---|---|---|
| `D25F525A7A0BBE06` | 512×512 | 10 (BC3) | Blue body with the shield in the top right corner |
| `F85175BDDD7D50AA` | 512×512 | 11 | Body normal map |
| `7D58BD0FC5DA272E` | 512×512 | 10 (BC3) | Cape (lining), trunks, boots and gold belt with S buckle |
| `AB2A145BE8A0C636` | 512×512 | 11 | Cape/trunks/boots normal map |
| `81E985D2CD3E08A9` | 512×512 | 9 | Head |
| `9C16F3042562B886` | 512×512 | 9 | White (specular) |

Regions:
- `D25F525A7A0BBE06`: pentagonal shield with corners (342,8), (483,10), (509,42), tip (412,131) and (315,42), wine-red (84,34,48) with the gold "S" (207,133,9).
- `7D58BD0FC5DA272E`:
  - wine-red pieces (86,34,48) across the whole texture;
  - the curved island on the left, up to (257,0)–(0,382), is the cape. It touches the trunks piece at (241,172), so it is cut out by outline, not by connectivity;
  - gold belt and S buckle at (0,400)–(512,512), with the buckle around (20–115, 435–495).
- The inside of the cape (the side facing the back) does not come from a replaceable texture and is not repainted; the user approved it this way. Test of 2026-11-11: painting `7D58BD0FC5DA272E` green changes only the outside, and with `--sr_texture_tag=all` the inside stays wine-red, with no key written.
- `81E985D2CD3E08A9` (head): the alpha is the hair mask (white = hair) and darkens the hair whatever the color underneath. With the hair alpha zeroed, the painted color shows.
- `E786C8E27A1892E6` (512×512) and `F008590FEE139933` (128×128) are the movie logo from the interface, not the costume.

## Forcing the costume (`--sr_costume`)

- The costume menu (Apt handler `sub_822B29E0`) only writes `costume+1` to the `SetCostumeNum` variable of the `SupermenActorWorldFlow` flow; `sub_822B18E0` only shows the "wearing" box. Nothing goes to the save.
- The script consumes the variable within 30–80 ms. A write before Superman exists has no effect, and the game goes back to the movie costume when it recreates Superman.
- The write is done half a second after the renderer decodes `D25F525A7A0BBE06`, with up to 3 attempts every ~3 s, until `E4620603169D8112` is decoded. Reapplying every 5 s worked, but caused hitches.
- In-game test (2026-10-29): a single write, already on the title screen. Golden Age stayed on through the opening cutscene, in Metropolis and on the switch to `SunnySkyboxWorldFlow`.
