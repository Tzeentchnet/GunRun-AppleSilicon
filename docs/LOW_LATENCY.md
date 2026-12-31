# Low latency: NVIDIA Reflex, AMD Anti-Lag 2 and Apple

Would any of them make GunRun answer a button sooner? Looked at on 30 December 2026, on top of 1.0.4.

**No.** They shorten a queue that GunRun doesn't have. What does help is their main idea, reading the controls as late as
possible. 3, 4 and 5 already did that. 1, 2, 2 Turbo and X only did with an option under Less input lag on. On this branch
they always do.

## What the three do

| | How it helps | Needs |
|---|---|---|
| [Reflex](https://developer.nvidia.com/performance-rendering-tools/reflex) | empties the queue of pictures waiting for a busy graphics card, and starts each frame as late as possible | Windows and NVAPI, or Vulkan with [`VK_NV_low_latency2`](https://docs.vulkan.org/refpages/latest/refpages/source/VK_NV_low_latency2.html) |
| [Anti-Lag 2](https://github.com/GPUOpen-LibrariesAndSDKs/AntiLag2-SDK) | the same: it waits just before the game reads the controls | Radeon RX 5000 or newer with DirectX 11 or 12, or Vulkan with [`VK_AMD_anti_lag`](https://docs.vulkan.org/refpages/latest/refpages/source/VK_AMD_anti_lag.html) |
| Apple | has nothing like it. [`CAMetalDisplayLink`](https://developer.apple.com/documentation/quartzcore/cametaldisplaylink) starts a frame in step with the screen | macOS 14 |

## Why they don't fit

- **No queue.** A frame of 1 or X takes 2 to 4 ms of a 16.9 ms frame. The rest is waiting for the board's clock. NVIDIA
  names games held up by the graphics card as the case Reflex is for.
- **Few would get it.** The games draw with SDL, OpenGL or Vulkan, depending on the game and the settings. Neither maker
  lists OpenGL, which draws the shaders.
- **We can wait ourselves.** The program sets the pace, so it knows when the next frame is due. That needs no driver and
  works on every system.

XX is the one game with a real load on the graphics card. It wasn't tried here.

## Measured

On an Apple M5 with its own 60 Hz screen.

**From reading the controls to handing over the picture**, 1,379 pictures each, 16:9, played from recorded keys without a
window:

| | 1.0.4 | This branch |
|---|---|---|
| 1 | 17.6 ms | 2.4 ms |
| X | 17.5 ms | 3.8 ms |
| X with 60fps | 17.5 ms | 5.9 ms |

**From there to the screen**, in full screen, from a small Metal program that shows plain colours at the game's pace:

| | |
|---|---|
| V-Sync off (the usual setting) | 3.5 ms |
| V-Sync on, 3 pictures in turn | 24.4 ms |
| V-Sync on, 2 pictures in turn | 24.3 ms |
| `CAMetalDisplayLink` | 33.0 ms |

So V-Sync off is already the quickest way on a Mac. `CAMetalDisplayLink` would also run the games at the screen's 60 Hz
instead of the board's 59.19.

## The change

`window_frame` in `games12/window.c` reads the controls after the wait for the next frame, not before it. With an option
under Less input lag on, it did so before.

- A press reaches the game exactly one picture sooner. With the same keys given one picture later, 1, 2, 2 Turbo and X show
  the same pictures as before (frames 700 and 1450).
- `mac_check.py`: 1, 2, 2 Turbo and X are the same as on Windows.

**Not tried:** Windows, Linux, a real pad, CRT output, and a screen with a variable refresh rate.

## What could come next

- **6:** "Read the buttons later" does the same there and is off by default. It could be on where the computer is fast
  enough. It has to guess how long a frame's work takes, so it can make a picture late. Not measured here.
- **V-Sync:** say in its description what it costs. It was about 20 ms here.
