#!/usr/bin/env python3
"""Per-function CPU profile of a GameCube/Wii game from a Chrome trace.

The WebAssembly JIT names compiled blocks ppc_<address>. This maps each block
to the game function containing it, using a decompilation project's symbol
list (dtk format: `name = .text:0x80123456; // type:function size:0x40`),
and ranks functions by time on the emulated CPU thread. A helper (Interpreter
fallback, memory access) called from a block counts toward that block.

  python3 symprof.py Trace-....json[.gz] symbols.txt [top=40]

Symbol lists, e.g.: Twilight Princess (GZ2E01)
https://raw.githubusercontent.com/zeldaret/tp/main/config/GZ2E01/symbols.txt
The Wind Waker: zeldaret/tww config/GZLE01/symbols.txt.
"""
import bisect, collections, gzip, json, re, sys

trace, symfile = sys.argv[1], sys.argv[2]
top = int(sys.argv[3]) if len(sys.argv) > 3 else 40
syms = []
for line in open(symfile, encoding='utf-8', errors='replace'):
    m = re.match(r'(\S+) = \.\w+:0x([0-9A-Fa-f]+); // type:function size:0x([0-9A-Fa-f]+)', line)
    if m:
        syms.append((int(m.group(2), 16), int(m.group(3), 16), m.group(1)))
syms.sort()
starts = [s[0] for s in syms]

def lookup(a):
    i = bisect.bisect_right(starts, a) - 1
    if i >= 0 and a < syms[i][0] + syms[i][1]:
        return syms[i][2]
    return '?%08x' % a

op = gzip.open if trace.endswith('.gz') else open
with op(trace, 'rt') as f:
    d = json.load(f)
ev = d['traceEvents'] if isinstance(d, dict) else d
profs = collections.defaultdict(lambda: {'nodes': {}, 'samples': [], 'deltas': []})
for e in ev:
    if e.get('name') == 'ProfileChunk':
        p = profs[(e['pid'], e['id'])]
        a = e['args']['data']
        cp = a.get('cpuProfile', {})
        for n in cp.get('nodes', []):
            p['nodes'][n['id']] = n
        p['samples'] += cp.get('samples', [])
        p['deltas'] += a.get('timeDeltas', [])

def is_cpu(p):
    # The thread running compiled blocks (works without function names too).
    return sum(n['callFrame']['functionName'].startswith('ppc_') for n in p['nodes'].values()) > 100

for key, p in profs.items():
    if not is_cpu(p):
        continue
    nodes = p['nodes']
    parent = {n['id']: n.get('parent') for n in nodes.values()}
    fn = lambda i: nodes[i]['callFrame']['functionName']
    T = sum(p['deltas'])
    byfn = collections.Counter()
    for s, dt in zip(p['samples'], p['deltas']):
        x = s
        while x is not None and not fn(x).startswith('ppc_'):
            x = parent.get(x)
        if x is not None:
            byfn[lookup(int(fn(x)[4:], 16))] += dt
    covered = sum(byfn.values())
    print(f'CPU thread {key}: {T // 1000} ms; {100 * covered / T:.1f}% in game code '
          f'(compiled blocks and what they call), {len(byfn)} functions')
    for name, v in byfn.most_common(top):
        print(f'{100 * v / T:6.2f}%  {name}')
