# RenderGraft

RenderGraft is a C++23 framework for instrumenting graphical applications on Windows. Its adapters connect what an application draws to the objects behind it. In Telegram Desktop, a message's sender determines which content to mask. In Far Cry 3, the camera and an object's position determine where to draw its bounding box.

The project explores how language models can help developers build and update application adapters.

## Working examples

| Telegram Desktop 7.5.1 · Qt 6.12.0 · x64 | Far Cry 3 · Direct3D 11 · x86 |
| --- | --- |
| [<img src="docs/images/telegram-masking.png" width="440" alt="Purple masks cover one sender's messages in a Telegram test chat. Replies from another sender remain readable.">](docs/images/telegram-masking.png) | [<img src="docs/images/esp-overlay.png" width="440" alt="Red boxes mark scene objects in a single-player Far Cry 3 frame.">](docs/images/esp-overlay.png) |
| The adapter masks a selected sender's text, raster images, and static avatars in message history. The preview lasts 15 seconds. | The adapter projects scene objects onto the screen using the current camera and draws boxes over the game frame. |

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
