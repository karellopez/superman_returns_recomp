# Vulkan on SteamOS

*English translation of [steamos-vulkan.md](steamos-vulkan.md), a note by the original author of the project
(Portuguese). The original is the reference if they differ.*

*Note added in this fork: this note describes the state of the original project's SteamOS/Vulkan branch in
December 2026, before the Linux build of the game existed. The game program has since been linked and run on Linux
in this fork; see [docs/linux/building.md](../linux/building.md).*

The Vulkan foundation and the integration tests can be built on Linux without the game files. The presenter based
on ReXGlue already compiles with the XCB surface used by SDL's X11 back end. Linking the recompiled executable still
depends on separating the capture of the game's graphics commands from the Direct3D 12 code used by the Windows
build.

The first performance target on the Steam Deck is an output of **1280 × 800** at **30 FPS**, with an interval of
about **33.3 ms per frame**. The test mode uses the same pacing control as the game's presenter.

## Build and test

The test build needs CMake 3.25+, a C++23 compiler, Vulkan headers v1.3.290 or newer, a Linux DXC with SPIR-V
support, and the XCB development headers and library. The GPU tests on Linux use `VK_EXT_headless_surface`. To also
build the presenter integrated with ReXGlue, pass `-DSR_VULKAN_REXGLUE_HEADERS=/caminho/sdk/linux-amd64/include`
(`caminho` = path) for version 0.10.0 of the SDK.

```bash
cmake -S tests/vulkan -B build/vulkan-linux -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DSR_VULKAN_HEADERS=/caminho/Vulkan-Headers/include \
  -DSR_VULKAN_DXC=/caminho/dxc/bin/dxc \
  -DSR_VULKAN_XCB_SMOKE=ON -DSR_VULKAN_GPU_TESTS=ON
cmake --build build/vulkan-linux
ctest --test-dir build/vulkan-linux --output-on-failure
```

In an X11 or XWayland session, the test below opens a 1280 × 800 window, presents frames with Vulkan and exercises
resizing, hiding and restoring. The driver may adjust the window size.

```bash
build/vulkan-linux/vulkan/sr_vulkan_smoke --steam-deck --self-test --validation
```

To measure the pacing without opening a window, run with `--headless` and save the intervals between accepted Vulkan
present calls. The CSV measures the test's pacing; it does not measure the game's rendering or the moment the frame
reaches the panel.

```bash
SR_PRESENTATION_CSV=deck-smoke.csv build/vulkan-linux/vulkan/sr_vulkan_smoke \
  --headless --steam-deck --frames=300 --validation
```
