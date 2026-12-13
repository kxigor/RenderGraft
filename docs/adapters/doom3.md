# Doom 3 adapter

The adapter supports the original Windows x86 Steam Doom 3 1.3.1 executable and its `base/gamex86.dll`. `Module::Locate` checks both PE images and the native function entries before installing hooks. Other Doom 3 releases and engine forks need their own verified layout profile.

The launcher and DLL are built with `dev-debug-x86`. Start a single-player level and run `build/dev-debug-x86/injector/injector_doom3.exe`. The launcher selects `Doom3.exe` and the adjacent `rgf_doom3.dll` without command-line arguments.

## Rendering

The adapter hooks `idGameLocal::Draw` and captures the current player's native render view after the game submits the scene. It reads live AI entities through the game's type hierarchy, uses native `ReactionTo` to identify hostile AI, and copies physics bounds, origin, and orientation. Native `CanSee` supplies the visibility classification. The snapshot contains copied values and owned strings, so the graphics callback does not dereference entity pointers.

The [public renderer view declaration](https://github.com/id-Software/DOOM-3/blob/master/neo/renderer/RenderWorld.h), [AI reactions](https://github.com/id-Software/DOOM-3/blob/master/neo/game/ai/AI.cpp), and [Windows graphics path](https://github.com/id-Software/DOOM-3/blob/master/neo/sys/win32/win_glimp.cpp) guided the investigation. The Steam binary and the running process were checked separately with Ghidra and Cheat Engine. The verified layout lives in `include/rgf/integrations/doom3/internal/layout.hpp`.

Projection uses both native FOV values and the view's 640 by 480 virtual viewport. Positive X is forward, positive Y is left, and positive Z is up in camera space. Box edges crossing the near plane are clipped before projection. The output scales to the current client surface, including stretched resolutions.

`render/opengl/swap_hook` provides the reusable `SwapBuffers` hook factory. `render/opengl/overlay` owns a separate WGL rendering context and the ImGui OpenGL 2 backend. Every callback restores the application's WGL and ImGui contexts. Window focus is unchanged. The shared `esp/labelled_box` primitive draws screen rectangles and labels for any adapter using ImGui.

Enemy ESP starts enabled. It shows names and health, with green boxes for visible enemies and orange boxes for enemies behind obstacles. Scene snapshots expire after 250 milliseconds when the game stops producing them.

## Input and controls

Insert toggles the menu. Menu controls enable or disable ESP and aim assist and change the full capture cone from 10 to 180 degrees. The initial cone is 60 degrees. Mouse4 holds aim assist. End and the menu's **Unload DLL** button request shutdown.

The menu reads Doom 3's native key states and continuous mouse coordinates, which remain available with exclusive DirectInput. It draws a software cursor. While the menu is open, the adapter reserves subsystem bit 2 through `idUsercmdGenLocal::InhibitUsercmd` to suppress game commands. The game's session and asynchronous inhibition bits remain owned by the engine. Closing the menu, losing focus, and unloading release the adapter's inhibition.

Aim assist runs inside the native view-angle update. It selects visible enemies already targeting the player and applies a bounded turn before the game updates its delta angles. ESP also includes hostile AI that has not selected the player as its enemy.

## Lifetime and validation

The DLL worker owns the adapter session. Shutdown disables the camera, game-draw, and graphics hooks, waits for detours to finish, releases input inhibition, destroys the graphics resources, and returns to the DLL bootstrap. A cleanup failure retains the session and reports the error in `rgf_doom3.dll.log`.

Tests cover camera coordinates, native FOV scaling, near-plane clipping, menu toggle behavior, and capture-cone selection. OpenGL tests use a hidden local window to verify the actual `SwapBuffers` hook, original-function restoration, graphics-state preservation, and graphics-resource cleanup on a worker thread.
