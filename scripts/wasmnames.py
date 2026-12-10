"""Function names for Chrome traces of the web core.

The site's core ships without function names (they'd add to the download), so
a trace shows Dolphin's own functions as wasm-function[N]. Every build writes
symbols/dolphin-thread-wasm.symbols.gz (N:name, from emcc --emit-symbol-map);
the numbers change with every build, so use the file from the same commit as
the core that was traced.
"""
import gzip, re

def load(path):
    if not path:
        return {}
    op = gzip.open if path.endswith('.gz') else open
    names = {}
    with op(path, 'rt', encoding='utf-8', errors='replace') as f:
        for line in f:
            i, _, name = line.rstrip('\n').partition(':')
            if i.isdigit():
                names[int(i)] = re.sub(r'\\([0-9a-fA-F]{2})', lambda m: chr(int(m.group(1), 16)), name)
    return names

def namer(names):
    def name(fn):
        m = re.fullmatch(r'wasm-function\[(\d+)\]', fn)
        return names.get(int(m.group(1)), fn) if m and names else fn
    return name
