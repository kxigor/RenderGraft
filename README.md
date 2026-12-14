# RenderGraft

RenderGraft is a C++23 framework for Windows that links application data to on-screen content across Qt, Direct3D 11, OpenGL, and Vulkan.

In Telegram Desktop, RenderGraft can mask one sender's messages even when two people post identical text. In three single-player games, it uses the camera and object positions to keep overlays aligned as the view changes.

## Working examples

| [Telegram Desktop](docs/adapters/telegram.md) · Qt 6.12.0 · x64 | [Far Cry 3](docs/architecture.md#far-cry-3) · Direct3D&nbsp;11 · x86 |
| :---: | :---: |
| [<img src="docs/images/telegram-masking.png" width="440" alt="Purple masks cover one sender's messages while the other participant's messages remain readable.">](docs/images/telegram-masking.png) | [<img src="docs/images/esp-overlay.png" width="440" alt="Red boxes outline objects in a coastal village, with the RenderGraft menu open on the right.">](docs/images/esp-overlay.png) |
| The preview masks text, images, and static avatars. | Red boxes track objects as the camera moves. |

| [The Talos Principle](docs/adapters/talos.md) · Vulkan · x64 | [Doom 3](docs/adapters/doom3.md) · OpenGL · x86 |
| :---: | :---: |
| [<img src="docs/images/talos-overlay.png" width="440" alt="Cyan, yellow, and red boxes label jammers, sigils, and mines among brick walls in The Talos Principle.">](docs/images/talos-overlay.png) | [<img src="docs/images/doom3-overlay.png" width="440" alt="A green box marks a visible enemy in a Doom 3 corridor. Orange labels mark enemies behind walls.">](docs/images/doom3-overlay.png) |
| Jammers are cyan, sigils are yellow, and mines are red. | Labels show enemy health. Color indicates visibility. |

## Build and test

Use Windows with MSYS2, a C++23 compiler, CMake 3.25 or newer, Ninja, and GoogleTest for the selected architecture. From the repository root, initialize the Dear ImGui submodule and build in a **UCRT64** shell for the 64-bit Telegram example.

```sh
git submodule update --init --recursive
cmake --preset dev-debug -DCMAKE_REQUIRE_FIND_PACKAGE_GTest=ON
cmake --build --preset dev-debug
ctest --preset dev-debug
```

To select a sender and run the Telegram example, follow the [Telegram adapter guide](docs/adapters/telegram.md#run-the-preview).

For the 32-bit Far Cry 3 example, use a **MINGW32** shell with the x86 toolchain and GoogleTest installed.

```sh
cmake --preset dev-debug-x86 -DCMAKE_REQUIRE_FIND_PACKAGE_GTest=ON
cmake --build --preset dev-debug-x86
ctest --preset dev-debug-x86
```

Start `farcry3_d3d11.exe`, then run `./build/dev-debug-x86/injector/injector_fc3.exe` from the repository root. Press **Insert** to toggle the menu and choose **Unload** to end the session.

For Steam Doom 3 1.3.1, start `Doom3.exe` and load a single-player level, then run `./build/dev-debug-x86/injector/injector_doom3.exe`. Enemy ESP shows boxes, names, and health. Green marks visible enemies and orange marks enemies behind obstacles. Press **Insert** to open the menu, toggle ESP and aim assist, or change the capture FOV. Hold **Mouse4** to aim at a visible attacking enemy. The default capture cone is 60 degrees across, or 30 degrees from the crosshair. Press **End** or use **Unload DLL** in the menu to remove the hooks and unload. The launcher uses `rgf_doom3.dll` beside its executable. Diagnostics are written to `rgf_doom3.dll.log` in the same directory. See the [Doom 3 adapter](docs/adapters/doom3.md) for the graphics and input integration.

For the original x64 Steam The Talos Principle, build with `dev-debug`, select **Vulkan** in the game, load a single-player level, and run `./build/dev-debug/injector/injector_talos.exe`. Press **Insert** to open the menu and toggle **Object ESP**. Boxes and labels distinguish puzzle objects, mines, and turrets by type and color. Press **End** or **Unload DLL** to stop. See the [Talos adapter](docs/adapters/talos.md) for the supported build and Vulkan integration. The first configuration downloads the pinned official Vulkan headers into the build directory.

GitHub Actions builds and tests both architectures. The UCRT64 job also runs clang-format and clang-tidy with the LLVM version pinned in the [Windows CI workflow](.github/workflows/ci.yml).

## Documentation

- [Research goals and evaluation](docs/research.md) covers related work, four hypotheses, and the planned experiments.
- [Framework architecture](docs/architecture.md) describes the shared modules, adapter boundaries, and session lifetime.
- [Doom 3 adapter](docs/adapters/doom3.md) describes the OpenGL renderer and its screen-space drawing code.
- [Telegram Desktop adapter](docs/adapters/telegram.md) documents the supported client, masking behavior, and development milestones.
- [The Talos Principle adapter](docs/adapters/talos.md) describes object ESP and the reusable Vulkan backend.

RenderGraft grew out of the Far Cry 3 project [AimbotFramework](https://github.com/kxigor/AimbotFramework). Its code is available for learning and research under the [Educational Source-Available License](LICENSE).
