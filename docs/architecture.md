# Framework architecture

Both working adapters run inside the application whose rendering they customize. Telegram associates Qt paint operations with a message and its sender. Far Cry 3 combines game state and the current camera to place an overlay on a Direct3D 11 frame. They share Windows process, hook, and module-lifetime code. Each adapter owns its application's data layout.

## Modules

| Responsibility | Modules | Use in the current examples |
| --- | --- | --- |
| Windows resources and process access | `rgf::win`, `rgf::remote`, `rgf::process` | Manage Win32 and COM resources, find the target process, load an adapter, and read module data. |
| Hook and DLL lifetime | `rgf::hook`, `rgf::module` | Manage hooks and reversible patches, run the session callback on a worker, and unload the DLL. |
| Direct3D 11 graphics | `rgf::render`, `rgf::app`, `rgf::math` | Manage the game session and per-frame callback, project world coordinates onto the screen, and draw the overlay. |
| Qt graphics | `rgf::qt` | Work with widgets, raster text, and image painting in the Telegram example. |
| Application data and behavior | `rgf::integrations::fc3`, `rgf::integrations::telegram` | Interpret camera and entity data or associate paint operations with Telegram messages and avatar owners. |
| Game features and controls | `rgf::esp`, `rgf::aimbot`, `rgf::menu`, `rgf::config` | Implement entity visualization, target selection, aim assist, diagnostics, and settings for the single-player example. |

The `rgf::*` names identify C++ namespaces and CMake target aliases. Each adapter has [public headers](../include/rgf/integrations), an [implementation](../src/integrations), and a corresponding [unit test directory](../tests/unit/integrations) for implemented behavior. The [launchers](../injector) select the process and DLL for each example.

## Session lifetime

The launcher, DLL, and target process use the same architecture. Each launcher takes no arguments and looks for its DLL beside the executable. A successful load starts the adapter callback asynchronously.

The DLL entry point hands the session to `rgf::module::DllEntry`. Its worker runs `OnAttach`. In the Far Cry 3 example, `app::Run` releases the session resources and returns to that callback. Once the callback has removed its hooks and its local objects have been destroyed, the worker unloads the DLL. An unexpected exception escaping the callback ends the worker and leaves the DLL loaded. [Module bootstrap](../src/module/entry.cpp)

A `VmtHook` owns one table-slot hook. Move construction transfers ownership of an enabled hook. The type disables move assignment. A default-constructed hook has no original function, rejects setup and enable operations, and supports safe cleanup. `Enable` and `Disable` report errors that prevent a slot change. Once the slot changes, the operation reports success even if restoring page protection fails. [VMT hook implementation](../src/hook/vmt_hook.cpp)

`InlineHook` builds an executable trampoline at creation and writes a five-byte jump when enabled. The x64 jump reaches the detour through a nearby stub. The decoder supports common x86 and x64 entry instructions, including relative calls, jumps, and x64 RIP-relative operands. Creation fails for unsupported encodings, such as VEX, EVEX, or loop branches, and for entries with insufficient patch space. [Inline hook implementation](../src/hook/inline_hook.cpp)

The hook pauses the other threads in its process snapshot during each patch. If a thread is paused inside the bytes being replaced, the operation leaves the entry untouched and reports that it is busy. Callers must coordinate any threads started during the update and let outstanding calls through the detour and trampoline finish before destroying the hook.

## Current boundaries

The game session accepts an `rgf::app::Game` implementation and still installs the Direct3D 11 hook itself. The overlay and aim-assist features depend on Far Cry 3. Telegram uses the Qt raster path described in the [adapter guide](adapters/telegram.md).

The planned separation gives the core responsibility for session and event handling, the graphics layer responsibility for drawing, and the adapter responsibility for application state. Doom 3 and Quake II RTX currently have skeleton adapters. Their OpenGL and Vulkan backends are pending. How much core code a new adapter can reuse is the first [research hypothesis](research.md#hypotheses-and-measurements).

Stream and file logging also remain an open design question, including how logger instances are created, who owns them, and how they report errors.
