# Rayman Raving Rabbids • PS Vita recompilation experiment

**0.20 enables color textures in the prison walkthrough and custom eight-song tour hub.** The PC campaign and original minigame logic are still unavailable.
The Vita reads your own Rayman4.bf directly. No commercial data is bundled.

## Install

1. Install RRR-Test-0.20.vpk with VitaShell over 0.19 (title ID RRRV00001).
2. Place the extracted file at `ux0:data/rrr_data/Rayman4.bf`. The tested file has 852037632 bytes and CRC32 6102E90B. No video, EXE, DLL or additional data is needed on Vita.
3. Launch RRR Recomp Test. Startup checks run automatically. The cell starts in TEX mode when the texture bank loads. Press Circle for Dance Floor. From the song list, Triangle opens the archive. Press Cross on entry 171 for the model viewer or 168 for the logo.

## 0.20 texture test

This build keeps the 0.19 tour save. SELECT cycles through the map, performance display and hidden HUD. Square compares textured and flat shading. Check the floor while moving, look at the walls with the right stick and use Triangle to inspect the three static cameras. Press Circle for free play or START for the current challenge. Returning to the room resets textures to on.

The room uses palette colors from the archive and averages source texels when shrinking images. The chosen materials remain experimental. Rayman still uses approximate solid colors. This is a partial test of the existing scenes. Original story progression, PC menus, game scripts and the complete level set are unavailable.

After generating both headers, run this test with Rayman4.bf in the working directory. It compares 16 views with textures off and on and writes the initial textured view.

```sh
cc -O2 texture_test.c -lm -o texture_test
./texture_test > cell.ppm
```

## 0.19 Vita tour

Follow the cyan player marker to the gold checkpoint on the map. Press Cross there or START anywhere to open the current song. Cross begins and Circle returns to the cell. Hit L and R as notes reach the rings. START pauses during a song. Circle while paused abandons that attempt. Score 70% to advance. Cross retries a failed stage. After eight clears the final screen shows the sum of stage percentages out of 800.

Completed stages resume from `ux0:data/rrr_data/tour-v1.sav`. After finishing, START in the cell starts a new tour. Clearing its first stage replaces the previous tour save. Free play keeps its own records. Square toggles room textures for the current visit. The song preview uses the existing dancer graphics. This native mode connects the existing cell and rhythm tests. It does not execute the PC story or unlock the original minigames.

Run `cc -O2 tour_test.c -lm -o tour_test && ./tour_test` after generating both headers with the archive in the working directory.

## 0.18 static recompilation branch

