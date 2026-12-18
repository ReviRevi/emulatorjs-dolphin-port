# Generates m_kernel.S: single-precision multiply-adds and multiplies on
# full-precision double operands (lfd: more than 28 significant bits, and
# subnormal doubles), the cases the compiled fast path hands to the
# Interpreter's formula; both halves and FPSCR recorded. Also mtspr/mfspr
# round trips through SRR0/SRR1/DAR/DSISR.
def A(op, xo, fd, fa, fb, fc): return (op << 26) | (fd << 21) | (fa << 16) | (fb << 11) | (fc << 6) | (xo << 1)
def X(op, xo, fd, fa, fb): return (op << 26) | (fd << 21) | (fa << 16) | (fb << 11) | (xo << 1)
OPS = [('ps_madd', 4, 29), ('ps_msub', 4, 28), ('ps_nmadd', 4, 31), ('ps_madds0', 4, 14), ('ps_madds1', 4, 15),
       ('ps_mul', 4, 25), ('ps_muls0', 4, 12), ('fmadds', 59, 29), ('fmsubs', 59, 28), ('fnmadds', 59, 31), ('fmuls', 59, 25)]
out = ['  .text', '  .globl m_kernel', '# m_kernel(r3 operands: 6 doubles per vector (a0 a1 b0 b1 c0 c1), r4 out, r5 n)',
       'm_kernel:', '  mtctr 5', '1:']
def emit(v, c): out.append(f'  .long 0x{v:08x}  # {c}')
# fa = f1, fb = f2, fc = f3 with both halves from doubles: lfd ps0, then ps_merge00 with a second lfd
for r, off in ((1, 0), (2, 16), (3, 32)):
    out += [f'  lfd {r}, {off}(3)', f'  lfd 9, {off + 8}(3)']
    emit(X(4, 528, r, r, 9), f'ps_merge00 f{r},f{r},f9')   # ps0 = f(r).ps0, ps1 = f9.ps0
for k, (name, opcd, xo) in enumerate(OPS):
    out += ['  mtfsb1 13', '  mtfsb1 14']
    uses_b = name not in ('ps_mul', 'ps_muls0', 'fmuls')
    emit(A(opcd, xo, 4, 1, 2 if uses_b else 0, 3), name)
    base = 24 * k
    out += [f'  stfd 4, {base}(4)']
    emit(X(4, 624, 5, 4, 4), 'ps_merge11 f5,f4,f4')
    out += [f'  stfd 5, {base + 8}(4)', '  mffs 0', f'  stfd 0, {base + 16}(4)']
n = 24 * len(OPS)
# SPR round trips (supervisor mode): SRR0, SRR1, DAR, DSISR
for i, spr in enumerate((26, 27, 19, 18)):
    out += [f'  lwz 6, {48 + 4 * i}(3)', f'  mtspr {spr}, 6', f'  mfspr 7, {spr}', f'  stw 7, {n + 4 * i}(4)']
out += ['  addi 3, 3, 64', f'  addi 4, 4, {n + 16}', '  bdnz 1b', '  blr']
open('m_kernel.S', 'w').write('\n'.join(out) + '\n')
print(len(OPS), n + 16)
