#!/usr/bin/env python3
"""Where a Chrome performance trace of the emulator spends its time.

    python3 scripts/traceprof.py Trace-....json.gz [--symbols symbols/dolphin-thread-wasm.symbols.gz]
        [--map game.map] [--profile profile.txt] [--top 40]

- The core's functions (wasm-function[N] in the trace) are named from the
  symbols file of the core that made the trace (symbols/ in this repo).
- Compiled game code shows up as aot_<address> (one per PowerPC function
  compiled ahead of time) and the block JIT's code as JIT:wasm-function[N].
- Each busy thread: its time split into game code / JIT / core / waiting, and
  its top functions by self time.
- The CPU thread's game code: how concentrated it is (how many functions make
  up 25/50/80/90% of it) and its top functions; with --map (a Dolphin or
  CodeWarrior symbol map: "address size vaddr align name" lines), their names.
- With --profile (the console output of
  EJS_emulator.Module._dolphin_aot_profile_report(n), run with
  DOLPHIN_AOT_PROFILE=1, saved to a file): each function's trace time per
  PowerPC instruction it ran, next to the profile's numbers for it. Best from
  the same session; across sessions only the ratios between functions mean
  anything. (Profiling slows compiled code: take the trace with it off.)
"""
import argparse, bisect, collections, gzip, json, re, sys

IDLE = ('emscripten_futex_wait', '__timedwait', '__pthread_cond_timedwait', '(idle)', '(program)',
        '(garbage collector)', 'emscripten_thread_sleep', 'nanosleep', '_emscripten_yield')


def opener(path):
    return gzip.open(path, 'rt') if path.endswith('.gz') else open(path)


def load_symbols(path):
    syms = {}
    with opener(path) as f:
        for line in f:
            i, _, n = line.rstrip('\n').partition(':')
            if i.isdigit():
                syms[int(i)] = re.sub(r'\\([0-9a-f]{2})', lambda m: chr(int(m.group(1), 16)), n)
    return syms


def load_map(path):
    """(starts, ends, names), sorted by start."""
    rows = []
    pat = re.compile(r'^\s*([0-9a-fA-F]{8})\s+([0-9a-fA-F]{8})\s+([0-9a-fA-F]{8})\s+(?:\S+\s+)?(\S+)')
    with opener(path) as f:
        for line in f:
            m = pat.match(line)
            if not m:
                continue
            size, vaddr, name = int(m.group(2), 16), int(m.group(3), 16), m.group(4)
            if size and 0x80000000 <= vaddr < 0x94000000:
                rows.append((vaddr, vaddr + size, name))
    rows.sort()
    return [r[0] for r in rows], [r[1] for r in rows], [r[2] for r in rows]


def map_name(m, addr):
    if not m:
        return ''
    starts, ends, names = m
    i = bisect.bisect_right(starts, addr) - 1
    if i >= 0 and addr < ends[i]:
        return names[i] + ('' if starts[i] == addr else f'+0x{addr - starts[i]:x}')
    return ''


