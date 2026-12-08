# Generates main.c: a branch-heavy benchmark for direct calls between JIT
# blocks. One function with N labels; each does a little arithmetic, counts
# down, and branches to one of two nearby labels (fixed targets, so b / bc
# with known destinations, as in game code), giving N small blocks that jump
# to each other. Built on transbench's harness (../transbench/main.c).
N = 2048
src = open('../transbench/main.c').read()
head = src[:src.index('static u32 __attribute__((noinline)) f0(')]
head = head.replace('// Block-transition benchmark for the WebAssembly JIT: 64 small functions',
                    '// Direct-branch benchmark: 2048 labels jumping to nearby labels with b / bc')
body = ['static u32 __attribute__((noinline)) run(u32 x, u32 n) {', '  goto L0;']
for i in range(N):
    h = (2654435761 * (i + 1)) & 0xffffffff
    a, b = (i + 1 + h % 3) % N, (i + 4 + (h >> 8) % 9) % N
    body.append(f'L{i}: x = x * {(h | 1)}u + {i}u; if (--n == 0) goto done; '
                f'if (x & (1u << {16 + i % 8})) goto L{a}; goto L{b};')
body += ['done: return x;', '}']
main = src[src.index('void main_c(void)'):]
open('main.c', 'w').write(head + '\n'.join(body) + '\n' + main)
