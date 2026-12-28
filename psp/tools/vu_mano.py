"""Programas 400, 402 y 419 de VU0 (coseno, seno y matriz desde tres ángulos) escritos a mano para la PSP. Mismas cuentas en el mismo orden:
el resultado sale igual bit a bit. Lo único agregado es dejar el ángulo entre -pi y pi (ya lo está si es normal): con uno gigante la PS2 da un número cualquiera y la PSP daba NaN. El seno y el coseno se calculan juntos, en pares. Los 19 niveles traen el mismo microcódigo (MD5_VUM).
Pisan: $1, C700, C710, C720, S010 (400 y 402) y además C010, C500-C530, C630, S731, S732 (419)."""
MD5_VUM = 'b2345440'
def par(ang):      # S700 = seno(ang), S701 = coseno(ang)
    return f'''lui $1, %hi(vu_k)
lv.q C710, %lo(vu_k)($1)
vmov.s S700, {ang}
lv.s S701, %lo(vu_k+32)($1)
lv.q C720, %lo(vu_k+16)($1)
vadd.s S701, S700, S701
vsub.p C702, C710, C700
vsub.p C712, C712, C700
vmin.p C700, C700, C702
vmax.p C700, C700, C712
vmin.p C700, C700, C710
vmax.p C700, C700, C710[-x,-y]
vmul.p C702, C700, C700
vmul.p C710, C700, C702
vscl.p C712, C710, S720
vmul.p C710, C710, C702
vadd.p C700, C700, C712
vscl.p C712, C710, S721
vmul.p C710, C710, C702
vadd.p C700, C700, C712
vscl.p C712, C710, S722
vmul.p C710, C710, C702
vadd.p C700, C700, C712
vscl.p C712, C710, S723
vadd.p C700, C700, C712
'''
def solo(antes, consts):
    return f'''lui $1, %hi(vu_k)
lv.q C710, %lo(vu_k)($1)
{antes}lv.q C720, %lo(vu_k+16)($1)
vsub.s S701, S710, S010
vsub.s S702, S712, S010
vmin.s S010, S010, S701
vmax.s S010, S010, S702
vmin.s S010, S010, S710
vmax.s S010, S010, S712
vmul.s S702, S010, S010
vmul.s S703, S010, S702
vmul.s S700, S703, S720
vmul.s S703, S703, S702
vadd.s S010, S010, S700
vmul.s S700, S703, S721
vmul.s S703, S703, S702
vadd.s S010, S010, S700
vmul.s S700, S703, S722
vmul.s S703, S703, S702
vadd.s S010, S010, S700
vmul.s S700, S703, S723
vadd.s S010, S010, S700
jr $31
nop
'''
PROD = '''vscl.q C720, C530, S500
vscl.q C700, C010, S501
vscl.q C710, C530, S510
vadd.q C720, C720, C700
vscl.q C700, C630, S502
vadd.q C500, C720, C700
vscl.q C720, C010, S511
vscl.q C700, C630, S512
vadd.q C710, C710, C720
vscl.q C720, C530, S520
vadd.q C510, C710, C700
vscl.q C700, C010, S521
vscl.q C710, C630, S522
vadd.q C720, C720, C700
vadd.q C520, C720, C710
'''
TEXTO = ('.balign 16\nvu0_400:\n' + solo('lv.s S701, %lo(vu_k+32)($1)\nvadd.s S010, S010, S701\n', 0) + '.balign 16\nvu0_402:\n' + solo('', 0) + f'''.balign 16
vu0_419:
vadd.t C630, C010, C000
vmidt.q M500
mfv $1, S630
sll $1, $1, 1
vmov.s S732, S631
beq $1, $0, VM_y
vmov.s S731, S632
{par('S630')}vadd.s S511, S000, S701
vadd.s S512, S000, S700
vadd.s S522, S000, S701
vsub.s S521, S000, S700
VM_y:
mfv $1, S732
sll $1, $1, 1
beq $1, $0, VM_z
nop
{par('S732')}vzero.q C530
vzero.q C630
vidt.q C010
vadd.s S530, S000, S701
vsub.s S532, S000, S700
vadd.s S630, S000, S700
vadd.s S632, S000, S701
{PROD}VM_z:
mfv $1, S731
sll $1, $1, 1
beq $1, $0, VM_f
nop
{par('S731')}vzero.q C530
vzero.q C010
vzero.q C630
vadd.s S530, S000, S701
vadd.s S531, S000, S700
vsub.s S010, S000, S700
vadd.s S011, S000, S701
vmov.s S632, S003
{PROD}VM_f:
sv.q C000, -11408($28)
jr $31
nop
.balign 16
vu_k:
.word 0x40490fda, 0x40490fda, 0xc0490fda, 0xc0490fda
.word 0xbe2aaaa4, 0x3c08873e, 0xb94fb21d, 0x362e9c14
.word 0x3fc90fda, 0, 0, 0
''').strip().split('\n')
TEXTO = [x if x.endswith(':') else '\t' + x for x in TEXTO]
