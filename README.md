# Rayman Raving Rabbids • PS Vita static recompilation experiment

**0.02 is a diagnostic build. It cannot start the game.** It runs eight small integer functions translated from the Steam PC executable and checks two files. No game assets are bundled.

## Test on Vita

1. Install RRR-Test-0.02.vpk with VitaShell. Title ID is RRRV00001.
2. Create `ux0:data/rrr_data/` and copy the following files from your extracted Steam installation. Keep the names and subdirectory as shown.

| Path relative to rrr_data | Bytes | Purpose |
| --- | ---: | --- |
| Rayman4.bf | 852037632 | Main archive check, expects BUG followed by a zero byte |
| video/intro.bik | 6230056 | Optional movie check, expects BIK |

3. Launch RRR Recomp Test. Expect PASS and an OK for each matching file. START exits. If a check fails, compare the exact path and size. Please include a screen photo and Vita model when reporting results.

The arithmetic test runs even with no data. File checks only inspect size and signature. They cannot detect corruption elsewhere. No Windows DLLs, EXEs or DirectX installers are needed on the Vita. Retain the full PC installation for future work.

## Build from your own copy

Use Linux with Python 3.9+ and VitaSDK including its common debugScreen sample. Set VITASDK to the SDK root. Run from the repository root.

```sh
sh build.sh "/path/to/Jade_enr.exe"
```

The supported executable is 4567040 bytes with SHA-256
`409eaf7588a12c8ce96c69060b6f0c036a924e4e202efc8ee00425fd065550e9`.
Other builds are rejected because the offsets are specific to this version.
The script generates lifted.h locally and produces RRR-Test-0.02.vpk. Keep generated files and commercial data out of source control.

## Scope and validation

lift.py decodes selected x86 functions that load a single stack argument, apply unsigned arithmetic, shifts or masks and return EAX. VitaSDK compiles the generated C into native ARM code. The harness compares each result against a reference expression for 4096 inputs. It does not emulate the PC or test the original executable at runtime.

For a host check after generation, run `cc -O2 main.c -o host && ./host` in a directory containing Rayman4.bf. Missing or mismatched main data gives a nonzero exit status. Host arithmetic checks passed, and the package passed ZIP integrity checks. Physical Vita testing is pending.

Remaining work includes translating control flow and memory access, implementing game initialization and Windows services, mapping Direct3D 9 rendering to Vita graphics, handling sound and controls, reading archive contents and decoding Bink video. The data requirements for gameplay remain undetermined.

## Startup fix in 0.02

Both hardware dumps from 0.01 stopped at module offset 0x1AC0 in _init_vita_heap before main. The code used a fixed address for _newlib_heap_memblock even though the Vita loaded the module at different addresses. The build now retains relocation records with -Wl,-q and uses -Wl,-z,nocopyreloc as in the VitaSDK toolchain. Keep these flags for future builds.

Install over 0.01 with the same title ID. Existing data files can stay in place. The first expected line ends in 0.02. If startup still fails, capture the new dump. Hardware confirmation is pending.
