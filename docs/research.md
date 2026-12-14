# Research goals and evaluation

An agent looking at a screen can read a chat message or see an object in a game. The pixels alone can leave out which account sent the message or where the object will appear when the camera moves. RenderGraft studies how to associate an on-screen object with the application data that identifies it at draw time.

The engineering goal is a reusable Windows instrumentation core, a graphics layer for each rendering API, and a small adapter for each application. The adapter supplies the application-specific state. The research also asks whether a language model can help a developer find and verify the fields a new adapter needs.

## Current examples and planned testbed

| Application | What it contributes | Status |
| --- | --- | --- |
| Telegram Desktop 7.5.1, Windows x64, Qt 6.12.0 | Sender identity determines which message content and static history avatars to mask. The adapter identifies the [supported executable build](../src/rgf/integrations/telegram/internal/build.hpp). | Working preview |
| Far Cry 3, Windows x86, Direct3D 11 | The camera and object positions determine where the overlay draws boxes on a frame. The executable is `farcry3_d3d11.exe`. A specific binary revision still needs to be recorded for timing runs. | Working single-player example |
| Steam Doom 3 1.3.1, Windows x86, OpenGL | Native camera and entity bounds drive enemy ESP through the original engine's rendering and input hooks. | Working single-player example |
| Steam The Talos Principle build 440323, Windows x64, Vulkan | Puzzle objects, mines, and turrets use the shared Vulkan overlay with application-specific camera and bounds access. | Working single-player example |

The [project overview](../README.md#working-examples) shows how each of these four adapters changes what appears on screen. The [framework at revision `c550bca`](https://github.com/kxigor/RenderGraft/tree/c550bca9fcb99ad7dd55aa603b46a5251984d128) is a starting point for the study. The Doom 3 and Talos adapters run in the original Steam executables. The controlled evaluation experiments below remain planned.

## Related work

| Work | What it shares with RenderGraft | Question for this project |
| --- | --- | --- |
| Cradle (Tan et al., ICML 2025) uses screenshots, a keyboard, and a mouse to control software. [Paper](https://proceedings.mlr.press/v267/tan25h.html) | Both address how agents can perceive graphical applications. | Which application object produced a particular part of the screen? |
| GameHook (Krähenbühl, CVPR 2018) derives labels such as depth and segmentation from Direct3D 11 game frames. [Project and paper](https://github.com/philkr/gamehook) | Both connect data from a running game to a rendered frame. | How much of the same core can serve a game overlay and a Qt interface? |
| Frida provides dynamic instrumentation of running programs. [Documentation](https://frida.re/docs/home/) | Both can observe calls and data at runtime. | Which parts of the association between an object and its drawing belong in a reusable adapter interface? |
| Ishida, Ikematsu, and Igarashi (PACM HCI, 2024) detect which screen regions to mask during screen sharing. [Conference paper](https://iss2024.acm.org/details/iss-2024-papers/9/Designing-Privacy-Protecting-System-with-Visual-Masking-Based-on-Investigation-of-Pri) | Both can keep selected content out of view. | Can a sender-based rule distinguish messages with identical text? |
| LOHRE (Jiang et al., 2026 preprint) checks model-inferred type layouts against execution evidence. [Preprint](https://arxiv.org/abs/2611.14946) | Both use runtime evidence to evaluate a model's interpretation of program data. | Does that evidence help rank the particular field an adapter needs? |

## Hypotheses and measurements

The four experiments are planned. The first two evaluate the framework, and the other two evaluate how developers build and maintain an adapter.

### H1 · Portability

**A new application can be added without editing the shared core.** Compare the revisions immediately before and after the port. Count added and deleted source lines in the core, graphics layer, and adapter separately. Zero changed core lines supports H1 for that port.

### H2 · Frame time

**The increase in the 95th-percentile frame time fits a budget, with state reads and drawing accounting for most of the increase.** Repeat the same scene under four conditions. Start with ordinary rendering, then measure an empty frame callback, a callback that reads state, and one that reads state and draws. Rotate the order across repeats.

Report the 95th percentile in milliseconds in each condition and its percentage increase over ordinary rendering. Differences between successive levels of instrumentation estimate the cost of each addition. Set the budget after the pilot and before the main runs.

### H3 · Updates

**A masked byte pattern identifies the same function in more builds without increasing the false-match rate.** Compare exact and masked patterns for the same functions on held-out revisions of a source-built application. Use debug symbols as the independent reference.

Report the fraction of target functions uniquely identified at the correct location and the fraction of all returned locations that are wrong. Count missing and ambiguous results separately.

### H4 · Field identification

**Adding runtime observations helps the model place the correct field among its first three candidates more often.** In both conditions the same model uses Ghidra, receives the same field description, and has the same time and tool-call limits. In the second condition it also receives read-only observations from Cheat Engine.

Score a hit when one of the first three candidates matches the reference field's offset and size. Report hits out of all attempts, elapsed time, and tool calls. Count timeouts and empty answers as misses.

The first H4 pilot uses fields with known answers in a local dhewm3 build. Both conditions use a fresh session and the same model settings. Debug information stays with the evaluator. The model uses the project's Ghidra MCP fork, which can address multiple open programs. The second condition also uses the third-party Cheat Engine MCP bridge. [GhidraMCP fork](https://github.com/kxigor/GhidraMCP) · [Cheat Engine MCP Bridge](https://github.com/miscusi-peek/cheatengine-mcp-bridge)

## Recording results

For each run, record the application version and executable hash or source revision, RenderGraft commit, architecture, tool versions, build configuration, workload, and number of repetitions. Frame-time results also need the hardware, graphics settings, and baseline. For model trials, record the model version, prompt, evidence supplied in each condition, limits, ground truth, and scores per attempt. Report each measurement with the revisions and conditions that produced it.
