"""parches.py memoria.bin salida.s : bucles de colisión reescritos a mano para la PSP (las cuentas de 128 bits de la PS2 no existen allí)."""
import struct, sys
d = open(sys.argv[1], 'rb').read(); W = lambda a, n: struct.unpack_from('<%dI' % n, d, a); S = lambda r, k=0: '%d($28)' % (-0x3000 + 16 * r + k); out = []
# A: abre un vértice de 32 bits (10+10+12), lo guarda como flotante y anota de qué lados de la caja queda fuera
A = [0x1f0410, 0x1f13c0, 0x1f2020]; NA = (0x4d8 - 0x410) // 4; BE = [0x1f0518, 0x1f14c8, 0x1f2128, 0x1f2fd0, 0x1f36f0]; NB = 16
for a in A:
    if W(a, NA - 2) != W(A[0], NA - 2): sys.exit('copia A distinta %x' % a)
    out.append(f'''#@ {a:x} {a + 4 * NA:x}
    sw $8, -0x28C0($28)
    sw $9, -0x28BC($28)
    lw $9, {S(10, 4)}
    ext $2, $10, 15, 1
    srl $3, $10, 31
    ext $4, $9, 15, 1
    ins $2, $3, 8, 1
    ins $2, $4, 16, 1
    sll $10, $2, 1
    or $10, $10, $2
    srl $8, $12, 16
    lw $9, {S(12, 4)}
    srl $1, $11, 16
    lw $2, {S(11, 4)}
    addu $13, $13, $28
    addu $14, $14, $28
A_{a:x}:
    lw $7, 0($14)
    addiu $14, $14, 4
    ext $3, $7, 0, 10
    ext $5, $7, 10, 10
    srl $4, $7, 20
    sll $3, $3, 6
    sll $5, $5, 6
    sll $4, $4, 4
    sll $6, $5, 16
    or $6, $6, $3
    mtv $6, S710
    mtv $4, S711
    subu $6, $3, $11
    subu $7, $12, $3
    srl $7, $7, 15
    ext $6, $6, 15, 1
    vs2i.p C700, C710
    ins $6, $7, 1, 1
    subu $7, $5, $1
    srl $7, $7, 15
    ins $6, $7, 8, 1
    vi2f.q C700, C700, 16
    subu $7, $8, $5
    srl $7, $7, 15
    ins $6, $7, 9, 1
    subu $7, $4, $2
    srl $7, $7, 15
    ins $6, $7, 16, 1
    subu $7, $9, $4
    srl $7, $7, 15
    ins $6, $7, 17, 1
    and $6, $6, $10
    mtv $6, S703
    addiu $15, $15, -1
    sv.q C700, 32($13)
    bgtz $15, A_{a:x}
    addiu $13, $13, 16
    lw $8, -0x28C0($28)
    lw $9, -0x28BC($28)
    j L_{a + 4 * NA:x}
    nop
''')
# B: descarta los triángulos cuyos tres vértices quedan fuera por el mismo lado
for a in BE:
    if W(a + 4, NB - 1) != W(BE[0] + 4, NB - 1): sys.exit('copia B distinta %x' % a)
    w = W(a, 1)[0]; sal = a + 4 + 4 * ((w & 0xffff) - ((w & 0x8000) << 1))
    if w >> 16 != 0x11ee: sys.exit('salto B distinto %x %08x' % (a, w))
    out.append(f'''#@ {a:x} {a + 4 * NB:x}
    addu $5, $15, $28
    addu $7, $14, $28
    lui $8, 0x0ac0
    ori $8, $8, 0x2000
B_{a:x}:
    beq $5, $7, BF_{a:x}
    lw $4, 0($5)
    move $1, $8
    move $2, $8
    ins $1, $4, 4, 8
    srl $3, $4, 8
    lw $6, 12($1)
    ins $2, $3, 4, 8
    srl $1, $4, 16
    lw $3, 12($2)
    move $2, $8
    ins $2, $1, 4, 8
    and $6, $6, $3
    lw $3, 12($2)
    and $6, $6, $3
    bnez $6, B_{a:x}
    addiu $5, $5, 4
    subu $15, $5, $28
    subu $3, $2, $28
    subu $8, $8, $28
    move $1, $8
    ins $1, $4, 4, 8
    srl $5, $4, 8
    move $2, $8
    ins $2, $5, 4, 8
    srl $4, $4, 24
    sw $1, {S(1)}
    sw $0, {S(1, 4)}
    sw $0, {S(2, 4)}
    sw $0, {S(3, 4)}
    j L_{a + 4 * NB:x}
    sw $0, {S(4, 4)}
BF_{a:x}:
    j L_{sal:x}
    move $15, $14
''')
# Lo que sigue se busca por sus instrucciones: es igual en los 19 niveles.
VC = dict(zip([n for n in range(32) if n not in (23, 25, 26, 27)], ['%d%d' % (m, c) for m in range(8) for c in range(4)]))      # el mismo reparto de traduce.py
def busca(*ws):
    k = struct.pack('<%dI' % len(ws), *ws); r = []; i = d.find(k, 29 << 16)
    while 0 <= i < 0x340000: r.append(i); i = d.find(k, i + 4)
    return r
