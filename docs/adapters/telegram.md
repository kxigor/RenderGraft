# Telegram Desktop adapter

The adapter masks content from a selected sender in Telegram Desktop **7.5.1 for Windows x64**, which statically links **Qt 6.12.0**. It uses the sender ID attached to the message, so two people can post identical text and only the selected sender's copy is masked. The preview changes what the local client draws. The messages stay in the chat.

## Run the preview

Use the [UCRT64 build environment](../../README.md#build-and-test). From the repository root, configure the adapter with the numeric Telegram user ID of a participant in your test chat.

```sh
read -r -p "Numeric Telegram user ID: " sender_id
cmake --preset dev-debug -DRGF_TELEGRAM_MASKED_USER_ID="$sender_id"
cmake --build --preset dev-debug
```

The selector is a positive decimal user ID. Usernames, phone numbers, and Bot API chat IDs are different identifiers. CMake keeps the selected ID in the local build cache. The default value `0` makes the adapter report the missing selection and unload.

Open the supported client and show a group chat containing messages from the selected participant and someone else. Run the launcher from the repository root.

```sh
./build/dev-debug/injector/injector_telegram.exe
```

For 15 seconds, purple rectangles cover the selected sender's content while other participants' messages remain visible. At the end, the adapter removes its hooks, requests a repaint, and unloads while Telegram keeps running. [Test chat screenshot](../images/telegram-masking.png)

## Masking coverage

| Element | What the preview displays |
| --- | --- |
| Message text | Masks all text runs drawn for the selected message, including names, timestamps, and reply previews. The original text draw runs before the mask. |
| Images inside messages | Replaces the original image or pixmap draw with a mask. This includes media thumbnails, decorative images, and snapshots drawn through the same message path. |
| Static history avatars | Masks the selected owner's photo or generated initials in ordinary message history and forum topics. Static fallback frames are included. |
| Other avatars | Sidebar, header, and profile avatars remain visible. Ready animated-avatar frames also remain visible in history. |

For a forwarded message, the selector uses the sender recorded on the displayed message. Anonymous and channel posts identify the model peer available to Telegram. Hidden forwarding authors without a native peer ID fall outside the filter. Changing a username leaves the numeric selector valid.

## Rendering and diagnostics

The [DLL entry point](../../dll/telegram/dllmain.cpp) delegates to the [Telegram adapter](../../src/integrations/telegram/adapter.cpp). The adapter validates the build-time setting and passes its [private diagnostic callback](../../src/integrations/telegram/internal/diagnostics.cpp) to the rendering probe. The adapter and its report writer are built only when `RGF_BUILD_DLL` is enabled.

The [unit tests](../../tests/unit/integrations/telegram) link the [Telegram library](../../src/integrations/telegram) directly. It contains the rendering probe and the [supported build profile](../../src/integrations/telegram/internal/build.hpp). Two references for the rendering path are the [Telegram Desktop v7.5.1 source](https://github.com/telegramdesktop/tdesktop/tree/v7.5.1) and the [Qt widget documentation](https://doc.qt.io/qt-6/qwidget.html).

- **Message context.** `MessageRenderHook` copies the message ID, dialog peer, model sender peer, and outgoing flag into an immutable `MessageInfo`. This preserves the active message across nested draws. `MessageSenderFilter` compares the full typed sender ID. The dialog and message IDs identify a message within one account, and temporary IDs can change after sending. When the metadata is unavailable, the original drawing proceeds and the probe counts the failure.
- **Raster drawing.** The text callback runs after the original draw. For images, its return value selects either the replacement or the original draw. The probe handles rectangle and point overloads, tiled pixmaps, and device-pixel scaling on the current message painter. Other paint engines continue their own draws, including cache construction.
- **Avatars.** Telegram paints history avatars after the message pass. `AvatarHook` supplies the owner during the avatar paint call. `HistoryImageHook` uses the matching history widget's original paint function and replaces the final image for a selected owner. Telegram still generates the cached avatar and determines placement, shape, clipping, and right-to-left layout.
- **Lifecycle.** The probe validates the build before enabling the preview. It installs and removes the hooks on the GUI thread and requests a repaint at both transitions. It reports repaint and cleanup failures separately. Confirmed removal permits unloading even if repainting fails. Uncertain removal keeps the DLL and its callback state resident until process exit.
- **Diagnostics.** The report writer sends draw counts, mask counts, metadata and history-paint failures, and lifecycle errors to the debugger and to `rgf_telegram.dll.log` beside the loaded DLL. The log omits message contents and peer IDs.

The shared `InlineHook` binds its target and detour at creation and exposes the original trampoline. RenderGraft implements the hook and instruction relocation internally. [Inline hook lifecycle](../architecture.md#session-lifetime)

## Milestones

| Milestone | Result | Status |
| --- | --- | --- |
| T1 | Load the adapter, record diagnostics, and unload while Telegram keeps running. | Done |
| T2 | Identify the supported build's Qt rendering path and verify it in the running client. | Done |
| T3 | Draw a test marker and restore normal rendering after removing the hook. | Done |
| T4 | Identify which image and avatar operations belong to message history. | Done |
| T4a | Associate text drawing with its message, dialog peer, model sender, and outgoing flag. | Done |
| T4b | Mask message text selectively by Telegram user ID. | Done |
| T4c | Apply the same sender filter to raster images inside messages. | Done |
| T4d | Filter static history avatars by owner, including initials. | Done |
| T5 | Add an on/off control and verify screen capture and restoration. | Next |
| T6 | Separate the shared Qt and instrumentation code from Telegram state, signatures, and masking rules. | Planned |
| T7 | Document the inputs, tools, proposed adapter bindings, and checks for a reproducible AI-assisted workflow. | Planned |
| T8 | Evaluate masking correctness, runtime overhead, and repeated attach/unload on a documented client build. | Planned |
