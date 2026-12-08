# Generates main.c: transbench (../transbench/main.c) widened to 4096 small
# functions, so a run spans game-like numbers of compiled blocks.
#   python3 gen.py && F="--target=powerpc-unknown-eabi -mcpu=750 -O2 -ffreestanding -nostdlib -fno-builtin"
#   clang-18 $F -c start.S -o start.o && clang-18 $F -c main.c -o main.o
#   ld.lld-18 -T link.ld start.o main.o -o transbench4k.elf && python3 elf2dol.py transbench4k.elf transbench4k.dol
# Checksum (rows 300/330): e359 36cb.
N = 4096
src = open('../transbench/main.c').read()
head = src[:src.index('static u32 __attribute__((noinline)) f0(')]
head = head.replace('// Block-transition benchmark for the WebAssembly JIT: 64 small functions',
                    '// Block-transition benchmark, wide version: 4096 small functions (game-like\n// block counts: thousands of distinct compiled blocks) instead of 64')
fs = []
for i in range(N):
    k = (2654435761 * i) & 0xffffffff
    fs.append(f'static u32 __attribute__((noinline)) f{i}(u32 a) {{ return (a ^ {k}u) * {2*i+1}u + {i}u; }}')
tail = f'''typedef u32 (*fn)(u32);
static fn const table[{N}] = {{ {", ".join(f"f{i}" for i in range(N))} }};
static u32 __attribute__((noinline)) run(u32 a, u32 n) {{
  for (u32 i = 0; i < n; i++) a = table[(a >> 7) & {N-1}](a) + table[(i * 2654435761u >> 20) & {N-1}](i);
  return a;
}}
'''
main = src[src.index('void main_c(void)'):]
open('main.c', 'w').write(head + '\n'.join(fs) + '\n' + tail + main)
