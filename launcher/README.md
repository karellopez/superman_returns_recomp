# Windows launcher (Windows only, from upstream)

> This launcher comes from the original project
> ([MrPowerUp82/superman_returns_recomp](https://github.com/MrPowerUp82/superman_returns_recomp)). It is a Windows
> (.NET 8 WPF) program, it is not built or used on Linux, and this fork does not change it. On Linux and the Steam
> Deck the game is started with the start scripts in `scripts/linux/`; see the [README](../README.md) and
> [docs/linux/packaging.md](../docs/linux/packaging.md). The text below is an English translation of the original
> author's description.

WPF GUI with a **Idioma / Language** selector for **Português (Brasil)** and **English**. The switch is immediate and
the choice is saved for the next start. Older installs and preferences stay in Portuguese by default. Restoring the
original quality keeps the chosen language. The selector changes only the launcher.
It starts the native renderer with the chosen API: Direct3D 12 (default and recommended) or Vulkan (experimental)
(`--sr_native_api`). API preferences that are already saved are respected.
With Vulkan, internal scale, FXAA, MSAA, shadows and anisotropic filtering stay at the game's defaults.
The launcher sends `--sr_native_gpu_luid` only when a specific GPU was chosen: an empty `--option=` argument makes the
engine's parser read the next argument as its value.

It offers resolution, borderless fullscreen/window, DXGI GPU, keyboard/mouse or controller, internal scale, FXAA,
texture filtering, shadows, MSAA, VSync and FPS limit.
No native limit is the default for new preferences; 30/60/120 FPS can still be selected. The unlimited mode uses
VSync off, as in Xenia Canary. Saved preferences and an explicit choice to turn VSync on are respected; turning VSync
on with a zero limit restores the original pacing. The real FPS above 30 still depends on the game's cost and needs
validation.
The internal scale in native D3D12 accepts 50% (640x360) and 75% (960x540), as well as 100% and higher values. The
renderer sizes the targets and resolves on the host and keeps the logical size 1280x720, including in the
composition and the HUD. The reduction option in Xenos is still incompatible and the launcher prevents starting it;
Vulkan keeps 100% for now. The window resolution is independent of the internal resolution and can be scaled up by
the presenter.

It detects the executable and the `game` folder, or lets you select them. It validates `default.xex` and `DATA`
before starting. Preferences are stored in
`%LOCALAPPDATA%\SupermanReturns\launcher\<install-identifier>.ini`.
The game writes `logs/game.log` next to the executable.

**Co-op — 2 players (experimental)** starts one instance with split screen. Connect two controllers before clicking
**JOGAR** (PLAY) and load a save in Metropolis. When P1 gets control in the world, the second Superman is created
automatically and bound to the second controller (internal port 1). It needs no PowerShell, external scripts or
simulated input. The save used is the game's normal one; the launcher does not replace it with the probe's save.

This mode selects Native + Direct3D 12, 100% internal scale, DLSS and frame generation off. The single-player choices
are kept and come back when the option is unticked. The benchmark uses the single-player settings. The automatic join
happens once per run; level transitions and death/respawn are still experimental. To restart a session, close the
game and open it from the launcher.

The **BENCHMARK** button starts the title-screen city flyover with the chosen options, measures for 60 s after a 5 s
warm-up and shows the results at the end. The results are also saved as JSON and CSV in the `benchmarks` folder.
For a run without a visible window, use `--sr_benchmark_headless=true` on the executable.

The selected GPU is sent by its DXGI LUID and resolved inside the game process, because the Windows graphics
preference can change the adapter order per application.
This control needs a build that knows `sr_native_gpu_luid`; use the game from the same package.

Building needs Windows and the .NET 8 SDK:

```powershell
powershell -File tools/build_launcher.ps1
dotnet run --project tests/launcher/LauncherChecks.csproj -c Release
```

The launcher is produced in the same folder as the game executable
(`port/out/build/win-amd64-release/SupermanReturnsLauncher.exe`, or `%SR_BUILD_DIR%`) and mirrored in
`artifacts/launcher`. The executable includes the .NET runtime.
`tools/package_release.ps1` puts this executable and the runtime notices into the ZIP.
With `-NoBuild`, build the launcher first. The `.cmd` scripts still work.
