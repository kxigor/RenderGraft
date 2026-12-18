# RenderGraft

RenderGraft is a C++23 framework for **Windows and Linux** that links application data to on-screen content across Qt, Direct3D 11, OpenGL, and Vulkan.

In Telegram Desktop, RenderGraft can mask one sender's messages even when two people post identical text. In three single-player games, it uses the camera and object positions to keep overlays aligned as the view changes.

The Talos Principle adapter has been verified in the running native Linux game, including the Vulkan overlay, menu input, and object ESP. Its scene collection, projection, and UI are shared with the Windows adapter.

## Platform support

| Adapter | Windows | Linux | Rendering |
| --- | --- | --- | --- |
| [The Talos Principle](docs/adapters/talos.md) | x64 | Native x64 | Vulkan |
| [Telegram Desktop](docs/adapters/telegram.md) | x64 | — | Qt |
| [Far Cry 3](docs/architecture.md#far-cry-3) | x86 | — | Direct3D 11 |
| [Doom 3](docs/adapters/doom3.md) | x86 | — | OpenGL |

## Working examples

| [Telegram Desktop](docs/adapters/telegram.md) · Qt 6.12.0 · x64 | [Far Cry 3](docs/architecture.md#far-cry-3) · Direct3D&nbsp;11 · x86 |
| :---: | :---: |
| [<img src="docs/images/telegram-masking.png" width="440" alt="Purple masks cover one sender's messages while the other participant's messages remain readable.">](docs/images/telegram-masking.png) | [<img src="docs/images/esp-overlay.png" width="440" alt="Red boxes outline objects in a coastal village, with the RenderGraft menu open on the right.">](docs/images/esp-overlay.png) |
| The preview masks text, images, and static avatars. | Red boxes track objects as the camera moves. |

| [The Talos Principle](docs/adapters/talos.md) · Windows & Linux · Vulkan · x64 | [Doom 3](docs/adapters/doom3.md) · OpenGL · x86 |
| :---: | :---: |
| [<img src="docs/images/talos-overlay.png" width="440" alt="Cyan, yellow, and red boxes label jammers, sigils, and mines among brick walls in The Talos Principle.">](docs/images/talos-overlay.png) | [<img src="docs/images/doom3-overlay.png" width="440" alt="A green box marks a visible enemy in a Doom 3 corridor. Orange labels mark enemies behind walls.">](docs/images/doom3-overlay.png) |
| Jammers are cyan, sigils are yellow, and mines are red. | Labels show enemy health. Color indicates visibility. |

## Build and test

Use a C++23 compiler, CMake 3.25 or newer, Ninja, and GoogleTest for the target architecture. Windows builds use MSYS2. From the repository root, initialize the submodules once.

```sh
git submodule update --init --recursive
```

### Linux x64 · Vulkan

Install X11 and XInput2 development files and a Vulkan runtime. CMake uses compatible installed Vulkan headers or downloads the pinned version.

```sh
cmake -S . -B build/linux-vulkan -G Ninja \
  -DRGF_BUILD_LINUX_VULKAN=ON \
  -DRGF_BUILD_DLL=ON -DRGF_BUILD_INJECTOR=ON \
  -DCMAKE_REQUIRE_FIND_PACKAGE_GTest=ON
cmake --build build/linux-vulkan --target rgf_stage_talos_dll \
  talos_unit talos_input_unit talos_scene_unit \
  ui_unit render_imgui_unit render_vulkan_unit
ctest --test-dir build/linux-vulkan --output-on-failure --no-tests=error \
  -R '^(talos|talos_input|talos_scene|ui|render_imgui|render_vulkan)_unit$'
```

Start the native Steam executable `Bin/x64/Talos`, select Vulkan, and load a single-player level. Then run the launcher, which loads the adjacent `rgf_talos.so` into the running game.

```sh
./build/linux-vulkan/injector/injector_talos
```

Press **Insert** to toggle the menu and **End** or **Stop overlay** to stop the session. The [Linux Talos guide](docs/adapters/talos.md#linux-graphics) lists the supported executable and explains input, camera selection, and object ESP.

### Windows x64 · UCRT64

Use the **UCRT64** shell for Telegram Desktop 7.5.1 and the original Steam release of The Talos Principle. CMake downloads the pinned Vulkan headers on first configuration.

```sh
cmake --preset dev-debug -DCMAKE_REQUIRE_FIND_PACKAGE_GTest=ON
cmake --build --preset dev-debug
ctest --preset dev-debug
```

The [Telegram guide](docs/adapters/telegram.md#run-the-preview) explains how to select a sender for the 15-second preview. The [Talos guide](docs/adapters/talos.md#running) lists the supported Steam build and Vulkan settings.

### Windows x86 · MINGW32

Use the **MINGW32** shell for Far Cry 3 and the original Steam release of Doom 3 1.3.1.

```sh
cmake --preset dev-debug-x86 -DCMAKE_REQUIRE_FIND_PACKAGE_GTest=ON
cmake --build --preset dev-debug-x86
ctest --preset dev-debug-x86
```

Start `farcry3_d3d11.exe`, then run `./build/dev-debug-x86/injector/injector_fc3.exe` from the repository root. Press **Insert** to toggle the menu and choose **Unload** to end the session.

The [Doom 3 guide](docs/adapters/doom3.md#input-and-controls) covers the menu, controls, and session shutdown.

GitHub Actions builds and tests Windows x64 and x86. The UCRT64 job also runs clang-format and clang-tidy with the LLVM version pinned in the [Windows CI workflow](.github/workflows/ci.yml).

## Documentation

- [Framework architecture](docs/architecture.md) explains how the adapters share rendering code and UI components while keeping application data separate.
- [Research goals and evaluation](docs/research.md) outlines experiments on how language models can help developers build and maintain adapters.

RenderGraft grew out of the Far Cry 3 project [AimbotFramework](https://github.com/kxigor/AimbotFramework). Its code is available for learning and research under the [Educational Source-Available License](LICENSE).
