# scripts/linux

Scripts that build and package the native Linux version (Steam Deck / SteamOS). The documentation is in
[`docs/linux/`](../../docs/linux/):

| Script | What it does | Docs |
| --- | --- | --- |
| `build_shader_tools.sh` | fetches and builds the shader emitter (XenosRecomp with the project's patches) into `.tools/xenosrecomp/` | [shader-tools.md](../../docs/linux/shader-tools.md) |
| `make_play_folder.sh` | puts a build, its runtime library, the shader tools and the start scripts into one play folder | [packaging.md](../../docs/linux/packaging.md) |
| `build_shader_library.sh` | makes the play folder's shader library from your game files | [shader-tools.md](../../docs/linux/shader-tools.md#the-shader-library) |
| `play-superman.sh` | start script; the graphics settings come from the in-game settings (`userdata/settings.ini`) | [packaging.md](../../docs/linux/packaging.md#start-scripts), [settings-menu.md](../../docs/linux/settings-menu.md) |
| `play-superman-16x9.sh` | the same, always in 16:9 | [packaging.md](../../docs/linux/packaging.md#start-scripts) |

Building the program itself: [building.md](../../docs/linux/building.md).
