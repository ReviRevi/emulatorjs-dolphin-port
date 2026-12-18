# Generates n_kernel.S: paired-single and single-precision arithmetic on
# operands that include quiet and signalling NaNs and infinities, recording
# each result (both halves, as floats) and FPSCR (with FI/FR set before
# every op, to see them cleared). Hand-encoded paired singles.
def A(op, xo, fd, fa, fb, fc): return (op << 26) | (fd << 21) | (fa << 16) | (fb << 11) | (fc << 6) | (xo << 1)
def psq_d(op, fd, ra, w, i, d): return (op << 26) | (fd << 21) | (ra << 16) | (w << 15) | (i << 12) | (d & 0xfff)
# (name, opcd, xo, uses b, uses c)
OPS = [('ps_add', 4, 21, 1, 0), ('ps_sub', 4, 20, 1, 0), ('ps_div', 4, 18, 1, 0), ('ps_mul', 4, 25, 0, 1),
       ('ps_muls0', 4, 12, 0, 1), ('ps_muls1', 4, 13, 0, 1), ('ps_madd', 4, 29, 1, 1), ('ps_msub', 4, 28, 1, 1),
       ('ps_nmadd', 4, 31, 1, 1), ('ps_nmsub', 4, 30, 1, 1), ('ps_madds0', 4, 14, 1, 1), ('ps_madds1', 4, 15, 1, 1),
       ('ps_sum0', 4, 10, 1, 1), ('ps_sum1', 4, 11, 1, 1),
       ('fadds', 59, 21, 1, 0), ('fsubs', 59, 20, 1, 0), ('fdivs', 59, 18, 1, 0), ('fmuls', 59, 25, 0, 1),
       ('fmadds', 59, 29, 1, 1), ('fmsubs', 59, 28, 1, 1), ('fnmadds', 59, 31, 1, 1), ('fnmsubs', 59, 30, 1, 1)]
out = ['  .text', '  .globl n_kernel', '# n_kernel(r3 operands: a,b,c as float pairs (24 bytes each), r4 out, r5 n)',
       'n_kernel:', '  mtctr 5', '1:']
def emit(v, c): out.append(f'  .long 0x{v:08x}  # {c}')
emit(psq_d(56, 1, 3, 0, 0, 0), 'psq_l f1,0(r3)')
emit(psq_d(56, 2, 3, 0, 0, 8), 'psq_l f2,8(r3)')
emit(psq_d(56, 3, 3, 0, 0, 16), 'psq_l f3,16(r3)')
for k, (name, opcd, xo, ub, uc) in enumerate(OPS):
    out += ['  mtfsb1 13', '  mtfsb1 14']   # FR, FI
    emit(psq_d(56, 4, 3, 0, 0, 16), 'psq_l f4,16(r3)  (fd starts as c)')
    emit(A(opcd, xo, 4, 1, 2 if ub else 0, 3 if uc else 0), name)
    emit(psq_d(60, 4, 4, 0, 0, 16 * k), f'psq_st f4,{16*k}(r4)')
    out += ['  mffs 0', f'  stfd 0, {16 * k + 8}(4)']
out += [f'  addi 3, 3, 24', f'  addi 4, 4, {16 * len(OPS)}', '  bdnz 1b', '  blr']
open('n_kernel.S', 'w').write('\n'.join(out) + '\n')
print(len(OPS))
