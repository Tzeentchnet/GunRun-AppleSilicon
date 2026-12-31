# What a Mac could do for GunRun

Which features of Apple silicon and macOS are worth adding? Looked at on 30 December 2026, on top of 1.0.4, on a
MacBook Air (M5, 60 Hz screen, macOS 27.2.1). The first two are in on this branch, the rest is only a study.

| | Worth it? | Why |
|---|---|---|
| Less busy waiting in 3, 4 and 5 | **Yes, done** | 0.1 to 0.9 W instead of 4 to 5 W, and the pictures come nearly as evenly |
| Game Mode | **Yes, done** | it comes on by itself now that each game is a small app of its own |
| HDR | **Yes, the most work** | the way the other systems do it works on a Mac too |
| Shaders by Metal | Later | the same picture, but OpenGL is fast enough |
| Video recording by the Mac's own encoder | Hardly | it saves about 7% of one core while recording |
| Exact timers for the wait between frames | No | already even in a real window |
| Pictures in between by Apple's AI | No | they blur the pixels, and 60fps already makes real ones |

## Less busy waiting in 3, 4 and 5

**Processor between frames** was on **Full** in 1.0.4: the game keeps a core busy until the next frame is due. That is
meant to keep the clock up. A MacBook Air has no fan, and on a battery the power counts.

Metal Slug 3 in a window, run-ahead off, two runs of each at 400 wide and one at 320 (Off only at 400; the time
between pictures from one run at 400):

| | One core busy | Power, the game alone | Time between pictures (the middle 90%) |
|---|---|---|---|
| Full (1.0.4, and still the default elsewhere) | 99 to 101% | 4.1 to 4.7 W | 16.8 to 17.0 ms |
| Light | 31 to 41% | 0.1 to 0.9 W | 16.6 to 17.2 ms |
| Off | 36 to 39% | 0.3 to 0.6 W | 15.7 to 18.1 ms |

- **The change:** Light is the default on a Mac (`games345/features.cpp`). Other systems keep Full. A settings file
  that says `full` from before gets Light too, because no menu of GunRun has this setting, so nobody chose it there.
- **The price:** the processor does slow down when it rests. In a small test the same work took 2.9 ms after Full and
  4.9 ms after Light, so a picture can be up to 2 ms later. Light already turns into Full with run-ahead at 2 frames
  or more, or on Auto.
- To have Full back, add `keep_awake_id = busy` under `[features]` in the game's `settings.ini`.

## Game Mode

In full screen, macOS can give a game the processor and graphics first. It also asks Bluetooth controllers and AirPods
[twice as often](https://support.apple.com/en-us/105118), so they lag less.

| Metal Slug 1 in full screen | Game Mode |
|---|---|
| 1.0.4: a plain program, started by an app in the games category | off |
| the same, with the category and Apple's Game Mode keys built into the program | off |
| inside a small app of its own in the games category, opened or started by another program | **on** |

- **The change:** `tools/mac_app.py` puts each game in an app of its own, `engine/NAME.app`, with
  `LSApplicationCategoryType` and Apple's
  [`LSSupportsGameMode`](https://developer.apple.com/documentation/bundleresources/information-property-list/lssupportsgamemode).
  The launcher starts the program in there. Libraries, shaders and borders stay in `engine`.
- Started as the launcher does it, Game Mode came on in full screen for 1, 2, 2 Turbo, X, 3, 4, 5 and 6, and stayed
  off in a window (tried with 1, 3 and 6). You can turn it off in the menu bar while a game is in full screen.
- Not yet for XX: its program looks for its files beside itself. It stays a plain program.
- Not measured: how much sooner a Bluetooth controller answers.

## HDR

The launcher says that HDR doesn't work on a Mac yet. The other systems show it through Vulkan
(`shared/shaders/common/slug_hdr_vk.cpp`), and [MoltenVK](https://github.com/KhronosGroup/MoltenVK) brings Vulkan to a
Mac.

A small program that opens the screen as that file does (HDR10, 10 bits a colour) and shows one bright colour worked:
MoltenVK offered the format, and in about two seconds macOS raised the screen's room above normal white from 1.0 to
**2.0**, all that this screen has. That is the number macOS gives; how a game looks in it is still to be seen.

- **The change:** the lines marked `OS` in that file and in `slug_shade_vk.h` for a Mac (the library, the window,
  whether the screen has HDR), and MoltenVK in the app (5 MB).
- **To work out:** the brightness. macOS decides how bright normal white is, and this screen has only twice that to
  give. Peak brightness and paper white have to follow the screen, or bright parts are cut off.

## Later, or not

**Shaders by Metal.** The librashader we ship can already do it. From 304x224 to 2485x1864, time for a picture:

| | OpenGL (now) | Metal |
|---|---|---|
| CRT Geom | 3.1 ms | 1.4 ms |
| CRT Royale | 3.2 ms | 2.6 ms |
| CRT Lottes | 2.7 ms | 2.6 ms |
| CRT Guest | 1.6 ms | 1.5 ms |
| CRT Light, CRT Newpixie, xBRZ, ScaleFX, Sharp bilinear | 0.3 to 1.2 ms | 0.4 to 1.2 ms |

The pictures differ by almost nothing (60 dB or more). A frame has 16.9 ms, so OpenGL is enough. Metal takes up to 3
seconds to open a shader the first time. It is the way out if Apple removes OpenGL, which it has called outdated since
macOS 10.14.

**Video recording.** At the same quality, in a test scene made from our screenshots, the Mac's encoder takes 0.2 ms of
processor time a picture instead of 1.3 ms, and the file is about a sixth smaller. Ours is light already and works the
same on every system.

**Exact timers.** Without a window, a wait on a Mac ends 2 to 3 ms late, and a timer marked as critical ends on time.
In a real window Metal Slug 1 is even without it (16.7 to 17.2 ms, with and without), so nothing was changed.

**Pictures in between** (`VTFrameProcessor`, macOS 26). It takes a picture as small as the game's and needs 0.5 ms,
but the result is soft, with torn letters. It also has to hold each picture back until the next one is there.

## Not tried

- An older Mac, an Intel Mac, a 120 Hz screen, a MacBook Pro's brighter HDR screen, a Bluetooth controller.
- 4 and 5 (the same engine as 3), 6 and XX. Apple's upscaling (MetalFX).
- The power of the whole Mac: the watts are what macOS counts for the game's own process.
- Saves in iCloud, Game Center, Shortcuts. As far as I know, the first two need a paid Apple developer account, and
  GunRun is signed without one.
