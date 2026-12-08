# Generates q_kernel.S: quantized psq_l/psq_st in every form (d, u, x, ux; W=0/1)
# for GQR1..GQR7, hand-encoded (the assembler has no paired-single mnemonics).
def psq_d(op, fd, ra, w, i, d): return (op << 26) | (fd << 21) | (ra << 16) | (w << 15) | (i << 12) | (d & 0xfff)
def psq_x(sub, fd, ra, rb, w, i): return (4 << 26) | (fd << 21) | (ra << 16) | (rb << 11) | (w << 10) | (i << 7) | (sub << 1)
L, LU, ST, STU = 56, 57, 60, 61
LX, LUX, STX, STUX = 6, 38, 7, 39
out = ['  .text', '  .globl q_kernel',
       '# q_kernel(r3 in bytes, r4 out floats, r5 in floats, r6 out bytes, r7 n)',
       'q_kernel:', '  mtctr 7', '  li 8, 4', '  li 10, 8', '1:']
lines = []
def emit(v, c): lines.append(f'  .long 0x{v:08x}  # {c}')
for i in range(1, 8):
    # loads from in-bytes (r3), store results as floats (GQR0 = float) to r4
    emit(psq_d(L, 1, 3, 0, i, 0), f'psq_l f1,0(r3),0,{i}')
    emit(psq_d(L, 2, 3, 1, i, 3), f'psq_l f2,3(r3),1,{i}')
    emit(psq_x(LX, 3, 3, 8, 0, i), f'psq_lx f3,r3,r8,0,{i}')
    lines.append('  mr 9, 3')
    emit(psq_d(LU, 4, 9, 0, i, 6), f'psq_lu f4,6(r9),0,{i}')
    emit(psq_x(LUX, 5, 9, 8, 1, i), f'psq_lux f5,r9,r8,1,{i}')
    for k, f in enumerate((1, 2, 3, 4, 5)):
        emit(psq_d(ST, f, 4, 0, 0, 8 * k), f'psq_st f{f},{8*k}(r4),0,0')
    lines.append('  stw 9, 40(4)')  # updated address
    # stores: floats from r5 (GQR0), quantized to r6
    emit(psq_d(L, 6, 5, 0, 0, 0), 'psq_l f6,0(r5),0,0')
    emit(psq_d(L, 7, 5, 0, 0, 8), 'psq_l f7,8(r5),0,0')
    emit(psq_d(ST, 6, 6, 0, i, 0), f'psq_st f6,0(r6),0,{i}')
    emit(psq_d(ST, 7, 6, 1, i, 4), f'psq_st f7,4(r6),1,{i}')
    emit(psq_x(STX, 7, 6, 10, 0, i), f'psq_stx f7,r6,r10,0,{i}')
    lines.append('  addi 9, 6, 12')
    emit(psq_d(STU, 6, 9, 1, i, 2), f'psq_stu f6,2(r9),1,{i}')
    emit(psq_x(STUX, 7, 9, 8, 0, i), f'psq_stux f7,r9,r8,0,{i}')
    lines.append('  subf 9, 6, 9'); lines.append('  stb 9, 23(6)')
    lines += ['  addi 3, 3, 16', '  addi 4, 4, 44', '  addi 5, 5, 16', '  addi 6, 6, 24']
out += lines + ['  bdnz 1b', '  blr']
open('q_kernel.S', 'w').write('\n'.join(out) + '\n')
