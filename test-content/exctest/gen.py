# Generates e_kernel.S: paired-single arithmetic on special operands (zeros,
# infinities, quiet and signalling NaNs, overflow/underflow-prone values),
# FPSCR cleared before each op, both halves and FPSCR recorded: the exception
# cases the compiled code hands to the Interpreter's formula. Also mtmsr
# round trips (FE0/FE1/RI toggled, MSR read back).
def A(op, xo, fd, fa, fb, fc): return (op << 26) | (fd << 21) | (fa << 16) | (fb << 11) | (fc << 6) | (xo << 1)
def X(op, xo, fd, fa, fb): return (op << 26) | (fd << 21) | (fa << 16) | (fb << 11) | (xo << 1)
OPS = [('ps_add', 21, 'ab'), ('ps_sub', 20, 'ab'), ('ps_mul', 25, 'ac'), ('ps_div', 18, 'ab'),
       ('ps_madd', 29, 'abc'), ('ps_msub', 28, 'abc'), ('ps_nmadd', 31, 'abc'), ('ps_nmsub', 30, 'abc'),
       ('ps_madds0', 14, 'abc'), ('ps_madds1', 15, 'abc'), ('ps_muls0', 12, 'ac'), ('ps_muls1', 13, 'ac'),
       ('ps_sum0', 10, 'abc'), ('ps_sum1', 11, 'abc')]
out = ['  .text', '  .globl e_kernel', '# e_kernel(r3 operands: 7 doubles per vector (a0 a1 b0 b1 c0 c1 zero), r4 out, r5 n)',
       'e_kernel:', '  mtctr 5', '1:']
def emit(v, c): out.append(f'  .long 0x{v:08x}  # {c}')
for r, off in ((1, 0), (2, 16), (3, 32)):
    out += [f'  lfd {r}, {off}(3)', f'  lfd 9, {off + 8}(3)']
    emit(X(4, 528, r, r, 9), f'ps_merge00 f{r},f{r},f9')
out += ['  lfd 10, 48(3)']
for k, (name, xo, ops) in enumerate(OPS):
    out += ['  mtfsf 0xff, 10']
    emit(A(4, xo, 4, 1, 2 if 'b' in ops else 0, 3 if 'c' in ops else 0), name)
    base = 24 * k
    out += [f'  stfd 4, {base}(4)']
    emit(X(4, 624, 5, 4, 4), 'ps_merge11 f5,f4,f4')
    out += [f'  stfd 5, {base + 8}(4)', '  mffs 0', f'  stfd 0, {base + 16}(4)']
n = 24 * len(OPS)
# mtmsr: toggle FE0 | FE1 | RI per the vector's bits (FPSCR cleared: FEX = 0)
out += ['  mtfsf 0xff, 10', '  mfmsr 6', '  lwz 7, 56(3)', '  andi. 7, 7, 0x0902', '  xor 7, 6, 7',
        '  mtmsr 7', '  mfmsr 8', f'  stw 8, {n}(4)', '  mtmsr 6', '  mfmsr 8', f'  stw 8, {n + 4}(4)']
out += ['  addi 3, 3, 64', f'  addi 4, 4, {n + 8}', '  bdnz 1b', '  blr']
open('e_kernel.S', 'w').write('\n'.join(out) + '\n')
print(len(OPS), n + 8)
