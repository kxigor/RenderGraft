# Framework architecture

The working adapters run inside the application whose rendering they customize. Telegram associates Qt paint operations with a message and its sender. Far Cry 3 places an overlay on a Direct3D 11 frame. Doom 3 combines its native render camera and entity bounds with an OpenGL overlay. The Talos Principle draws object labels on Vulkan frames. They share Windows process, hook, and module-lifetime code. Each adapter owns its application's data layout.

## Modules

| Responsibility | CMake targets | Use in the current examples |
| --- | --- | --- |
| Shared C++ utilities | `rgf::core` | Provide pointer conversions, error categories, and [calling conventions](../include/rgf/core/calling_convention.hpp) as headers. |
| Windows resources and process access | `rgf::win`, `rgf::remote`, `rgf::process` | Manage Win32 and COM resources, find the target process, load an adapter, and read module data. |
| Hook and DLL lifetime | `rgf::hook`, `rgf::module` | Manage hooks and reversible patches, run the session callback on a worker, and unload the DLL. |
| Shared application support | `rgf::app::support` | Provide logging and callback lifetime tracking for Far Cry 3, Doom 3, and The Talos Principle. |
| Telegram adapter | `rgf::integrations::telegram::adapter` | Validate the build-time setting and write the [diagnostic report](adapters/telegram.md#rendering-and-diagnostics) for the DLL. |
| Far Cry 3 adapter | `rgf::integrations::fc3::adapter` | Create the game object and pass it to the session. |
| Far Cry 3 session | `rgf::integrations::fc3::session` | Own the Direct3D 11 session, its menu, settings access, and fault reporting. |
| Screen geometry and projection | `rgf::math` | Define screen coordinates and project world positions onto the screen. |
| Direct3D 11 graphics | `rgf::render::dxgi`, `rgf::imgui::win32`, `rgf::imgui::dx11` | Draw on the swap chain and report the overlay window and back buffer size. |
| OpenGL graphics | `rgf::render::opengl`, `rgf::imgui::opengl2` | Own a separate WGL context and restore the application's graphics state after drawing. |
| Vulkan graphics | `rgf::render::vulkan`, `rgf::imgui::vulkan` | Borrow the application's Vulkan handles, draw into acquired swapchain images, and chain overlay submissions with presentation semaphores. |
| Shared UI | `rgf::ui` | Draw labelled rectangles and the shared menu controls with ImGui. |
| Qt graphics | `rgf::render::qt` | Work with widgets, raster text, and image painting in the Telegram example. |
| Application data and behavior | `rgf::integrations::fc3`, `rgf::integrations::doom3`, `rgf::integrations::talos`, `rgf::integrations::telegram` | Interpret each application's state and data layout. |
| Far Cry 3 features and controls | `rgf::integrations::fc3::esp`, `rgf::integrations::fc3::aimbot`, `rgf::integrations::fc3::menu`, `rgf::integrations::fc3::settings` | Group the single-player example's geometry, drawing, diagnostics, and settings. |

Shared libraries live under [include/rgf](../include/rgf) and [src/rgf](../src/rgf). Each adapter has [public headers](../include/integrations), an [implementation](../src/integrations), and [unit tests](../tests/unit/integrations) for implemented behavior. The [launchers](../injector) select the process and DLL for each example.

Shared code uses the `rgf` namespace. Adapters use `integrations::<adapter>`. CMake target aliases keep the `rgf::` prefix for both groups.

| Example | Header | C++ namespace | CMake target |
| --- | --- | --- | --- |
| Shared math | [`<rgf/math/vec3.hpp>`](../include/rgf/math/vec3.hpp) | `rgf::math` | `rgf::math` |
| Qt drawing | [`<rgf/render/qt/raster_canvas.hpp>`](../include/rgf/render/qt/raster_canvas.hpp) | `rgf::render::qt` | `rgf::render::qt` |
| Doom 3 | [`<integrations/doom3/doom3.hpp>`](../include/integrations/doom3/doom3.hpp) | `integrations::doom3` | `rgf::integrations::doom3` |

## Session lifetime

The launcher, DLL, and target process use the same architecture. Each launcher takes no arguments and looks for its DLL beside the executable. A successful load starts the adapter callback asynchronously.

The DLL entry point hands the session callback to `rgf::module::DllEntry`. Its worker runs that callback. In the Far Cry 3 example, `integrations::fc3::session::Run` releases the session resources and returns to the adapter. Once the callback has removed its hooks and its local objects have been destroyed, the worker unloads the DLL. An unexpected exception escaping the callback ends the worker and leaves the DLL loaded. [Module bootstrap](../src/rgf/module/entry.cpp)

A `VmtHook` owns one table-slot hook. Move construction transfers ownership of an enabled hook. The type disables move assignment. A default-constructed hook has no original function, rejects setup and enable operations, and supports safe cleanup. `Enable` and `Disable` report errors that prevent a slot change. Once the slot changes, the operation reports success even if restoring page protection fails. [VMT hook implementation](../src/rgf/hook/vmt_hook.cpp)

`InlineHook` builds an executable trampoline at creation and writes a five-byte jump when enabled. The x64 jump reaches the detour through a nearby stub. The decoder supports common x86 and x64 entry instructions, including relative calls, jumps, and x64 RIP-relative operands. Creation fails for unsupported encodings, such as VEX, EVEX, or loop branches, and for entries with insufficient patch space. [Inline hook implementation](../src/rgf/hook/inline_hook.cpp)

The hook pauses the other threads in its process snapshot during each patch. If a thread is paused inside the bytes being replaced, the operation leaves the entry untouched and reports that it is busy. Callers must coordinate any threads started during the update and let outstanding calls through the detour and trampoline finish before destroying the hook.

## Current boundaries

The [shared application support library](../src/rgf/app/CMakeLists.txt) depends only on core and Windows utilities. Doom 3 and The Talos Principle link this library for their common services. Each owns its session and chooses its renderer independently of Far Cry 3.

### Far Cry 3

The [DLL directory](../dll/fc3) contains the entry point and the rules for the final binary. The [adapter](../src/integrations/fc3/adapter.cpp) owns the only [implementation](../src/integrations/fc3/adapter/farcry3.hpp) of [`integrations::fc3::session::Game`](../include/integrations/fc3/game.hpp). Its local game object lives for the duration of [`session::Run(Game&)`](../include/integrations/fc3/session.hpp). The [session](../src/integrations/fc3/session.cpp) knows the interface and owns the Direct3D session resources.

The [CMake rules](../src/integrations/fc3/CMakeLists.txt) build the adapter as an object library only when `RGF_BUILD_DLL` is enabled on Windows. The model, drawing code, and settings remain independent of that target. The [palette tests](../tests/unit/integrations/fc3/colour_unit.cpp) use the same compiled palette as the drawing library without linking the renderer.

The [settings](../include/integrations/fc3/settings.hpp) and [their tests](../tests/unit/integrations/fc3/settings_unit.cpp) build independently of the Windows adapter. The [menu header](../include/integrations/fc3/menu.hpp) exposes both [drawing](../src/integrations/fc3/menu/view.cpp) and [Win32 message handling](../src/integrations/fc3/menu/input.cpp). The [drawing declaration](../include/integrations/fc3/menu/view.hpp) has no Windows includes.

### Compatibility

To update existing adapter clients, drop the leading `rgf/` from integration includes and the leading `rgf::` from integration namespaces. Rebuild clients to pick up the new C++ symbol names. Keep existing CMake target names. The FC3 error category now reports `integrations::fc3`.

Qt clients should use the `rgf/render/qt/` include prefix and the `rgf::render::qt` C++ namespace. Rebuild clients after updating both. The CMake aliases `rgf::qt` and `rgf::render::qt` point to the same library.

Replace the old include paths with the headers that own the declarations. The existing CMake aliases `rgf::config`, `rgf::menu`, `rgf::app`, `rgf::aimbot`, `rgf::esp`, and `rgf::esp::draw` remain available.

| Removed include | Use instead | C++ name or namespace |
| --- | --- | --- |
| `rgf/abi/abi.hpp` | [`rgf/core/calling_convention.hpp`](../include/rgf/core/calling_convention.hpp) | Calling convention macros |
| `rgf/config/config.hpp` | [`integrations/fc3/settings.hpp`](../include/integrations/fc3/settings.hpp) | `integrations::fc3::settings` |
| `rgf/menu/menu.hpp` | [`integrations/fc3/menu.hpp`](../include/integrations/fc3/menu.hpp) | `integrations::fc3::menu` |
| `rgf/app/app.hpp` | [`integrations/fc3/session.hpp`](../include/integrations/fc3/session.hpp) | `integrations::fc3::session::Run` |
| `rgf/app/game.hpp` | [`integrations/fc3/game.hpp`](../include/integrations/fc3/game.hpp) | `integrations::fc3::session::Game` |
| `rgf/aimbot/aimbot.hpp` | [`integrations/fc3/aimbot/aimbot.hpp`](../include/integrations/fc3/aimbot/aimbot.hpp) | `integrations::fc3::aimbot` |
| `rgf/esp/esp.hpp` | [`integrations/fc3/esp/esp.hpp`](../include/integrations/fc3/esp/esp.hpp) | `integrations::fc3::esp` |
| `rgf/esp/labelled_box.hpp` | [`rgf/ui/labelled_box.hpp`](../include/rgf/ui/labelled_box.hpp) | `rgf::ui::DrawLabelledBox` |
| `rgf/render/overlay.hpp` | [`rgf/render/dxgi/overlay.hpp`](../include/rgf/render/dxgi/overlay.hpp) | `rgf::render::dxgi` |
| `integrations/fc3/module.hpp` | [`integrations/fc3/diagnostics.hpp`](../include/integrations/fc3/diagnostics.hpp) | `integrations::fc3::Diagnostics` |
| `rgf/render/qt/internal/paint_api.hpp` | [`rgf/render/qt/paint_api.hpp`](../include/rgf/render/qt/paint_api.hpp) | `rgf::render::qt` |

The FC3 namespace changes also apply to clients that already use the new headers. `ScopedHooks`, `DetourGuard`, and logging stay in `rgf::app`. The session supplies a required [surface size callback](../include/rgf/render/frame.hpp) to `Game::OnFrame` and `esp::DrawFrame`.

Use `rgf::ui::DrawLabelledBox` in place of `rgf::esp::DrawLabelledBox`. Use `rgf::render::SurfaceSize` from `<rgf/render/frame.hpp>` and qualify `BackBufferSize`, `OverlayWindow`, and `ShutdownOverlay` with `rgf::render::dxgi`.

Qt clients can use the [paint API](../include/rgf/render/qt/paint_api.hpp) without `internal/abi.hpp` or the raster and widget layouts. The [OpenGL](../include/rgf/render/opengl/overlay.hpp) and [Vulkan](../include/rgf/render/vulkan/overlay.hpp) overlays manage resources internally. The former public `opengl/context.hpp`, `vulkan/device.hpp`, `vulkan/frames.hpp`, and `vulkan/loader.hpp` have no public equivalents.

### Compiler targets and calling conventions

[`core/architecture.hpp`](../include/rgf/core/architecture.hpp) defines a marker only when the corresponding compiler condition holds. Use `#ifdef` or `defined(...)` to test it.

| Marker | Compiler condition |
| --- | --- |
| `RGF_ARCH_X86` | `__i386__` or `_M_IX86` |
| `RGF_ARCH_X64` | `__x86_64__` or `_M_X64` |
| `RGF_ARCH_GNU_I386` | `__i386__` |

The narrower marker preserves the existing rule for [calling conventions](../include/rgf/core/calling_convention.hpp). A compiler that defines only `_M_IX86` selects the 32-bit x86 branch and keeps its default calling convention.

Use `sizeof` for questions about pointer width. CMake checks the configured pointer size when a preset requests one. Each adapter owns the size and offset checks for its application's data structures.

### Header dependencies

The [Far Cry 3 umbrella header](../include/integrations/fc3/fc3.hpp) still groups the model API. For a single type, include its own header. Code that previously included `fc3/internal/structs.hpp` directly can use [`camera_basis.hpp`](../include/integrations/fc3/camera_basis.hpp), [`entity_info.hpp`](../include/integrations/fc3/entity_info.hpp), [`pawn_info.hpp`](../include/integrations/fc3/pawn_info.hpp), or [`rejection.hpp`](../include/integrations/fc3/rejection.hpp).

[`Diagnostics`](../include/integrations/fc3/diagnostics.hpp) and the [reach functions](../include/integrations/fc3/reach.hpp) have their own headers. The [trace API](../include/integrations/fc3/trace.hpp) also includes the reach declarations.

The [private FC3 headers](../src/integrations/fc3/internal) live in the adapter source tree. The [tests](../tests/unit/integrations/fc3/CMakeLists.txt) that need them get a private include path to the FC3 directory. Linking the library does not add that path to a consumer's include directories.

For Qt drawing, [`drawing_types.hpp`](../include/rgf/render/qt/drawing_types.hpp) defines `PointF`, `RectF`, and `Color` in `rgf::render::qt`. The [paint API](../include/rgf/render/qt/paint_api.hpp) provides opaque types, callback signatures, and the paint slots used by Telegram. The ABI describes Qt 6.12.0 built with MSVC for Windows x64. The adapter owns application addresses and build checks. Use `rgf::render::qt` for public types previously qualified with `internal` and rebuild clients.

The [Doom 3 menu](../include/integrations/doom3/menu.hpp) includes a small header for its own input types. Talos keeps its [Windows menu](../src/integrations/talos/windows/menu.hpp) and [Linux menu](../src/integrations/talos/linux/menu.hpp) in separate platform directories, alongside their module and scene bindings. Its native layouts use matching `windows/layout.hpp` and `linux/layout.hpp` paths. Projection uses the [Doom 3 render view](../include/integrations/doom3/internal/render_view.hpp) or the [Talos camera](../include/integrations/talos/internal/camera.hpp). Neither menu nor projection needs the full application layout.

### Graphics dependencies

Each adapter links its own [renderer](../src/rgf/render/CMakeLists.txt). Far Cry 3 uses DXGI, Doom 3 uses OpenGL, and The Talos Principle uses Vulkan. These three overlay backends share [`rgf::render::frame`](../include/rgf/render/frame.hpp), which defines the callbacks and surface dimensions without including platform or graphics headers.

Telegram uses the [Qt renderer](../src/rgf/render/qt) for widget and raster painting. Qt works independently of ImGui and the frame callback. The [Qt tests](../tests/unit/render/qt) and [Telegram tests](../tests/unit/integrations/telegram) share [drawing fixtures](../tests/unit/support/qt). Only the Qt implementation and these tests need the [raster and widget layouts](../src/rgf/render/qt/internal). Each test includes the layout it exercises.

The [DXGI overlay](../include/rgf/render/dxgi/overlay.hpp) supplies `BackBufferSize`, `OverlayWindow`, and `ShutdownOverlay`. The FC3 session passes `BackBufferSize` by reference through `Game::OnFrame` and `esp::DrawFrame`. The [diagnostic panel](../src/integrations/fc3/esp/panel_world.cpp) reads the size only when it draws the back buffer row.

The CMake target `rgf::render` still links DXGI and OpenGL together for existing consumers. It is now an interface target. Consumers that used the combined static archive directly need to link the individual backend libraries.

The [ImGui targets](../third_party/CMakeLists.txt) separate the core library (`rgf::imgui::core`) from its Win32, Direct3D 11, OpenGL 2, and Vulkan backends. Code that only draws widgets or uses draw lists links the core. The `rgf::imgui` alias still provides the Win32 and Direct3D 11 combination for existing callers.

OpenGL and Vulkan share [private ImGui helpers](../src/rgf/render/internal/gui_context.hpp) for context ownership, frame timing, and input and drawing callbacks. Each overlay tracks its own frame time and supplies its own display size. DXGI uses the ImGui Win32 backend for these updates.

The [OpenGL API](../include/rgf/render/opengl) exposes the overlay and swap callback. The [WGL context owner](../src/rgf/render/opengl/context.hpp) is private to the renderer and its test. `CreateSwapHook` accepts a typed `SwapBuffersFn` detour and returns an `InlineHook`. `Overlay::Draw` accepts the device context and callbacks for input and drawing. It restores the calling thread's WGL context and the previous ImGui context after every frame. `Reset` runs after the hooks are removed and active callbacks have finished. The backend can be reused by other Windows applications with a compatible OpenGL context.

### Shared UI and adapter responsibilities

The [labelled-box primitive](../include/rgf/ui/labelled_box.hpp) in `rgf::ui` takes a screen rectangle, a label, and a color. It depends on screen geometry and ImGui draw lists. Far Cry 3 owns its [frame drawing and diagnostic panels](../src/integrations/fc3/esp). The former `esp/internal` headers are private to this implementation.

Doom 3 and Talos use the same [menu layout and footer](../include/rgf/ui/menu.hpp). Each adapter supplies a button label and an optional keyboard hint through `MenuFooter`. `DrawMenuFooter` draws a separator, the hint when present, and the button. The adapter handles the click.

Doom 3's native camera layout, AI classification, physics access, input state, and settings remain in `integrations/doom3`. Its game-draw hook captures a scene snapshot, and its OpenGL callback projects that snapshot and calls the shared drawing primitive. The addresses identifying the Steam game-draw entry belong to this adapter. The common `SwapBuffers` hook belongs to the graphics backend. See the [Doom 3 adapter](adapters/doom3.md).

The [Vulkan API](../include/rgf/render/vulkan) exposes presentation, drawing, and errors. The [renderer](../src/rgf/render/vulkan) keeps its loader, device dispatch, and frame resources private. The [presentation types](../include/rgf/render/vulkan/presentation.hpp) describe the borrowed device, queue, swapchain, and current frame. They require only Vulkan and standard library headers. The backend owns the overlay resources. Its caller supplies the presentation frame and serializes queue access. The [Talos adapter](adapters/talos.md) provides the native function-table hooks, camera selection, object bounds, and input. How much core code a new adapter can reuse is the first [research hypothesis](research.md#hypotheses-and-measurements).

### Adapter reports

The [Doom 3](../src/integrations/doom3/internal/report.cpp) and [Talos](../src/integrations/talos/internal/report.cpp) sessions own their statistics. Each adapter formats its own records and sends them to the [shared log](../src/rgf/app/log.cpp), which appends entries.

In Telegram, the [render probe](../src/integrations/telegram/render_probe.cpp) collects counters and errors. Its [report formatter](../src/integrations/telegram/internal/report.cpp) sends status text to the supplied callback. The [DLL diagnostics](../src/integrations/telegram/internal/diagnostics.cpp) combine this text with the application details and replace the previous report.

### Open questions

Stream and file logging also remain an open design question, including how logger instances are created, who owns them, and how they report errors.

The launcher interface also needs a future ownership review: model `Run` and
`Target` as one cohesive abstraction, distinguish the target process from the
injected DLL, and make ownership explicit.