def load_profile(path):
    """addr -> dict of the profile report's columns."""
    cols = ['insn%', 'insns/blk', 'blk/entry', 'loop%', 'disp%', 'ld/100', 'st/100', 'calls/entry',
            'slow/100', 'blocks', 'bytes']
    out, total = {}, None
    with open(path) as f:
        for line in f:
            m = re.search(r'totals: (\d+) instructions', line)
            if m:
                total = int(m.group(1))
            parts = line.split()
            if len(parts) == 12 and re.fullmatch(r'[0-9a-f]{8}', parts[0]):
                try:
                    out[int(parts[0], 16)] = dict(zip(cols, map(float, parts[1:])))
                except ValueError:
                    pass
    return out, total


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('trace')
    ap.add_argument('--symbols', default='symbols/dolphin-thread-wasm.symbols.gz')
    ap.add_argument('--map')
    ap.add_argument('--profile')
    ap.add_argument('--top', type=int, default=40)
    a = ap.parse_args()

    syms = load_symbols(a.symbols)
    gmap = load_map(a.map) if a.map else None
    with opener(a.trace) as f:
        d = json.load(f)
    ev = d['traceEvents'] if isinstance(d, dict) else d

    tname, tid_of = {}, {}
    profs = collections.defaultdict(lambda: {'nodes': {}, 'samples': [], 'deltas': []})
    for e in ev:
        if e.get('name') == 'thread_name':
            tname[(e['pid'], e['tid'])] = e['args']['name']
        elif e.get('name') == 'Profile':
            tid_of[(e['pid'], e['id'])] = (e['pid'], e['tid'])
        elif e.get('name') == 'ProfileChunk':
            p = profs[(e['pid'], e['id'])]
            ad = e['args']['data']
            cp = ad.get('cpuProfile', {})
            for n in cp.get('nodes', []):
                p['nodes'][n['id']] = n
            p['samples'] += cp.get('samples', [])
            p['deltas'] += ad.get('timeDeltas', [])

    def name(cf):
        fn, url = cf.get('functionName', ''), cf.get('url', '')
        m = re.fullmatch(r'wasm-function\[(\d+)\]', fn)
        if m and url.startswith('blob:'):
            return syms.get(int(m.group(1)), fn)
        if m and url.startswith('wasm://'):
            return 'JIT:' + fn
        return fn or '(anon)'

    def cat(nm):
        if nm.startswith('aot_'):
            return 'game code (AOT)'
        if nm.startswith('JIT:'):
            return 'game code (JIT)'
        if nm.startswith(IDLE):
            return 'waiting'
        return 'core'

    threads = []
    for k, p in profs.items():
        nm = {i: name(n['callFrame']) for i, n in p['nodes'].items()}
        selfc, cats = collections.Counter(), collections.Counter()
        for s, dt in zip(p['samples'], p['deltas']):
            if s in nm:
                selfc[nm[s]] += dt
                cats[cat(nm[s])] += dt
        T = sum(selfc.values())
        if T and (T - cats['waiting']) / T >= 0.10:
            threads.append((T - cats['waiting'], k, T, selfc, cats))
    threads.sort(reverse=True)

    cpu = max(threads, key=lambda t: t[4]['game code (AOT)'] + t[4]['game code (JIT)'], default=None)
    for busy, k, T, selfc, cats in threads:
        label = tname.get(tid_of.get(k), '?') + (' = CPU thread' if cpu and k == cpu[1] else '')
        print(f'\n== {label} {tid_of.get(k)}: {T / 1e6:.1f} s, busy {100 * busy / T:.0f}%')
        print('   ' + ', '.join(f'{c} {100 * v / T:.1f}%' for c, v in cats.most_common()))
        shown = 0
        for n2, v in selfc.most_common():
            if n2.startswith('aot_') and cpu and k == cpu[1]:
                continue
            print(f'  {100 * v / T:6.2f}%  {n2[:110]}')
            shown += 1
            if shown >= (20 if cpu and k == cpu[1] else 10):
                break

    if not cpu:
        return
    _, _, T, selfc, _ = cpu
    aot = sorted(((v, int(n[4:], 16)) for n, v in selfc.items() if re.fullmatch(r'aot_[0-9a-f]{8}', n)),
                 reverse=True)
    A = sum(v for v, _ in aot) or 1
    acc, marks = 0, {}
    for i, (v, _) in enumerate(aot):
        acc += v
        for f in (0.25, 0.5, 0.8, 0.9):
            if f not in marks and acc >= f * A:
                marks[f] = i + 1
    print(f'\n== CPU thread game code: {100 * A / T:.1f}% of its time, {len(aot)} functions; '
          f'{"/".join(str(marks.get(f, "-")) for f in (0.25, 0.5, 0.8, 0.9))} of them make up 25/50/80/90%')

    prof, ptotal = load_profile(a.profile) if a.profile else ({}, None)
    hdr = f'  {"time%":>6}  {"addr":8}  {"function":40}'
    if prof:
        hdr += f'  {"insn%":>6}  {"time/insn":>9}  {"insns/blk":>9}  {"disp%":>5}  {"ld/100":>6}  {"st/100":>6}  {"calls/entry":>11}'
    print(hdr)
    tot_insn_share = None
    for v, addr in aot[:a.top]:
        line = f'  {100 * v / T:6.2f}  {addr:08x}  {map_name(gmap, addr)[:40]:40}'
        if prof and addr in prof:
            r = prof[addr]
            # time share / instruction share: 1.0 = average cost per instruction
            rel = (v / A) / (r['insn%'] / 100) if r['insn%'] else 0
            line += (f'  {r["insn%"]:6.2f}  {rel:8.2f}x  {r["insns/blk"]:9.1f}  {r["disp%"]:5.1f}  '
                     f'{r["ld/100"]:6.1f}  {r["st/100"]:6.1f}  {r["calls/entry"]:11.2f}')
        print(line)
    if prof:
        print('  time/insn: the function\'s share of game-code time over its share of instructions run '
              '(1.00x = average; high = costly per instruction: register traffic, calls, slow paths, float)')


if __name__ == '__main__':
    main()