# C: gira los vértices de un objeto, de a dos, y anota de qué lados de la caja queda cada uno. La última vuelta la da el código original, que deja los registros como espera lo que sigue
CI = busca(0x4bc1093c, 0xddc10010, 0x4bc2113c, 0xddc20018)
if len(CI) != 4: sys.exit('copias C: %d' % len(CI))
for a in CI:
    w = list(W(a, 46)); m = (12, 14, 17, 18); x = [w[k] for k in m]
    lo, hi = x[0] >> 16 & 31, x[1] >> 11 & 31; f6 = lambda t, s, q: 0x4bc00000 | t << 16 | s << 11 | q << 6 | 0x2c
    if x != [f6(lo, 1, 6), f6(1, hi, 7), f6(lo, 2, 8), f6(2, hi, 9)] or [y for k, y in enumerate(w) if k not in m] != [y for k, y in enumerate(W(CI[0], 46)) if k not in m]: sys.exit('copia C distinta %x' % a)
    if w[44] & 0xffff != (-45 & 0xffff): sys.exit('vuelta C distinta %x' % a)
    v = lambda c: '''    vscl.t C720, C030, S0%s0
    vscl.t C700, C100, S0%s1
    vadd.t C720, C720, C700
    vscl.t C700, C110, S0%s2
    vadd.t C0%s0, C720, C700
    vsub.t C120, C0%s0, C%s0
    vsub.t C130, C%s0, C0%s0
''' % (c, c, c, c, c, VC[lo], VC[hi], c)
    signos = lambda r: '''    vi2c.q S700, C120
    vi2c.q S701, C130
    mfv $6, S700
    mfv $7, S701
    and $6, $6, $9
    and $7, $7, $9
    srl $6, $6, 7
    srl $7, $7, 6
    or $%d, $6, $7
''' % r
    sig = lambda c, k: '''    lv.s S700, %d($14)
    lv.s S701, %d($14)
    vs2i.p C0%s0, C700
    vi2f.q C0%s0, C0%s0, 16
''' % (k, k + 4, c, c, c)
    out.append(f'''#@ {a:x} {a:x}
    slti $6, $15, 17
    bnez $6, CF_{a:x}
    lui $9, 0x0080
    ori $9, $9, 0x8080
    addu $13, $13, $28
    addu $14, $14, $28
    vi2f.q C010, C010, 0
    vi2f.q C020, C020, 0
CB_{a:x}:
{v('1')}{signos(1)}{v('2')}    sv.q C010, 32($13)
    sw $1, 44($13)
{signos(2)}    sv.q C020, 48($13)
    sw $2, 60($13)
{sig('1', 16)}{sig('2', 24)}    addiu $15, $15, -16
    slti $6, $15, 17
    addiu $14, $14, 16
    beqz $6, CB_{a:x}
    addiu $13, $13, 32
    vf2iz.q C010, C010, 0
    vf2iz.q C020, C020, 0
    subu $13, $13, $28
    subu $14, $14, $28
CF_{a:x}:
''')
# D: celdas del mapa que toca un objeto (posición más y menos su radio), en un byte cada una
DI = busca(0x702114a8, 0x8f2600a0, 0x704013a9, 0x70221808, 0x70220848, 0x70031bbf, 0x70010bbf, 0x70612b89, 0x70052dc8, 0x70052ec8)
if len(DI) != 1: sys.exit('copias D: %d' % len(DI))
for a in DI:
    if W(a - 4, 1)[0] != 0x48213000: sys.exit('copia D distinta')      # r1 sale de vf6
    out.append(f'''#@ {a:x} {a + 40:x}
    mfv $1, S120
    mfv $2, S121
    mfv $3, S123
    addu $6, $28, $25
    lw $6, 160($6)
    subu $5, $1, $3
    addu $1, $1, $3
    ext $5, $5, 14, 8
    subu $7, $2, $3
    addu $2, $2, $3
    ext $7, $7, 14, 8
    ext $1, $1, 14, 8
    ins $5, $7, 8, 8
    ext $2, $2, 14, 8
    ins $5, $1, 16, 8
    ins $5, $2, 24, 8
    sw $0, {S(5, 4)}
    sw $0, {S(5, 8)}
    sw $0, {S(5, 12)}
''')
# P: color y movimiento de las partículas más comunes
PA = [0x48aa1800, 0x700c6688, 0x48ab2000, 0x700c6588, 0x4b03193c, 0xa70a000a, 0x4b04213c, 0, 0x700d6e88, 0xdb010010, 0x700d6d88, 0xdb220000, 0x48ac2800, 0x200f0008, 0x48ad3000, 0x71ea78e8, 0x4a041bbc, 0x000f7a40, 0x48af3800, 0, 0x4be5293c, 0x930e0008, 0x4be6313c, 0x4b07393e, 0x4bc20868, 0x21ce0001, 0x4a421083, 0xa30e0008, 0x4a272958, 0x4a273198, 0x4a2000e4, 0x4b0000e0, 0xfb010010, 0xfb220000, 0x4be331bf, 0x4be328c8, 0xc701000c, 0xc722001c, 0x4be3197c, 0x46020840, 0x482c1800, 0x700c65c8, 0x700c66c8, 0xe701000c, 0x03e00008, 0xaf0c0004]
PI = busca(*PA)
if len(PI) != 1: sys.exit('copias P: %d' % len(PI))
for a in PI:
    col = lambda r, c, k: f'''    ext $1, ${r}, 0, 8
    ext $15, ${r}, 8, 8
    ins $1, $15, 16, 8
    mtv $1, S{k}0
    ext $1, ${r}, 16, 8
    srl $15, ${r}, 24
    ins $1, $15, 16, 8
    mtv $1, S{k}1
    vs2i.p {c}, C{k}0
    vi2f.q {c}, {c}, 16
'''
    out.append(f'''#@ {a:x} {a + 4 * len(PA):x}
    mtv $10, S030
    mtv $11, S100
    addu $24, $24, $28
    addu $25, $25, $28
    sh $10, 10($24)
    vi2f.s S030, S030, 0
    vi2f.s S100, S100, 0
{col(12, 'C110', '70')}{col(13, 'C120', '71')}    addiu $15, $0, 8
    min $15, $15, $10
    sll $15, $15, 9
    vdiv.s S730, S030, S100
    vmin.s S730, S730, S733
    .word 0xdd0100e4
    vmax.s S730, S730, S733
    mtv $15, S130
    lv.q C010, 16($24)
    lv.q C020, 0($25)
    lbu $14, 8($24)
    vi2f.s S130, S130, 12
    vadd.t C010, C010, C020
    addiu $14, $14, 1
    vadd.s S022, S022, S023
    sb $14, 8($24)
    vmul.s S113, S113, S130
    vmul.s S123, S123, S130
    vsub.s S033, S003, S730
    vadd.s S030, S000, S730
    sv.q C010, 16($24)
    sv.q C020, 0($25)
    vscl.q C720, C120, S033
    vscl.q C700, C110, S030
    vadd.q C030, C720, C700
    lwc1 $f1, 12($24)
    lwc1 $f2, 28($25)
    vf2iz.q C030, C030, 0
    add.s $f1, $f1, $f2
    mfv $12, S030
    mfv $13, S031
    andi $12, $12, 255
    mfv $1, S032
    ins $12, $13, 8, 8
    mfv $13, S033
    ins $12, $1, 16, 8
    ins $12, $13, 24, 8
    swc1 $f1, 12($24)
    sw $12, 4($24)
    subu $24, $24, $28
    jr $31
    subu $25, $25, $28
''')
open(sys.argv[2], 'w', newline='\n').write(''.join(out)); print('parches', len(out))
