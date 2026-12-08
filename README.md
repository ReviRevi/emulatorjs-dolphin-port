# emulatorjs-dolphin-port

**An unofficial port of [Dolphin](https://dolphin-emu.org) (GameCube / Wii) to the web**: a
RetroArch (libretro) core built from [libretro/dolphin](https://github.com/libretro/dolphin)
for [EmulatorJS](https://github.com/EmulatorJS/EmulatorJS), running in the browser with
WebGPU and a PowerPC → WebAssembly JIT.

> **Not affiliated with or endorsed by the Dolphin Emulator Project.** Please report problems
> with this port [here](https://github.com/ReviRevi/emulatorjs-dolphin-port/issues), not to
> Dolphin's issue tracker: bugs in this port are very likely not bugs in Dolphin.

> **Made with AI assistance.** Most of this port's code (the Emscripten/WebGPU/JIT changes in
> `patches/`, the scripts and the test programs) was written with Anthropic's Claude, directed,
> tested and reviewed by the repository owner. Changes were checked against test programs where
> possible (checksums with the JIT on and off), tried in real games by the owner, and written up
> in [`NOTES.md`](NOTES.md), including the experiments that didn't work. Treat it accordingly,
> and don't submit code from here to upstream Dolphin without reading their contribution rules.

Dolphin itself is the work of the Dolphin Emulator Project and its contributors; this port only
adds what it takes to run it in a browser. All credit for the emulator goes to them.

## Status

Plays GameCube games at or near full speed on a fast desktop CPU, in desktop Chrome or Edge:

- **Rendering:** WebGPU backend (Dolphin's shaders translated to WGSL with naga, off the main
  thread), hybrid ubershaders so new effects don't stall; WebGL2 fallback.
- **CPU:** Dolphin's CachedInterpreter plus a PowerPC → WebAssembly JIT (integer, floating point,
  paired singles, loads/stores, loops), compiled blocks installed in batches.
- **Threads:** dual core (CPU and GPU on separate threads), frame pipelining on 8+ thread desktops.
- **Controls:** per-game controller choice for Wii games (sideways Wiimote, Nunchuk, Classic,
  GameCube controller), analog GameCube triggers. No real Wii Remotes yet (needs WebHID).

**What CPU it needs:** speed depends on one core's speed (the emulated PowerPC runs on one
thread). A 2021 8-core laptop chip (Core i7-11800H) runs Mario Superstar Baseball and Super
Paper Mario at ~90%, Super Mario Sunshine near full speed and Twilight Princess at 60–95%; busy
areas of demanding games need about 1.7× that single-core speed (current high-end desktop
CPUs, Apple M4/M5). Phones and tablets haven't been tuned for.

## Try it

`dist/` is a self-contained test site: patched EmulatorJS + the prebuilt core +
a homebrew test program (`colorbars.dol`).

```bash
cd dist
python3 serve.py 8080        # sends the COOP/COEP headers threads need
# open http://localhost:8080/
# your own game: http://localhost:8080/?game=/path/under/dist/MyGame.rvz
```

Threaded EmulatorJS cores need `SharedArrayBuffer`, so the page **must** be served with:

```
Cross-Origin-Opener-Policy: same-origin
Cross-Origin-Embedder-Policy: require-corp
```

For nginx:

```nginx
add_header Cross-Origin-Opener-Policy same-origin always;
add_header Cross-Origin-Embedder-Policy require-corp always;
```

### Using it on an existing EmulatorJS site

1. Apply `patches/emulatorjs.patch` to your EmulatorJS checkout (or copy
   `dist/data/src/{consts.js,emulator.js,GameManager.js}`). It adds the `gamecube` / `wii`
   systems, marks the core as needing threads + WebGL2, and loads Dolphin's Sys files.
2. Copy `dist/data/cores/dolphin-thread-wasm.data` and `dist/data/cores/dolphin-sys.zip`
   into your `data/cores/`.
3. On the page: `EJS_core = "gamecube"; EJS_threads = true;`

## Dolphin source as a fork

The Dolphin changes live here as `patches/dolphin.patch` (applied by `scripts/setup.sh` to the
pinned libretro/dolphin revision). The same changes are also on the `web` branch of a GitHub fork
of libretro/dolphin, as a normal commit on top of that revision, so the lineage is visible and
upstream changes can be merged: [ReviRevi/dolphin-web](https://github.com/ReviRevi/dolphin-web/tree/web).
The patch here stays the source of truth for builds; the commit log and `NOTES.md` of this
repository have the step-by-step history.

## Build from source

```bash
scripts/setup.sh work     # emsdk 3.1.52 + pinned Dolphin / RetroArch / EmulatorJS + patches
scripts/build.sh work     # -> work/EmulatorJS/data/cores/dolphin-thread-wasm.data
```

A full build takes a while (Dolphin is ~1,200 compile units). See `NOTES.md` for how the
port works, what was changed, and what's next.

## Layout

| Path | What |
|---|---|
| `patches/dolphin.patch` | Emscripten support for libretro/dolphin |
| `patches/dolphin-sfml.patch` | Lets bundled SFML compile under Emscripten |
| `patches/retroarch-emulatorjs.patch` | Registers `dolphin` in EmulatorJS's RetroArch build script |
| `patches/emulatorjs.patch` | EmulatorJS frontend support (systems, threads/WebGL2, Sys files) |
| `packaging/core.json` | EmulatorJS core metadata (extensions, default options) |
| `scripts/` | setup / build / local server / headless browser smoke test |
| `test-content/colorbars/` | Tiny bare-metal GameCube test program (clang PowerPC) |
| `test-content/cpubench/` | Integer CPU benchmark (green = correct, binary counter = iterations) |
| `test-content/fpbench/` | FP / paired-single benchmark; checksum must match with the JIT on and off |
| `test-content/psqtest/`, `transbench/`, `transbench4k/`, `jumpbench/` | JIT test programs (quantized loads/stores, block transitions, branches) |
| `scripts/symprof.py` | Per-function game profile from a Chrome trace and a decompilation's symbols |
| `dist/` | Ready-to-serve test site with prebuilt core |

## License and credits

- **Dolphin** © the Dolphin Emulator Project and contributors, GPL-2.0-or-later
  ([dolphin-emu.org](https://dolphin-emu.org), [libretro/dolphin](https://github.com/libretro/dolphin)
  for the libretro frontend).
- **RetroArch** © the libretro team, and **EmulatorJS** © its contributors, GPL-3.0.
- **naga** (shader translation, via `naga-wasm`) © the gfx-rs developers, MIT / Apache-2.0.

The combined core and this repository's patches and scripts are distributed under **GPL-3.0**
(see `LICENSE`); the full source of everything in `dist/` is in this repository plus the pinned
upstream revisions in `scripts/setup.sh`. "Dolphin" refers to the upstream project; this port
is not an official Dolphin release.

You must supply your own legally dumped games.
