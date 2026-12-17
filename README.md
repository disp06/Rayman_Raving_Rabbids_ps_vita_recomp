# Rayman Raving Rabbids • PS Vita recompilation experiment

**0.04 browses the Steam archive and previews sound. Gameplay is unavailable.**
The Vita reads your own Rayman4.bf directly. No commercial data is bundled.

## Install

1. Install RRR-Test-0.04.vpk with VitaShell over 0.03 (title ID RRRV00001).
2. Place the extracted file at `ux0:data/rrr_data/Rayman4.bf`. The tested file has 852037632 bytes and CRC32 6102E90B. No video, EXE, DLL or additional data is needed on Vita.
3. Launch RRR Recomp Test. The first selection is audio entry 2168 (Mus_lancerbiere2.wam). Press Cross to play. Start with low volume.

| Control | Action |
| --- | --- |
| Up / Down | Previous / next entry |
| Left / Right | Jump 10 |
| L / R | Jump 100 |
| Triangle | First world list |
| Square | First sound |
| Select | Entry 0 |
| Cross | Play selected supported sound |
| Circle | Stop playback and return to browsing |
| START | Exit while browsing |

Press once per move. During audio playback only Circle is handled. If startup fails, check the path and file size. For an audio issue, include the entry number and whether playback stopped or sounded distorted.

## Build and extract on Linux

Set VITASDK to a VitaSDK installation containing the common debugScreen sample. Run with Python 3.9+ from the repository root.

```sh
sh build.sh "/path/to/Jade_enr.exe"
```

The supported executable has SHA-256
`409eaf7588a12c8ce96c69060b6f0c036a924e4e202efc8ee00425fd065550e9`.
The address map is specific to this build. Keep the relocation flags in build.sh. Omitting them caused 0.01 to crash in _init_vita_heap. Version 0.02 booted on hardware.

For the host tools, generate lifted.h as above or run lift.py directly. Place Rayman4.bf in the working directory.

```sh
python3 lift.py "/path/to/Jade_enr.exe" > lifted.h
cc -O2 main.c -o host
./host list
./host 2068 preview.wav
./host 16 world.wol
```

Extraction refuses existing destinations. Audio exports retain Xbox ADPCM encoding. Other exports contain raw stored payloads including any padding. Packed BIN resources still require decompression.

## Implementation and tests

The index starts at 0x44 with 8-byte offset/key pairs. The name records start at 0x1911C with an 88-byte stride. The reader decodes metadata with XOR 0x66CC98B3, checks increasing aligned offsets and bounds each selected payload against its successor. Entries 0 through 6 use placeholder labels because their metadata is incomplete. World previews show up to ten reference keys.

Eight translated arithmetic routines run on 4096 inputs each. The new translation of the byte loop at 0x428580 checks the lengths of 2528 terminated names. Archive parsing, the text interface and audio are native C. The full engine, graphics, packed resource loading, game input and gameplay remain unfinished.

The host checked 2535 entries and decoded 5771338 blocks across 467 standalone 24 kHz sounds. Mono entry 2068 and stereo entry 2300 matched the first 64 frames of each FFmpeg-decoded block. 
## Audio changes in 0.04

Version 0.03 played audio on hardware, with reported roughness on entry 2168. This build opens on that entry for comparison. Square still selects 2068.

- Preload the selected compressed track into a 16 MiB heap before playback. The 12 MiB track limit covers all 467 tested sounds. Buffering may briefly delay playback.
- Convert 24 kHz to 48 kHz with a 32-tap Kaiser-windowed sinc interpolation phase and a delayed original phase. Filter history persists across packets.
- Alternate output buffers, fade over 5 ms at the edges and reduce gain from 50% to 37.5%.
- Host test on entry 2168 measured power above 13 kHz relative to power below 10.55 kHz at about -53 dB, compared with -18 dB for sample repetition. This measures a digital artifact. The cause of the reported distortion on the console remains unconfirmed.
