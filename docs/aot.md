# Ahead-of-time optimization ("Optimize game performance")

Branch `aot` of gc-core. First target: The Legend of Zelda: Twilight Princess
(GZ2E01 / GZ2P01 / GZ2J01).

## What it is

The wasm JIT compiles one block at a time (a straight run of PowerPC code, up
to its first exit). Every exit between blocks flushes the cached registers to
memory, writes pc/downcount, checks the time slice, looks up the exit cache
and tail-calls the next block, which loads registers again. Removing only the
call (direct jumps inside a batch module, 2026-12-08) gained nothing: the
register traffic and exit bookkeeping are the cost.

This compiles a whole PowerPC function (all its blocks) as one WebAssembly
function:

- **One function, many blocks.** The function's blocks are sections of one
  wasm function, entered through a dispatch on pc (`br_table` over the
  function's address range), so it can be entered at its start and at every
  return point after a call.
- **Registers stay in locals.** The GPRs the function uses are loaded once on
  entry and live in wasm locals across all of its blocks and loops; they are
  written back only when control leaves the function (calls, returns,
  indirect jumps, end of the time slice) or before C++ helpers that read
  them (interpreter fallbacks, callbacks), and reloaded after those.
- **Internal jumps are plain branches.** An exit whose target is a block of
  the same function subtracts the block's cycles, and while the slice lasts
  branches back to the dispatch (`br $top`) with registers untouched.
  Everything else leaves as the per-block JIT does today (exit cache, block
  map, dispatcher).
- **Same semantics as the block JIT.** Each block's code is emitted by the
  existing per-block compiler (inline instructions, FPR cache, loops and
  forward regions inside a block, fallbacks), so correctness work done there
  carries over. Timing is charged per block exactly as now.
- **Invalidation.** All of a function's blocks share one table slot. When the
  game changes code (icbi), destroying any member block disables the whole
  function (every member goes back to the per-block path) and frees it once.

## Preparing ("Optimize game performance?")

On launching a supported game, the arcade asks once (remembered per game):
"Optimize game performance? This prepares the game for faster play and may
take a little while." Yes turns on the core option `dolphin_aot`; then, once
the game's main program is in memory and running:

1. **Find the code.** The main program (DOL) lists its code sections. Function
   starts: the entry point, every `bl` target inside the code, and standard
   prologues (`stwu r1,-N(r1)`) after a `blr`. A function runs to the next
   start.
2. **Find each function's blocks.** From its start, compile blocks with the
   normal analyzer (branch following off, so calls end blocks and their
   return points start new ones) and follow every direct branch target and
   fall-through inside the function (worklist).
3. **Compile** each function's blocks into one wasm function (above), in
   modules of many functions, with progress reported to the page ("Preparing
   … 37%").
4. **REL modules** (Twilight Princess keeps much of its game code in modules
   linked later): left to the JIT at first; prepared when they're linked
   (OSLink) in a later step.
5. **Budget.** Everything goes through the normal block cache (128 MB of
   operand space: a whole main program fits) and the browser's code space;
   the size of what's compiled and the time it takes are logged, with a
   budget (`DOLPHIN_AOT_BUDGET_MB`) until real numbers from Twilight Princess
   say what's safe.

Later: remember which functions were hot (addresses only, kept in the
player's browser) so later boots prepare those first; cache compiled code
locally once it's position-independent. Nothing derived from game code ever
goes to the arcade's servers.

## Switches

- `dolphin_aot` core option (the arcade's prompt sets it).
- `DOLPHIN_AOT=0/1` overrides it; `DOLPHIN_AOT_PIN=0` keeps the function
  compiler but flushes registers at every block like the block JIT (A/B of
  the register part alone); `DOLPHIN_AOT_BUDGET_MB`;
  `DOLPHIN_AOT_PRECISE_WB=0` and `DOLPHIN_AOT_KNOWN_FALLTHROUGH=0` (precise
  write-back, below); `DOLPHIN_AOT_FLOWDBG=1` prints each jump it can't place.
- `Module.dolphinAotStats()`: functions found / compiled, blocks, wasm bytes,
  time, entries and internal jumps.

## Test plan

1. test-content benches (fpbench, psqtest, transbench, judgebench, retbench,
   lcbench, brtest): identical checksums with AOT on and off, single and dual
   core; speed on each.
2. Twilight Princess (Jared): boot with the prompt, Ordon and Hyrule Field,
   fps with AOT on/off, `dolphinAotStats()`, a trace each.
3. Then the other heavy games (Wind Waker, TTYD), and REL preparation.

## Status (2026-12-14, first working version)

Built as designed, with three changes found by measuring:

- **Basic blocks, not the JIT's long blocks.** The first version compiled
  every entry point with the JIT's usual long blocks (conditional continue +
  branch following); they overlap, so code was compiled many times over
  (psqtest: 4.3 MB of wasm for 104 blocks, too big for V8 to optimize: 58%
  slower). Now each function's leaders come from its decoded instructions
  (start, branch targets, return points, reachable code only) and each block
  runs to the next leader (`Analyze` with a size cap; existing blocks over
  the range are invalidated first): no instruction is compiled twice
  (psqtest 0.3 MB). Conditional branches still don't end blocks (their
  fall-through stays inline; `DOLPHIN_AOT_CC=0` ends them), and a branch
  back to a block's own start loops in place.
- **Calls are wasm calls.** A call (bl/bctrl/blrl) to another AOT function
  calls it directly (looked up through the fast block map; only AOT
  functions, `WASM_JIT_AOT` in `calls`; depth up to 32). While a function
  was called that way its exits return instead of chaining; back in the
  caller, at the return point with time left, the pinned registers are
  reloaded and it carries on inline, else the dispatcher takes over from
  memory. retbench went from -22% to -9% with it. `DOLPHIN_AOT_CALLS=0`
  turns it off.
- **Pinned registers** gave no measurable difference on the test programs
  (`DOLPHIN_AOT_PIN=0` vs 1 within noise); kept, decided by real games.

Test programs (SwiftShader box, 2 cores, single runs, iterations/s, noisy
by ±20%): checksums identical with AOT off and on for all six.

| program | AOT off | AOT on |
|---|---|---|
| psqtest | 3894 | 5618 (+44%) |
| transbench | 358 | 621 (+73%) |
| judgebench | 355 | 507 (+43%) |
| retbench | 1234 | 1126 (-9%) |

To try it: `DOLPHIN_AOT=1` (in `jl-emu-globals` on the site) or the core
option "Optimize Game Code"; `DOLPHIN_AOT_DEBUG=1` logs every function's
size. The console prints `[aot] main program: …` at boot and `[aot] prepared
N functions (…) in … s` when done; `EJS_emulator.Module.aotStats` has the
numbers.

## Modules, budget (2026-12-14)

First Twilight Princess run (desktop, 16 threads): `prepared 4032 functions
(41234 blocks, 96.0 MB of WebAssembly, 124914 internal jumps) in 1.8 s`: it
works, but stopped at the 96 MB budget partway through the main program,
and no visible fps change. 256 MB ran fine, so that's the default now
(`DOLPHIN_AOT_BUDGET_MB`). Code size is ~2.3 KB of wasm per block, about 10x
the block JIT's; shrinking it is still open.

**Modules (RELs).** Much of TP's game logic is in modules loaded from the
disc after boot. The core now watches the OS module list (OSModuleInfo, head
at 0x800030C8) every ~250 ms once the main program is prepared. A listed
module whose section table holds addresses (OSLink has linked it), unchanged
on two scans in a row (its relocations are done by then), has its code
sections (bit 0 of a section's offset) compiled like the main program: same
function finding, blocks and calls. Modules share a separate budget on top
(`DOLPHIN_AOT_MODULE_BUDGET_MB`, default 128; installed AOT code is counted
live, so code that dissolves gives its bytes back). `DOLPHIN_AOT_MODULES=0`
turns it off. Each one logs `[aot] module <id> (0x…): N functions, K KB in
T ms`; totals in `Module.aotStats.modules`.

**Going round again.** Every dissolved function (its code patched, e.g. by
linking another module that calls into it, or the memory reused, or every
one when a save state loads and the JIT cache clears) marks its address
range. The next scan sends the module (or the main program) owning that range
round again, compiling only the functions that aren't compiled any more; at
most 16 times per module while it stays loaded. After a save state loads, the
main program is compiled again with the progress note shown again.

**reltest** (test-content/reltest): code in the data section (so only the
module scan can compile it), registered in the module list the way OSLink
does; each epoch does the same work, patching one instruction halfway and
back, and every 4th epoch unlinks the module for a while. Checksum `fa10
1319` with AOT off and on, 0 epochs differing; the module is compiled
within ~250 ms and only the patched function each time after. The other six
programs keep their checksums.

## Finding every function (2026-12-15)

User traces (7.1 build: modules, 256 MB), CPU thread's busy time:

| | Ordon before | Ordon now | Outset before | Outset now |
|---|---|---|---|---|
| optimized, main program | - | 54.0% | - | 42.7% |
| optimized, modules | - | 4.8% | - | 6.8% |
| JIT, main program | 76.3% | 33.2% | 83.8% | 26.7% |
| JIT, modules | 6.5% | 0.1% | 6.8% | 15.6% |
| dispatcher | 13.3% | 5.9% | ~9% | 5.6% |

The old Ordon trace's CPU thread waited 36% of the time (clock lowered by the
downclocker); the new one 2% (clock at 100%, which the user noticed).
Nearly all the main-program JIT time was in functions the first pass never
found (no aot_ start inside them; e.g. J3DAnmTransformFull::getTransform,
J3DGDSetGenMode, J2DPrint::parse): reached only through pointers (virtual
methods) and/or without a stack frame. The old compile loop did carry on past
a function's last block into what followed, which is how the test programs'
pointer-only functions were covered, but that stopped at padding and at the
block cap.

Now (`DOLPHIN_AOT_GAPS=0` turns it off): past the last instruction a function
reaches, the next code that follows a return, padding, or a branch that
doesn't jump forward over it starts a function, which is checked the same
way (a run of them is found one after another). Not after bctr or a forward
branch: a switch's jump table lands on its cases there. Each function found
this way joins the group of the first-pass function before it (up to about
half the block cap), compiled as one wasm function: separate wasm functions
made transbench (64 leaf functions called through a table) 25% slower, since
a call between wasm functions costs more than those functions; in a group
those calls are jumps. The console says `[aot] N functions found (M of them
past another function's end), in G groups`.

test-content/ptrtest: six leaf functions reached only through a pointer
table: all found, checksum `8aef 1004` off and on. All other programs keep
their checksums; transbench the same speed with the pass on or off.

## Correction: it was the budget; most-called first (2026-12-15)

Ordon trace 20261215T113625 (the build above): optimized code covers the
main program up to ~0x8028xxxx and nothing above it; 2571 of 2574 JIT blocks
sit above the last optimized function (the previous trace: the same, cut at
0x80297618). Functions are compiled in address order and the 256 MB budget
ran out about three quarters through the program, before the libraries
linked at its end (SDK, J3D, JSystem, MSL: PSMTXConcat, J3DLightObj::load,
__save_gpr, ...), which are among the hottest code in every scene. The
"never found" reading of the earlier traces was wrong: those functions were
past the budget, not missed. (The pointer-only pass is still right, and makes
a little more code, so the cut moved slightly lower.)

Now groups are compiled most-called first: the scan counts the bl call sites
into each function; a group's total decides its place (the entry point's
group first). When the budget runs out, what's left is code called from few
places. The console says so: `[aot] budget of N MB reached; ...`.
`DOLPHIN_AOT_ORDER=0` compiles in address order again. Still to do: smaller
code (~2.3 KB of wasm per block, ~10x the block JIT's), so the whole program
fits.

Also in that trace: no compile pauses, no unusual threads; the CPU thread is
98% busy throughout (the page thread spins in emscripten_get_now while it
waits for it). The short slowdowns the user sees are likely the dynamic clock's
trial step-downs (DOLPHIN_DYNAMIC_CLOCK_LOG=1 shows them;
DOLPHIN_DYNAMIC_CLOCK=0 turns it off).

Budget default now 512 MB (the user's call): Twilight Princess's whole main
program needs roughly 350-400 MB at today's code size. Most-called-first
stays as the safety net for bigger programs.

## Quiet re-compiles; first compile after a short wait (2026-12-15)

Ordon trace 20261215T120920 (512 MB, most-called first): 92.5% of the CPU
thread's busy time in optimized code (main 84.0%, modules 8.5%), block JIT
0.1%, dispatcher 4.0%. Fortune Street (Wii, 20261215T121635): 90% optimized,
1.1% JIT, dispatcher ~4%, CPU thread 98% busy.

- A game's cache invalidations (icbi over a few addresses) dissolve the
  function there; the next scan compiles it again. Those rounds no longer
  show the progress note: only the first compile, or a round of more than 64
  groups (after a save state loads), does; the rest log `[aot] main program
  again: N functions ...`. The main program has no limit on rounds any more
  (it had 16, after which dissolved functions stayed on the block JIT);
  modules keep theirs.
- The first compile waits until the main program has run 3 s
  (`DOLPHIN_AOT_DELAY_MS`), started over by a save state load (block cache
  cleared): the arcade loads its resume point right after the start, which
  threw the first compile away.

## Save/restore helpers inlined (2026-12-15)

Ordon's hottest functions after the matrix math were __save_gpr (1.8%) and
__restore_gpr (1.6%): a function saves its non-volatile registers by calling
into the middle of a run of `stw rN, d(r11)` (restores: `lwz`; the _fpr
ones: `stfd`/`lfd`) ending in blr. Each was a call between wasm functions:
every register written back before, reloaded after. The analyzer now takes
a call-follow filter (PPCAnalyzer::SetCallFollowFilter; only with
OPTION_BRANCH_FOLLOW off): AotJit gives it one that recognizes those
helpers by their instructions (consecutive registers, offsets rising, base
r11, up to blr; no names needed), so the call and its return are followed
and the stores or loads compiled in place; the callee's instructions don't
count toward the block's size, and the block's end in its function is taken
from its own instructions. `DOLPHIN_AOT_INLINE=0` turns it off; the console
says how many calls were inlined.

test-content/savetest: Metrowerks-style helpers, a function saving r20-r31
and f28-f31 through them, overwriting all, restoring; the C caller keeps its
own values in those registers across the calls. Checksum `c84e 9bde` with
AOT off, on, and inlining off; 4 calls inlined. Other programs unchanged.

## Leaner code, step 1: one shared exit per function (2026-12-17)

A dump of judgebench's AOT module (`DOLPHIN_AOT_DUMP=n` writes the first n
modules to /aotdump/<address>.wasm in the emulator's file system; binaryen's
wasm-dis reads them) showed where the size went: a 256-instruction function
was 102 KB of wasm (~400 bytes per PowerPC instruction, twice its blocks
compiled alone), with 4495 stores and the PowerPCState address as a
constant 5749 times. Every exit carried its own register write-back three
times over (out of time, the direct-call path with its reload, and the plain
exit), mostly cold.

Now every way out of a function (out of time, a call, a branch out, a pc
that isn't one of its blocks) writes back only what it changed since the
last write-back, puts the return address of a call in a local (L_RET, else
0) and branches to one shared exit after `$top`: there a call to another AOT
function is made (then, back at the return point with time left, the pinned
registers are reloaded and `$resume`, a loop around the whole body, goes
through the dispatch at the top again); called directly or out of time it
returns 0; else it returns the next compiled function for pc (the
dispatcher's loop calls it), or 0. judgebench's functions: 102338 -> 78994,
21463 -> 15463 bytes. Speed on the test programs the same within this box's
(large) noise, A/B against the previous core.

Found while measuring: a jump to the shared exit one level too far (onto
`$resume`) made every call take the slow road (dispatch, not a block of the
function, chain through the dispatcher): retbench 41% slower, correct
results. `DOLPHIN_AOT_COUNT=1` counts the shared exit's paths
(`Module._dolphin_aot_counter(0..7)`: leaves, calls, called, resumed,
chained, to the dispatcher; compile-time call / other exit sites).

Step 2: pc in a local (L_PC). Each exit loads npc once (stored to pc as
before, kept in L_PC); the two checks and the dispatch at the top use the
local instead of reading pc from memory three more times. L_PC is set from
memory on entry and from L_RET when resuming after a direct call. Checksums
unchanged; test programs at the top of this box's range.

## Leaner code, step 3: uncommon address translation out of line (2026-12-17)

Every load and store carried, besides its plain-RAM fast path, a full inline
copy of the uncommon translation (TranslateGeneric: data BATs, page
crossing, the locked cache, MEM2, cache-inhibited stores), in an `else`
that games rarely take. Now every AOT module starts with 16 helper
functions (fixed indices 0..15: size 1/2/4/8, load/store, MSR.DR off/on;
BuildModuleMulti's `helpers`), each TranslateGeneric as a function of the
effective address returning the host address or 0 for the slow path; the
access calls its helper (5 instructions) instead. Other sizes (dcbz's 32,
lmw/stmw ranges) stay inline, and so does the block JIT.
`DOLPHIN_AOT_MEMCALL=0` turns it off. judgebench's functions: 78994 ->
69611 and 15463 -> 12458 bytes (from 102338 / 21463 before step 1).
Checksums unchanged, lcbench's locked-cache accesses (through the helpers)
included.

## Float registers pinned in locals (2026-12-17)

GPRs used by an AOT function already stay in wasm locals across its blocks;
FPRs didn't: every jump between blocks wrote changed paired-single halves
back to memory and the next block reloaded them. Now the FPRs a function
touches (found by the sizing pass, as for the GPRs) are pinned too: loaded
once on entry and after resuming from a direct call, written back only at
the function's exits (Flush), the `$default` leave, and around anything that
leaves the function. Block-to-block jumps (own loop, `br $top`) keep them in
the locals; FPRs the function never touches aren't loaded. The emitter's
per-half `floaded`/`fdirty` masks carry the pinned set (`fpinned`) the same
way `loaded`/`dirty` carry `pinned`. `DOLPHIN_AOT_FPIN=0` turns it off.
All test checksums unchanged (fpbench, psqtest included). Speed: not
measurable on this box (psqtest varied 554-5734 it/s between identical
runs); profile in Chrome with the switch on and off.

## Cut-off blocks end with an inline store (2026-12-17)

A block cut off by the length limit (not ending in a branch) ends with
`WriteBrokenBlockNPC`, which only sets npc to the next instruction. The
wasm code still emitted it as an unknown callback: write every cached
register back, an indirect call into C++, then reload them all. It's now
the store itself, with every cached register kept. In the Ordon and Outset
traces of the 69ffe66 build the callback was 1.3-1.4% of the CPU thread.
`DOLPHIN_WASM_JIT_INLINE_BROKEN=0` restores the callback. Checksums
unchanged (fpbench has such blocks: its code went 0.8 -> 0.7 MB).

## Cheaper stores, block exits and register copies (2026-12-17)

Three bit-exact changes to the generated code, each with its own switch:

- **RAM before the gather pipe on stores** (`DOLPHIN_WASM_JIT_GP_LAST=0`
  for the old order). Every store first tested whether its address was in
  the GPU FIFO's page (0xCC008000), then whether it was RAM. The FIFO check
  now runs only on the uncommon path, after the RAM test fails; the two
  ranges can't overlap. About four operations and a branch less per RAM
  store. Checked with colorbars.dol, which feeds the GPU through the FIFO.
- **Known block-exit targets** (`DOLPHIN_WASM_JIT_KNOWN_NPC=0`). After an
  unconditional `b`/`bl` or a cut-off block, npc is a compile-time
  constant: pc is set from it without reloading npc, and "same block?" /
  "inside this function?" are decided while compiling instead of compared
  at run time. Code 0.7-2% smaller on the test programs.
- **`mr` (`or rA,rS,rS`) and `and rA,rS,rS`** emit the copy instead of
  `x | x` / `x & x`.

Looked at and left alone: the float code (every check in it is for
accuracy: 25-bit multiplier rounding, NaN hand-off, FPSCR.NI), and the
slow paths' register write-backs (cold code).

## Counting exits to the Interpreter (2026-12-17)

`DOLPHIN_WASM_JIT_EXIT_COUNT=1` (read when the JIT starts; when off, no
code is emitted for it) counts at run time every time compiled code hands
work to the Interpreter: a whole instruction that isn't inlined, the slow
path of an inlined one (a load/store that isn't plain RAM, a NaN float
result, an unexpected quantization type, ...), and every callback. Each of
these writes back and reloads the cached registers, which with pinned
registers is expensive (the cut-off-block callback alone was worth ~10%).

From the page console:

    EJS_emulator.Module._dolphin_wasm_jit_exit_report()   // top 80, most first
    EJS_emulator.Module._dolphin_wasm_jit_exit_reset()    // start over

Lines read `count  share  [slow path: ]instruction` or `callback: <name>`.

## DOLPHIN_* switches reach the CPU thread (2026-12-17)

Switches are set on the page's `globalThis` (e.g. from `jl-emu-globals`),
but in dual core the emulated CPU, and with it the JIT and AOT compiler,
runs in a worker with its own `globalThis`, so every switch read there
silently kept its default. At game load (`retro_load_game`, on the page's
thread, before the CPU thread starts) the core now copies every numeric
`DOLPHIN_*` global into a table that `WebGLDebugFlag` reads first on any
thread, and the JIT's own switches (`DOLPHIN_WASM_JIT`, `_DISABLE`,
`_FPRCACHE`, `_FPR_DEFER`, `_INLINE_CHECKFPU`, `_INLINE_BROKEN`,
`_GP_LAST`, `_KNOWN_NPC`, `_EXIT_COUNT`, `_PSQ_QUANT`, `_EXITCACHE`,
`_RETCACHE`) now go through it. Changing a switch takes a game restart.

## Cheaper trips to the Interpreter; NaN and infinity rules inline (2026-12-17)

The exit counts from Mario Superstar Baseball, Wind Waker and Fortune Street
showed where compiled code still hands work to the Interpreter: system
instructions (`mtmsr`, `mtspr`, `mfspr`, `mftb`, `rfi`, `sc`: 70% of
Fortune Street's), paired-single math with NaN results (millions in MSB),
and quantized loads/stores.

- **Narrowed write-backs** (`DOLPHIN_WASM_JIT_LEAN_FALLBACK=0` for the old
  behaviour). Every trip used to write back every dirty register (and a
  whole-instruction fallback then reloaded all of them). Now only the GPRs
  and FPRs the instruction reads are written back, plus the FPR it writes
  (some writes keep the other half, which the Interpreter takes from
  memory), by Dolphin's instruction table (`PPCTables` flags: the same ones
  its JITs allocate registers by); a whole-instruction fallback reloads only
  what it writes. Load/store-multiple and string instructions (register
  ranges) and anything with an rC input keep the full write-back.
- **NaN results inline** (`DOLPHIN_WASM_JIT_NAN_INLINE=0`): for
  single-precision and paired arithmetic, the Interpreter's NaN rules
  (NI_add/sub/mul/div, NI_madd_msub): FPSCR.FI and FR cleared; the first
  NaN operand (a, b, c for the multiply-adds, which test the unrounded c; a
  then Force25Bit(c) for multiplies) quieted; the negated forms leave a NaN
  un-negated. A signalling NaN or an invalid operation (exception bits) still
  goes to the Interpreter. `ps_sum0/1` no longer bail on a NaN pass-through
  half (it is only rounded to single).
- **FPSCR rules the fast paths were missing** (`DOLPHIN_WASM_JIT_INF_RULES=0`):
  add/sub/multiply-add clear FI and FR when an operand is infinite; divide
  by zero (an infinite result with a zero divisor) goes to the Interpreter
  for ZX; `fmuls`/`fmul` clear FI and FR; `fmadds` sets FI = (product !=
  single result) and clears FR. Single and double forms.

Checked with a new test, `test-content/nantest`: 22 single/paired operations
on quiet and signalling NaNs, infinities, zeros, normals and a subnormal,
recording each result and FPSCR with FI/FR set before every op. Masking only
FPRF (which Dolphin's JITs don't compute by default), the checksum equals
the Interpreter's (`956f deca`) with the JIT and AOT, NaN inline on and off;
per operation, all 22 match. Before these changes, `fmuls`/`fmadds` and the
infinity cases already differed from the Interpreter in FI/FR. All other
test checksums unchanged.

## Quantized loads/stores for whatever the GQR holds at run time (2026-12-17)

`psq_l`/`psq_st` (and the update/indexed forms) were compiled for the format
their GQR held when the block was compiled, behind a guard that sent any
other format to the Interpreter. The JIT compiles a block when it first
runs, so it usually saw the game's real settings, but the AOT pass compiles
the whole program a few seconds after boot, often before the game has set
its GQRs: their quantized loads and stores then went to the Interpreter on
every execution (the top exits in Mario Superstar Baseball and Wind Waker).

Now the type and scale are read when the instruction runs: the compile-time
format first (constants, as before), then any integer type (u8/u16/s8/s16,
one variant each) with the scale's factor loaded from the same tables the
constants came from (same arithmetic, so the same results), then float.
The undefined types 1-3 still go to the Interpreter.
`DOLPHIN_WASM_JIT_PSQ_DYNAMIC=0` restores the guard.

psqtest (GQR1-7 random integer types/scales every pass): exits to the
Interpreter 1.76 M -> 0; checksum unchanged with the JIT and AOT. Other
tests unchanged; colorbars draws.

## CheckIdle without a register write-back (2026-12-17)

`CheckIdle` (an idle loop's callback: if npc is the loop's address, tell
CoreTiming to skip ahead) went through the generic callback path, which
writes back every cached register and forgets them all. It never touches a
CPU register (npc and downcount live in memory) and always returns nonzero,
so it's now just the call. Part of `DOLPHIN_WASM_JIT_LEAN_FALLBACK`.
0.5-1.5 M calls per run in the MSB/WW/Fortune Street exit counts. Test
checksums unchanged; nantest's idle loop (385 k CheckIdle calls) correct.

## Exact helpers and plain SPRs (aot-next, after ce20e91)

Three exact changes, driven by the exit reports (WW `ps_madds0` 19%, `mtspr`/`mfspr` 10–15% in every game):

- **Single-precision multiply-add, the cases the inline fast path can't do** (an `a` operand with more than 25 low mantissa bits set, i.e. not single precision, or the result tie the Interpreter corrects): instead of a full Interpreter fallback (write registers back, re-decode, compute both halves with all FPSCR bookkeeping, reload), the compiled code calls `WasmJitMaddSingle<sub>` — the value part of `NI_madd_msub<sub, true>` verbatim (Force25Bit(c), `std::fma`, tie fix-up) — through the function table with the operands from locals, and applies the existing inline NaN/infinity rules to the result. The other half of a paired op stays on its fast path.
- **Force25Bit on a subnormal double** now calls the Interpreter's own `Force25Bit` (it normalizes first). The inline version only reproduced the normal-number path; this was a small pre-existing inexactness.
- **mfspr/mtspr**: every SPR the Interpreter treats as plain storage is now compiled inline (behind the same MSR.PR check): mfspr except DEC, TL, TU, WPAR, IABR, UPMC1–4; mtspr except TL, TU, TL_W, TU_W, PVR, HID0/1/2/4, WPAR, DMAL, L2CR, DEC, SDR, MMCR0/1, THRM1–3 and the BATs. This covers the SRR0/SRR1 writes before every `rfi`, DAR/DSISR, etc.

Switches (default on): `DOLPHIN_WASM_JIT_EXACT_HELPERS`, `DOLPHIN_WASM_JIT_PLAIN_SPRS`.

Test: `test-content/maddtest` — multiply-adds/multiplies (ps and scalar, 11 ops) on full-precision, subnormal and near-tie doubles, both halves and FPSCR (FPRF masked), plus SRR0/SRR1/DAR/DSISR round trips. Interpreter = JIT = AOT, helpers on and off: `3f4e 9c19`. In it, `mtspr`/`mfspr` exits go 10.4M → 0 each and the multiply-add slow paths disappear. All earlier regression checksums and nantest (aggregate and per-op) unchanged.

## Inline mtmsr; paired-single exception cases through the Interpreter's formula

From the exit reports: `mtmsr` is 11–35% of exits in every game (OSDisableInterrupts / OSRestoreInterrupts), and MSB has identical `ps_mul` / `ps_div` slow-path counts (a divide by zero followed by infinity × 0).

- **mtmsr inline.** `Interpreter::mtmsr` is: msr = rS; `MSRUpdated()`; `CheckFPExceptions()`; `CheckExceptions()`; the block ends (the analyzer already ends it there). The compiled code stores MSR directly when every one of those is a no-op beyond the store: supervisor mode, IR/DR unchanged (so feature flags and membase are unchanged), no page-table update due under DR, no enabled FP exception (FEX with FE0/FE1), and no exception that `CheckExceptions` would take (any non-external one; an external one only when the new EE is set). Anything else: the Interpreter, as before.
- **Paired-single exception cases.** The cases the inline paired-single arithmetic leaves out — a signalling NaN operand, an invalid operation (∞−∞, 0×∞, 0/0, ∞/∞), divide by zero — now call `WasmJitNISingle<op>`, which runs the Interpreter's own `NI_add/sub/mul/div/madd/msub` for that half against the real `PowerPCState` (exception bits, FX/VX/FEX, FI/FR, result), instead of handing the whole instruction to the Interpreter. Paired-single ops always write their result (unlike the scalar forms with VE set), and the FPSCR updates (OR-ing exception bits, clearing FI/FR) don't depend on the order of the two halves, so the result and FPSCR are the same. Scalar ops are unchanged. As elsewhere in compiled code, FPRF isn't computed on this path (the fallback used to compute it).

Switches (default on): `DOLPHIN_WASM_JIT_INLINE_MTMSR`; the exception helpers are under `DOLPHIN_WASM_JIT_EXACT_HELPERS`.

Test: `test-content/exctest` — 14 paired-single ops on special operands (±0, ±∞, quiet and signalling NaNs, 2^127, 2^-126), FPSCR cleared before each op, both halves and FPSCR recorded (FPRF masked), plus mtmsr round trips toggling FE0/FE1/RI. Interpreter = JIT = AOT, switches on and off: `5546 3945`. In it, `mtmsr` exits (6.9M) and the paired-single slow paths go to 0. All earlier checksums (incl. maddtest, nantest aggregate and per-op) unchanged.

Also in this commit: the exit report names `mfspr`/`mtspr` exits with the register, e.g. `mtspr 923 (DMAL)`, so the remaining side-effect SPR writes can be told apart.

Measured cost of the exact helpers in generated code size (AOT modules, helpers off → on): fpbench 446,035 → 454,211 bytes (+1.8%), psqtest +0.3%, transbench unchanged.

## HID0 inline; time base reads through a helper

From the exit reports: TP, WW and Fortune Street spend 16–23% of their remaining exits on `mtspr 1008 (HID0)`, and `sc`/`rfi` come with them — the OS's `PPCSync()` system call (sets HID0.ABE and restores it, then `rfi`). `mftb` is 4–16%.

- **mtspr HID0** inline: `Interpreter::mtspr` only logs on a HID0 write, except with ICFI set (flash-invalidate the instruction cache: Dolphin then throws away all compiled code). The compiled code stores the value when ICFI is clear, and hands an ICFI write to the Interpreter (privilege check as for the other SPRs).
- **mftb / mfspr TL, TU**: `WasmJitReadTimeBase` does `Interpreter::mfspr`'s time-base read (`WriteFullTimeBaseValue(GetFakeTimeBase())`, then the half asked for) from compiled code, instead of a whole-instruction fallback (no register write-back/reload). Same function, same moment, same value.

Switches: `DOLPHIN_WASM_JIT_INLINE_HID0` (default on); the time base helper is under `DOLPHIN_WASM_JIT_EXACT_HELPERS`.

Test: `test-content/sprtest` — PPCSync-style HID0 ABE set/restore, other HID0 bits toggled, an occasional ICFI write, all read back; time base read with mftb and mfspr, both halves, checked monotonic. Interpreter = JIT = AOT, switches on and off: `4580 fba3`. In it, exits go from 1.41M (HID0, TL, TU) to 0. All earlier checksums unchanged.

## DMAL through a helper

From the exit reports: Fortune Street spends 8% of its exits (1.33M) on `mtspr 923 (DMAL)`, the locked cache DMA it uses heavily.

- **mtspr DMAL**: the compiled code stores the value (privilege check as for the other SPRs), then calls `WasmJitDMAL`, which is `Interpreter::mtspr`'s DMAL case: if DMA_T is set, the copy between RAM and the locked cache (`MMU::DMA_MemoryToLC` / `DMA_LCToMemory`, at once, as there; 0 blocks means 128; the EFB and MMIO special cases included), then DMA_T cleared. SPRs are never held in locals, so the helper sees the stored DMAL and DMAU, and the compiled code's next `mfspr 923` sees DMA_T cleared. The copy only touches RAM and the locked cache, so the GPRs held in locals stay as they are (no write-back/reload as the fallback did).

Switch: `DOLPHIN_WASM_JIT_INLINE_DMAL` (default on; also needs `DOLPHIN_WASM_JIT_EXACT_HELPERS`).

Test: `test-content/dmatest` — 3000 random DMAs RAM → locked cache (1–127 blocks and 0 = 128), every word read back and changed in the locked cache, then locked cache → RAM with the 8 words after checked untouched; DMA_T polled as games do, DMAL/DMAU read back. JIT with the fallback (300beb9) = this commit, AOT on and off: `de71 abd7`. In it, DMAL exits go 660k → 0. All earlier checksums unchanged.

## WebGPU: EFB depth peeks through a color texture

Not a JIT change; found in Super Mario Sunshine's console (its game INI turns CPU EFB access on): at 1x internal resolution every EFB depth peek copied a 64×64 tile straight out of the Depth32Float EFB with `copyTextureToBuffer`, which WebGPU refuses for depth formats ("the entire subresource must be copied"), so the command buffer, and with it the frame's other work in that submit, was dropped. The backend claimed `bSupportsPartialDepthCopies`; it now says false, so Dolphin draws the tile into its R32F EFB cache texture first and copies that (the path D3D takes, and the one WebGPU already took above 1x).

## Exit report: load/store slow paths by address

TTYD's report is 87% `slow path: lhz` (79M), and TP's is half store/load slow paths; the RAM, locked cache and gather-pipe stores already have fast paths, so these are something else. With `DOLPHIN_WASM_JIT_EXIT_COUNT=1`, every load/store slow path now also calls `WasmJitCountSlow` right before the Interpreter runs the instruction: it computes the effective address the way the Interpreter will (`(rA|0) + d`, `+ rB` for indexed forms, the 12-bit offset for psq_l/psq_st; the registers it reads are written back by then) and counts it per (instruction, where). The report gets a second table, "slow paths by address": hardware registers (0xCC00xxxx) exactly, with their block (CP, PE, VI, PI, MI, DSP, DI, SI, EXI, AI, GP), everything else by region (cached/uncached RAM, EFB, locked cache, other). Nothing is generated with counting off.

Test: `test-content/slowtest` — known numbers of `lhz` from VI+0x2C, `lhzx` from DSP+0x04, `lwz` from PI+0x00, halfword stores to uncached RAM and `psq_l` from the EFB per loop (1000 : 500 : 250 : 200 : 100); the report shows each at its address in exactly those ratios. Regression checksums unchanged (no code without counting).

## PPCSync's system call done inline (HLE)

`sc` and its `rfi` are 23–30% of the remaining exits in TP, WW and Fortune Street. The GameCube OS uses `sc` only for `PPCSync()`, whose handler it copies to 0xC00:

```
mfspr r9, HID0 / ori r10, r9, 8 / mtspr HID0, r10      (block 1: 4 cycles)
isync / sync / mtspr HID0, r9                          (block 2: 6 cycles; mtspr ends blocks)
rfi                                                    (block 3: 2 cycles)
```

The real sequence: `Interpreter::sc` raises the system call exception and `CheckExceptions` takes it (SRR0 = pc + 4, SRR1 = MSR & 0x87C0FFFF, LE = ILE, MSR &= ~0x04EF36, pc = 0xC00); the three blocks run; `rfi` restores MSR's 0x87C0FFFF bits from SRR1, clears bit 18 and goes to SRR0. Its net effect: SRR0 = pc + 4, SRR1 = MSR & 0x87C0FFFF, r9 = HID0, r10 = HID0 | 8, HID0 unchanged, MSR &= 0xFFFBFFFF (checked over 2M random MSRs: the exception's changes are exactly undone), on at pc + 4, 12 more cycles. The compiled `sc` now does just that, when every step would:

- the handler's seven words are at physical 0xC00 (checked at run time: a game that changes it gets the real path, whatever it put there);
- no ISI/PROGRAM exception pending (they come before the system call in `CheckExceptions`);
- HID0.ICFI clear (else a `mtspr HID0` would flash the instruction cache and drop compiled code);
- no page table update for `rfi`'s `MSRUpdated` (MSR.DR with one pending);
- no time slice ending inside the handler: CoreTiming (and external interrupts) run only between blocks once downcount ≤ 0, so the inline path is taken only if downcount − (this block's cycles + 4 + 6) > 0. Then the real path would have gone straight through the three blocks, and the inline one ends at pc + 4 with the same downcount (−12 on top of the block's own), so CoreTiming sees the same time at the same place.

Otherwise the Interpreter, as before. `isync`/`sync` are no-ops in Dolphin. The first `sc` compiled logs whether the vector holds the handler.

Switch: `DOLPHIN_WASM_JIT_HLE_SYSCALL` (default on).

Test: `test-content/sctest` — installs the handler, 200000 `sc` with MSR FE0/FE1/RI varied, every 997th with the handler patched (dcbst/icbi) so the real path runs; r9, r10, SRR0, SRR1, MSR, HID0 checksummed. Then 100000 `sc` with decrementer interrupts on (a counting handler at 0x900): the interrupt count and a time base sum depend only on cycle accounting. Inline on = off, AOT on and off: `081d 79c6`, 195 interrupts, time base sum `04f7`. In it, `sc` exits go 1,036,020 → 38,579 and `rfi` 875,732 → 38,243 (the rest: the patched handler and slice ends). All earlier checksums unchanged.

## Load/store slow paths through the MMU directly; gather-pipe update forms; stfs of single subnormals

From the exit reports with addresses: nearly every remaining load/store slow path is a hardware register — TP ~30% of its exits on the DSP mailboxes/control (`CC005000…500A`), PI's interrupt cause/mask, VI, SI, EXI; Fortune Street the same plus Wii IPC (`CD00xxxx`); TTYD 57% one register, PE_TOKEN (`CC00100E`). Each was a whole-instruction Interpreter fallback (write back every cached register, re-decode, reload). Two more TP holes: `stwu` into the gather pipe (7.6%) and `stfs` to plain RAM (7.6%).

- **Slow paths direct.** The integer loads/stores (`lbz lhz lha lwz stb sth stw`, update and indexed forms) now handle their slow path the way the Interpreter's own functions do, from the locals: `m_mmu.Read<T>(EA)` / `Write<T>(rS, EA)` (through `WasmJitMemRead`/`WasmJitMemWrite`) — hardware registers, the EFB, Wii hardware, page-table translation, page crossings and cache-inhibited small stores all happen inside — then rD (sign-extended for `lha`) and rA = EA only if no DSI exception is pending, exactly as `Interpreter::lhz` etc. No register write-back or reload, no re-decode. The exit report counts them as e.g. `slow path: lhz (direct)`, with their addresses.
- **Gather pipe, update forms.** `stwu`, `stwux`, `stfsu`, `psq_stu` etc. into the gather pipe were kept off its fast path (`gp_store = store && !update`); the fast path now also sets rA = EA, as the RAM path does.
- **stfs of a value that is subnormal as a single** (double exponent 874..896): `ConvertToSingle`'s formula for that case — `((0x80000000 | (frac >> 21)) >> (905 - exp)) | sign` — is now inline instead of a slow path.
- The address labels also show Wii hardware (`0xCD00xxxx`, `0xCD80xxxx`) exactly.

Switches (default on): `DOLPHIN_WASM_JIT_DIRECT_SLOW`, `DOLPHIN_WASM_JIT_GP_UPDATE`, `DOLPHIN_WASM_JIT_SINGLE_DENORMAL`.

Test: `test-content/memtest` — slow paths (uncached halfword/byte stores, page-crossing word/`lha` and update forms through the uncached mirror with rA checked, PI interrupt mask written and read back, EFB peeks), 60000 `stfs`/`stfsx`/`stfsu` with double exponents 870–900, and `stwu`/`stfsu`/`stwux` into the gather pipe with rA and the PI FIFO write pointer checked. Old paths (the build before) = each switch on = each off, AOT on and off: `cfc6 320f` (sections `9f6e`, `2311`, `a51f`). In it, every integer slow path is `(direct)`, the stfs slow paths (40k) and gather-pipe update stores (9.6k) are gone. All earlier checksums unchanged.

## rfi inline

`rfi` ended every exception handler, PPCSync's real path and every interrupt return as a whole-instruction Interpreter fallback (after 25c483a: Fortune Street ~12% of its exits, WW ~3.6%). `Interpreter::rfi` is, apart from the user-mode check:

```
MSR = (MSR & ~0x87C0FFFF) | (SRR1 & 0x87C0FFFF);  MSR &= 0xFFFBFFFF;   // bit 18 cleared
npc = SRR0;  MSRUpdated();
```

The compiled `rfi` now does exactly that from the cached state (SPRs and MSR live in `PowerPCState` anyway, so nothing to write back first): MSR computed and stored, the next PC set from SRR0, and `PowerPC::MSRUpdated` called through a helper (`WasmJitMSRUpdated`) only when it would do something — MSR.IR or DR changed (the MMU/fastmem mode), or DR set with a page table update pending. The block ends there, as before (`rfi` always did). In user mode (MSR.PR) it takes the Interpreter's path, which raises the program exception.

Switch: `DOLPHIN_WASM_JIT_INLINE_RFI` (default on).

Test: `test-content/rfitest` — 100000 rounds of three kinds of `rfi`: back to the next instruction with SRR1 = MSR with one of EE, FP, IP-free bits and bit 18 flipped; into real mode (IR/DR off) at the code's physical address, a store and load at physical 0x2004, and back to virtual; into user mode (PR) for an `addi`, then `sc` through a handler at 0xC00 that clears PR and `rfi`s back. MSR, SRR0/SRR1 and the loads checksummed. Before (Interpreter `rfi`) = inline on = inline off, AOT on and off: `b399 0962`. `sctest`, `exctest` and all earlier checksums unchanged.

## FPSCR moves inline; DEC through helpers; mtmsr's pending exception through a helper

The exit reports after inline `rfi` (WW, Fortune Street): `mtspr DEC` 2.5% (Fortune Street), `mffs`/`mtfsf` ~0.9% each (the OS saving and restoring FP state on context switches), `slow path: mtmsr` 0.7–0.9%. Each was a whole-instruction Interpreter fallback.

- **FPSCR moves.** `mffs` is FD.ps0 = 0xFFF8000000000000 | FPSCR. `mtfsf`, `mtfsfi`, `mtfsb0`, `mtfsb1` compute the new FPSCR the way `Interpreter_SystemRegisters.cpp` does (including `UReg_FPSCR`'s = and |= dropping the reserved bit 20, 0x800, which `mtfsb0` and `SetFPException` don't go through, and `mtfsb1` of an exception bit setting FX when it wasn't set), then `FPSCRUpdated`: VX and FEX recomputed; a program exception if FEX with MSR.FE0/FE1; `RoundingModeUpdated`, which does nothing on WASM (the generic `SetSIMDMode` is empty). Inline when no exception results; otherwise the Interpreter, before anything is stored. Rc forms: the Interpreter, as for all FP.
- **DEC.** `mtspr DEC` stores the value, then `WasmJitDECWrite(old)` does `Interpreter::mtspr`'s DEC case: the decrementer exception if the top bit went 0 → 1, then `DecrementerSet` (`GetTicks` and the event it schedules, which may shorten the slice, see the same downcount as the Interpreter would: it's never cached in a local). `mfspr DEC`: `WasmJitDECRead`, `Interpreter::mfspr`'s DEC case (still counting: the current value). Both after the MSR.PR check.
- **mtmsr with an exception to take.** The inline `mtmsr` went to the Interpreter when `CheckExceptions` would take something — typically `OSRestoreInterrupts` turning EE on with an interrupt pending. Now it stores MSR and calls `PowerPCManager::CheckExceptions` through `WasmJitCheckExceptions`: that's what `Interpreter::mtmsr` does after `MSRUpdated` and `CheckFPExceptions`, which are no-ops under the inline path's guards. pc and npc are already written (the instruction is `Interpret<true>`), so SRR0/SRR1 and npc come out as with the Interpreter, and the block end goes to npc. User mode, IR/DR changes, FP exceptions and DR with a page table update still go to the Interpreter.

Switches (default on): `DOLPHIN_WASM_JIT_INLINE_FPSCR`, `DOLPHIN_WASM_JIT_INLINE_DEC`, `DOLPHIN_WASM_JIT_MTMSR_EXC`.

Test: `test-content/fdtest` — 40000 rounds of FPSCR from a random value then 4 of 112 FPSCR moves (`mtfsb0`/`mtfsb1` on every bit, `mtfsfi` on every field with 4 immediates, `mtfsf` with 16 field masks) with `mffs` after each; 8000 rounds with MSR.FE0 or FE1 on (a program exception handler at 0x700 counts, records SRR0 and turns FE off); 60000 random `mtdec` (including top bit set: software-triggered decrementer exceptions) and `mfdec` with decrementer interrupts on (handler at 0x900 counts and records SRR0); 20000 `mtmsr` turning EE on after a short DEC that may have fired with EE off. Old paths (each switch off) = all on, AOT on and off: `01f5 545c`, FPSCR checksum `b6c6 11db`, 7200 program exceptions, 17018 decrementer interrupts. `sctest`, `exctest`, `maddtest` unchanged.

## Page crossings inside a BAT block inline; the cache-inhibited store guard fixed

Fortune Street's remaining `psq_l`/`psq_st` slow paths were all at `0x92xxxxxx`/`0x93xxxxxx` (Wii MEM2). Plain MEM2 accesses were already inline; these were paired accesses (8 bytes) crossing a 4 KB page — arrays of 12-byte vectors do that regularly — which `TranslateGeneric` sent to the slow path. (MEM1 at 0x80000000 has its own fast path that ignores pages: contiguous.)

Only BAT-mapped and real-mode addresses get through `TranslateGeneric` (page-table translation takes the slow path), and a BAT maps whole `BAT_PAGE_SIZE` (128 KB) blocks contiguously. `MMU::ReadFromHardware` reads a page-crossing access byte by byte, each translated: inside one BAT block, adjacent addresses — the same bytes. `WriteToHardware` splits a crossing store in two: the same bytes, except for cache-inhibited memory, where the parts are sub-word stores with the duplicated-data quirk; those were meant to take the slow path anyway (below). Every region's bounds (RAM, MEM2, the locked L1) are 128 KB-aligned, so the start's region is the end's. So the check is now "crosses a 128 KB block" instead of "crosses a 4 KB page". Switch: `DOLPHIN_WASM_JIT_BAT_CROSS` (0: the 4 KB check, as before).

**A bug this uncovered:** the guard sending cache-inhibited stores that aren't an aligned word to the slow path tested `L_WI & (phys & 3)`, but `L_WI` is `BAT_WI_BIT` (4) or 0, so that was always 0: unaligned cache-inhibited word stores were done inline, where Dolphin duplicates the data and raises a PI interrupt. The 4 KB check had hidden it for crossing stores (memtest's); a non-crossing one at e.g. 0xC0400FFD was already wrong. Now "both nonzero".

Tests:
- `test-content/mem2test` — the first Wii-mode test (a DOL containing `mtspr HID4` boots as Wii software; linked at 0x80004000 because `SetupWiiMemory` writes the Wii globals at 0x80003100.. after loading it; shown at 16:9, the Wii's default, so `"wii": true` in expected.json makes the runner read rows at `90 + (row + 12) * 1.125`). psqtest's kernel on buffers in MEM1 and at 0x90100FC0 (MEM2, placed so paired accesses cross pages). `11de a967` (MEM1 `067d fc49`, MEM2 `3a5d c979`), with no slow paths (299450 with `BAT_CROSS=0`); same with the JIT off, AOT on and off.
- `test-content/uctest` — stw/sth/stfd at any alignment through the uncached mirror, some crossing a page; lwz at any alignment; read back through the cached mirror; the PI interrupt cause at the end. `222a 9b3b`, cause `0001`: JIT off = new = `BAT_CROSS=0` (before the guard fix: `c7a3 1df6`).

`scripts/regress.mjs` also got `--report 1` (prints the exit report after the case; use with `--env DOLPHIN_WASM_JIT_EXIT_COUNT=1`).

## Codegen profiling; libusb and hidapi out of the WebAssembly build

**libusb / hidapi.** In a Fortune Street trace (20261218T095553) one thread spent the whole session in `libusb_handle_events_timeout_completed`: Dolphin's libusb event thread (`LibusbUtils.cpp`) loops on it with a 5 s timeout, and in the browser there's nothing for it to wait on, so it returns at once and the loop spins a core for as long as a Wii game runs. The browser has no USB for libusb to reach anyway (passthrough devices, the GameCube controller adapter), nor HID for real Wii Remotes (hidapi, built on libusb there). Both are left out of the Emscripten build now (`CMakeLists.txt`: `NOT EMSCRIPTEN`); Dolphin uses its stub USB context, as on Android and iOS. No effect on emulation. (Because `__LIBUSB__` is a global definition, the change recompiles everything once.)

**Where the CPU thread's time goes** (same trace): 82% in AOT-compiled game code, 0.6% block JIT, ~13% core (dispatcher 1.9%, hardware reads 1.5%, cache-line invalidation, CoreTiming, gather pipe), ~5% waiting. The game code is spread out: 1073 functions, 70 of them make half the time, the hottest 3.2%. So gains have to come from cheaper compiled code in general, not from a few functions.

**`DOLPHIN_AOT_PROFILE=1`** (read when the JIT starts; off: no code at all) gives every function compiled as one unit (AOT) a row of 64-bit counters its own code adds to:

| counter | what |
|---|---|
| entries | entered (dispatcher or direct call) |
| blocks, instructions | blocks run (each pass of a block's own loop counted), PowerPC instructions in them |
| own loop | a block looping back to its own start, registers in place |
| dispatch | a jump to another block of the function through the `br_table` at the top |
| leaves, calls, resumed | left through the shared exit; of those calls; back from a direct call with registers reloaded |
| loads, stores | GPR / FPR-half loads from and stores to PowerPCState (the register traffic the pinning is meant to avoid) |
| slow | Interpreter fallbacks, callbacks, direct slow paths (not CheckIdle) |

`EJS_emulator.Module._dolphin_aot_profile_report(n)` prints the totals (instructions per block, blocks per entry, how blocks are reached, loads/stores per 100 instructions, stores per leave, slow paths) and the top n functions (default 60) by instructions run; `_dolphin_aot_profile_reset()` zeroes them. Counting slows compiled code, so time comes from traces taken with it off; the counts are exact either way.

**`scripts/aotprof.py`** reads a Chrome trace: names the core's functions from `symbols/`, splits each busy thread's time (game code AOT / JIT, core, waiting), shows how concentrated the CPU thread's game code is and its top functions; `--map` names them from a game symbol map (Dolphin / CodeWarrior format), `--profile` joins the profile report: per function, its share of game-code time over its share of instructions run (1.00x = average), next to its instructions per block, dispatch share, register loads/stores and calls. `scripts/regress.mjs --report profile` prints the report after each test case.

What to look for first: stores per leave (every exit writes back every pinned register the function writes anywhere: `MarkPinnedDirty`), the dispatch share (an indirect branch per block-to-block jump), and calls per entry (write-back and reload around every call between functions).

## Benchmark stage and fsbench (2026-12-18)

Before the codegen work for Fortune Street (leaf inlining, direct branches,
precise write-back, downcount and pc in locals), a way to measure every step:

**`test-content/fsbench`**: a stand-in for the shape of Fortune Street's hot
code, all its own (no game data): a scene-graph walk calling a paired-single
3x4 matrix product (`mtx.S`, generated by `gen.py`: hand-encoded `psq_l`,
`ps_muls0`, `ps_madds0/1`, `ps_merge01`) per node, and board logic with
players behind function-pointer tables (C++ virtual calls), byte/halfword
fields and integer divides. Its profile is close to the game's: 10.8
instructions per block (the game: 7.6), 61.6% of blocks reached through the
dispatcher (67.4%), ~75 register loads/stores per 100 instructions. Checksum
`35f7 4376` with the JIT off, on and AOT on; it's in the regression suite too.

**`scripts/benchmark.mjs`** times the DOLs in `test-content/bench.json`:
emulated frames per second with EmulatorJS's fast forward unlimited (no frame
limiter) and the clock fixed at 100% (`DOLPHIN_DYNAMIC_CLOCK=0`), so a frame
is always the same CPU work and 60 fps = 100% speed. `--base dir` compares
against another core's dist/, alternating runs on the same machine; a case
counts as slower only when the medians differ by more than `--threshold`
(5%) and every run was slower than every base run. Same-core runs here vary
by about ±7% (a 2-core sandbox), hence the overlap rule and 5 runs a side.
`--env` applies switches to the new side only: `--base dist --env X=0` is an
A/B of one switch on one core.

**Jenkins**: a Benchmark stage beside Regression (the two run in parallel):
this commit's core against main's (on main, the commit before; with
ENV_FLAGS, this core with and without them), split over BENCH_SHARDS pods.
Slower turns the stage yellow, never the build: the website still deploys.
The numbers go on the build's description.

## Fortune Street codegen, step 1: precise write-back (2026-12-21)

Before, every block of a function started out assuming that every pinned
register the function ever writes was dirty, so each leave (a call, a return,
out of time) stored all of them. Now pass 1 (the dry, unpinned one) records
per block which registers it writes and where each of its exits can go, and a
small solver works out, per block, which registers may be dirty on arrival
(the union over the jumps into it). Pass 2 starts each block with that set.

Where the next block isn't known at compile time, it records what is known:
- a block ending in a conditional `bc` goes to its target or falls through
  (both recorded);
- after the not-taken side of an in-block conditional exit, npc is the
  fall-through (`DOLPHIN_AOT_KNOWN_FALLTHROUGH`);
- a conditional `bclr`/`bcctr` may fall through, and a `blr` may land after
  one of the function's calls *into itself*. These are checked at run time:
  going there keeps the registers in their locals, anywhere else in the
  function writes everything back first.

Only calls into the same function count as return points. Counting every
call's return point made the 120-calls-per-entry function 80003608 worse
(83 → 141 stores per 100 instructions), since its own final `blr` then
seemed to reach all of them.

fsbench, register stores per 100 instructions (checksum unchanged):

| | before | after |
|---|---|---|
| overall | 94.1 | 56.5 |
| 80003608 (37% of instructions) | 175.2 | 83.0 |
| 8000435c | 56.5 | 54.3 |
| 80003c54 | 48.9 | 35.4 |
| 80003110 | 4.1 | 1.5 |
| 800041f0 | 58.0 | 33.6 |

Every other function is unchanged. Code shrinks too (80003608 100 → 74 KB,
80003110 65 → 50 KB). Speed: +0.5% on fsbench here (A/B of the switches on
one core), within this sandbox's noise. Stores aren't what fsbench waits on:
61% of its blocks are still reached through the dispatcher, and half its
leaves are calls. Those are the next steps (precise loads, then leaf inlining
and direct branches), and they build on this dataflow.

### Follow-up: calls and jumps through CTR (2026-12-22)

Jenkins #20 had judgebench 6.4% and transbench 4% slower. Both call small
functions through pointers (`bctrl`), grouped into the caller's wasm
function, so those calls and their returns are jumps inside it. Neither had a
known target, so each wrote back every changed register: stores per 100
instructions went 0.8 → 76.7 (judgebench) and 0.1 → 52.9 (transbench). Now:

- a jump through CTR (`bcctr`, a switch's jump table) may land on any block:
  every block assumes what it may have left changed, and it writes nothing;
- a call through CTR may land on the functions grouped in after the first
  (the ones found in pointer tables), checked at run time;
- a return from a function may land after the calls to it made here (direct
  calls naming it; calls through pointers if it's one of those), checked at
  run time. Counting every call's return point for every return had cost
  80003608 (its own final return seemed to reach all its call sites).

The run-time check is a binary search of compares over the sorted places
(transbench's 64 functions: six compares), not one compare each.

| stores per 100 instructions | before | #20 | now |
|---|---|---|---|
| fsbench | 94.1 | 56.5 | 56.6 |
| 80003608 | 175.2 | 83.0 | 82.9 |
| judgebench | 0.8 | 76.7 | 0.8 |
| transbench | 0.1 | 52.9 | 0.1 |

Checksums unchanged (also ptrtest, retbench, lcbench, fpbench, reltest).

### Follow-up: the dispatch decides (2026-12-23)

Jenkins #29 timed what the check above costs: transbench 15.2% slower than
main (it had been 4% with the stores), judgebench 4%. transbench is almost
nothing but calls through a pointer and returns, into functions of three or
four instructions, so six compares on each call cost more than the stores
they save.

The function's dispatch already looks pc up in a `br_table` the moment the
jump arrives, so the question "is it one of the places this jump may land?"
can be answered there for nothing. Each function now gets, beside its usual
table, one table per set of places that is large enough to need a long
search (sixteen or more): the functions grouped in from pointer tables, and for each
function here the return points of the calls to it. A table maps those
places to their blocks and every other address to `$default`, which writes
back everything pinned and leaves (already the way out for an address that
isn't a block start, so it is safe for anything). A jump of that kind writes
back what isn't pinned, sets `L_SEL` to its table's number and branches to
`$top`; the dispatch starts with `if (L_SEL) { L_SEL = 0; br_table on that
table }` (with more than one table, a small `br_table` picks it first).
Other jumps pay one `local.get`/`if` at `$top`, and only in functions that
have such tables.

Smaller sets, and a conditional return's fall-through with its return
points, keep the inline compares: with a table for as few as four places,
judgebench (four judge functions) was 8% slower here, since its few compares
cost less than the dispatch's extra indirect jumps. At most eight tables per
function and 32768 entries in all (each table is as long as the function).

Here (headless Chrome, 2 cores, 3 runs each, noise about ±5%), against the
core before this change: transbench 58.0% → 72.6% (+25%), judgebench +4%,
fsbench +3%, cpubench −3% and retbench −6% (both within the noise: their runs
overlap, and retbench was +0.7% in an earlier run). Checksums unchanged
(transbench, judgebench, retbench, ptrtest, reltest, lcbench, cpubench).
