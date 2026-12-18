# The Talos Principle adapter

The adapter targets the original Windows x64 Steam executable, build 440323
(2019-06-07), with Vulkan selected in the game's graphics options. The layout
profile identifies `Talos.exe` with SHA-256
`f9f500f51899462cf7171ac5b737ad5b4fdf3e45b9b2f050f6ef1660139d9a38`.
`Module::Locate` checks the executable's PE identity and native code before
installing hooks. Other releases need a verified profile.

For native Linux x64 rendering, input, and ESP, see [Linux graphics](#linux-graphics).

## Running

Build in an MSYS2 UCRT64 shell with `dev-debug`. Start `Bin/x64/Talos.exe`, select
Vulkan, load a single-player level, and run
`build/dev-debug/injector/injector_talos.exe`. The launcher selects `Talos.exe`
and its adjacent `rgf_talos.dll` without command-line arguments.

Press **Insert** for the RenderGraft menu. **Object ESP** controls boxes
and labels for jammers, connectors, carriable items, fans, sigils, switches,
pressure plates, puzzle arrangers, mines, and turrets. Items sharing the engine's
generic carriable class use the label **Carriable item**. The adapter reads the
objects in the local player's current world.

Boxes and labels use the same color for each object type:

| Objects | Color |
| --- | --- |
| Mines and turrets | Red |
| Jammers | Cyan |
| Connectors | Purple |
| Carriable items | Orange |
| Fans | Blue |
| Sigils | Yellow |
| Switches and pressure plates | Green |
| Puzzle arrangers | White |

Press **End** or **Unload DLL** to end the session. Diagnostics are appended to
`rgf_talos.dll.log` beside the launcher. Loading, drawing, and unloading do not
change window focus.

## Application integration

The application profile, native layouts, object classification, and input
handling belong to `integrations/talos`. Platform-specific files use matching
`windows/` and `linux/` directories. Native offsets and function signatures live
in `include/integrations/talos/{windows,linux}/layout.hpp`; scene collection,
classification, projection, and labels are shared.

On Windows the adapter observes the transition to 2D rendering to copy the
preceding perspective camera. It selects a full-size viewport whose camera is
within 32 world units of the local player's placement;
this excludes separate views used by other rendering passes. The profile is
intended for the player's normal view.

The engine's handle registry identifies the current player and world. Class
metadata identifies puzzle objects, mines, and turrets. Native placement and
renderable bounds methods supply positions and world-space bounds through typed
function pointers.
The scene snapshot is protected by a mutex before the presentation callback
projects the boxes.

Input is collected from the game's native message handler. Raw mouse motion
drives an ImGui software cursor. While the menu is open, the adapter consumes
game input messages and clears the native key and mouse buffers. Losing focus
closes the menu.

## Vulkan rendering and reuse

The reusable backend lives in `include/rgf/render/vulkan` and
`src/rgf/render/vulkan`, exposed as `rgf::render::vulkan`. It accepts borrowed
instance, physical-device, device, queue, and swapchain handles. It owns its
ImGui context, render pass, image views, framebuffers, command buffers, fences,
and semaphores. It leaves ownership of the application's Vulkan objects with
the application.

Talos resolves Vulkan entry points into its own function table. The adapter
hooks the presentation and swapchain-destruction slots in that table. It calls
the previous entries, preserving the existing graphics-layer chain.

An overlay submission waits on the game's presentation semaphores, loads the
existing swapchain image, draws ImGui, and signals a semaphore associated with
that image. The forwarded presentation waits on this semaphore. Command buffers
and fences rotate independently of the acquired image index. Empty overlay
frames preserve the game's original presentation waits.

The caller must serialize queue access while drawing or resetting the backend.
The Talos session performs GPU cleanup in the presentation callback before
removing hooks. Swapchain destruction releases the overlay resources before
forwarding the game's destruction call. The DLL worker waits for cleanup and
outstanding callbacks, then returns to the bootstrap for unloading.

The backend loads Vulkan entry points dynamically. Dear ImGui's Vulkan
renderer comes from the existing submodule. On Linux, CMake looks for an
installed VulkanHeaders package compatible with 1.4.321. If the headers
are unavailable, CMake fetches the same pinned v1.4.321 archive as on Windows.

## Linux graphics

On Linux x64, `RGF_BUILD_LINUX_VULKAN=ON` enables the rendering libraries and
the native runtime adapter.
`rgf::render::vulkan` draws into a Vulkan frame supplied by the caller.
`rgf::integrations::talos::view` provides the status display, menu, projection,
and object labels. The Linux runtime supplies presentation frames for the
native x64 executable with GNU build-id
`ae65668313bb3f3c4fe60620472595931e464c6c`. It validates the build identity and
the presentation and input call sites before installing its callbacks.

The Linux menu uses the game's X11 event queue and relative XInput2 motion.
Press **Insert** to open or close it and **End** or **Stop overlay** to stop
the session. Losing focus closes the menu and clears pending mouse input.
Autorepeat does not toggle the menu repeatedly. The menu consumes new key
and button presses and pointer motion while open. Releases still reach the
game. Movement keys held before opening remain active until released.

Object ESP reads the current player's world, class metadata, placement, and
renderable bounds using the Linux profile and System V calling convention.
The adapter captures the perspective scene during the game's indexed Vulkan
draw calls, before HUD rendering replaces its camera. It samples once per
presentation and clears stale snapshots when no eligible scene was drawn.
The foreground pass shares the player's camera origin but uses a different
field of view. Its short far plane is excluded from world ESP; the selected
world projection retains the game's current zoom.
Primary viewports may use a lower render resolution with the same proportions
as the presentation surface. Boxes are projected onto the presentation size.
The object types and colors match the Windows adapter.

Use a C++23 compiler, CMake 3.25 or newer, Ninja, LLVM, X11 and XInput2
development files, and GoogleTest. The renderer loads `libvulkan.so.1` at runtime.

```sh
git submodule update --init -- third_party/imgui
cmake -S . -B build/linux-vulkan -G Ninja \
  -DRGF_BUILD_LINUX_VULKAN=ON -DCMAKE_REQUIRE_FIND_PACKAGE_GTest=ON
cmake --build build/linux-vulkan --target talos_unit talos_input_unit talos_scene_unit ui_unit render_imgui_unit render_vulkan_unit
ctest --test-dir build/linux-vulkan --output-on-failure --no-tests=error \
  -R '^(talos|talos_input|talos_scene|ui|render_imgui|render_vulkan)_unit$'
```

For a display-only frame, bind `rgf::render::vulkan::Overlay` to the caller's
`DeviceInfo`. Given the bound overlay and a `PresentFrame`, pass
[`DrawStatus`](../../include/integrations/talos/view.hpp) as the frame callback.

```cpp
auto result = overlay.Draw(frame, []() noexcept {}, &integrations::talos::DrawStatus);
```

The badge shows the ImGui frame rate and leaves keyboard and mouse input
alone. Check `result` for errors before presenting. When it contains a
semaphore, wait on that semaphore. An empty optional preserves the original
waits. Serialize queue access and call `Reset()` before destroying the swapchain.
