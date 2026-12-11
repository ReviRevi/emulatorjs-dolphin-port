# Generates lc_kernel.S: a video-decoder-shaped loop over the locked cache
# (0xE0000000): quantized psq_st into it, plain and quantized loads back out.
# Hand-encoded paired-single instructions (the assembler has no mnemonics).
def psq_d(op, fd, ra, w, i, d): return (op << 26) | (fd << 21) | (ra << 16) | (w << 15) | (i << 12) | (d & 0xfff)
L, ST = 56, 60
o = ['  .text', '  .globl lc_kernel',
     '# lc_kernel(r3 src floats (8 pairs, RAM), r4 locked-cache slot, r5 out (RAM), r6 slots)',
     '# each slot: 64 bytes of locked cache, 32 bytes of output', 'lc_kernel:', '  mtctr 6', '1:']
e = lambda v, c: o.append(f'  .long 0x{v:08x}  # {c}')
for k in range(8): e(psq_d(L, 1 + k, 3, 0, 0, 8 * k), f'psq_l f{1+k},{8*k}(r3),0,0')
for k in range(8): e(psq_d(ST, 1 + k, 4, 0, 1, 2 * k), f'psq_st f{1+k},{2*k}(r4),0,1')
for k in range(8): e(psq_d(ST, 1 + k, 4, 0, 3, 16 + 4 * k), f'psq_st f{1+k},{16+4*k}(r4),0,3')
o += ['  lwz 7, 0(4)', '  lwz 8, 4(4)', '  stw 7, 48(4)', '  stw 8, 52(4)', '  stfs 1, 56(4)', '  sth 7, 60(4)', '  stb 8, 62(4)']
e(psq_d(L, 9, 4, 0, 2, 0), 'psq_l f9,0(r4),0,2')
e(psq_d(L, 10, 4, 0, 4, 16), 'psq_l f10,16(r4),0,4')
e(psq_d(L, 11, 4, 1, 2, 7), 'psq_l f11,7(r4),1,2')
e(psq_d(ST, 9, 5, 0, 0, 0), 'psq_st f9,0(r5),0,0')
e(psq_d(ST, 10, 5, 0, 0, 8), 'psq_st f10,8(r5),0,0')
o += ['  stfs 11, 16(5)', '  lwz 7, 48(4)', '  stw 7, 20(5)', '  lwz 7, 56(4)', '  stw 7, 24(5)',
      '  lhz 7, 60(4)', '  sth 7, 28(5)', '  lbz 7, 62(4)', '  stb 7, 30(5)', '  lfs 12, 56(4)', '  stfs 12, 32(5)',
      '  addi 4, 4, 64', '  addi 5, 5, 36', '  bdnz 1b', '  blr']
open('lc_kernel.S', 'w').write('\n'.join(o) + '\n')
