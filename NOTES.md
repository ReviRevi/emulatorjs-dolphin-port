# Developer notes

Working notes for continuing this port (written for whoever picks it up next — including Claude).

## Pinned versions

| Component | Revision |
|---|---|
| libretro/dolphin | `a91b1d311d4d57757282e0644a63bfd100d8d232` (2026-11-25) |
| EmulatorJS/RetroArch | `97f2cfa65d01d57406e4ce9459242c8ada7c7e3b` |
| EmulatorJS/EmulatorJS | `5a65bde5d3b47c75f22e90453c3c14c469411589` (4.3.0-pre) |
| Emscripten | 3.1.52 (LLVM 18, Binaryen 115) |

EmulatorJS's own core builds use emsdk 3.1.74; 3.1.52 was used here only because it matches
the system LLVM 18 in the build VM. Moving to 3.1.74 should be fine (watch for the
`.worker.js` file disappearing — EmulatorJS handles both layouts).

## How the core is put together

1. Dolphin is configured with `LIBRETRO=ON ENABLE_GENERIC=ON` (no JIT, `_M_GENERIC`) and
   built with `emcmake` into static libs; `dolphin_libretro` is made `STATIC` under Emscripten.
2. All ~43 static libs are merged with `emar -M` into `dolphin_libretro_emscripten.a`, copied
   to `RetroArch/emulatorjs/dolphin_libretro_emscripten.bc`.
3. `RetroArch/emulatorjs/build-emulatorjs.sh --threads` links it with the EmulatorJS
   RetroArch frontend. `dolphin` is in the `largeStack`, `largeHeap`, `needsGles3`,
   `needsThreads`, `largeThreads`, `noCHD` lists → 128 MB stack, 512 MB initial heap
   (growable to 4 GB), 32 pre-spawned pthreads, WebGL2/GLES3, no CHD.
4. The resulting `dolphin_libretro.{js,wasm,worker.js}` + `core.json`/`license.txt`/`build.json`
   are 7z'd into `dolphin-thread-wasm.data` (~3 MB compressed, ~10 MB wasm).
5. EmulatorJS downloads `cores/dolphin-sys.zip` and unpacks it to
   `/home/web_user/retroarch/system/dolphin-emu/Sys`; RetroArch's `system_directory` is set
   to `/home/web_user/retroarch/system` for this core.

## Dolphin changes (patches/dolphin.patch)

Most changes reuse paths the libretro fork already has for Switch 2 / webOS (no mmap, no JIT,
32-bit). Everything is behind `__EMSCRIPTEN__`/`EMSCRIPTEN`.

- **Memory arena**: `Common/MemArenaEmscripten.cpp` (copy of the Switch 2 arena) backs
  emulated RAM with one allocation; no views, no fastmem region. `MemArena.h` exposes
  `m_backing` for Emscripten.
- **Boot defaults** (`DolphinLibretro/Boot.cpp`): fastmem off, CPU core forced to Cached
  Interpreter (Interpreter allowed), **single-core mode forced**. Reason: in dual-core mode
  `retro_run` blocks the browser main thread waiting for the GPU/CPU threads, and Emscripten
  proxies worker filesystem syscalls *to* the main thread → deadlock risk. Single-core runs
  the whole emulator inside `retro_run` (`CPU::RunSingleFrame`).
- **GL** (`VideoContexts/GLContextLR.cpp`): function pointers come from
  `emscripten_webgl2_get_proc_address` first; the generic lookup returned WebGL1 `*EXT`
  variants (e.g. `glGenQueriesEXT`) that crash on a WebGL2 context.
- **Stream buffers** (`OGL/OGLStreamBuffer.cpp`): `BufferSubData`/`BufferData` re-bind their
  buffer before uploading. WebGL lacks BaseVertex so these fallbacks are used, and the
  element-array binding is per-VAO → "bufferSubData: no buffer".
- Platform `#if` fixes: `Timer.cpp` (CLOCK_MONOTONIC), `DriverDetails.cpp` (OS_ALL),
  `Socket.h` / `AMMediaboard.cpp` / `EXI_DeviceEthernet.h` (POSIX socket branch),
  `Thread.cpp` (no `pthread_setname_np`), `MemoryUtil.cpp` (no `sysinfo`).
- **libusb, hidapi**: not built for Emscripten (top-level `CMakeLists.txt`, `NOT EMSCRIPTEN`;
  docs/aot.md). libusb's null backend left its event thread spinning a core on Wii games;
  real Wii Remotes go through WebHID instead (`IOWebHID`, "Real Wii Remotes through WebHID").