The default branch preserves 0.16. This branch adds an independent JADE generator inspired by the separation of generator and host runtime in [repentogxm](https://github.com/0xl0cal/repentogxm). No Isaac source or game data is used. This is a startup test. The walkthrough continues to use native C. The PC entry point, original game loop, Windows imports and Direct3D backend are not running.

Use Python 3.9+, GNU objdump with pei-i386 support and a C compiler. From the repository root, run

```sh
python3 engine/generate.py "/path/to/Jade_enr.exe" generated
cc -O2 engine/test.c -o guest_test
./guest_test
```

The generator pins the executable hash and scans the .text disassembly. It creates generated/guest.inc, generated/targets.tsv and generated/coverage.json locally. Keep generated files private. Compare the summary with [the baseline](engine/coverage.json). The Vita build runs both generators.

| Scan and host test | Result |
|---|---:|
| Direct call sites inside .text targeting .text | 74,149 |
| Distinct targets | 5,144 |
| Targets emitted as C | 365 |
| With conditional branches | 106 |
| With nested direct calls | 20 |
| Direct sites referring to emitted targets | 4,179 |
| Returned to synthetic caller | 184 |
| Unresolved in synthetic test | 181 |

0.17 emitted 231 targets and 118 returned on the synthetic probe. Branch and call counts can overlap. A linear scan can misclassify data as instructions and misses indirect-only targets. Counts measure neither complete functions nor gameplay progress. Seven arithmetic checks overlap the earlier translator.

The generator follows linear instruction sequences up to 64 instructions with labels for local conditional jumps. It fuses adjacent TEST or CMP and supported signed, unsigned and equality branches. It rejects jumps outside decoded boundaries and removes callers with missing direct callees until the set is closed. No general flag register, indirect calls, floating point or Windows imports are implemented.

The runtime models eight integer registers, synthetic stack and low memory and up to 32 zero-filled data pages per probe. It checks nested return addresses and limits nesting to 12 calls with a shared budget of 2,048 calls and branch-label visits. Discard state after a fault. A synthetic return only means one input reached the caller. Real objects and global initialization are missing.

Startup checks seven arithmetic results across 4,096 inputs each, stores, invalid addresses, name lengths 0 through 64 and a two-node lookup through 0x41c9f0 → 0x704040 → 0x705b50. A deliberately circular list must stop at the budget. The newly generated loop at 0x428580 runs during indexing on 2,528 real names alongside the legacy specialization and native strlen. This exercises the new translator on real data while the archive parser remains native.

Expected host results are 365 emitted, 184 synthetic returns, 181 unresolved and PASS. Only 0.18 waits for Cross after archive validation. The 0.17 tester saw 29 FPS in PAR TEX THIRD. No renderer changes are intended here.

## 0.16 parallel rendering test

The 0.15 hardware screenshot showed 20 FPS and 30 ms of scene work in textured third person. The time outside the scene timer included display synchronization and copying. The screenshot alone cannot identify how much each cost.

This build requests user core 1 for the character and core 2 for display output. The main thread renders the room. A depth comparison combines the layers, with the room winning ties. The display worker owns the completed canvas until it has copied it. The next frame can render during that interval. Both workers stop before the menu opens.

- PAR means both workers started. SAFE means at least one task runs synchronously because worker setup failed.
- DRAW is the average elapsed time for scene work, including the character join and excluding stalls for the previous canvas.
- WAIT measures the display worker's wait for vblank. COPY measures scaling and writing the framebuffer. All three are rounded milliseconds. Their intervals can overlap, so adding them does not give frame duration.
- Walk and rotate for several seconds in TEX / THIRD, then press R to compare FIRST. Check for tearing and use Circle to verify return to the menu.

The 768-frame host comparison against 0.15 was pixel-identical. Vita scheduling, frame rate and frame pacing require a hardware test.

## 0.15 performance test

The 0.14 Vita screenshot showed 19 FPS in TEX / THIRD. To compare, walk and turn for several seconds, then press R to repeat in FIRST. The HUD rounds FPS to the nearest integer. MS measures mean CPU milliseconds from the movement update through scene drawing, excluding the HUD, display wait and framebuffer copy. Hardware results for 0.15 are pending.

The camera and movement queries now use an XY grid of candidate wall triangles with a full-scan fallback. Projection runs once per vertex. Shared clip flags reject triangles outside the view and allow fully near-plane-safe character triangles to skip clipping. Resolution, character detail and texture mode are unchanged.

On the development host, 768 frames matched the 0.14 scene canvas byte for byte. Median CPU time across three runs fell from 0.571 s to 0.505 s. The benchmark excludes Vita presentation and input. After generating lifted.h and placing Rayman4.bf here, run

```sh
cc -O3 -fno-math-errno cell_bench.c -lm -o cell_bench
./cell_bench
```

An optional output filename writes raw frames for comparison (401,080,320 bytes). Use a fresh path. The cell regression also compares 4,096 grid queries with a full scan.

## Controlling Rayman

Use the left stick for camera-relative movement. The right stick orbits the player. R toggles THIRD and FIRST. Cross resets the player and camera. The camera shortens its distance near obstacles and temporarily switches to first person in tight spaces. If the character cannot load, the walkthrough starts in first person.

Bank 1002 contains the basic player object at record 1146. The test assembles eight pieces from records 956, 973 (also mirrored for the second shoe), 989, 1010, 1029, 1042 and 1141. The assembled mesh has 1,198 vertices and 2,300 triangles. Mesh assignments, attachment offsets and colors are approximate. The stride uses procedural part movement. Original character materials, animation playback, player scripts, spawn rules and level transitions remain unresolved.

The host regression exercises 64 additional camera angles with moving limbs and a close-wall fallback. On hardware, compare THIRD and FIRST while walking at the same location. The 0.13 first-person test held 29 FPS with textures on and off on the tester's Vita.

## Cell walkthrough

Use the left stick to walk and strafe, and the right stick to look around. Cross resets the player and camera. SELECT toggles the controls and FPS display. Circle opens the song list. To return to the cell, relaunch or press Cross on archive entry 1001.

Square switches between the experimental texture preview and flat shading. Triangle cycles through three fixed camera views and back to walking. Cross returns to the starting position. For a hardware comparison, stand at the starting point and compare TEX and FLAT FPS after two seconds each. The 0.12 tester reported a stable 29 FPS.

The loader matches eleven world references from entry 1001 to bank 1002. It reads the floor, shell, curtain, toilet and chain from records 2896, 2903, 2906, 2909 and 2912 with their RLI lighting. The full set has 1,203 vertices and 2,092 triangles. Placement uses GAO transforms from records 2683, 2686, 2687, 2689 and 2690 relative to the shell. The prop associations are inferred from record order, names and geometry.

The renderer clips triangles at the near plane and interpolates UVs with perspective correction at 240 × 136. TEX uses palette colors from images 224, 70, 3 and 129 in bank 1016 with approximate material assignments and vertex lighting. Original palette links and surface assignments remain unverified. FLAT is the fallback if the texture bank fails.

Walking uses floor sampling and approximate torso-height checks against the shell and toilet. Bounds reject distant triangles before intersection. The starting position is inferred. Camera records 3174, 3527 and 3618 supply static viewpoints with an inferred forward axis. Some views show mostly floor or incomplete geometry. Original camera scripts, player spawn, doors, full furnishings, collision logic and progression are still missing. No new PC routines were translated for this build.

After generating lifted.h and placing Rayman4.bf in the working directory, run the host test to check 32 angles in each shading mode, three archive camera views, wall detection and bounded movement. It writes a PPM preview to standard output.

```sh
cc -O2 cell_test.c -lm -o cell_test
./cell_test > cell.ppm
```

## Dance Floor

Eight songs use cue times from the Steam audio files. The dancer uses archive meshes, textures and motion tracks. The lane patterns, scoring and menus are new Vita code. Music runs on a separate thread and the playfield follows the submitted audio sample count.

- Up and Down select a track. Square switches Normal and Hard. Cross starts. START exits from this list.
- Hit cyan notes with L or D-pad Left and pink notes with R or Cross as they reach the rings. Gold notes on Hard need both sides together.
- Within 75 ms earns 100 points. Within 155 ms earns 60. A wrong side or missed note breaks the combo. Earn 70% of possible points to clear.
- START pauses or resumes. Circle while paused returns to the list. At results press Cross to retry or Circle for the list.
- Left and Right on the list adjust timing by 10 ms up to ±150 ms. Positive values delay the targets relative to the music. This adjustment lasts until exit.
- Best whole percentages are saved per song and difficulty in `ux0:data/rrr_data/dance-v1.sav`.

After generating lifted.h, run these checks with Rayman4.bf in the working directory.

```sh
cc -O2 dance_test.c -lm -o dance_test
./dance_test
```

Host checks decoded all eight tracks and tested 3,136 notes across 16 charts, including replay resets, timing windows and misses. On Vita, check sync at the beginning and end of a song, pause and resume, then relaunch to verify the best score. Hardware performance for Dance Floor is pending.

## Archive animation preview in 0.10

The viewer opens on BF 271. R cycles credits records 271, 275, 288, 291 and 294 from entry 171, then the previous Idle, Wave, Hop and Rest previews. L pauses and resumes. While viewing an archive record, Up and Down pause and step one tick forward or backward. START changes the playback rate from 30 to 15 to 60 ticks per second. These are preview rates. The original timing has not been verified. SELECT switches between Adaptive and Full rendering.

Each selected record supplies 13 rotation tracks and one pelvis translation track. The reader validates key counts, durations and ranges. It reconstructs a positive quaternion scalar, interpolates the shortest arc with normalized linear blending and linearly interpolates pelvis motion. The renderer combines the upper-body rotations with the mesh bind transforms and applies the normalized skin weights.

This is a partial reconstruction. The hierarchy, track assignments and vertical offset are inferred. Feet follow the pelvis, ears follow the head and fingers follow the hands. Some costume pieces may intersect. The four earlier modes remain procedural or static. The viewer has no collision checks. The executable references ZDE tests and foot ZDM data, but the loader has no verified collision shape mapping.

To run the host regression after generating lifted.h, place Rayman4.bf in the working directory and run the following commands.

```sh
cc -O2 pose_test.c -lm -o pose_test
./pose_test
```

The test samples 64 times per mode per body and checks 252 rendered views across all four resolutions. 

## Performance

Adaptive mode starts enabled. During motion it uses 272 × 232 at ordinary zoom and 182 × 155 for close-ups. Two consecutive renders above 28 ms reduce detail by one step, down to 136 × 116. Twelve consecutive renders under 12 ms allow a step back up within the zoom limit. Pausing motion and releasing both sticks restores 544 × 464. Models 1–3 skip back-facing triangles in adaptive motion. Fine edges may look softer while moving.

Select toggles Full mode, which stays at 544 × 464. Hold the left stick for at least one second to compare FPS at the same zoom. The readout shows the last motion average and the internal resolution at the end of that interval.

The scanline renderer interpolates reciprocal depth and texture coordinates across covered pixels. In 28 full-detail host comparisons with 0.07, at most three pixels per frame changed. Host tests exercised all seven bodies at all four resolutions. The 0.10 hardware tester reported 60 FPS in Adaptive and 30 FPS in Full without zoom.

## Model viewer

| Control | Action |
| --- | --- |
| Select | Switch adaptive and full resolution |
| R | Next archive or procedural motion |
| Up / Down | Step archive ticks |
| START | Change archive tick rate |
| L | Pause or resume |
| Left stick | Orbit and tilt |
| Right stick up/down | Zoom |
| Left / Right | Cycle seven body meshes, including detail variants |
| Square | Cycle four body textures |
| Triangle | Toggle the temporary iris effect |
| Cross | Reset camera |
| Circle | Return to archive |

The native C software renderer uses a 544 × 464 viewport inside the Vita display, perspective-correct UV interpolation and a depth buffer. The credits data in entry 171 contains separate body and eye meshes. Each supported body record has 22 bone records. Rest bypasses deformation to show the stored pose. The seven offsets are specific to this Steam build.

Texture choices from bank 185 are manual previews. The eye geometry is original. The blue iris effect is procedural. Unresolved costume materials on bodies 4, 5 and 7 and all of body 6 use matte shading. Some components can intersect. This viewer does not run the original game loop.

Host tests exercised all seven bodies across four camera and texture settings with address and undefined behavior sanitizers. The 0.06 viewer ran on hardware with reported slow rotation.

## Archive controls

| Control | Action |
| --- | --- |
| Up / Down | Previous / next entry |
| Left / Right | Jump 10 |
| L / R | Jump 100 |
| Triangle | First world list |
| Square | First sound |
| Select | Next known texture bank, wrapping to 168 |
| Cross | Open a texture bank or play a sound |
| Circle | Stop playback and return to browsing |
| START | Return to Dance Floor |

Press once per move. During audio playback only Circle is handled. If startup fails, check the path and file size. For an audio issue, include the entry number and whether playback stopped or sounded distorted.

## Texture viewer

Press Left or Right to browse and L or R to skip ten. Circle returns to the archive. Press Select there to advance to the next known bank and Cross to open it. Try 168, 185 and 700. Audio controls are unchanged.

The viewer draws to the 960 × 544 framebuffer with aspect ratio preserved. A checkerboard shows transparency. The palette selection uses the closest compatible record by order. Some colors may be wrong. Use Up or Down to change palette, Cross to toggle alpha, Square to swap 4-bit pixel order and Triangle to swap red and blue. Changes are temporary.

The Steam build scan found 28,702 indexed image records across 97 banks, including repeats. Two translated x86 instruction sequences at 0x7CB894 and 0x7CB8BB read block lengths. These are parts of a routine, so the startup count stays at nine complete functions. A native bounded LZO1X decoder handles compressed chunks up to 512,000 output bytes. The viewer limits expanded banks to 10 MiB. It skips unsupported records including true-color images.

Host previews confirmed the logo, font and controller sheets. The 0.05 hardware test confirmed the logo texture. Full scene transforms are still unverified.

## Build and extract on Linux

Set VITASDK to a VitaSDK installation containing the common debugScreen sample. Run with Python 3.9+ from the repository root.

```sh
sh build.sh "/path/to/Jade_enr.exe"
```

The supported executable has SHA-256
`409eaf7588a12c8ce96c69060b6f0c036a924e4e202efc8ee00425fd065550e9`.
The address map is specific to this build. Keep the relocation flags in build.sh. Omitting them caused 0.01 to crash in _init_vita_heap. Version 0.02 booted on hardware.

For the host tools, run both generators. Place Rayman4.bf in the working directory.

```sh
python3 engine/generate.py "/path/to/Jade_enr.exe" generated
python3 lift.py "/path/to/Jade_enr.exe" > lifted.h
cc -O2 main.c -lm -o host
./host obj 1 body.obj
./host list
./host banks
./host 168 1 0 logo.ppm
./host 2068 preview.wav
./host 16 world.wol
```

OBJ export accepts body numbers 1 through 7 and writes vertices, UVs and grouped faces for the body and eyes. It omits textures, materials and animation.

For PPM export use the archive entry, one-based image number, mode (0 through 7) and a new filename. Mode bits 1, 2 and 4 toggle nibble order, opacity and red/blue swap. Extraction refuses existing destinations. Audio exports retain Xbox ADPCM encoding. Other exports contain raw stored payloads including any padding. The two-argument extraction command preserves BIN compression.

## Implementation and tests

The index starts at 0x44 with 8-byte offset/key pairs. The name records start at 0x1911C with an 88-byte stride. The reader decodes metadata with XOR 0x66CC98B3, checks increasing aligned offsets and bounds each selected payload against its successor. Entries 0 through 6 use placeholder labels because their metadata is incomplete. World previews show up to ten reference keys.

Eight translated arithmetic routines run on 4096 inputs each. The new translation of the byte loop at 0x428580 checks the lengths of 2528 terminated names. Archive parsing, the text interface and audio are native C. Original PC gameplay and scene handling remain unfinished.

The host checked 2535 entries and decoded 5771338 blocks across 467 standalone 24 kHz sounds. Mono entry 2068 and stereo entry 2300 matched the first 64 frames of each FFmpeg-decoded block. 
## Audio changes in 0.04

Version 0.03 played audio on hardware, with reported roughness on entry 2168. The 0.04 hardware retest sounded good on that entry. Square still selects 2068.

- Preload the selected compressed track into a 16 MiB heap before playback. The 12 MiB track limit covers all 467 tested sounds. Buffering may briefly delay playback.
- Convert 24 kHz to 48 kHz with a 32-tap Kaiser-windowed sinc interpolation phase and a delayed original phase. Filter history persists across packets.
- Alternate output buffers, fade over 5 ms at the edges and reduce gain from 50% to 37.5%.
- Host test on entry 2168 measured power above 13 kHz relative to power below 10.55 kHz at about -53 dB, compared with -18 dB for sample repetition. This measures a digital artifact. The cause of the reported distortion on the console remains unconfirmed.