- **zlib-ng**: configure with `-DWITH_OPTIM=OFF` (Emscripten's toolchain reports x86).
- **SFML**: treat Emscripten as Linux (`patches/dolphin-sfml.patch`).

Link with `ERROR_ON_UNDEFINED_SYMBOLS=0` (RetroArch's default!) means any missing libc
function becomes a *runtime abort*. After each link, check:
`grep -o "undefined symbol: .*" rabuild.log | sort -u` — it must be empty.

## Test results (2026-11-27)

- Headless Chrome (SwiftShader software GL, 2 vCPU VM): core loads, Dolphin OGL backend
  initialises on WebGL2 ("OpenGL ES 3.0 (WebGL 2.0)"), `colorbars.dol` boots and animates.
  ~16 emulated frames/s for that trivial program on that machine. Real GPU + desktop CPU
  should be considerably faster; commercial games not yet tested.
- Missing GL features reported by Dolphin on WebGL2: DualSourceBlend, PrimitiveRestart,
  EarlyZ, BufferStorage, BaseVertex, ClipControl, DepthClamp, CopyImageSubData, MSAA/SSAA,
  GS instancing. Expect some graphical inaccuracies (blending/depth edge cases).
- "Failed to create shared context for shader compiling" warnings are expected: no shared
  GL contexts on the web, so shaders compile synchronously on the main thread (stutter).

## WebAssembly JIT (Source/Core/Core/PowerPC/CachedInterpreter/CachedInterpreterWasm.cpp)

A tier on top of the Cached Interpreter (Emscripten only):

- Every block's callback list starts with a `WasmEntry` callback holding `{fn, calls, block}`.
  `ExecuteOneBlock` counts runs; at `WASM_JIT_THRESHOLD` (16) the block is compiled.
- `CompileWasm` walks the callback list and emits one WebAssembly function per block
  (`WasmEmitter.h` builds the module: imports the main module's table + shared memory).
  JS glue (`EM_JS`) does `new WebAssembly.Module` + `Instance`, puts the export in the table
  (`-sALLOW_TABLE_GROWTH`, see the RetroArch patch) and returns the index; freed in
  `OnDestroyBlock` (hooked into `CachedInterpreterBlockCache::DestroyBlock`).
- The function returns the next block's table index (0 = back to the dispatcher). With
  WebAssembly tail calls (detected at run time) it `return_call_indirect`s into it instead.
  A block that branches to itself loops inside its own function.
- Inline code (`EmitInline`): integer ALU / compare / rotate / shift / mul / div / carry ops,
  D- and X-form loads and stores (u8/u16/u32, update forms) with a RAM fast path that mirrors
  `MMU::ReadFromHardware`/`WriteToHardware` (BAT translation, RAM/EXRAM; page tables, MMIO,
  locked L1, dcache emulation, page-crossing and odd cache-inhibited stores go to the
  Interpreter), `b`/`bc`/`bclr`/`bcctr`, and `EndBlock` (no perf-monitor blocks).
  Everything else calls the Interpreter's function (fallback).
- GPRs are cached in locals per block; flushed before Interpreter calls/callbacks/exits.
  Rule: never load a register for the first time inside a conditional path.
- MSR.DR is a compile-time constant per block (blocks are keyed by DR/IR; MSR writers end blocks).
- Only runs on the thread that compiled (tables are per thread): the web build runs the CPU on
  the browser main thread (single-core mode).

Controls / diagnostics (page JavaScript, in the emulator's frame):
- `globalThis.DOLPHIN_WASM_JIT = 0 | 1 | 2` before the game starts: off / calls only / inline (default).
- `EJS_emulator.Module.wasmJitBlocks`: blocks compiled. `EJS_emulator.Module.wasmJitFallbacks`:
  per-instruction count of compiled call sites that still use the Interpreter (what to inline next).

Test + benchmark: `test-content/cpubench` (green = 32 results identical to the native build of the
same C; binary counter = iterations). `scripts/bench.mjs <mode> <frame>` reports emulated fps.
Results in the build VM (2 vCPU, software WebGL), steady state:

| Mode | cpubench emulated fps |
|---|---|
| Cached Interpreter (JIT off) | 23.1 |
| + blocks compiled as calls | 23.4 |
| + inline integer/load/store | 31.4 |
| + inline branches, EndBlock, block chaining | 42.6 |
| + register locals (no gain on this test) | 42.9 |
| + self-loops, tail calls | 58.5 (display-capped at 60) |

### Floating point / paired singles / SPRs (inline, `EmitInlineFP`)

Rule: an inline result must be bit-identical to the Interpreter. Anything that could differ
(NaN inputs/outputs, single-precision madd rounding ties, operands with excess precision) branches
to the Interpreter call at run time. FPRF/FI/FR are not updated (same as Jit64's defaults); `Rc=1`
forms go to the Interpreter.

- Loads/stores: `lfs(u)(x)`, `lfd(u)(x)`, `stfs(u)(x)`, `stfd(u)(x)`; `psq_l(u)`/`psq_st(u)` for the
  float GQR type (quantized integer types and HID2.LSQE=0 go to the Interpreter).
- Opcode 59 (`fadds`..`fnmadds`), opcode 63 (`fadd/fsub/fmul/fdiv`, `fsel`, `fcmpu/fcmpo`, `frsp`,
  `fctiwz`, `fmr/fneg/fabs/fnabs`), opcode 4 (`ps_*` arithmetic, merges, sums, muls/madds0/1,
  compares, moves).
- `mfspr`/`mtspr` for LR, CTR, XER (GetXER/SetXER split fields), GQR0-7, SPRG0-3 (supervisor ones
  check MSR.PR at run time and fall back to the Interpreter, which raises the exception).

Bisecting a miscompile: `globalThis.DOLPHIN_WASM_JIT_DISABLE = <bitmask>` turns groups back into
Interpreter calls: 1 FP loads/stores, 2 psq, 4 FP single, 8 FP double, 16 FP moves, 32 FP compares,
64 paired-single arithmetic, 128 integer.

`test-content/fpbench`: paired-single/FP kernel; prints a checksum (rows 300/330) that must be the
same with `DOLPHIN_WASM_JIT=0` and `2` (currently `c056 bd4f`). `scripts/readrow.py` reads it from
a screenshot.

| Test | JIT off | JIT on |
|---|---|---|
| cpubench | 23.1 fps | 56-58 fps (display-capped) |
| fpbench | 11.0 fps | 32.8 fps |

Bugs found this way: `psq_st` kept the second value in a local that address translation reused
(wrong ps1 stored; likely the black screen after Start in Mario Superstar Baseball).

Also inline: `stfiwx`, `subfze`, `fres`/`frsqrte`/`ps_res`/`ps_rsqrte` (table estimates through the function table; zero/NaN/inf/negative to the Interpreter), `lmw`/`stmw` (whole range in one page), `mfmsr`, CR logic ops (`crand`..`crxor`),
`mcrf`, `mfcr`, `mtcrf`, `psq_lx`/`stx`/`lux`/`stux`, and double `fmadd`/`fmsub`/`fnmadd`/`fnmsub`
(WebAssembly has no FMA, so these call `std::fma` through the function table; NaN results go to
the Interpreter). `DOLPHIN_WASM_JIT_DISABLE` group 256 = CR ops.

Next: `mfcr`/`mtcrf`/`mcrf`, CR logic ops, quantized integer psq types, `fres`/`frsqrte`,
FPRs cached in locals.

### WebGL depth range

WebGL rejects `glDepthRange(near > far)` (INVALID_OPERATION, the old range stays), and it has no
depth clamp. Games that use an inverted console depth range (`zRange < 0`, e.g. Mario Superstar
Baseball's cutscenes) then drew nothing: black screen with audio running. On Emscripten,
`VertexShaderManager::UseVertexDepthRange()` now maps depth in the vertex shader for those
viewports (glDepthRange stays 1-MAX..1). Without depth clamp, geometry outside the console's
depth range clips instead of clamping.

### WebGL readback (EFB copies to RAM, EFB peeks)

Emscripten's `glMapBufferRange` refuses `GL_MAP_READ_BIT`, and WebGL2 `glReadPixels` only takes
RGBA/UNSIGNED_BYTE (normalized) or RGBA/FLOAT (float buffers), not GL_BGRA or GL_RED. On
Emscripten, `OGLStagingTexture` keeps its data in CPU memory: readback does `glReadPixels` into it
(RGBA8, BGRA8 with an R/B swap, R32F via RGBA/FLOAT), uploads `glTexSubImage3D` from it.
Before this, every EFB-to-RAM copy logged `readPixels: invalid format` and returned nothing.

### WebGL feedback loops

WebGL rejects a draw when a texture attached to the bound framebuffer is also bound to a texture
unit the program samples from, even if the shader never reads it ("Feedback loop formed between
Framebuffer and active Texture"). Dolphin leaves stale bindings (e.g. a texture-cache entry it
later renders into). On Emscripten, `OGLGfx::Draw`/`DrawIndexed` call `BreakFeedbackLoops()`, which
unbinds such textures first. Seen as a black screen after the Mario Superstar Baseball main menu.

### Profiling a real game (2026-11-27, Mario Superstar Baseball, RTX 3060, Chrome 158)

Chrome Performance trace: the page's main thread (CPU emulation + Dolphin's GL calls) was busy
35%; Chrome's GPU process main thread was busy 96%. `retro_run` took ~8.5 ms but ran only ~12
times a second: the page waits for the GPU process to finish frames. So the bottleneck is the
cost of Dolphin's WebGL command stream in the GPU process (ANGLE/D3D11), not the PowerPC side.

Counters to find out which part: `Module.dolphinGLStats()` returns running totals (draws, buffer
uploads/KB, texture uploads/KB, shader compiles, program links, readbacks, EFB copies, texture
and program binds, flushes); the website overlay shows them per second.
`globalThis.DOLPHIN_GL_STREAM = 1` switches vertex/index/uniform uploads from glBufferSubData
into one buffer (WebGL has no base vertex, so Dolphin rewrites from offset 0 every flush) to
glBufferData orphaning, for A/B tests.

### WebGL dual-source blending

Without dual-source blending, Dolphin writes the 6-bit EFB alpha in ocol0.a, and blending uses
that value too: with a constant destination alpha (`bpmem.dstalpha`), draws blend with the
constant instead of the fragment's alpha, so things can vanish (Mario Superstar Baseball's menu
UI). Chrome has `WEBGL_blend_func_extended`: on Emscripten, OGLConfig enables it if a test
shader with `layout(location = 0, index = 1)` compiles, `FRAGMENT_OUTPUT_LOCATION_INDEXED`
becomes `layout(location = x, index = y)` (WebGL has no glBindFragDataLocationIndexed), and
`DOLPHIN_GL_DUALSRC=0` turns it off. `scripts/shadercheck.mjs` boots a test DOL with
ubershaders precompiled to compile every GX shader variant in headless Chrome: the ubershader
currently fails (`case label type does not match switch init-expression type`), with or
without dual-source; ubershaders are off by default.

### Depth comparisons (the missing-menu bug)

The first black-screen fix set `bSupportsReversedDepthRange = false` for Emscripten (WebGL rejects
`glDepthRange(near > far)`). With that flag VideoCommon stores depth as 1 - z, and the backend
must flip its depth comparisons (D3D's table: NEVER, GREATER, EQUAL, GEQUAL, LESS, NOTEQUAL,
LEQUAL, ALWAYS). OGL never did, so every depth test was backwards: UI drawn in front of a
background failed LEQUAL (Mario Superstar Baseball's menu). `OGLGfx::ApplyDepthState` now uses
the flipped table on Emscripten and `ClearRegion` clears to 1 - z. Found by replaying a FIFO log.

Also: depth clamping via `EXT_depth_clamp` (+ `WEBGL_clip_cull_distance` when present;
`DOLPHIN_GL_DEPTHCLAMP=0` to disable), so oversized viewport depth ranges clamp like on desktop.

### FIFO logs

Desktop Dolphin's Tools > FIFO Player records a few frames of GPU commands (.dff). The browser
build boots them (FifoPlayerThread doesn't enter its blocking loop in libretro single core; the
FIFO CPU core breaks after each frame). `scripts/fifoplay.mjs file.dff out.png` plays one in
headless Chrome. `DOLPHIN_GL_TRACE_FROM=N` (+ `DOLPHIN_GL_TRACE_COUNT`) logs draws, EFB copies
and clears with their BP/XF state to the console as `[gltrace]`.

### Profiling compiled blocks

Each compiled block's module carries a name section, so Chrome profiles show `ppc_<address>`
instead of `wasm-function[0]`. `EJS_emulator.Module._dolphin_disasm(0x80123456, 40)` prints the
PowerPC instructions there (console). TTYD (2026-11-27): main thread 97% busy, 73% in compiled
blocks: CPU-bound, unlike Mario Superstar Baseball (GPU-process-bound: draw-call count).

### Long blocks (conditional continue + branch following)

TTYD's hottest loop (0x8014505c, 16.5% of the time) was 5 blocks per iteration: every `beq` ended
a block, and block exits (flush, downcount, map lookup, call) cost more than 3-5 instructions.
With the WebAssembly JIT on, the analyzer now uses OPTION_CONDITIONAL_CONTINUE and
OPTION_BRANCH_FOLLOW like Jit64: conditional branches become `EndBlockIfTaken` (exit only if
npc != fall-through; inline in wasm, flushing registers but keeping them for the fall-through),
followed `b`/`bl` don't end the block, and the callee's `blr` is skipped by the analyzer.
fpbench: 34 -> 39 fps, 138 -> 65 blocks, same checksum. `DOLPHIN_WASM_JIT_LONGBLOCKS=0` reverts.

### GX constants upload (per-draw cost)

ProgramShaderCache::UploadConstants re-uploaded all GX constants (~6.6 KB: pixel + vertex +
geometry) through the stream buffer and re-bound 4 UBO ranges whenever anything changed: once
per draw, ~800 draws a frame in Mario Superstar Baseball gameplay, which saturated Chrome's GPU
process. On Emscripten the constants live in one persistent UBO that stays bound; only the dirty
sections (pixel / vertex / geometry) are uploaded with glBufferSubData. Utility uniforms (which
bind the stream buffer) mark it for re-binding; custom pixel constants use the old path.
Dirty sections are then compared with a shadow copy of the buffer and only changed spans
(16-byte grain, merged across gaps < 256 bytes) are uploaded. Menu FIFO: buffer uploads
130 -> 50 (sections) -> 9.5 KB per frame (diff), same picture. Real games: Mario Superstar
Baseball gameplay 41% -> ~60% speed, TTYD 34% -> 41% (sections only). `DOLPHIN_GL_UBO_PARTIAL=0`
reverts.

### WebGL call count

Bytes uploaded don't matter much in Chrome's GPU process; the number of calls does (cutting
constant uploads 3x in bytes didn't speed Baseball up). `scripts/glcalls.mjs` counts WebGL calls
per frame by name while replaying a FIFO log. Menu: ~12.5 calls per draw, ~2.5 of them redundant
`bindBuffer` and ~0.6 redundant `activeTexture`. A JS-side filter installed on GLctx at init
(`dolphin_webgl_install_call_filter`, `DOLPHIN_GL_FILTER=0` to disable) drops binds that don't
change anything (ELEMENT_ARRAY_BUFFER tracked per VAO; deletes reset the cache): 475 -> 374 calls
per frame, identical picture. The constants upload now does at most one bufferSubData per dirty
section (first to last changed vec4).

### Draw batching (DOLPHIN_GL_BATCH)

WebGL2 has no base-vertex draws, so the BufferSubData stream buffer rewrites offset 0 of the
vertex and index buffers before every draw: 2 uploads per draw. The call filter
(`dolphin_webgl_install_call_filter` in Common/GL/GLUtil.cpp, now a wrapper over every GLctx
method) can record instead: after each draw (`WebGLBatchBegin` in OGLGfx::Draw/DrawIndexed) the
following calls are queued. Stream-buffer uploads go into JS staging arrays; each draw is
rewritten to its staged data (indices rebased on the CPU by vertex offset / VAO stride and widened
to u32; primitive restart 0xFFFF -> 0xFFFFFFFF). A flush uploads the staged vertices and indices in
one bufferSubData each, then replays the queue. Any call not on the record list (getParameter
except binding queries, which are answered from tracked state; texture uploads; deletes;
readbacks) flushes first, and GLContextLR::Swap and the end of retro_run always flush. Draws that
reuse data uploaded before the run (second passes) re-stage a JS copy of the last upload.
Menu FIFO: 374 -> 244 calls per frame, ~10 draws per flush, no draws falling back.
`gl.__dolphinBatchStats` (on the WebGL2 context) counts flushes, recorded draws and what forced
flushes. The same layer now also drops redundant enable/disable, blend/depth/scissor/viewport,
useProgram, bindTexture/bindSampler and uniform-buffer range rebinds. `DOLPHIN_GL_BATCH=0` /
`DOLPHIN_GL_FILTER=0` turn the parts off.

Remaining per-draw calls: one constants upload (bufferSubData) per changed section, texture binds,
blend state. Versioning the constants buffer would only trade bufferSubData for bindBufferRange.

## WebGPU backend (branch `webgpu`, experimental)

`Source/Core/VideoBackends/WebGPU`: a new Dolphin video backend for the browser build, on with
`DOLPHIN_WEBGPU=1` (jl-emu-globals). RetroArch still gets a WebGL context; the core renders with
WebGPU and copies each finished frame into RetroArch's GL framebuffer.

- **Split C++/JS.** `WGPUBackend.cpp` implements Dolphin's abstract renderer (textures, staging
  textures, framebuffers, shaders, pipelines, vertex formats, Gfx, VertexManager) as thin handles;
  `WGPURuntime.js` does the WebGPU work through small EM_JS stubs (no webgpu.h, so no Emscripten
  upgrade). `scripts/gen_wgpu_embed.py` embeds the runtime and naga into `WGPUEmbedded.inc`
  (generated, not in the patch; build.sh runs it).
- **Device.** Requested at module start (`AutoKick` static initializer) because it's asynchronous;
  by the time a game boots it's ready. Optional features used if present: dual-source-blending,
  float32-filterable, texture-compression-bc, depth32float-stencil8.
- **Shaders.** Dolphin generates Metal-style GLSL 4.5 (api_type Metal: same NDC/depth/origin
  conventions as WebGPU). glslang preprocesses it (`SPIRV::PreprocessShader`), then JS rewrites
  what WGSL can't express and naga (npm `naga-wasm`, 2 MB wasm, embedded) translates to WGSL:
  combined image-samplers split into texture (binding 2n) + sampler (2n+1), including function
  parameters; `bool` uniform-block members become uint; `isnan()` expanded; a lone `index = 0`
  output loses its index. WGSL gets `diagnostic(off, derivative_uniformity)` because Dolphin samples
  inside non-uniform branches. Dynamic sampler indexing, geometry/compute shaders, palette
  conversion, logic ops, bbox, depth clamp, large points are reported unsupported.
- **Binding.** Group 0: one uniform ring buffer bound three times with dynamic offsets (PS, VS, GS;
  utility pipelines read the utility block at all three). Group 1: textures/samplers, layout taken
  from the WGSL's declared bindings; bind groups cached per pipeline. A texture that's an attachment
  of the current pass is replaced with a dummy (the EFB stays bound to unused samplers). Depth
  textures are sampled through an r32float copy made with copyTextureToBuffer.
- **Passes.** Begun lazily on the first draw after SetFramebuffer; whole-target clears become the
  pass's loadOp (as Metal); copies and uploads end the pass. Uploads go through mapped staging
  buffers inside the command encoder so they stay ordered with draws. Destroyed objects are kept
  until the next submit.
- **Batched uploads.** Vertex, index and uniform data is copied into JS mirrors of the GPU ring
  buffers and written with one writeBuffer per buffer just before each submit (menu FIFO: 3 writes
  per frame instead of one per draw per buffer). Texture uploads go through queue.writeTexture,
  which doesn't end the render pass, unless the texture is already referenced by commands recorded
  since the last submit (tracked per texture); then they're copied inside the command stream.
- **Readbacks** are asynchronous: StagingTexture::Map returns whatever has arrived (usually the
  previous frame's data) instead of stalling.
- **Present.** Default: copy the backbuffer to a mappable buffer, texImage2D it into a GL texture
  when the map completes, blit into RetroArch's framebuffer (a frame or two of latency).
  `DOLPHIN_WEBGPU_PRESENT=1` tries the GPU-only route (copy to a WebGPU canvas, texImage2D from
  the canvas); in headless SwiftShader the canvas snapshot came back blank, untested on real GPUs.
- **Testing.** Headless Chrome runs WebGPU on SwiftShader (`--enable-unsafe-webgpu
  --use-webgpu-adapter=swiftshader --enable-features=Vulkan`), but WebGPU canvases don't show in
  screenshots: read textures back with `Module.__wgpu._list()` / `_read(id)` (scripts/tex2png.py).
  `Module.__wgpu.stats` counts draws, passes, submits, shader failures. `scripts/xlat.mjs` runs the
  GLSL->WGSL path in node on dumped shaders. Menu FIFO: all 26 shaders translate, no validation
  errors, picture matches the WebGL build.
- **Known gaps.** Viewports are clamped to the target (WebGPU requires it), which distorts
  geometry when a game's viewport extends off-screen; no MSAA; R16 textures map to r16float;
  D24S8 depth can't be read back or sampled; ~7 draws per render pass on the menu (uploads and
  copies end passes).

### Gather pipe stores in the JIT

Baseball trace on the WebGPU build (2026-11-28): main thread ~96% busy; ~71% CPU emulation
(37.5% compiled PowerPC code, 15.4% Interpreter fallbacks, 12.3% the CachedInterpreter dispatch
loop), ~22% GPU side (10.8% WebGPU JS calls). The fallbacks were mostly `stw`/`stb` (and FP
stores) to 0xCC008000: games feed the GPU by storing to the write-gather pipe, which isn't RAM, so
those stores took the Interpreter -> MMU::WriteToHardware -> GPFifo path. Compiled stores now
check for the gather pipe page first (EA 0xCC008000 with MSR.DR, 0x0C008000 without; non-update
forms): the value is written big-endian at `ppcState.gather_pipe_ptr` (what GPFifoManager::FastWrite*
does), and `FastCheckGatherPipe` is called once the pipe holds 32 bytes. Covers stb/sth/stw(x),
stfs/stfd/stfiwx and float psq_st (quantized psq_st still falls back). fpbench checksum unchanged.
`relink.sh` now links with `--profiling-funcs` so browser traces show function names.

### Pointers above 2 GB in JS glue

The heap is ~2.3 GB, so wasm pointers can be >= 0x80000000. Passed to EM_JS as `int`/pointer
they arrive in JS as negative numbers, and `HEAPU8.slice(p, ...)` / `subarray` then count from
the end of memory. Symptom (2026-11-28, WebGPU build, which allocates more): JIT blocks failed
with "expected magic 00 61 73 6d, found 00 00 00 00" and stayed interpreted (team select 30%,
gameplay ~10%), and WebGPU texture/vertex uploads read the wrong memory (garbage overlay in
gameplay). Every EM_JS that takes a pointer now does `p >>> 0` (JIT install, all wgpu_* stubs,
UTF8ToString calls, GL stats).

### RAM fast path for compiled loads/stores

Trace after the 2 GB fix (baseball gameplay, steady state): compiled PowerPC code 61-65% of the
main thread, GPU side 21-26%, dispatcher 3-4%, Interpreter ~0 (the 12% dispatcher in earlier
traces was warm-up). `Emitter::Translate` now starts with a fast path when, at compile time, the
DBAT table maps 0x80000000 + [0, RAM size) to physical RAM, cached, and data cache emulation is
off (`fast_ram`): `ea - 0x80000000 <= ram_size - size` -> host = ram + offset, skipping the BAT
table load, the dcache flag load, the page-crossing check and the RAM-range masking. Anything else
falls through to the old path. Safe because MMU::DBATUpdated clears the JIT cache. fpbench
checksum unchanged.

### Forward branches inside a compiled block

TTYD gameplay trace (2026-11-28): ~24% of the main thread in five 6-instruction blocks at
0x8014505c..0x801450c8 - one loop (64 iterations x 4 checks of a flag bit, collecting active
entries) where each `beq` skips 3 instructions. A taken conditional branch left the block
(EndBlockIfTaken), so every iteration crossed up to 5 block boundaries. Now, when the target of a
forward `bc` (no link) is a later instruction of the same block reached in straight-line order
(no followed branches or block ends in between) and properly nested inside any open region, the
taken path is a `br_if` out of a wasm `block` that ends right before the target. Registers:
dirty ones are flushed (kept dirty) before the branch, so memory is right on the taken path; at
the join only registers loaded on both paths stay loaded, and ones first loaded and modified
inside are written back at the end of the fall-through path. Skipped instructions' cycles still
count against the downcount (slight over-count). `DOLPHIN_WASM_JIT_FWDBRANCH=0` disables it.
Test: `test-content/brtest` (a copy of the TTYD loop plus nested forward branches): same checksum
with and without, loop 35.4 -> 43.9 fps headless; fpbench checksum unchanged.

### Dual core (experimental, `DOLPHIN_DUALCORE=1`)

Single core was forced because dual core blocks the main thread waiting for worker threads while
workers' filesystem calls are proxied to the main thread. With the flag, Boot.cpp leaves
MAIN_CPU_THREAD on: the CPU runs in a pthread (web worker) and retro_run does the libretro dual
core frame (DoFrameStep, then RunGpuLoop on the main thread until the CPU thread's StopGpuLoop),
so the GPU side (FIFO decode, vertex loading, WebGPU/WebGL) overlaps the CPU within each frame.
Emscripten's main-thread waits spin while processing proxied calls, so the boot-time file reads
from the CPU thread went through. Fix needed: audio (SYNC_PER_FRAME) is pushed from the CPU
thread, but RetroArch's audio driver (RWebAudio*) is JS bound to the main thread ("Cannot read
properties of null (reading 'sampleRate')" in the worker) - samples produced off the main thread
are queued and handed to batch_cb at the end of retro_run (`Audio::DrainPendingAudio`).
That crackled: a frame's samples arriving just after the hand-off waited a frame (bursts of two,
then none). Now in dual core the CPU thread's NewField skips the push and retro_run mixes one
frame's worth (`Stream::PushAudioForFrame`) on the main thread after each frame.
The JIT compiles and runs blocks on the CPU thread (its own function table), so
`Module.wasmJitBlocks` / failures are counted on the worker's Module: the overlay's `jit` line
reads 0 in dual core. Headless: fpbench and brtest checksums match single core (WebGL and WebGPU).
Each thread has its own wasm function table: the first real dual-core boot died with
"WebAssembly.Table.set(): invalid" when a block compiled on the CPU thread was destroyed from the
main thread. `dolphin_wasm_jit_install` now records the slots it fills (`Module.__wasmJitOwn`, per
thread) and `dolphin_wasm_jit_free` only frees those; a slot owned by another thread is left
allocated there (the block's entry.fn is cleared, so it's never called).
First real test (baseball, actually still single core - the flag wasn't set): stadium load 82-84% (vs ~60%), gameplay unchanged at 50-60% - the
threads don't overlap much in gameplay yet; needs a dual-core trace (main vs worker timelines).

## Known issues / TODO (rough priority)

1. **Test real games** (user-supplied). Watch the console for `[libretro ERROR]` and aborts.
2. **Performance**: keep extending the WebAssembly JIT (see its Next list). Heap is 2 GB even for tiny programs; check.
3. Audio: confirm DSP HLE audio actually plays (RWebAudio path); tune `audio_latency`.
4. Wii: needs Wiimote mapping defaults in EmulatorJS and NAND/SYSCONF handling; untested.
5. Large ISOs: EmulatorJS loads the whole game into MEMFS (RAM). Prefer RVZ/compressed
   formats; longer term, a lazy File-backed FS node (read-on-demand) like the Dolphin-for-web
   port at bit-axis-labs does.
6. Save data persistence (`/data/saves` is IDBFS; check memory cards/Wii saves land there).
7. EmulatorJS default control mapping for `gamecube` / `wii`, and a `cores/reports/dolphin.json`
   (enables core caching; currently a 404 warning).
8. Consider shader pre-compile / ubershaders option for stutter.

## Toolchain without emsdk

The build VM couldn't download emsdk's prebuilt binaries, so the toolchain was assembled by hand:
system LLVM 18 (`apt install llvm-18 lld-18 clang`), Emscripten **3.1.52** from git (last
release expecting LLVM 18; run `./bootstrap`, set `LLVM_ROOT`/`BINARYEN_ROOT`/`NODE_JS` in
`.emscripten`), Binaryen `version_115` built from source. Emscripten ports that download
tarballs (zlib) were satisfied by placing a source tree in `cache/ports/zlib/zlib-1.2.13`
with a matching `.emscripten_url` marker. Dolphin's bzip2 submodule (gitlab) was replaced with
the Ubuntu bzip2 1.0.8 source. On a normal machine `scripts/setup.sh` (emsdk) avoids all of this.

## Test program

`test-content/colorbars`: bare-metal C + asm, built with
`clang --target=powerpc-unknown-eabi -mcpu=750`, linked at 0x80003100, converted with
`elf2dol.py`. Sets VI for 480i and fills the XFB with moving bars. Its VI/YUV setup is
approximate (bars are not perfectly placed) — it exists only to prove CPU + VI + XFB work.

### Dual core: page freeze around save states (fixed)

The site autosaves every 30 s. A save pauses the CPU and the GPU loop's
"emulator running" flag; on the next `retro_run` the main thread entered
`RunGpuLoop()` and returned early every pass ("do nothing while paused")
while waiting for the CPU thread's end-of-frame `StopGpuLoop`, which never
came. The browser's main thread was stuck, so the tab couldn't even reload.
Fix: on emscripten the GPU loop now ends as soon as the CPU thread is parked
(stepping and idle), checked before the paused early return; after each
frame `RunGpuLoopUntilCPUIdle(50)` services any GPU work the CPU queued
between its frame-end signal and parking. Headless test: 30 back-to-back
saves in dual core with no hang; fpbench/brtest checksums unchanged.

### Dual core: main thread never blocks on the CPU thread without servicing the GPU

`CPUManager::PauseAndLock` and `SetStepping(true)` wait for the CPU thread to
go idle. In the browser the GPU work only runs when the main thread runs the
GPU loop, so if the CPU thread was itself waiting on the GPU (EFB peek, full
FIFO, swap) that wait deadlocked and froze the tab. On emscripten, in dual
core, on the main thread, the wait now runs the GPU loop in 2 ms slices
(`WaitForCPUThreadIdle`). Not reproduced headless; written for reports of
Gauntlet freezing at boot in dual core.

### Dual core: drain the GPU FIFO at the end of each frame (tried, reverted)

Smear and the Wind Waker post-cutscene crash appear only in dual core. The CPU
thread pauses as soon as it ends a frame, often far ahead of the GPU, and the
paused GPU loop skipped the rest of the FIFO ("do nothing while paused"). The
next frame's CPU work then overwrote textures and vertex data the GPU hadn't
read yet. `RunGpuLoopUntilCPUIdle` (after each frame, 200 ms cap) now keeps
processing the FIFO while paused and only stops once the CPU is parked and
the FIFO is drained (`IsGpuFifoDrained`).

Reverted: the smear stayed and Paper Mario fell from ~80% to ~60%.

### Dual core: WebGPU calls from other threads are proxied to the main thread

The WebGPU device and every object the backend made live in the browser's
main thread; a call from the CPU thread would find no `Module.__wgpu` there
and throw (an uncaught worker error shows as "Uncaught [object ErrorEvent]",
like the Wind Waker crash after a few minutes in dual core). Each backend
EM_JS call now checks the thread; off the main thread it runs synchronously
on the main thread (emscripten system proxying queue) and logs
`[wgpu] call from a non-main thread, proxied: <name>` with a stack trace,
once per function. Headless test programs log none.

### Performance batch (SIMD, canvas present, per-draw trims, async pipelines) + save states on main

- **WebAssembly SIMD:** `-msimd128` for `common`, `videocommon` and `xxhash`
  (texture decoding, hashing, vertex loops get auto-vectorized). xxhash.h
  includes the NEON compat header inside `extern "C"` under SIMD128, which
  breaks C++; those targets force-include `arm_neon.h` first and use
  `XXH_VECTOR=0` for the inline header (the xxhash library itself keeps SIMD).
- **Present:** the WebGPU canvas path is now the default (GPU copy, no ~1 MB
  CPU readback, no extra frame of latency). `DOLPHIN_WEBGPU_PRESENT=0` restores
  the readback. It rendered blank in headless SwiftShader; untested on real GPUs.
- **Per draw:** viewport/scissor dedupe without allocating, numeric sampler
  keys, no per-draw stats string, bind group reused without building a key
  when the textures/samplers match the pipeline's last draw.
- **Async pipelines:** game (GX) pipelines use `createRenderPipelineAsync`; draws
  are skipped until ready (Dolphin's skip-drawing async mode). Utility
  pipelines stay synchronous. `DOLPHIN_WEBGPU_SYNC_PIPELINES=1` turns it off.
  Shader translation (GLSL to WGSL via naga) is still synchronous, so a first-use
  hitch can remain.
- **Save states in dual core** now run on the main thread with the CPU paused
  (`CPUThreadGuard`), instead of the measuring pass running on the CPU thread
  and touching the video state from a thread with no WebGPU device. Suspected
  cause of the smear that appears right after a short stall (the 30 s autosave).

Headless: fpbench/brtest checksums correct in GL, WebGPU and WebGPU dual core;
FIFO replay of the baseball menu identical with async vs sync pipelines; 30
saves without a hang in WebGPU single and dual core. (State tests need
`--enable-unsafe-webgpu --use-webgpu-adapter=swiftshader`, otherwise the
backend never starts and a save dereferences a null framebuffer manager.)

### Vertex loader JIT, WebGPU command batching, persistent shader cache

- **Vertex loader JIT** (`VideoCommon/VertexLoaderWasm.cpp`): each vertex format
  compiles to a WebAssembly function `(src, dst, count) -> loaded`, a port of
  VertexLoaderX64 (same native declaration, zfreeze caches, skipped vertices,
  NTB/index3, all color formats). Installed in the compiling thread's function
  table; another thread falls back to the software loader. Off with
  `DOLPHIN_WASM_VERTEX_LOADER=0`. `Module.wasmVertexLoaders` counts compiled ones.
  `WasmEmitter.h` gained f32 ops and a function-type parameter for `BuildModule`.
- **Command batching:** texture/sampler/viewport/scissor/pipeline changes,
  uniform uploads (data copied) and draws are queued in wasm memory and run by
  `W.exec` in one call at the next call that needs a result (vertex/index
  upload, texture work, present...). Off with `DOLPHIN_WEBGPU_BATCH=0`.
  The thread checks now use an owner thread (`s_wgpu_owner`, main by default),
  in preparation for the GPU worker.
- **Shader cache:** translated WGSL is stored in IndexedDB (`dolphin-wgsl`),
  keyed by a hash of the GLSL plus a hash of the translator code (changing the
  translator drops stale entries). Off with `DOLPHIN_WEBGPU_SHADER_CACHE=0`.
- JIT block linking and idle-loop skipping were already in place (blocks
  return the next block; `CheckIdle` is handled).

Headless: baseball menu FIFO replay renders identically with all three on.

### GPU worker (experimental, `DOLPHIN_GPU_WORKER=1` with `DOLPHIN_DUALCORE=1`)

The WebGPU device and the GPU loop move to their own pthread worker:
- Spawned from the WebGPU static initializer (the worker's `requestAdapter`
  only completes while the page thread runs its event loop, so it must start
  long before the backend initializes; blocking the page thread while waiting
  for it deadlocked). Page flags (`DOLPHIN_*`) are copied into the worker.
- The worker returns to its event loop after every GPU slice
  (`FifoManager::RunGpuSlice(3000)`), driven by a MessageChannel; WebGPU
  promises, readbacks and proxied calls run between slices.
- All backend calls from other threads are proxied to the worker (owner
  thread `s_wgpu_owner`). Save states run their whole DoState on the worker.
- Frames: the worker copies the backbuffer to an OffscreenCanvas,
  `transferToImageBitmap()`, and posts it to the page with the worker's own
  `postMessage` (transferred). The page listens on the pthread workers; in
  `retro_run` it waits (max 100 ms) for the CPU to finish the frame, draws the
  newest bitmap into RetroArch's framebuffer and calls `video_cb`.
- On the page thread the CPU waits no longer pump the GPU loop; the worker
  services the GPU.
- JS exceptions in `present`/`exec` are caught: a throw in a proxied call
  would leave the caller waiting forever.

Headless: runs, 30 saves OK, every frame received and drawn (540/540), but the
picture can't be checked in SwiftShader (WebGPU canvas content reads blank
there, as with the canvas present path).

### Dual core: main-thread watchdogs

Reports of random tab lockups only in dual core. The browser thread now never
waits unbounded in the GPU loop: `retro_run` bounds `RunGpuLoop()` to 500 ms
(`SetGpuLoopDeadline`); on expiry it logs `[dolphin] GPU loop watchdog ...`
with the CPU state, CPU idle flag and FIFO distance, and returns (the next
frame carries on). Waits that can't safely be cut short log once after 2 s with
a stack trace instead: CPU pause (`WaitForCPUThreadIdle`, now also a timed wait
in GPU-worker mode) and `RunOnCPUThread` jobs.

### Dual core lockups: the main thread now runs proxied calls while it waits

The watchdog fired in Gauntlet (boot, start over) and Twilight Princess (5x)
with "cpu state 0 (running), cpu idle 0, fifo distance 0": the CPU thread was
running but not finishing the frame, with no GPU work pending. Other threads'
file-system access (DVD reads, memory card) is proxied to the browser's main
thread, and those calls only run when the main thread processes its queue. It
didn't while blocked in the GPU loop, so a disc read stalled the frame until
the main thread returned: forever before the watchdog (the tab lockups), 500 ms
with it. The GPU loop, CPU-pause waits, CPU-job waits and the GPU-worker frame
wait now call `emscripten_main_thread_process_queued_calls()`. The watchdogs
stay as a safety net.

### Twilight Princess profile (dual core, 2026-12-04) and FPR caching

Trace: the CPU thread is ~91% busy (82% running compiled code, 9% parked at
frame ends); the main thread spends ~60% of its time waiting for it. So the
game is CPU-bound, and the cost is spread thin over the compiled blocks
themselves (68.7% of CPU-thread samples, no single hot block above 1.3%), plus
~10% dispatcher (`CachedInterpreter::Run` self 8.6%, block lookup 1.1%) and
~4% compiling new blocks. Interpreter fallbacks: 0.6% (the fallback list is
static per-block counts: mtmsr 392, mftb 68, sc 30, mtspr 28, ... all rare at
run time).

First change: paired-single registers are cached in wasm locals within a block
(write-through: `UseF` at an instruction's top level for the FPRs it may use,
reads from the local, stores to both; refreshed after Interpreter calls,
invalidated after callbacks, narrowed after forward-branch regions). Off with
`DOLPHIN_WASM_JIT_FPRCACHE=0`. fpbench/brtest checksums unchanged (single and
dual core); no measurable change headless (that test is GPU-bound there).

GPU worker fix: 30 fps games strobed (every other frame one solid color). On
frames with no new picture retro_run sent a duplicate-frame callback, which
left RetroArch's framebuffer cleared. It now redraws the last picture (kept
as an uploaded GL texture; the bitmap is closed after upload). User report:
worker mode was slightly slower than without it in Twilight Princess, which
fits the profile (CPU-bound, main thread mostly waiting).

FPR cache follow-up: the first version refreshed every cached FPR after each
Interpreter fallback call (each instruction's slow path), which doubled the
compiled code (fpbench's largest block 68 KB -> 160 KB) and likely ate the
gain (user: +1-2% in Twilight Princess). Now only frD is refreshed, and only
for instructions that can write an FPR; module sizes are back to the uncached
ones. Tuning aid added: `DOLPHIN_WASM_JIT_DUMP = "803464e4,..."` (or "all")
keeps those blocks' compiled modules in `Module.wasmJitDumps` (base64) for
`wasm-dis`.

### Twilight Princess block dumps (8 hottest blocks from the trace)

21-45 KB of wasm each, paired-single math heavy (40-55 fmul, 30-40 fadd per
block, a NaN check and single rounding each). 50-200 Interpreter calls per
block, all on cold slow paths. One thing stood out: every one of them starts
with a CheckFPU callback (call_indirect + flush of all cached registers +
invalidating them all) right after its first instruction. CheckFPU is now
inline: test MSR.FP, and only when it's clear flush and call the callback
(which raises the exception and ends the block). Off with
`DOLPHIN_WASM_JIT_INLINE_CHECKFPU=0`. fpbench/brtest checksums unchanged.

## Picture clipped to a corner on large screens / phones (fixed)
Dolphin's OpenGL backend keeps GL_SCISSOR_TEST on permanently. RetroArch draws
the core's framebuffer onto the canvas without touching the scissor, so the
game-sized scissor (640x528 at 1x) clipped the full-canvas quad to its
lower-left corner whenever the canvas was bigger than that: the picture looked
magnified with only the lower-left visible. Phones lay the page out ~980 px
wide, so they always hit it. GLContextLR::Swap now disables the scissor before
handing the frame over, and retro_run re-enables it before Dolphin draws again.

## WebGPU on by default
DOLPHIN_WEBGPU defaults to 1 when navigator.gpu exists; the core still falls
back to WebGL if no adapter/device is ready when the video backend is chosen.
DOLPHIN_WEBGPU = 0 forces WebGL.

## FIFO log recording
globalThis.DOLPHIN_FIFO_RECORD = <frames> (in the player frame) records that
many frames of GPU commands into a Dolphin .dff and downloads it (also left at
globalThis.DOLPHIN_FIFO_URL). Frames end on XFB copies, so homebrew that writes
the XFB directly never finishes a recording.

## Twilight Princess minimap (WebGPU fixed)
TP builds the minimap as bit flags (OR logic op) in a 216x216 EFB region, copies
it as R8, then samples that copy as a C8 texture with a palette. Without
palette conversion the texture cache can't use the GPU copy and decodes RAM
that was never written -> black. WebGPU now supports palette conversion: no
texel buffers in WebGPU, so each palette goes into a row of an r16uint texture
bound at slot 0 (runtime W.paletteUpload). WebGL still lacks it (still black).
Exact logic ops via a framebuffer copy exist behind DOLPHIN_WEBGPU_LOGICOP=1
(off: the OR approximation is exact for TP's single-bit flags and the copy
breaks the render pass per draw).
Debug: globalThis.WGPU_DEBUG = 1 enables WGPU_TRACE (per-draw log),
WGPU_SNAP_AT (copy the target after draw N) and WGPU_PIX (one pixel after each
draw in a range). DOLPHIN_LOG_COPIES = 1 logs the first 40 EFB copies.

## WebGPU present on phones
DOLPHIN_WEBGPU_PRESENT: 1 = copy into an off-page WebGPU canvas and texImage2D
it into RetroArch's GL framebuffer (desktop default), 2 = OffscreenCanvas +
transferToImageBitmap (phone default, by user agent), 0 = GPU->CPU readback.
Phones showed one picture every few seconds with sound at full speed: an
off-page WebGPU canvas seems to update only when composited. Mode 2 takes the
frame explicitly. Untestable headless (SwiftShader returns black for 1 and 2).

## TODO (stubbed, not started)
- Shader conversion (GLSL->WGSL via naga) off the GPU thread: translate in a
  Web Worker, skip GX draws until the module is ready (utility shaders stay
  synchronous). Removes the first-time stall when a new effect appears.
- Background CPU block compilation: keep interpreting a block until its wasm
  module compiles asynchronously, then switch. Smooths warm-up (TP gets faster
  the longer it runs).
- Shader precompile before start: turn on dolphin_wait_for_shaders only when a
  GZ2E01.uidcache-style list exists, report progress to the page, add a console
  command to download a game's list so lists can be bundled with the site.

## JIT: loops inside blocks, deferred FPR stores, branch-follow limit
- Loops: a conditional branch back to an earlier instruction of straight-line
  code in the same block becomes a WebAssembly `loop` (registers flushed and
  forgotten at the head; each taken back-branch charges (end-head)/4+1 cycles
  and continues while downcount > 0, else leaves like EndBlock). Before, every
  iteration left the block and came back through the dispatcher. Properly
  nested loops only; forward regions inside a loop must end inside it.
  DOLPHIN_WASM_JIT_LOOPS=0 turns it off. Module.wasmJitLoops counts them.
- Deferred FPR stores: stores to cached FPR halves only update the local and
  mark it dirty; Flush writes them back (also before Interpreter fallbacks and
  at region ends). DOLPHIN_WASM_JIT_FPR_DEFER=0 = write-through.
- DOLPHIN_WASM_JIT_FOLLOW=<n>: unconditional branches/calls/returns a block may
  follow (default 2, Dolphin's). Larger = longer blocks, more compile work.
Checksums unchanged on fpbench/brtest with each switch on and off; speed on
those micro tests is within noise, so real games decide.
Not done: per-exit "last target" cache (saves ~2 loads per block exit, needs
cache validation against reused block memory; loops remove the hottest case),
remaining Interpreter fallbacks (~0.6% of time, mostly mtmsr).

## Per-game speed settings
- Dolphin's game INIs win over the core's settings (game layer > base layer).
  The Wind Waker's (GZL.ini) turns on EFBAccessEnable (CPU reads EFB pixels,
  for the sun flare) and turns OFF EFBToTextureEnable, so every EFB copy is
  read back and written to emulated RAM, and the texture cache re-decodes and
  hashes those copies from RAM. Overrides on the current-run layer:
  DOLPHIN_EFB_TO_TEXTURE=1 (copies stay on the GPU; Picto Box may crash) and
  DOLPHIN_EFB_ACCESS=0 (sun flare shows through walls). The console logs
  "[dolphin] game <id>: EFB copies to RAM ..., CPU EFB access ..." at boot.
- "Speed Hack" OnFrame patches from the shipped INIs (Twilight Princess's
  Hyrule Field Speed Hack, GC and Wii versions) are enabled by default;
  DOLPHIN_SPEED_PATCHES=0 leaves them off.

## WebGPU optimization pass (2026-12-07, tag `webgpu-pre-opt` = before)
- **Rings in wasm memory.** Vertex (48 MB), index (8 MB) and uniform (8 MB)
  rings are allocated by `WGPU::VertexManager`; `ResetBuffer` points Dolphin's
  vertex loader and index generator straight into them, `CommitBuffer` only
  records offsets, uniform blocks are copied in once (`OP_UBO` carries just
  slot + offset). A 6-word dirty-range struct in wasm memory tells the runtime
  what to `writeBuffer` (directly from HEAPU8) at each submit. Before, every
  draw made three wasm->JS calls (vertices and indices returned values, so they
  also flushed the command batch) and data was copied heap -> JS mirror ->
  GPU. Now a draw is only batched commands. Wraps submit first; a uniform wrap
  re-uploads all three GX blocks.
- **Readbacks** no longer submit mid-frame: `stFlush` queues the maps for the
  next natural submit (normally present); `Map()` was already non-blocking, so
  the data arrives no later. Map buffers are reused per staging texture, and
  rows are written straight into the staging texture's `m_data` in the heap.
  D24S8 readbacks go through the depth copy (below) instead of being skipped.
- **Shared layouts.** Bind group layouts / pipeline layouts are cached by their
  binding list; bind groups are cached per layout, so pipelines with the same
  bindings share them and switching between them keeps group 1 bound. No more
  global bind-group cache clear on every texture destroy (keys use unique view
  ids). Group 0 is only re-set when its dynamic offsets change. Layouts with no
  textures get an (empty) bind group set, as validation requires.
- **Depth for sampling.** The r32float copy is made by a small render pass
  (`textureLoad` on a depth-only view) instead of copyTextureToBuffer +
  copyBufferToTexture through a new buffer; works for every depth format. It's
  only redone after a draw with depth writes, a depth clear, an upload or a copy
  (before: every pass with a depth attachment marked it stale), and before the
  pass begins (`prepShadows`), never mid-pass.
- **Upload pool:** in-stream texture uploads use pooled MAP_WRITE buffers
  (power-of-two sizes, re-mapped after the submit that used them, 48 MB cap).
- **Palette rows:** 256 (was 64, which forced a submit after 64 palettes).
- **Present:** the GL texture the frame passes through gets `texStorage2D`
  once per size and `texSubImage2D` per frame (both present paths).
- **Ids** are reused after destroy (free list).
- **Async shader translation:** GLSL->WGSL runs in a Web Worker (Blob worker
  with the same translator + naga). Shaders not in the IndexedDB cache are
  created without a module; GX pipelines wait for them (draws skipped until
  ready); utility/uber pipelines translate a pending shader synchronously.
  `DOLPHIN_WEBGPU_ASYNC_SHADERS = 0` turns it off.
- **Flags:** primitive restart on (`DOLPHIN_WEBGPU_PRIMRESTART = 0` turns it
  off). Depth clamp is opt-in, `DOLPHIN_WEBGPU_DEPTHCLAMP = 1`, and only with
  the `depth-clip-control` and `clip-distances` features (Dolphin then writes
  gl_ClipDistance; untested whether naga's output is accepted).
- New `Module.__wgpu.stats` counters: layouts, bindGroups, depthCopies,
  uploadBufs, readbackBufs, shadersAsync, shadersForcedSync, skipNoRings.
- Not done: presenting straight to a WebGPU canvas (skipping RetroArch's GL),
  which needs a plan for RetroArch's menu/overlays.
- Testing here: the runtime was run in node against a recording mock of WebGPU
  (rings, layouts, depth copies, pooled uploads, readbacks, worker translation
  incl. failures, id reuse). Headless Chrome/SwiftShader, menu FIFO (blah.dff),
  single core, 45 s: no [wgpu] errors or validation messages, 715 frames (old
  core 713: SwiftShader-bound, so no speed signal), ~1 submit and ~3
  writeBuffers per frame, 5 layouts / 25 bind groups total; more draws skipped
  on first sight (358 vs 60) because new shaders now wait for the worker (no
  shader cache in a fresh profile). Dual core + GPU worker on fpbench.dol: runs,
  no errors. (FIFO replay in dual core hangs at boot headless with the old core
  too.) Not run on a real GPU. Built with system LLVM 18 + emscripten 3.1.52 +
  binaryen 115 (emsdk downloads blocked), zlib port from a git clone of v1.2.13,
  bzip2 submodule from github.com/libarchive/bzip2; linked with
  DOLPHIN_EXTRA_LDFLAGS=--profiling-funcs.

## CPU-thread pass (2026-12-07, after the WebGPU traces)
Traces of Wind Waker and Mario Superstar Baseball (dual core, new WebGPU build)
showed both CPU-thread bound: CPU thread 91-95% busy (85% compiled code), the
main thread 50-74% waiting for it, WebGPU work 5-8% of the main thread. So
this pass is about the CPU thread.
- **Quantized psq_l/psq_st inline** (`DOLPHIN_WASM_JIT_PSQ_QUANT=0` off): GQR
  types 4-7 (u8, u16, s8, s16) used to fall back to the Interpreter (~5% of the
  CPU thread in baseball: psq_lu/psq_stu + Helper_Quantize/Dequantize). Type and
  scale are read from the GQR at run time (float keeps its path; reserved types
  1-3 and NaN stores go to the Interpreter). Loads: int -> f64 * 2^-scale (exact,
  equal to the Interpreter's float math); stores: float(ps) * 2^scale in f32,
  clamped (f32.min/max), truncated. Quantized gather-pipe stores inline too.
  `test-content/psqtest`: every form (d/u/x/ux, W=0/1) with GQR1-7 re-randomized
  each pass; checksum `f6cd 5bc8` with JIT off and on. Microbenchmark (kernel
  200x per counter update): 344 vs 177 iterations/s, quant on vs off. Each psq
  grows by ~1.1 KB of wasm.
  Built like fpbench: `clang --target=powerpc-unknown-eabi -mcpu=750 -O2
  -ffreestanding -nostdlib -fno-builtin`, `ld.lld -T link.ld`, `elf2dol.py`;
  `gen.py` writes q_kernel.S (hand-encoded psq instructions).
- **Fix (old bug):** Emitter::TranslateGeneric's "not BAT-mapped" exit branched
  one level too far (past the Interpreter fallback): loads/stores to page-table
  mapped addresses were silently skipped. Only games using the MMU's page
  tables hit it.
- **Frame pipelining** (dual core without GPU worker; opt-in,
  `DOLPHIN_PIPELINE_FRAMES=1`): retro_run steps the CPU one frame and returns
  when it's parked, so the CPU thread idles until the next animation frame (its
  5-9% "waiting"). With pipelining, when a frame took longer than 17.5 ms
  (behind), the next frame is released before retro_run returns; the next call
  services its GPU work. Save states, serialize-size and unload first finish a
  frame in flight (`LibretroFinishFrameInFlight`, C linkage). One frame of input
  latency while behind. Off by default: on the 2-core build VM fpbench in dual
  core ran slower with it (~3.3k vs ~5.8k it/s; the CPU thread then competes
  with the browser's software renderer during the hand-off). Untested on real
  many-core machines.
- **WebGPU uniform dedupe** (`DOLPHIN_WEBGPU_UBO_DEDUPE=0` off): a GX constants
  block identical to its last upload keeps its ring offset (memcmp). Forgotten
  when the uniform ring wraps.
- **Dispatcher counters:** `EJS_emulator.Module._dolphin_jit_stats()` prints and
  resets slices, dispatches (per slice), dispatches into compiled code,
  interpreted blocks, new blocks. `CachedInterpreter::Run` self time was
  5.5-8.5% in the traces with interpreted blocks ~0; psqtest (dual core) shows
  1.0 dispatch per slice, i.e. chaining works and the dispatcher only runs at
  slice ends. Worth checking in real games. (The per-exit "last target" cache
  was not done: chaining already looks blocks up inline and tail-calls; the
  cache would save ~3 loads per exit, and reused function-table slots make it
  risky.)
- **`DOLPHIN_CPU_CLOCK = <percent>`:** Dolphin's emulated CPU clock override.
- Not done: background block compilation (the CPU thread never returns to its
  event loop, so an async WebAssembly.compile can't be picked up; would need
  the CPU thread to yield or a different hand-off); the main thread's busy
  wait (browsers don't let the main thread block; GPU worker mode is the way
  to a sleeping wait).

## Ubershaders on WebGPU (hybrid by default)
`globalThis.DOLPHIN_UBERSHADERS`: 1 (default with WebGPU) = hybrid
(AsynchronousUberShaders: ubershader until the specialized pipeline is ready),
2 = ubershaders only, 0 = the core option's mode. Set on the current config
layer in Video.cpp when the WebGPU backend is chosen (not for WebGL).
- The backend reports no background compiling, so Dolphin's "async" compiles
  run synchronously and the specialized pipeline object exists at once, while
  the runtime is still creating it (createRenderPipelineAsync, shaders
  translated in the worker). So `AbstractPipeline::IsReady()` (default true)
  was added; WGPU::Pipeline asks the runtime (`W.pipelineReady`) until it's
  ready, then caches it. VertexManagerBase::UpdatePipelineObject uses the
  specialized pipeline only when ready, else the ubershader one if ready, else
  skips the draw, and re-checks on the next draw while on the fallback.
  Ubershader (GXUber) pipelines are now created asynchronously too; only
  utility pipelines stay synchronous.
- naga's GLSL front end treats a `case` that returns as falling through (even
  with a `break` after it; WGSL has no fall-through) and rejects a non-void
  function that ends in a switch. `fixSwitches` rewrites Dolphin's pattern
  (function ending in a switch whose cases return) into
  `T _sw_r = T(0); switch ... { case X: _sw_r = ...; break; } return _sw_r;`.
  All ubershaders of the menu FIFO translate (5 dumped ones: 24-60 KB WGSL).
  The translator hash changes, so cached WGSL from older builds is dropped.
- Menu FIFO (headless): 67 shaders, 0 failures, no skipped draws (330 before:
  draws whose specialized pipeline wasn't ready). Final frame with ubershaders
  only vs specialized only: visually the same; 5.85% of pixels differ by >2
  (max 41), in the cloud texture (faint) and the highlighted menu button.
  Specialized-only runs are identical to each other. In hybrid mode the
  ubershader only draws an effect until its specialized pipeline is ready.
- Fallback idea if ubershaders don't pan out (not done): store each game's
  shader UID list in the arcade's cloud storage; the first player deposits
  it, later players precompile from it (Dolphin's "compile shaders before
  starting" with a progress bar).

## JIT experiments that didn't pay off (2026-12-07) + Wind Waker override
- **Curated per-game overrides** (`DOLPHIN_GAME_OVERRIDES=0` off), in
  ApplySpeedOverrides: The Wind Waker (GZL*) gets CPU EFB access off (only the
  sun's lens-flare occlusion uses it; the flare shows through walls). Its EFB
  copies to RAM stay on (Picto Box). Dolphin's defaults are already the fast
  settings (EFBToTexture on, EFB access off); 161 game INIs force EFB copies to
  RAM and 43 force EFB access because the game needs them (e.g. Mario
  Sunshine's goop), so neither is overridden globally.
- **Cross-module call cost:** V8 microbenchmark (bench in session, 64 tiny
  functions tail-calling each other): separate modules 8.3 ns per tail call,
  same module indirect 3.7 ns, same module direct 1.8 ns. Suggested ~15% of
  TP's CPU thread (~27M block transitions/s) was module crossings.
- **Batched compilation** (hot blocks queued, compiled 32 or all-at-once per
  module) was built and reverted: on `test-content/transbench` (64 small
  functions called through a pointer table, ~30M transitions/s) all hot
  blocks in ONE module vs one module per block: 288 vs 288 it/s (medians of
  3, dual core). The crossing itself isn't what a transition costs in the real
  code (block lookup, downcount, register flush/reload around it are), and
  batching delays compilation. Also `--js-flags=--no-liftoff` (everything
  optimized up front): no change, so V8 tier-up isn't holding blocks back
  either.
- TP trace (2026-12-07 20:27, dual core, this build): CPU thread 95% busy,
  6829 distinct blocks, top 10 = 5% of the thread, 808 blocks for half the
  compiled-code time: flat, no game-specific hot spot. Interpreter fallbacks
  0.4%. `CachedInterpreter::Run` self 12.8% (+2.8% js-to-wasm): still
  unexplained; `_dolphin_jit_stats()` from TP would say whether it's slice ends
  or chaining misses. Static op histogram of 8 dumped TP hot blocks: f64
  arithmetic is a tiny share; constants, masks, local/state moves and address
  checks dominate.
- `test-content/transbench`: checksum `9bd1 bb6b` (JIT off, on).

## psq compiled for the GQR in use (2026-12-07)
- The inline quantized psq_l/psq_st (previous pass) read the GQR at run time
  and emitted all four integer formats plus the float path in every psq:
  ~1.1 KB of wasm each, and float-type psq (the common case) got ~3% slower
  (fpbench).
- Now the JIT reads the GQR when the block is compiled and emits only that
  format, with the type and scale as constants, behind a single compare
  (type+scale bits unchanged) that falls back to the Interpreter if the game
  has changed the GQR since. Float-type GQRs get exactly the code from before
  the quantized pass; integer types (u8/u16/s8/s16) get only their own load or
  store path, no table lookups.
- Checksums unchanged: fpbench `c056 bd4f`, psqtest `f6cd 5bc8` (single and
  dual core), transbench `9bd1 bb6b`. fpbench rate, dual core, medians of 3:
  6742 (quant on) vs 6878 it/s (off): within run-to-run noise (6483-7273),
  as expected now that the float-type code is identical.

## Save-state hitches (2026-12-07)
- The arcade page autosaves a resume state every 30 s (and one for the cloud
  every 3 min). A GameCube state is ~87-91 MB (24 MB RAM, 16 MB ARAM, 32 MB
  fake VMEM, ...). Measured on the build VM (fpbench, WebGPU, dual core):
  Dolphin's part is small (measure 0.1 ms, write ~15 ms); RetroArch's
  `save_state_info` ~20 ms in all (calloc + write); the JS copy out of the
  wasm heap ~44 ms; the page's IndexedDB `put` ~110 ms of synchronous
  structured clone on the main thread. Old path: ~220-290 ms main-thread
  stall per autosave here.
- Core: under WebGPU, states no longer include the texture cache's EFB/XFB
  copies (`GFX_SAVE_TEXTURE_CACHE_TO_STATE` off; `DOLPHIN_STATE_TEXTURES=1`
  keeps them). WebGPU readbacks are asynchronous, so the texels saved were
  stale anyway (StagingTexture::Map returns whatever arrived earlier, and the
  readback texture is reset at the end of every save), while each copy cost a
  GPU copy + map while the game was paused. fpbench state 91.3 -> 87.4 MB;
  games with many EFB copies save more. Loading such a state: the game redraws
  its copies (as with Dolphin's own setting off; the GL path already
  invalidated the cache on load). Load tested: no errors, frames continue.
- `DOLPHIN_STATE_TIMING=1` logs each state pass's time and size.
- Website (emuEgg.js + new stateWorker.js): the state is copied out of the
  core's shared memory and written to IndexedDB by a worker; the main thread
  only calls `_save_state_info`. The cloud upload reuses the autosave's state
  (the worker also hashes and gzips it). Main-thread gaps with the worker
  path matched the idle baseline on the VM (~110 ms there, from the emulator's
  own frames); the old path added ~110 ms on top.

## Batched block modules; pipelining default (2026-12-07)
- **Frame pipelining is on by default** on desktops with 8+ threads
  (`dolphin_debug_flag` in GLUtil.cpp; `DOLPHIN_PIPELINE_FRAMES=0/1`
  overrides). User, i7-11800H: Twilight Princess quiet areas ~60% -> ~95%,
  Ordon 50% -> 55-60%, no added latency noticed. Off on phones (UA /
  userAgentData.mobile) and smaller machines.
- **Ordon trace (pipelining on):** CPU thread ~98% busy; the page thread ~70%
  waiting for it (spinning: the main thread can't block); vertex loading /
  culling ~2%, so TP's `CPUCull` isn't the issue. jit_stats: 3.1 dispatches
  per slice, 0.3% interpreted. Slowdown scales with NPC count (game code).
- **`CachedInterpreter::Run` self time explained:** 10% in TP but 0.2-0.5% in
  every test program (CPU-thread profiles via CDP worker sessions,
  test/wprof.mjs). New `test-content/transbench4k` (transbench with 4096
  functions, checksum `e359 36cb`): Run self 26% + CPU::CPUManager::Run 11%,
  4x slower per transition than 64-function transbench, all blocks compiled
  and chained (1.0 dispatch per slice). So the time is block-to-block jumps
  that the profiler charges to the frame under the chain. Chrome 158
  microbenchmark (4096 functions tail-calling in a pseudo-random walk):
  separate modules 195 ns per call; modules of 16: 107; 64: 93; 256: 89; one
  module: 55-59 ns. With 64 functions: 31 vs 4 ns. The earlier batching try
  was measured on 64-function transbench, where it didn't show.
- **Batched modules:** a block reaching the threshold is compiled into the
  batch (`calls = WASM_JIT_PENDING`, keeps running interpreted); the batch is
  installed as one module (exports f0..fN) when it has 64 blocks
  (`DOLPHIN_WASM_JIT_BATCH`, 1 = old behaviour), 1 MB of code, or has waited
  64 timing slices (`DOLPHIN_WASM_JIT_BATCH_WAIT`). A module that fails is
  retried one block at a time. OnDestroyBlock drops pending blocks from the
  batch. The threshold test is now `calls < THRESHOLD` (sentinels above it).
  transbench4k single core (dual core on the 2-core VM is bimodal noise):
  57-61 it/s with 1, 71-74 with 32, 72-76 with 128, 76-78 with 256.
  Checksums unchanged (fpbench, psqtest single/dual, transbench, transbench4k
  single/dual); save/load OK single and dual core.
- A module stays alive while any of its blocks is; batches of 64 bound that.
- **Fix (same day):** the first version wrote the table slots into wasm memory
  from JS (`HEAPU32[...]`). On the CPU thread in dual core (a worker) that
  write was lost, so batched blocks got fn = 0 with calls past the threshold:
  marked compiled, never run compiled, never retried. User's Ordon trace: 22%
  of the CPU thread in the Interpreter (was ~1%), 4493 compiled blocks in use
  (was 6812), noticeably slower. Checksums still passed (the Interpreter is
  correct) and the speed comparisons above ran single core, where the CPU is
  the page thread and it worked. The slots now come back as return values
  (`dolphin_wasm_jit_slot`), a slot of 0 marks the block never-compile.
  jit_stats, dual and single core, psqtest / fpbench / transbench4k: every
  dispatch into compiled code, 0 interpreted. The transbench4k numbers above
  are single core, so they stand.

## Per-game controls (2026-12-07)
- **Wiimote device "Automatic (per game)"** (`dolphin_wiimote_default_device`,
  now the default): a hand-picked table by the game ID's first three
  characters (Input.cpp `auto_wii_device`). Dolphin's database doesn't record
  how a game is held (GameTDB lists required extensions but not sideways).
  Sideways: NSMB Wii, Kirby's Return to Dream Land, Kirby's Epic Yarn, Wario
  Land: Shake It!, Super Paper Mario, Pokemon Battle Revolution, Mario Party
  9, Punch-Out!!, Excite Truck. GameCube controller: Mario Kart Wii, Brawl,
  Sonic Colors, Tatsunoko vs. Capcom. Nunchuk: DKC Returns, Galaxy 1/2, TP
  Wii, Metroid Prime 3 / Trilogy, Okami, RE4 Wii, No More Heroes 1/2, Mario
  Strikers Charged, Sin & Punishment 2, Pikmin 1/2 NPC. Classic: Xenoblade,
  Monster Hunter Tri, Radiant Dawn; Classic Pro: GoldenEye 007. MotionPlus:
  Wii Sports Resort; MotionPlus + Nunchuk: Skyward Sword. Unlisted games keep
  the port's device. IDs checked against Data/Sys/wiitdb-en.txt.
- **Sideways Wiimote on a gamepad:** 2 on the bottom face button (libretro B /
  Xbox A), 1 on the left and right ones (Y|A), Wiimote A on top (X), B on LB,
  shake on RT or RB, D-pad also on the left stick, tilt = right stick while
  LT is held (the right stick otherwise still aims the pointer). Was 1 on the
  bottom, 2 on the right, tilt on the left stick.
- **GameCube camera stick left/right** (`dolphin_gc_camera_x`: normal /
  inverted, default normal). It used to have an "auto" default that swapped it
  for The Wind Waker and Twilight Princess GC; that swapped it where players
  didn't want it, so it's now only ever the player's choice (2026-12-18).
- Ports set before the game ID is known are redone once it is
  (`Libretro::Input::OnGameIdKnown`, from ApplySpeedOverrides).
- Real Wii Remotes in the browser: WebHID (see "Real Wii Remotes through
  WebHID" below). Not done: requiring one for motion games.
- Untested on the real games here (no discs): DOLs (game ID "ID-<name>") boot
  and pass the checksums through the new paths.

## Background shader readout (2026-12-07)
- `EJS_emulator.Module.dolphinShaderStats()` (WebGPU): `pending` (pipelines
  not ready: translating or compiling), `translating` (GLSL -> WGSL jobs in
  the worker), `uberPending`, `waveDone`/`waveTotal` (progress of the current
  wave: pipelines queued since the queue was last empty), `ready`, `failed`,
  `skippedDraws` (running total of draws with no ready pipeline). Menu FIFO
  headless: a 32-pipeline wave (29 uber) went 0 -> 32 over ~20 s, 0 failed, 0
  skipped draws. The arcade page's stats overlay (backtick) shows it as a
  `shader` line.
- Failed-shader capture: `EJS_emulator.Module.dolphinFailedShaders()` lists
  shaders that didn't translate (stage, naga's error, GLSL; up to 64 distinct)
  and `dolphinDownloadFailedShaders()` saves them as
  dolphin-failed-shaders.json. The worker now returns naga's error message.
  `failed` in dolphinShaderStats is shaders only; `pipelinesFailed` counts the
  pipelines they break (the first readout added both). User report: Super
  Paper Mario showed 64 failed, Paper Mario: TTYD 97 (both counts summed) —
  to collect and fix next.

## Native SDK routines: measured, not worth doing for TP (2026-12-08)
- Idea: recognize hot Nintendo SDK routines (memcpy/memset, PSMTX/PSVEC
  matrix math, GX register writes, libm) and run native versions instead of
  emulating them instruction by instruction.
- Measured first, with the Ordon trace (2026-12-07 23:57, batching fix in)
  and the TP decomp's GZ2E01 symbol list (zeldaret/tp
  config/GZ2E01/symbols.txt). New `scripts/symprof.py` maps every compiled
  block (ppc_<address>) to its function and ranks them.
- Result: 88.5% of the CPU thread is in game code, spread over ~3,150
  functions; the hottest is 1.6%. By area: J3D models/animation 21.7%,
  collision (dBg/cBg) 13.6%, lighting 5.7%, audio 5.9%, actor lists 5.4%,
  other game code 27.7%, the whole SDK (GX, PSMTX/PSVEC, libc, libm, OS)
  7.9% over dozens of routines. Biggest SDK routine: PSMTXConcat 1.25%; then
  __ieee754_sqrt 0.31%, GXSetTexCoordGen2 0.25%, GXLoadTexObj 0.24%,
  PSVECDotProduct 0.20%. memcpy/memset aren't in the list at all.
- Native versions of the top PSMTX/PSVEC routines (~1.9% together) would save
  maybe 1%, and must match Dolphin's paired-single rounding bit for bit
  (Force25Bit, FPSCR/FPRF effects) or physics and animation drift; GX writes
  would need the gather pipe replicated. Not done: risk out of proportion to
  ~1%.
- What the profile does say: the cost is per-instruction overhead spread over
  all game code (memory-access checks, block transitions, register traffic),
  so the general JIT items are the levers: direct calls within a batch module,
  compiling hot paths of blocks together, cheaper memory access.

## Two fixes from a TTYD console log (2026-12-08)
- **Vertex loader JIT broken since batching (7474425):** BuildModule started
  exporting "f0" (via BuildModuleMulti), but the vertex loader JIT's install
  looks up exports["f"]: every compile failed ("WebAssembly.Table.set():
  Argument 1 is invalid") and vertex loading fell back to the C++ loader.
  BuildModule exports "f" again; the batched block install builds its modules
  with BuildModuleMulti ("f<i>"). Menu FIFO: 1 wasm vertex loader, 0 failed.
- **TTYD / Super Paper Mario failed shaders:** both game INIs set
  BBoxEnable=True. The WebGPU backend has no bounding box
  (bSupportsBBox=false), but ShaderHostConfig took bounding_box from the
  config alone, so every ubershader declared the BBox storage buffer
  (`coherent buffer BBox`, which naga rejects, and which the backend has no
  binding for anyway): all ubershader pipelines failed (specialized shaders
  already dropped it via backend_bbox). bounding_box now also requires
  backend support. Effects that need bounding box behave as with Dolphin's
  bbox off; real support (storage buffer + atomics + async readback) would be
  separate work.

## Direct calls between blocks of a batch: no gain, reverted (2026-12-08)
- Tried: compile a batch's blocks together at install time and, at an exit
  with a fixed target (b, bc taken, fall-through) that's in the same module,
  `return_call <index>` guarded by pc == target, MSR feature flags and a
  per-block alive word (never reused; OnDestroyBlock clears it), instead of
  the fast-map lookup + return_call_indirect.
- New `test-content/jumpbench`: one function, 2048 labels each branching to
  one of two nearby labels (checksum `7875 b24f`, same with the JIT off).
  Only ~450 of ~4000 exits had their target in the same batch; single core,
  3 runs each: 100/102/93 it/s with direct calls vs 118/97/84 without:
  within noise. Expected anyway: V8 same-module indirect vs direct tail call
  is ~3.7 vs 1.8 ns, and the guards eat most of that.
- Reverted (code not kept). Batching already took the cross-module cost.

## Analog triggers (2026-12-08)
- GameCube L/R are analog (Sunshine's spray, many racing games); the gamepad's
  triggers only arrived as pressed / not pressed. Three layers:
  - EmulatorJS `gamepad.js`: a `buttonvalue` event when a button's analog
    value changes (>= 0.01); `emulator.js` sends it for whatever is bound to
    L2 / R2 as new inputs 24 / 25 (0..0x7fff) next to the digital press.
  - RetroArch `emulatorjs_input.c`: keymap slots 24 / 25; RETRO_DEVICE_ANALOG
    with RETRO_DEVICE_INDEX_ANALOG_BUTTON returns them for L2 / R2 (0 falls
    back to the digital button, as before). In patches/retroarch-emulatorjs.patch.
  - Core (Input.cpp): the analog L/R were already `Trigger0+/1+`; the digital
    click (full press) was `Trigger | (L2 & !Trigger)`, so any pull past 50%
    counted as a click, and `!` being 1 - x in Dolphin's expressions made a
    half-pulled trigger with the digital press a click too. Now
    `(Trigger > 0.95) | (L2 & !(Trigger > 0))`.
- Tested: a fake standard gamepad in headless Chrome, left trigger 0.3 / 0.7
  / 1.0 / 0 -> simulate_input(0, 24, 9830 / 22937 / 32767 / 0) plus the
  digital L2. Not verifiable here on the core end (no input test program):
  check in a game.
- Bug, found in Sunshine (half press still a full press): EmulatorJS's
  `GameManager.simulateInput` treats inputs 24-29 as hotkeys (24 quick save,
  25 quick load, ...) and never passes them to the core. The test above hooked
  that function, so it saw 24 going in. Moved to inputs 30 / 31 (keymap and
  `ejs_value` in emulatorjs_input.c, `30 + j - 12` in emulator.js); test now
  hooks `gameManager.functions.simulateInput` (the call into the core):
  9830 / 22937 / 32767 / 0 on input 30.
- Also: EmulatorJS caches the core in IndexedDB by URL, `cores/<file>?v=
  <buildStart>`, for 5 days when the server sends no max-age (nginx sends
  `no-cache`). buildStart is `dist/data/cores/reports/dolphin.json`, which
  hadn't changed since 7e24558, so a browser could keep an older core for
  days after the site updated. Commit `reports/dolphin.json` with every core
  (scripts/build.sh writes it); the website's Dockerfile now also sets it from
  the core's hash.

## Netplay (2026-12-08, `netplay` branch)
- This EmulatorJS's netplay: the host runs the game and streams its canvas
  (captureStream(30), ~1.8 Mbps) and audio to the guests over WebRTC; guests'
  emulators are paused, their presses go back over a WebRTC data channel.
  The netplay server (EmulatorJS-Netplay, rust branch) only lists rooms per
  domain + game id and relays the WebRTC setup (socket.io).
- Changes in netplay.js:
  - A server under a path (`EJS_netplayUrl = origin + "/netplay"`): socket.io
    goes to `<path>/socket.io` (io() took the path for a namespace).
  - Rooms keyed by `EJS_netplayGameId` (settable at runtime on the window)
    before `EJS_gameID`, which also keys the settings in localStorage.
  - `netplay.host() / join() / leave() / rooms()` for pages with their own UI
    (the menu is hidden behind the cube on jaredlytle.dev), and `netplay`
    events on the emulator: joined / video / players / left / failed / error.
  - Bug: guests numbered themselves by their place in the server's player
    list, a Rust HashMap (random order), so a guest could drive player 1. The
    host now assigns ports per connection (2, 3, 4 in connect order).
  - Bug: guest presses went over the data channel and again through the
    server; the server's copy lands late, after the release: ghost presses.
    The server path is now only used while no data channel is open.
- Tested headless (two browser contexts, local server behind a /netplay
  proxy, a 512-byte GBA test ROM showing KEYINPUT as the backdrop colour on
  mGBA): room listed, joined, guest gets 1280x720 video with the right
  colour, guest's A arrives at the host once each as player 2.
- Gotcha found: a canvas with zero height captures no frames (my test page);
  the site's emulator iframe has a real size, fine.
- Same random order bit the host: its own presses went out as whatever
  index it had in that list (sometimes player 2). The host is now always
  player 1 (getUserIndex).
- The netplay server is now built into the arcade service
  (ReviRevi/arcade-service, src/netplay.js: same socket.io protocol,
  approved players only, names from accounts), at
  `EJS_netplayUrl = origin + "/arcade/api/netplay"`. A refused connection
  (not signed in) now also comes as a `netplay` error event.
- Site test (jaredlytle.dev's arcade built locally, mocked arcade service,
  two browsers): host from the online panel, the other sees them on the
  same game and joins; the guest's cube shows the host's game (host holds
  Right+L: the guest's screen turns the matching colour, 3/3 runs).

### Netplay: real-world black screens (2026-12-09)
- N64 (Pokémon Stadium): many games draw with alpha 0. A WebGL canvas with
  alpha captures those pixels as black (checked: clear to (1, .5, 0, 0)
  captures as black with alpha, orange without). The site makes the
  emulator's WebGL canvas opaque (player.html; GameCube's WebGPU canvas was
  already `alphaMode: 'opaque'`).
- Guests still black on SNES across the internet: EmulatorJS called the
  connection made as soon as the host's offer arrived (ontrack fires before
  any network path works), so a failed connection showed a black canvas
  forever. Now: "video" only once a frame decodes; no frame in 25 s ->
  "failed" with reason network (no path) or no-video (a path, no picture).
- `netplay.diagnostics()`: per peer connection state, the candidate types of
  the path in use (host / srflx / relay) and the types found, frames, bytes.
  The site shows it in the stats overlay (` key) and the online panel.
- Regression from the above: the "video" event waited for the video
  element's loadeddata, which didn't fire in real use, so after 25 s a
  working stream was cut off as "no picture". Now the first frame the draw
  loop actually draws marks it connected. Tested 35 s.
- diagnostics() also gives the other side's candidate types, "host(mdns)"
  (a hidden .local address) vs "host(ip)", and connection checks sent /
  answered / failed routes, for "no path" cases.
- Host kept a peer connection for every guest that ever tried to join (each
  attempt is a new socket id): they sat at new/new forever. Closed when the
  player list no longer has that socket.
- diagnostics() also counts button changes per connection (sent by the guest, received by the host, with the host's port for that guest) and the data channel's state.
- Stream quality: capture at 60 fps (was 30), ceilings 5 Mbps direct / 1.5 Mbps relayed (were 1.8-2.5 / 0.9), degradationPreference balanced (was maintain-framerate, which gave up all sharpness first). WebRTC's congestion control goes lower by itself on weak connections.

## Parked idea: whole functions compiled ahead (2026-12-09, not built)

Static recompilation (N64: Recompiled, XenonRecomp / Unleashed Recompiled,
the GameCube recompilers gcrecomp, DolRecomp, NWiiRecomp) translates a game's
whole program ahead of time. Done in full it takes hand work per game (function
boundaries, jump tables, a runtime replacing the console). The generic part
for this port is a hybrid that keeps Dolphin underneath (as ReXGlue keeps
Xenia, with its JIT swapped for ahead-of-time code):

- Compile whole functions of the game's main program into one WebAssembly
  function each: registers in locals, loops and branches inside the function
  as real control flow, no dispatcher trip between its blocks. Either the
  first time a function gets hot, or by scanning the DOL at first boot; cache
  the result per game (IndexedDB) so later runs skip the warm-up.
- Anything uncertain falls back to the current JIT: unclear boundaries or jump
  tables, code loaded later (RELs), code that changes (the icbi invalidation
  the JIT already handles drops the compiled function too), indirect branches
  (through the normal block lookup).
- Needs downcount / exception checks at loop back-edges inside a function to
  keep timing. Memory accesses still go through fastmem / the slow path.
- Ceiling: only the time spent in translated game code. Measure first: in
  Ordon, split frame time into generated code vs. dispatch / block lookup vs.
  hardware emulation (GPU, DSP, video). Under about half in game code, not
  worth it. This is item 2 of the to-try list (several blocks as one
  function), taken to whole functions.
- Per-game packs built offline would be faster still but contain the game's
  code: never shared through the cloud.

## Game Boy Advances on the link cable (branch gba-host)

For GameCube ↔ GBA games (Four Swords Adventures, Crystal Chronicles, the
Tingle Tuner): Dolphin's own integrated GBAs (its mGBA, `-DUSE_MGBA=ON` in
`scripts/build.sh`), one per controller port set to the new controller type
"Game Boy Advance (link cable)". New in the patch:

- `DolphinLibretro/GBALink.cpp`: Dolphin's GBA host interface (the libretro
  fork returned none, so no GBA ever showed a screen). Each finished GBA frame
  is copied into a per-port buffer the page reads out of the core's memory.
  Exports (`EMSCRIPTEN_KEEPALIVE`):
  - `dolphin_gba_port(port, on)`: port 0-3 becomes a GBA (or a controller)
  - `dolphin_gba_port_is(port)`: whether a GBA is in it now
  - `dolphin_gba_rom(port, path)`: a cartridge for it (none: the game sends
    the GBA its program over the cable)
  - `dolphin_gba_screen(port)`: `{ u32 frame, width, height; RGBA pixels[240*160] }`
- `Input.cpp`: the GBA controller type (the port's RetroPad is the GBA's
  B, A, L, R, Select, Start and D-pad); a port that's already a GBA (a save
  state put it there) keeps its GBA running.
- `Boot.cpp`: the GBA BIOS is `<system>/gba_bios.bin` (the page writes it
  there; each GBA reads it as it starts); no cartridges by default.
- `Externals/mGBA/CMakeLists.txt`: `_GNU_SOURCE` for Emscripten (strtof_l).
- `emulatorjs.patch` (netplay.js): the host adds a second, small video to
  each guest's connection if the page offers one
  (`window.EJS_netplayGuestVideo(player)`, player 1-3 = ports 2-4); the guest
  hands it to the page (`window.EJS_onNetplayGuestVideo(stream)`). The arcade
  sends each guest only their own GBA's screen this way.

Tested here (headless Chrome, colorbars.dol): a GBA in port 2 runs a test
ROM at ~57 fps with its screen read out; player 2's buttons drive it and
player 1's don't; over netplay the guest got the 240x160 stream of their GBA
and its colour followed their button presses; a save state with a GBA loads
when the GBA is already plugged in (Dolphin rejects a state whose SI devices
differ, so the arcade plugs last time's GBAs in before resuming).

Not tested: a real GBA BIOS with a real game (needs the user's). The
Cult-of-GBA open-source BIOS can't stand in: it has no JoyBus/multiboot
receive (its MultiBoot call is a stub and reset always jumps to the
cartridge), so it can't boot what the GameCube sends.

## Dynamic CPU clock (on by default)

When the emulated CPU can't finish a frame within a display refresh, the core
steps Dolphin's CPU clock override down (5-15 points at a time, about as
much as frames are over, floor 70%); with room to spare (frames under 80% of
a refresh for two seconds) it steps back up by 5. Games that need the full
clock then slow down internally instead of the whole thing stuttering.

- Timing: each frame from its kick (`DoFrameStep`) to its end, stamped on the
  CPU thread in `Callback_NewField` (`dolphin_frame_step_end_ms`), so time
  spent waiting for the display doesn't count; single core times
  `RunSingleFrame`. Decisions on half-second windows (median frame time),
  acting on two-second averages.
- A step down is judged over the two seconds after it (skipping the first
  half second): if frames didn't get at least 6% faster (the GPU or the
  browser was the limit, not the CPU), it's undone and not tried again for
  10 s, doubling to 80 s while it keeps not helping.
- Off when the clock is fixed: `DOLPHIN_CPU_CLOCK`, or the core option.
- Page globals (emulator frame, before the game starts):
  `DOLPHIN_DYNAMIC_CLOCK = 0` off; `DOLPHIN_DYNAMIC_CLOCK_MIN` floor
  (default 70); `DOLPHIN_DYNAMIC_CLOCK_LOG` 1 changes / 2 every window;
  `DOLPHIN_DYNAMIC_CLOCK_TARGET` (tenths of a ms) a frame-time goal for tests.
- `dolphin_cpu_clock()` (percent) and `dolphin_dynamic_clock(what)` (0 last
  window's frame time in tenths of a ms, 1 on, 2 changes made, 3 wanted clock)
  for the arcade's stats overlay.

Tested here (2 vCPU, software WebGL, single core): fpbench (CPU-bound,
~35 ms frames) went to 70% with frames at ~17-25 ms; cpubench and colorbars
(frames well under a refresh) stay at 100%. This box is too noisy to tune
the judging threshold (frame medians swing ±25% at a fixed clock): real
hardware in dual core, where frames exclude the GPU's time, should be much
steadier. Tune on real games with the stats overlay.

## Block exit cache; function names for traces (2026-12-10)

Wind Waker trace (user, i7-11800H, dual core + pipelining, DevTools open):
the CPU thread is busy the whole time, ~90% of it in compiled game code
(3421 functions, 9288 blocks); the page thread spends ~70% waiting for it, so
the emulated CPU is the limit (as in the Ordon trace). By game function
(zeldaret/tww symbols, `scripts/symprof.py`): actor-list searches ~9%
(`cNdIt_Judge` 4.2%, `cTgIt_JudgeFilter` 3.4%, `fpcSch_JudgeByID` 1.5%),
collision ~7%, J3D animation/matrices ~5.5%, audio ~2.5%, sea/sky/grass ~3%.
The searches are tiny loops making an indirect call per actor: two block
transitions per actor.

- **Exit cache** (CachedInterpreterWasm.cpp, `DOLPHIN_WASM_JIT_EXITCACHE=0`
  turns it off): every block exit looked its next block up in the
  dispatcher's map (fast_map -> JitBlock -> normalEntry -> fn, four dependent
  loads and three checks; a map collision went back to the C++ dispatcher).
  Each exit site now has a slot { pc, feature_flags, epoch, fn } holding the
  block it went to last, checked first and filled by the lookup. Any
  destroyed block bumps the epoch (OnDestroyBlock), which empties every slot.
  32768 slots handed out round-robin; sites sharing one only miss more.
- New `test-content/judgebench` (shaped like `cNdIt_Judge`: 512-node list,
  same judge function through a pointer for a whole search): checksum
  `6f0c 5ad3` (JIT off and on, single and dual core). Single core, 4 pairs:
  194-204 it/s off vs 270-284 on (+37%). transbench (random targets, the worst
  case: nearly every exit misses) ~5% slower, within this box's noise;
  transbench4k about the same. Checksums unchanged: fpbench `c056 bd4f`,
  psqtest `f6cd 5bc8`, transbench `9bd1 bb6b`, transbench4k `e359 36cb`,
  single and dual core.
- **Function names:** the site's core has no name section, so traces show
  Dolphin's code as `wasm-function[N]`. build.sh now links with
  `--emit-symbol-map` and keeps the map in `symbols/dolphin-thread-wasm.symbols.gz`
  (not shipped to players). Numbers change with every build: use the map from
  the same commit as the traced core. `scripts/traceprof.py Trace.json.gz 40 40
  --names symbols/dolphin-thread-wasm.symbols.gz`; symprof.py now finds the
  CPU thread by its `ppc_` blocks, so it works without names.

## GBA without a BIOS; audio stretch; eased clock; return cache; repack (2026-12-10)

- **JoyBoot without a BIOS** (`Core/HW/GBAJoyBootHLE.cpp`, wired in
  GBACore.cpp): a GBA started with no BIOS file and no cartridge waits in an
  idle loop in IWRAM (marked "JBHL" there, so a save state shows it's still
  waiting) while the core answers the GameCube's JoyBus commands as the BIOS
  would, decrypts the program into EWRAM and starts it at its JoyBus entry
  (0x020000E0, boot mode byte 0xC4 = 1, RCNT in JoyBus mode). SWIs come from
  mGBA's HLE BIOS as for any BIOS-less GBA. A real BIOS file, if present, is
  used as before. Every JoyBus reset starts a new session (games probe with
  resets; the library's boot starts with one and expects status 08, then 18).
  Written from the protocol, not from BIOS code; the sending side was learned
  from the Wind Waker decompilation's SDK library and Dolphin's DSP HLE
  (DSPHLE/UCodes/GBA.cpp), and the test sender below was written from the
  protocol description in GBAJoyBootHLE.h (no decompiled code).
  `test-content/joyboot`: GameCube program that JoyBoots `gba.S` to port 2
  and checks every reply; rows 300 (ff = booted), 330 (status | error << 8),
  360/390 the booted program's JOY_TRANS (600DB007). Passes; GBA screen red.
- **Audio stretch** (web; **off by default** since the next commit,
  `DOLPHIN_AUDIO_STRETCH=1` turns it on: on the user's machine the build with
  it ran in bursts, fine / slow / fine, most likely the frontend's audio sync
  waiting on a buffer kept full): when a frame takes over 1.2 refreshes, Audio.cpp
  pushes the real time's worth (up to 3 frames) so the frontend doesn't run
  dry; the mixer's granule queue (new `MAIN_AUDIO_GRANULE_STRETCH`, on for
  the web build) replays granules while it's short, more the shorter it is,
  so the sound slows at its own pitch instead of crackling. Not listened to
  here.
- **Dynamic clock eased:** steps 3-10 down / 3 up (were 5-15 / 5), and a new
  clock moves one point every 3 frames.
- **Return cache** (`DOLPHIN_WASM_JIT_RETCACHE=0` off): call exits push {return
  point's exit slot, return address} on a 64-entry shadow stack; a blr exit
  whose LR matches the top (or the entry below) uses and pops that slot.
  `test-content/retbench` (two small functions called from 64 sites;
  checksum `9a27 ac32`): no change with default block following (the calls
  are followed into the caller's block), +6% (591 -> 625 it/s) with
  DOLPHIN_WASM_JIT_FOLLOW=0. Kept: correct, cheap.
- **Repack** (`DOLPHIN_WASM_JIT_REPACK=0` off, N>1 = most blocks, default
  2048): compiled blocks count their entries (`WasmEntryOperands::hits`, the
  old padding word) and their function bodies are kept; every 3 s (real
  time) the blocks covering 95% of entries are rebuilt into one module (at
  most 4 MB), old slots freed, exit-cache epoch bumped; skipped when 90% of
  them are already packed together. transbench4k single core: 66 -> 70 it/s
  (3 of 3 pairs; one repack of 3464 blocks, 2.1 MB). Smaller than the
  module-crossing microbenchmark suggested: the register flush/reload and
  slice bookkeeping around each transition dominate.
- Checksums with everything on, single and dual core: fpbench `c056 bd4f`,
  psqtest `f6cd 5bc8`, transbench `9bd1 bb6b`, transbench4k `e359 36cb`,
  judgebench `6f0c 5ad3`, retbench `9a27 ac32`.

## Split (2026-12-10): experimental parts moved to a branch

On the user's machine the e082bec build had hiccups every few seconds even
with the audio push off. Kept on main: the BIOS-free JoyBoot and the eased
dynamic clock. Moved to branch `experimental-jit-audio` (= bef0130) for
review: the return cache, repacking and the audio stretch (Mixer granule
stretch, MAIN_AUDIO_GRANULE_STRETCH, Audio.cpp real-time push). The notes
above describe them as they are on that branch. Tags: pre-gba-hle (8f6a2e3),
pre-audio-toggle (e082bec), pre-split (bef0130).
- (later the same day) The return cache is back on main, as on the branch
  (`DOLPHIN_WASM_JIT_RETCACHE=0` turns it off). Restore tag: pre-retcache.
- GBA JoyBus log: `DOLPHIN_GBA_LOG=1` (read on the main thread at game load:
  the page's globals aren't visible to the GBA threads) prints each GBA's
  JoyBus commands, bytes and replies, repeats folded, the first 3000 lines per
  GBA; `EJS_emulator.Module._dolphin_gba_log()` prints the whole log at once
  from the page. For comparing a game's exchange with the real BIOS and with
  JoyBootHLE (Four Swords Adventures sees the GBAs but never starts them).
  The log now folds the loader's program words (first and last 8 shown, the
  rest counted) and notes what the loader decided: key B and length, CRC
  received vs computed, proof, game code, echo. Four Swords' first log (cut
  off by the line limit) showed the exchange fine through the start of the
  program transfer.
- Four Swords' second log: the loader answered three status polls, then a
  GBA state load switched it off (`[link on]`, status 08 forever, the game
  resetting in a loop). Now, with no BIOS and no cartridge, any GBA state
  load hands the GBA back to the loader unless a JoyBoot program is running
  in it (boot mode byte 0xC4 = 1, a branch at 0xE0, CPU outside the BIOS
  area). Tested: a state saved with the Cult of GBA BIOS running, loaded
  without a BIOS: the loader boots test-content/joyboot's program.
- Later idea (user): a splash screen for the BIOS-less GBA, like the real
  BIOS's boot logo, while it waits.
- Four Swords' third log: the whole JoyBoot went through (33440 bytes, CRC
  e0b1 = e0b1, proof and game code accepted, program started), then the game
  kept resetting the GBA (status 08 every time): the program doesn't answer.
  The log now prints the program's entry words at start and, for 80 lines
  after, the GBA's pc, cpsr, IE/IF/IME, JOYCNT/JOYSTAT, RCNT and DISPCNT.
- Four Swords' fourth log: entry 0E0 holds code (ldr r3,[pc,#0x70]), not a
  branch; right after start the CPU sits in a 4-instruction loop at
  0x02000114-0x120 with IE/IME 0, DISPCNT 0x0080 (forced blank: the white
  screen), JOYSTAT 08 (the program wrote JOY_TRANS) and JOYCNT 01 (the
  GameCube's resets, unhandled). The log now also dumps the startup code
  (0xE0-0x19F) and the cable registers at start, to decode the loop. Note:
  after the loader, JOY_RECV is 0; after the real BIOS it would still hold
  the GameCube's last word (the echoed game code).
- Four Swords without a BIOS, found: its JoyBus entry trades the game code
  with the GameCube itself (posts header 0ACh in JOY_TRANS, waits for JOYCNT
  flags == exactly 4 (read), acks, == exactly 2 (written back), acks, checks
  JOY_RECV against it, then unpacks its payload with SWI 11h and jumps). The
  loader had been doing that exchange on the program's behalf, so the program
  waited for a read that never came and the GameCube gave up and reset it.
  Now the loader stops once the GameCube has read the proof and starts the
  program with clean cable registers (JOYCNT/JOYSTAT/JOY_* = 0); everything
  after goes through mGBA's real JoyBus. The joyboot test program does the
  same exchange (own code, strict JOYCNT checks): PASS, and the state-load
  test PASS. "Program running" (state load) now checks the 0C0h branch, since
  Four Swords' 0E0h entry is a load, not a branch.
- Four Swords' movies ran the emulated CPU flat out (trace 20261210T151212):
  its video decoder stores its pixels with quantized psq_st into the locked
  L1 cache (physical 0xE0000000, 16 KB), which the WebAssembly JIT's memory
  fast path didn't know (RAM only), so each of those stores ran the whole
  Interpreter (psq_st -> Helper_Quantize -> MMU::WriteToHardware). The JIT
  now serves the locked cache from its host buffer after BAT translation,
  as MMU::Read/WriteToHardware do (before RAM and the cache-inhibited store
  rule). test-content/lcbench (decoder-shaped psq_st/psq_l/plain accesses to
  the locked cache): checksum 541f cde7 with and without the JIT; 3304 ->
  7142 it/s. Other checksums unchanged (fpbench, psqtest, transbench,
  judgebench, retbench).
- GBA loader splash (GBAJoyBootSplash): while the GameCube sends the program,
  a BIOS-free GBA shows a cube and a handheld joined by a cable (original
  art, mode 4, drawn by the core while the CPU idles): pulses run down the
  cable, the handheld's screen fills with the real progress, then "LINKED!",
  sparkles and a two-note chime; the program starts 40 frames later (the
  GameCube sees status 0, nothing posted, meanwhile). Display and sound go
  back to power-on values before the program starts. joyboot test: PASS.
- GBA loader splash, second version (the user's pick from two mockups): in
  the spirit of a console boot logo, original art. On white, a soft lavender
  band sweeps right to left and reveals a small purple cube and "LINK BOOT"
  (own heavy slanted 7x9 letterforms, 2x); a row of 24 dots under them fills
  with the real transfer progress, each dot the next color of a rainbow
  (red to violet); once the program is in (and the sweep is over), a shine
  passes over cube and wordmark with the two-note chime, and the program
  starts 40 frames later. Mode 4, redrawn per frame, only changed halfwords
  written. joyboot test: PASS.
- Four Swords' movies, second trace (20261210T161439, with the locked-cache
  fix): the slow helpers fell from ~165 to ~45 ms per second of video; what
  was left of them was dcbz (Interpreter -> ClearDCacheLine -> eight
  WriteToHardware calls per line). The JIT now zeroes the line inline (four
  8-byte stores) when it's RAM or the locked cache; HID0.DCE off, low MEM1
  (the low-dcbz hack), page tables etc. still go to the Interpreter.
  lcbench now zeroes lines in RAM and the locked cache too: checksum
  9a27 a76b with and without the JIT; dcbz gone from the JIT's fallback
  counts. The rest of the video time (~85%) is the decoder's own compiled
  code (blocks around 0x8042b000), i.e. raw JIT speed.
- WebAssembly JIT, cache-control instructions (the user: "be thorough"):
  dcbz_l like dcbz (plus the HID2.LCE check); dcbf/dcbst/dcbi without data
  cache emulation call JitInterface::InvalidateICacheLine directly (dcbi in
  user mode and dcache emulation: Interpreter); dcbt/dcbtst/sync/eieio are
  no-ops, as in the Interpreter, instead of a fallback each. (ps_res and
  ps_rsqrte were already compiled; the comment saying otherwise was stale.)
  lcbench now also does dcbz_l and patches code in RAM flushed with
  dcbst/dcbf/dcbi, with the instruction cache off so only the dropping of
  compiled code decides (row 410 counts stale runs: 0). Checksum bf7d c32a
  with and without the JIT; the other checksums unchanged.
- Video settings groundwork: dolphin_anti_aliasing and dolphin_max_anisotropy
  now apply while a game runs; dolphin_video_info (most MSAA samples: 1 on
  WebGL 2, which lacks multisample textures; EFB scale; WebGPU or not) and
  dolphin_dynamic_clock_hold (keeps the clock still while measuring).
  Fixed: a live EFB scale change only went into g_Config, so the next config
  change (VideoConfig::Refresh) put the old scale back; it's in the config
  too now.
- GPU trace on demand: globalThis.DOLPHIN_GL_TRACE_FRAMES = n (player frame)
  traces the next n frames from the start of the next one ([gltrace] lines:
  draws with viewport, projection type and raw values, EFB scissor offset;
  clears; EFB copies with rects and scale flags), then resets to 0. For the
  Twilight Princess collection screen's short Link.
- Measured and dropped: skipping the fast path's RAM range check (loads only,
  experiment flag never committed) changed judgebench/transbench4k/retbench/
  fpbench within noise; the check is ~3 cheap, perfectly predicted ops.
- Twilight Princess (trace 20261210T171622, zeldaret symbols): compiled game
  time is flat (top function 1.8%, PSMTXConcat 1.4%, memcpy not in the top
  30): HLE of library functions would buy ~2-3%. CachedInterpreter::Run
  (block dispatch) ~12% of the CPU thread: the biggest target.
- Twilight Princess's short Link (collection screen, WebGPU only; right on
  WebGL): the game draws Link with a 608x448 viewport whose top is 100 lines
  above the EFB (GPU trace), cropped by the scissor. WebGPU needs viewports
  inside the render target; the runtime clamped it, squeezing 448 lines into
  348. Now (bSupportsOversizedViewports = false for WebGPU) VideoCommon clamps
  the viewport itself in BPFunctions::SetScissorAndViewport and folds the
  difference into the projection rows (x' = x*sx + w*ox, y' = y*sy + w*oy;
  clip y up, window y down) and the pixel-center correction, so geometry is
  cropped as by the full viewport. Normal rendering pixel-identical (GPU
  recording on WebGPU, before/after).
- Audio froze games past 2 GB of memory: RetroArch's RWebAudioQueueBuffer
  shifted the sample pointers with >> (signed), so pointers above 2 GB
  (negative as int32) read the wrong place and threw, ending the main loop.
  Now >>>, and a failure drops that audio instead of throwing. (The arcade's
  GBA screen reader and state saving had the same pointer bug: fixed there.)
- Post-processing option dolphin_post_shader (disabled / FXAA, live): plumbed;
  on the WebGPU present path it doesn't show yet (investigating).

## Audio: AudioWorklet ring with WSOLA stretch (2026-12-10)

- **What clicked before:** RetroArch's RWebAudio turned every 10 ms of audio
  into its own AudioBufferSource scheduled back to back. An underrun cut the
  wave mid-cycle (click) and restarted it mid-cycle (click); start times
  rounded to samples could leave one-sample gaps/overlaps at seams; and every
  chunk allocated a buffer and a source on the main thread.
- **Now** (`emscripten/library_rwebaudio.js` in retroarch-emulatorjs.patch):
  when the page is cross-origin isolated (the threaded cores are), the driver
  copies samples into a SharedArrayBuffer ring and an AudioWorklet plays it on
  the audio thread. Control words: [0] written, [1] released (the worklet keeps
  ~16 ms of played input for its splice search), [2] underruns, [3] speed ×1000,
  [4] consumed. RetroArch's write-avail (rate control and audio sync) is the
  latency target minus the exact unplayed amount, so pacing is as before and
  nothing extra is pushed (the earlier stretch's stall can't happen).
- **WSOLA:** 20 ms Hann grains at a 10 ms output hop. With ≥ 3/4 of the
  latency target queued (48 of 64 ms) grains are taken back to back: exact
  passthrough (white-noise test: max error 6e-8 at a fixed 82 ms delay). Below
  that the input hop shrinks linearly to half at 30 ms queued and each grain
  is placed (±6 ms search, coarse then fine correlation) where it continues
  the last one, so audio slows at its own pitch. Fill is smoothed (50 ms
  falling, 200 ms rising); speed 1 is kept until 6 ms below the threshold.
- **Underruns:** with < 1 grain queued the last grain's falling half-window
  finishes and silence follows; restart after 30 ms queued with a rising
  half-window. No step larger than the signal's own (440 Hz test).
- Simulated emulator speeds (440 Hz, 64 ms latency, 8 s): 120/100/90/75%:
  0 underruns, pitch 440 Hz, speed follows (0.9 → ~0.9, 0.75 → ~0.73);
  60%: 5 underruns in the first 2 s, none after; 50% and below: soft gating
  (half speed is the floor).
- Browser (menu.dff, SwiftShader, emulator at ~40%): worklet active, speed
  0.5-0.8, fps 24.9 vs 23.4 with the old path (no cost).
- `window.EJS_audioWorklet = false` before launch keeps the old path;
  `EJS_emulator.Module.rwebaudioStats()` shows path, fill, underruns, speed.
- Also: core options only count as updated when their value changed
  (Options.cpp); before, any change re-ran every live update and an EFB-scale
  "change" reinitialised RetroArch's video and audio.
- FXAA (`dolphin_post_shader`): the post-processing pass does run it on
  WebGPU (found, compiles, final pipeline every frame). The earlier "no
  change" came from headless screenshots of a WebGPU canvas being black; not
  yet checked by eye.

## Netplay and screen recording get the GameCube's sound (2026-12-10)

- EmulatorJS's netplay host capture (and its screen recorder) only knew
  OpenAL cores (`Module.AL.currentCtx`) and a `gameManager.audioNode` nothing
  sets, so RWebAudio cores (Dolphin) were never captured: "[NETPLAY HOST] No
  audio context found for capture", guests had no GameCube sound. Not new
  with the AudioWorklet ring; the old buffer sources weren't tapped either.
- RWebAudio now sends everything through one GainNode, published as
  `Module.rwebaudioOutput = { context, node }`; netplay.js
  (`_captureHostAudio`) and emulator.js (`collectScreenRecordingMediaTracks`)
  check it first. Browser check (menu.dff): capture connects, 1 audio track,
  recorder stream has audio.

## WebGPU canvases in the device's preferred format; netplay keeps its frame rate (2026-12-10)

- **Canvas format:** frames left Dolphin through a hidden WebGPU canvas with a
  plain texture copy, which needs the canvas in the frame's format
  (rgba8unorm). Macs (and most desktops) prefer bgra8unorm, so Chrome added a
  conversion pass and warned ("WebGPU canvas configured with a different
  format than is preferred by this device"). WGPURuntime.js `toCanvas()`:
  canvases now take `navigator.gpu.getPreferredCanvasFormat()`; same format
  as the frame: the plain copy, as before; different: one full-screen
  triangle (textureLoad, pixel for pixel; a pipeline per format). Used by the
  desktop canvas, the phone ImageBitmap path, the GPU-worker channel and
  `_show`. Check: a 37x23 pattern through the draw path into a bgra8unorm
  canvas reads back exact (0 of 3404 values off); the game runs in both
  present modes with bgra8unorm faked. The phone path's "shared image is not
  being accessed" WebGL errors (124 in 5 s) are the same with and without it:
  this box's software GPU, not this change.
- **Netplay:** `degradationPreference` "maintain-framerate" (was "balanced"):
  when the encoder must hold back it drops sharpness, not frames.
  `diagnostics()` adds codec, coder (the en/decoder: OpenH264 or libvpx are
  software), limit (host: qualityLimitationReason, cpu / bandwidth) and
  dropped (guest); the arcade's net line shows them.

## Netplay connection check: join test, then warn and drop (2026-12-10)

The host decides (netplay.js "Connection quality"; defaults overridable with
`window.EJS_netplayQuality`, `{ off: true }` turns it off):
- **Join:** when a guest's input channel opens, the host pings it 5 times
  (median round trip) and sends a 1.5 MB burst on a second data channel
  ("speedtest"), which the guest times (first chunk to last) and reports.
  That's the real path: the host's upload to this guest's download, no
  speed-test server. Needs >= 4 Mbps and <= 150 ms, else the guest is turned
  away with the numbers (and can't reconnect: the host ignores its signals).
- **Playing:** each second the guest reports frames decoded (the larger
  video: the game, not a GBA screen); the host compares with frames it sent
  over a 3 s window, so a slow host doesn't count against the guest. After a
  10 s grace, under 75% delivered (or a round trip over 250 ms) for 10 s
  straight: warning; 20 s more: dropped. Recovering clears it.
- Events: "netplay" { type: "quality", role, state: passed / rejected / warn
  / ok / kicked, name, mbps, rtt, ratio, reason, limit }; the arcade turns
  them into messages for both sides.
- Two headless browsers (colorbars.dol, local netplay server): pass (165 Mbps,
  42 ms; no false warnings over 20 s of play), reject (minMbps forced high:
  both sides told, guest leaves), warn then kick (forced: warn at 3 s, kick
  3 s later, guest leaves, its reconnect request ignored). The ping round trip
  includes the host page's main thread (busy with Dolphin's GPU work): ~40 ms
  locally here, well inside the 150 ms limit.

## Real Wii Remotes through WebHID (branch webhid, 2026-12-18)

Wii games can be played with real Wii Remotes in Chrome and Edge on a computer.
The browser has no Bluetooth for this, but a Wii Remote paired with the computer
is a HID device, and WebHID reaches it.

- **Core: `Core/HW/WiimoteReal/IOWebHID.{h,cpp}`**, a scanner backend like
  Android's (registered with the others in `WiimoteReal.cpp`, built only for
  Emscripten). The emulator page opens the remotes and moves their reports
  through a mailbox in the core's memory: 4 slots, each with a 64-report input
  ring (page → core) and output ring (core → page), counters the two sides own,
  and futex / `Atomics.notify` wake-ups on them, so no call crosses between
  JavaScript and C++ per report. `IORead` waits on the input counter for up to
  200 ms like hidapi's backend, and adds the 0xA1 header; `IOWrite` drops 0xA2.
  A slot's `state` and `gen` (bumped per remote) let a `WiimoteWebHID` notice
  its remote is gone (`IORead` returns 0, Dolphin disconnects it).
  `FindAttachedWiimotes` returns slots with an unclaimed remote; it runs even
  without "continuous scanning", once a player's source is Real.
- **Exports:** `dolphin_webhid_mailbox()` (its address; static storage, so it
  stays put when memory grows), `dolphin_webhid_player_slot(player)` (which
  slot a player's remote is in, -1 none), `dolphin_wiimote_set_real(player, on)`
  (Input.cpp: the player plays with a real remote whatever the frontend set
  for the port; off gives back the frontend's device),
  `dolphin_wiimote_real_is(player)` (1 / 0, -1 not a Wii game).
- **Page (website `public/emu/player.html`, `jlWiimote`):** opens the allowed
  remotes (a status request first: Windows lists remotes it can no longer
  reach, which open but fail the first write), puts each in a free slot, sends
  the core's output reports in order (`Atomics.waitAsync` on the output
  counter), and tells the arcade page when a remote comes or goes. Runs in a
  dedicated worker where the browser has WebHID in workers, on the page
  otherwise. The arcade page's Wiimotes panel (`src/gcWiimote.js`) chooses the
  remote (`requestDevice`, needs the click) and which players use one;
  the iframe needs `allow="hid"`.
- **Windows:** once a remote turns off, Windows doesn't let anything reach it
  again until it's paired again (desktop Dolphin re-enables its HID service on
  every scan; a browser can't). The panel shows the re-pair steps when a remote
  drops out; a small tray helper is the planned way around it.
- **Test:** `scripts/wiimote-test.mjs --dist <website dist> --dol mem2test.dol`
  runs the website's emulator page with a pretend remote (`jlWiimoteFakeHid`):
  opened, nothing sent until a player wants it, player 1 gets it (LED 1),
  reports flow both ways, unplugged → "lost" and Dolphin lets go, plugged
  back → player 1 again, player back on the controller. All pass with
  mem2test (Wii mode); a Wii DOL has no Bluetooth stack, so what the game does
  with the remote is for the real-remote test.

## Which Wii Remote the page remaps (2026-12-22)

The website's Controller buttons has a layout per way of holding the emulated
Wii Remote (upright, sideways, with a Nunchuk), since the core turns the same
RetroPad input into a different remote button in each (Input.cpp). The page
asks which is in play:

- **Core: `dolphin_wiimote_device(port)`** (Input.cpp): 1 upright, 2 sideways,
  3 Nunchuk, 4 Classic / Classic Pro, 5 GameCube controller, 6 real Wii
  Remote, 0 nothing or not a Wii game; MotionPlus counts as the remote without
  it. It can change once the game ID is known (`OnGameIdKnown`), so the page
  asks again each second and re-applies when it does.
- **Page (website `public/emu/player.html`, `remapNow` / `jlRemapSystem`):**
  1-3 get the arcade's `wii` / `wiisw` / `wiinc` layouts, 5 and GameCube games
  the `gamecube` one, 4 and 6 the stock buttons (a real remote is never
  remapped). A core without the export: Wii games as before.
- **Checked** with mem2test (with `dolphin_wiimote_default_device` upright,
  sideways and nunchuk: 1, 2, 3, each layout applied) and fpbench (0, the
  GameCube layout).

## Memory card writes on demand (2026-12-22)

The arcade fingerprints a game's save files when it takes a resume state, so
a state only goes back in on top of the save it was taken with (website
`saveGuard.js`). Dolphin writes a GCI folder memory card to its files only
after the game has been quiet for a second (`GCMemcardDirectory::FlushThread`),
while the state already holds the card (`DoState` keeps the saves), so a state
taken within that second was fingerprinted with the old files and later
looked older than the save.

- **Core: `dolphin_flush_memcards()`** (DolphinLibretro/Main.cpp): both slots'
  pending writes now, through `MemoryCardBase::FlushNow` (a no-op except
  `GCMemcardDirectory`, which runs `FlushToFile` under its own write lock,
  only when save data is writable). GameCube games only. Emulation untouched.
- **Page:** the arcade calls it before writing out saves (`flushSaves`, which
  runs before every state) and before an upload (`cloudPush`). A core without
  it: as before.
- **Checked:** fpbench and mem2test call it 20 times mid-game (0.1 ms; the
  game keeps running, no errors).

## The Wii pointer from the page (2026-12-22)

The arcade aims the Wii Remote with the mouse or a finger. The page used to
send mouse events to the emulator's canvas, which RetroArch maps into its
pointer through its own idea of the viewport: it assumed a 16:9 Wii picture
has bars inside the 4:3 canvas, but the core stretches the picture over the
whole canvas, so the cursor moved a third further than the mouse vertically.

- **Core: `dolphin_aim(port, x, y)`** (Input.cpp): where the player points on
  the game's picture, -1..1 across and down; the pointer device's first
  index reads it instead of the frontend's pointer (NaN for x lets go).
  **`dolphin_aim_read(port, axis)`**: what the Wii Remote's Point group reads,
  in thousandths (tests).
- **Page:** `jlAim.point` calls it in Wii games, along with desktop Dolphin's
  pointer calibration (bar above the TV, 10 cm, 25° yaw, 20° pitch).
- **Checked** with mem2test in the arcade: canvas (0.5, 0.5) reads 0/0,
  (0.75, 0.5) 500/0, the edges ±1000, (0.5, 0.25) 0/500 (the old way read
  0/666 there).
- **Widescreen:** the pointer's 25° across fits a 4:3 picture; in a 16:9
  game (Super Mario Galaxy, measured from photos) the cursor went 4/3 as far
  from the middle as the mouse. `dolphin_video_info(3)` reports the
  picture's aspect (thousandths, `Libretro::frame_aspect`); the page scales
  left/right by (4/3) / aspect and shapes the arcade's screen to it.

## RetroAchievements (branch achievements, 2026-12-22)

The web build runs Dolphin's own RetroAchievements client (docs/achievements.md):
`USE_RETRO_ACHIEVEMENTS` on for EMSCRIPTEN (libretro builds turn it off),
`Common/HttpRequest.cpp` gets a web version (a synchronous XMLHttpRequest from the
calling worker, this site only, `X-Arcade: 1`), `DolphinLibretro/Boot.cpp` starts it from
the page's `DOLPHIN_RA_USER` / `DOLPHIN_RA_HOST` (casual, a placeholder token the arcade's
proxy swaps), and `Main.cpp` exports `dolphin_ra_events`, `dolphin_ra_summary` and
`dolphin_http_stats`. Badges aren't fetched in the core (the page has them).

- Found by `dolphin_http_stats`: the sign-in was queued (`client=1`) but never sent
  (`sent=0`): boot's `CloseGame` emptied the queue. Now it only does with a game loaded.
- Checked (arcade harness, colorbars.dol, a fake arcade API): the sign-in reaches the
  proxy as a POST with `X-Arcade: 1`, as the linked username with the placeholder token;
  the summary then has the player and their points. A `.dol` loads no achievements
  (Dolphin hashes discs only), so a game's set and unlocks need a real disc.
