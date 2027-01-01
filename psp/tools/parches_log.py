"""parches_log.py memoria.bin salida.s : más bucles de la lógica escritos a mano (mismo formato que parches.py).
Cada tramo se busca por sus instrucciones; las direcciones que cambian de nivel a nivel se leen de ellas."""
import os, struct, sys
d = open(sys.argv[1], 'rb').read(); W = lambda a, n: struct.unpack_from('<%dI' % n, d, a); S = lambda r, k=0: '%d($28)' % (-0x3000 + 16 * r + k); out = []
def busca(nombre, ws, uno=True):
    """ws: palabras; None vale cualquiera y (x,) compara solo la mitad alta"""
    global ULT; ULT = nombre[0]
    f = next(i for i in range(len(ws) - 1) if isinstance(ws[i], int) and isinstance(ws[i + 1], int)); k = struct.pack('<2I', ws[f], ws[f + 1]); r = []; i = d.find(k, 0x1d0000)
    while 0 <= i < 0x340000:
        a = i - 4 * f
        if i % 4 == 0 and all(w is None or (v == w if isinstance(w, int) else v >> 16 == w[0] >> 16) for w, v in zip(ws, W(a, len(ws)))): r.append(a)
        i = d.find(k, i + 1)
    if uno and len(r) != 1: print('OJO', nombre, len(r), 'copias'); return []
    return r
s16 = lambda w: (w & 0x7fff) - (w & 0x8000)
def hilo(t):
    if ULT in os.environ.get('SOLO', ULT): out.append(t)      # SOLO=ER: solo esos tramos, para medir
# E (visit_camera_sphere_volumes): recorre 64 x 64 casillas de punteros, casi todas en cero. Las vacías se miran de a cuatro. Delante del original,
# que atiende la primera ocupada. Entra con r2 = 64 * fila + r4. Pisa r1, r2, r3, r18 y r20: el original los vuelve a poner antes de leerlos.
for a in busca('E', [None, None, 0x00021080, 0x00431021, 0x8c520000, None, 0x24940001, None, 0x8e420000]):
    w = W(a, 45)
    fila, fin = a + 0x84, a + 0x94
    if W(fila, 4) != (0x0280202d, 0x28820040, 0x1440ffdc, 0x02c41021) or w[0] >> 16 != 0x3c03 or w[1] >> 16 != 0x8c63: sys.exit('E distinta %x' % a + ' %08x %08x %08x %08x' % W(fila, 4) + ' %08x' % w[6])
    hilo(f'''#@ {a:x} {a:x}
    lui $1, 0x{w[0] & 0xffff:x}
    addu $1, $1, $28
    lw $3, {s16(w[1])}($1)
    sll $18, $2, 2
    andi $1, $4, 3
    addu $18, $18, $3
    bne $1, $0, EU_{a:x}
    addu $18, $18, $28
EC_{a:x}:
    lw $1, 0($18)
    lw $2, 4($18)
    lw $3, 8($18)
    lw $20, 12($18)
    or $1, $1, $2
    or $3, $3, $20
    or $1, $1, $3
    bne $1, $0, EU_{a:x}
    nop
    addiu $4, $4, 4
    slti $1, $4, 64
    bne $1, $0, EC_{a:x}
    addiu $18, $18, 16
    j L_{fin:x}
    addiu $20, $0, 64
EU_{a:x}:
    lw $1, 0($18)
    bne $1, $0, EF_{a:x}
    addiu $18, $18, 4
    addiu $4, $4, 1
    andi $1, $4, 3
    bne $1, $0, EU_{a:x}
    slti $1, $4, 64
    bne $1, $0, EC_{a:x}
    nop
    j L_{fin:x}
    addiu $20, $0, 64
EF_{a:x}:
    addu $2, $22, $4
''')
# R (build_resident_visibility_list): reparte los objetos visibles en listas por orden. Bucle entero. Entra con r1 (en memoria), r15, r24, r25, vf1, vf4 = 1.
# Al salir valen r24 y las listas; r25, r1-r14, vf2, vf3 y ACC no los lee nadie (lo que sigue los vuelve a poner).
RP = [0x80220120, 0x20210100, None, 0x23390001, 0x04410005, 0x2003ffff, 0x1443fff9, 0, None, 0, 0xd8220010, 0, 0x902c0030, 0, 0x942a0034, 0x4bc110ac, 0x48ac1800, 0x200300ff, 0x902b0031, 0x31420002, 0x1c40ffeb, 0x4b03193c, 0x1d60000d, 0x4bc210aa, 0x1183000b, 0, 0x4b031abe, 0, 0x4b0220fc, 0x4b0220fd, 0x4b02208e, 0x48221000, 0x0002103c, 0, 0x0440ffdd, 0,
    0x802d0021, 0x31441000, 0x902e0022, 0x28840001, 0x01af1020, 0x20030001, 0x05a1ffd5, 0xa0430c80, 0x000e10c0, 0xa7190000, 0x004f1020, 0x28840001, 0x8c430004, 0x00042040, 0x0304c020, 0, 0x10600003, 0xac410004, None, 0xac610028, None, 0xac410000]
for a in busca('R', RP):
    fin = a + 0xe8
    hilo(f'''#@ {a:x} {fin:x}
    lw $6, {S(1)}
    addu $7, $15, $28
    addiu $8, $0, -1
    addiu $9, $0, 255
    addu $6, $6, $28
RN_{a:x}:
    lb $2, 288($6)
    addiu $6, $6, 256
    bltz $2, RM_{a:x}
    addiu $25, $25, 1
    lhu $10, 52($6)
    lbu $11, 49($6)
    andi $3, $10, 2
    bne $3, $0, RN_{a:x}
    lbu $12, 48($6)
    bne $11, $0, RV_{a:x}
    lb $13, 33($6)
    beq $12, $9, RV_{a:x}
    mtv $12, S030
    lv.q C020, 16($6)
    vi2f.s S030, S030, 0
    vsub.t C020, C020, C010
    vmul.s S720, S030, S030
    vmul.t C020, C020, C020
    vsub.s S720, S720, S020
    vsub.s S720, S720, S021
    vsub.s S020, S720, S022
    mfv $2, S020
    bltz $2, RN_{a:x}
    nop
RV_{a:x}:
    addiu $3, $0, 1
    addu $2, $13, $7
    bgez $13, RN_{a:x}
    sb $3, 3200($2)
    lbu $14, 34($6)
    addu $4, $24, $28
    sh $25, 0($4)
    sll $2, $14, 3
    addu $2, $2, $7
    ext $4, $10, 12, 1
    lw $3, 4($2)
    sll $4, $4, 1
    addu $24, $24, $4
    subu $5, $6, $28
    beq $3, $0, RP_{a:x}
    sw $5, 4($2)
    addu $3, $3, $28
    j RN_{a:x}
    sw $5, 40($3)
RP_{a:x}:
    j RN_{a:x}
    sw $5, 0($2)
RM_{a:x}:
    bne $2, $8, RN_{a:x}
    nop
    j L_{fin:x}
    nop
''')
# M (reveal_map_around_position): casillas del mapa por descubrir. Salta de a un byte lo que no está pendiente y descarta aquí lo que cae fuera del
# círculo; las que pasan las dos pruebas siguen en el original. Pisa r2, r3, r4, r18, r19 y el auxiliar, que el original escribe antes de leer.
MP = [0x00b0182a, 0x8ee4000c, 0x26020007, 0x0203100b, 0x00872021, 0x000210c3, 0x00829021, 0x92430000, 0x10600036, 0x32030007, 0x92420000, 0x006b9804, 0x00531024, 0x10400031, 0x00b1102a, 0x0280182d, 0x0222180b, 0x000318c3, 0x00662021, 0x02e42021, 0x000318c0, 0x908201a4, 0x02231823, 0x00621007, 0x30420001, 0x54400026]
for a in busca('M', MP):
    fin = a + 0x110
    if W(a - 0x18, 6) != (0x2405ffff, 0x8fa20068, 0x240b0001, 0x008aa021, 0x004a8821, 0) or W(a + 0xfc, 5) != (0x26100001, 0x26940001, 0x0216102a, 0x1440ffbd, 0x26310001): sys.exit('M distinta %x ' % a + ' '.join('%08x' % x for x in W(a - 0x18, 6) + W(a + 0xfc, 5)))
    hilo(f'''#@ {a:x} {a:x}
    addu $at, $23, $28
    lw $4, 12($at)
    addu $4, $4, $7
    addu $4, $4, $28
MB_{a:x}:
    sra $2, $16, 3
    addu $18, $2, $4
    lbu $3, 0($18)
    andi $2, $16, 7
    srlv $3, $3, $2
    beq $3, $0, MS_{a:x}
    andi $19, $3, 1
    bne $19, $0, MT_{a:x}
    nop
MA_{a:x}:
    addiu $16, $16, 1
    addiu $20, $20, 1
    slt $2, $16, $22
    bne $2, $0, MB_{a:x}
    addiu $17, $17, 1
    j L_{fin:x}
    nop
MS_{a:x}:
    addiu $3, $0, 8
    subu $3, $3, $2
    addu $16, $16, $3
    addu $20, $20, $3
    slt $2, $16, $22
    bne $2, $0, MB_{a:x}
    addu $17, $17, $3
    j L_{fin:x}
    nop
MT_{a:x}:
    sra $2, $17, 31
    andi $2, $2, 7
    addu $2, $2, $17
    sra $2, $2, 3
    addu $18, $2, $6
    addu $18, $18, $at
    lbu $18, 420($18)
    sll $2, $2, 3
    subu $2, $17, $2
    srav $18, $18, $2
    andi $18, $18, 1
    bne $18, $0, MA_{a:x}
    nop
''')
# G, H, I y J (coll_line): preparación de la caja de cada celda, cortes de la línea con las celdas y dos bucles cortos. La función usa r1 de la PS2
# (en memoria), así que el auxiliar es r1. Cada tramo repite las cuentas del original sin hacer las mitades altas que nadie lee.
# G: salen r10, r11, r12 (dos palabras), r13, vf11, vf14, vf15 y vf16. r1-r9 y vf1, vf2 los vuelve a poner lo que sigue (tramo A).
G = [0x00000000, 0x4bc0f2cb, 0x4bc1517c, 0x3c080001, 0x4bc2597c, 0x35080101, 0x70084688, 0x70084588, 0x70084afc, 0x700853fc, 0x48210800, 0x700c1e88, 0x48221000, 0x70031d88, 0x70031b3c, 0x70691808, 0x48a38000, 0x700a55c8, 0x70230848, 0x70431048, 0x4bd0813c, 0x220d1fe0, 0x702258e8, 0x702260c8, 0x71685848, 0x71886008, 0x4bd0f3ac, 0x4bd0fbec, 0x700b5dc8, 0x700c65c8, 0x8dc10000, 0x3c07000f, 0x8dc20004, 0x34e7fc00]
for a in busca('G', G):
    hilo(f'''#@ {a:x} {a + 0x88:x}
    vscl.t C700, C620, S003
    vadd.t C230, C720, C700
    vf2iz.t C010, C220, 0
    vf2iz.t C020, C230, 0
    ext $2, $12, 0, 8
    ext $3, $12, 8, 8
    ext $4, $12, 16, 8
    srl $5, $12, 24
    sll $2, $2, 12
    sll $3, $3, 12
    sll $4, $4, 12
    sll $5, $5, 12
    addiu $2, $2, 0x800
    addiu $3, $3, 0x800
    addiu $4, $4, 0x800
    mtv $2, S400
    mtv $3, S401
    mtv $4, S402
    mtv $5, S403
    mfv $1, S010
    mfv $5, S020
    subu $1, $1, $2
    subu $5, $5, $2
    min $11, $1, $5
    max $12, $1, $5
    mfv $1, S011
    mfv $5, S021
    subu $1, $1, $3
    subu $5, $5, $3
    min $6, $1, $5
    max $7, $1, $5
    vi2f.t C400, C400, 0
    mfv $1, S012
    mfv $5, S022
    subu $1, $1, $4
    subu $5, $5, $4
    min $2, $1, $5
    max $3, $1, $5
    addiu $11, $11, -1
    addiu $12, $12, 1
    addiu $6, $6, -1
    addiu $7, $7, 1
    addiu $2, $2, -1
    addiu $3, $3, 1
    ins $11, $6, 16, 16
    ins $12, $7, 16, 16
    andi $2, $2, 0xffff
    andi $3, $3, 0xffff
    vsub.t C320, C620, C400
    vsub.t C330, C630, C400
    ori $5, $0, 0x8000
    sll $10, $5, 16
    or $10, $10, $5
    addiu $13, $16, 8160
    sw $5, {S(10, 4)}
    sw $0, {S(10, 8)}
    sw $0, {S(10, 12)}
    sw $2, {S(11, 4)}
    sw $0, {S(11, 8)}
    sw $0, {S(11, 12)}
    sw $3, {S(12, 4)}
    sw $0, {S(12, 8)}
    sw $0, {S(12, 12)}
''')
# H: cortes de la línea con los planos de la rejilla. Entran r1, r2, r3 = +-1, r4, r15, vf2x y Q; salen r4 y r15.
for a in busca('H', [0x00012b00, 0x3c063f80, 0x48a51800, 0x00000000, 0x4b03193c, 0x4b0218ec, 0x4b0018dc, 0x21ef0001, 0x48251800, 0x70a628e8, 0x70a028c8, 0x48a00000, 0xac850000, 0x20840004, 0x1422fff1, 0x00230820]):
    hilo(f'''#@ {a:x} {a + 0x40:x}
    lw $1, {S(1)}
    lui $6, 0x3f80
    addu $4, $4, $28
HH_{a:x}:
    sll $5, $1, 12
    mtv $5, S030
    addiu $15, $15, 1
    vi2f.s S030, S030, 0
    vsub.s S030, S030, S020
    vmul.s S030, S030, S730
    mfv $5, S030
    addiu $4, $4, 4
    min $5, $5, $6
    max $5, $5, $0
    sw $5, -4($4)
    bne $1, $2, HH_{a:x}
    addu $1, $1, $3
    subu $4, $4, $28
''')
# I: quita celdas seguidas repetidas. Entran r1, r2, r3 y r5; salen r1, r2, r3, r4, r5 y r6.
for a in busca('I', [0x94240004, 0x3c063f80, 0x10a60009, 0x20210008, 0x70042688, 0x700420b7, 0x1064fff9, 0x8c250000, 0xac440000, 0x00801825, None, 0x20420004]):
    hilo(f'''#@ {a:x} {a + 0x30:x}
    lw $1, {S(1)}
    lui $6, 0x3f80
    addu $2, $2, $28
    addu $1, $1, $28
IT_{a:x}:
    lhu $4, 4($1)
    beq $5, $6, IF_{a:x}
    addiu $1, $1, 8
    ext $5, $4, 10, 6
    ext $4, $4, 2, 6
    ins $4, $5, 16, 6
    lw $5, 0($1)
    beq $3, $4, IT_{a:x}
    nop
    sw $4, 0($2)
    move $3, $4
    j IT_{a:x}
    addiu $2, $2, 4
IF_{a:x}:
    subu $1, $1, $28
    sw $1, {S(1)}
    subu $2, $2, $28
    sw $0, {S(4, 4)}
    sw $0, {S(4, 8)}
    sw $0, {S(4, 12)}
''')
# J: reparte los índices de una cara de cuatro lados. Entran r1, r2 y r3; salen r1, r2, r3 = 0, r4 y r5.
g = busca('G2', G)
for a in (x for x in busca('J', [0x90240002, 0x2063ffff, 0x90450000, 0x20420001, 0xa0240001, 0xa0250002, 0x1460fff9, 0x20210004], False) if g and 0 < x - g[0] < 0x400):      # hay dos copias más en otras funciones
    hilo(f'''#@ {a:x} {a + 0x20:x}
    lw $1, {S(1)}
    addu $2, $2, $28
    addu $1, $1, $28
JB_{a:x}:
    lbu $4, 2($1)
    lbu $5, 0($2)
    addiu $3, $3, -1
    addiu $2, $2, 1
    sb $4, 1($1)
    sb $5, 2($1)
    bne $3, $0, JB_{a:x}
    addiu $1, $1, 4
    subu $2, $2, $28
    subu $1, $1, $28
    sw $1, {S(1)}
    sw $0, {S(4, 4)}
    sw $0, {S(5, 4)}
''')
# V (coll_line): lo que la línea choca con el escenario fijo solo depende de los dos puntos, las opciones y el mapa de choques, y muchas consultas se repiten (enemigos quietos,
# sombras, el piso bajo cada objeto). Se guarda eso (choque_mem: 128 entradas de 192 bytes) y la lista de casillas; los objetos, que se mueven, se miran siempre.
# Ojo: S733 (con S730) es una constante de todo el código traducido; aquí solo se pisan C700, C710 y C720.
# Entrada: puntos y opciones (8 palabras), cara, fracción, palabras de la lista, punto, normal y triángulo (15) y la lista (hasta 18).
VEC = 'VECHOQUE' in os.environ      # prueba: calcula también los aciertos y los compara (choque_n: aciertos y distintos)
V1 = busca('V', [0x482de800, 0x700c4dc8, 0xae003800, 0x70094ec8, 0xae093804, 0x700d6b3e, 0x1c800011, 0x22083ffc, 0x3181ffff])
V2 = busca('V', [0x00000000, 0x4bcd68ea, 0x96033804, 0x22013808, 0x22023804, 0x70031e88, 0x20150000, 0x4b03183d, 0x4b0360ca, 0x700318b7])
if V1 and V2:
    a, f = V1[0], V2[0] - 4; assert f - a == 0x680
    PT = ('-11376', '-11360', '-11344')
    lee = ''.join(f'    lw ${r}, {4 * k}($3)\n    xor ${r}, ${r}, ${q}\n    or $2, $2, ${r}\n' for k, (r, q) in enumerate(((1, 5), (1, 6), (1, 7), (1, 9), (1, 10), (1, 11), (1, 15), (1, 24))))
    hilo(f"""#@ {a:x} {a:x}
    lui $25, %hi(choque_pend)
    sw $0, %lo(choque_pend)($25)
    mfv $5, S620
    mfv $6, S621
    mfv $7, S622
    mfv $9, S630
    mfv $10, S631
    mfv $11, S632
    andi $15, $19, 0xffff
    sll $2, $5, 5
    addu $2, $2, $5
    xor $2, $2, $6
    sll $3, $2, 5
    addu $2, $2, $3
    xor $2, $2, $7
    sll $3, $2, 5
    addu $2, $2, $3
    xor $2, $2, $9
    sll $3, $2, 5
    addu $2, $2, $3
    xor $2, $2, $10
    sll $3, $2, 5
    addu $2, $2, $3
    xor $2, $2, $11
    srl $3, $2, 15
    xor $2, $2, $3
    srl $3, $2, 7
    xor $2, $2, $3
    xor $2, $2, $15
    andi $2, $2, 127
    sll $3, $2, 7
    sll $2, $2, 6
    addu $3, $3, $2
    lui $2, %hi(choque_mem)
    addiu $2, $2, %lo(choque_mem)
    addu $3, $3, $2
    move $2, $0
{lee}    bne $2, $0, VF_{a:x}
    lw $1, 40($3)
    beq $1, $0, VF_{a:x}
    nop
""" + ("""    lui $2, %hi(choque_ve)
    addiu $2, $2, %lo(choque_ve)
    sw $3, 4($2)
    addiu $1, $2, 64
    sw $1, %lo(choque_pend)($25)
    j VN_{a:x}
    nop
""".replace('{a:x}', f'{a:x}') if VEC else f"""    lw $22, 32($3)
    lv.s S530, 36($3)
    vone.t C300
    beq $22, $0, VL_{a:x}
    sra $2, $22, 31
    sw $2, -11932($28)
    lv.q C700, 48($3)
    lv.q C710, {PT[0]}($28)
    vmov.t C710, C700
    sv.q C710, {PT[0]}($28)
    lv.q C700, 64($3)
    lv.q C710, {PT[1]}($28)
    vmov.t C710, C700
    sv.q C710, {PT[1]}($28)
    lv.q C700, 80($3)
    lv.q C710, {PT[2]}($28)
    vmov.t C710, C700
    sv.q C710, {PT[2]}($28)
    lv.s S600, 60($3)
    lv.s S601, 76($3)
    lv.s S602, 92($3)
    lv.s S610, 96($3)
    lv.s S611, 100($3)
    lv.s S612, 104($3)
VL_{a:x}:
    addu $5, $16, $28
    addiu $3, $3, 108
VK_{a:x}:
    lw $2, 0($3)
    addiu $1, $1, -1
    addiu $3, $3, 4
    sw $2, 14340($5)
    bne $1, $0, VK_{a:x}
    addiu $5, $5, 4
    j L_{f:x}
    nop
""") + f"""VF_{a:x}:
    sw $5, 0($3)
    sw $6, 4($3)
    sw $7, 8($3)
    sw $9, 12($3)
    sw $10, 16($3)
    sw $11, 20($3)
    sw $15, 24($3)
    sw $24, 28($3)
    sw $0, 40($3)
    sw $3, %lo(choque_pend)($25)
VN_{a:x}:
#@ {f:x} {f:x}
    lui $25, %hi(choque_pend)
    lw $3, %lo(choque_pend)($25)
    beq $3, $0, VT_{a:x}
    sw $0, %lo(choque_pend)($25)
    sw $22, 32($3)
    sv.s S530, 36($3)
    lv.q C700, {PT[0]}($28)
    lv.q C710, {PT[1]}($28)
    lv.q C720, {PT[2]}($28)
    vmov.s S703, S600
    vmov.s S713, S601
    vmov.s S723, S602
    sv.q C700, 48($3)
    sv.q C710, 64($3)
    sv.q C720, 80($3)
    sv.s S610, 96($3)
    sv.s S611, 100($3)
    sv.s S612, 104($3)
    addu $5, $16, $28
    lw $2, 14340($5)
    sw $2, 108($3)
    move $1, $0
    lui $15, 0x3f80
VG_{a:x}:
    lw $2, 14344($5)
    addiu $1, $1, 1
    addu $4, $1, $1
    sltiu $4, $4, 20
    beq $4, $0, VT_{a:x}
    sw $2, 112($3)
    beq $2, $15, VH_{a:x}
    lw $4, 14348($5)
    sw $4, 116($3)
    addiu $5, $5, 8
    j VG_{a:x}
    addiu $3, $3, 8
VH_{a:x}:
    sll $1, $1, 1
    sll $2, $1, 2
    subu $3, $3, $2
    sw $1, 48($3)
""" + ("""    jal choque_compara_asm
    nop
""" if VEC else '') + f"""VT_{a:x}:
""")
# K (FastTweenColor): mezcla dos colores de 4 bytes, a * (1 - t) + b * t, y corta los decimales. Con t entre 0 y 1 el empaque lo hace la VFPU; si no, byte a byte, como el original
for a in busca('K', [0x70042688, 0x44016000, 0x70042588, 0x70052e88, 0x70052d88]):
    hilo(f'''#@ {a:x} {a + 0x48:x}
    lui $1, 0xff
    ori $1, $1, 0xff
    and $2, $4, $1
    srl $4, $4, 8
    mtv $2, S700
    and $4, $4, $1
    and $2, $5, $1
    srl $5, $5, 8
    mtv $4, S701
    and $5, $5, $1
    mtv $2, S702
    mfc1 $1, $f12
    mtv $5, S703
    lui $2, 0x3f80
    mtv $1, S010
    sltu $1, $2, $1
    vs2i.p C020, C700
    vs2i.p C030, C702
    vsub.s S013, S003, S010
    vi2f.q C020, C020, 16
    vi2f.q C030, C030, 16
    vscl.q C720, C020, S013
    vscl.q C700, C030, S010
    vadd.q C010, C720, C700
    bne $1, $0, KF_{a:x}
    sw $0, {S(2, 4)}
    vf2iz.q C010, C010, 23
    vi2uc.q S700, C010[x,z,y,w]
    mfv $2, S700
    jr $31
    nop
KF_{a:x}:
    vf2iz.q C010, C010, 0
    mfv $2, S010
    mfv $1, S012
    andi $2, $2, 0xff
    ins $2, $1, 8, 8
    mfv $1, S011
    ins $2, $1, 16, 8
    mfv $1, S013
    ins $2, $1, 24, 8
    jr $31
    nop
''')
# L, M y N (eval_marked_moby_joints y su gemela): los giros de cada hueso vienen en 16 bits. El original los abre a 32 y los pasa a decimales con ocho registros de
# 128 bits, que aquí salían a más de cien instrucciones; la VFPU lo hace de a cuatro. L además normaliza lo mezclado, M solo mezcla y N copia. r5 a r8 no se leen después
def abre(*r): return ''.join('    vs2i.p C%s, C%s\n' % x for x in r) + ''.join('    vi2f.q C%s, C%s, 31\n' % (x[0], x[0]) for x in r)
DOS = abre(('200', '700'), ('220', '702'), ('210', '710'), ('230', '712'))
for a in busca('L', [0x2042fffe, 0x78880000, 0x70e02d88, 0x48a00000, 0x70052c3f, 0x48a00000, 0x71003588, 0x48a54000, 0x7006343f, 0x48a00000, 0x70e03da8, 0x48a64800, 0x70073c3f, 0x710045a8, 0x7008443f, 0x48a75000, 0x48a85800, 0x00000000, 0x4be8413f, 0x4be9493f, 0x4bea513f, 0x4beb593f], False):
    hilo(f'''#@ {a + 4:x} {a + 0x58:x}
    lw $1, {S(1)}
    addu $7, $28, $4
    addu $1, $1, $28
    lv.q C700, 0($1)
    lv.q C710, 0($7)
{DOS}''')
for a in busca('M', [0x2042fffe, 0x78880000, 0x70e02d88, 0x48a00000, 0x70052c3f, 0x48a00000, 0x71003588, 0x48a54000, 0x7006343f, 0x48a00000, 0x70e03da8, 0x48a64800, 0x70073c3f, 0x710045a8, 0x7008443f, 0x48a75000, 0x48a85800, 0x00000000, 0x4be8413f, 0x218c0080, 0x4be9493f, 0x20210010, 0x4bea513f, 0x4beb593f], False):
    hilo(f'''#@ {a + 4:x} {a + 0x60:x}
    lw $5, {S(1)}
    addu $7, $28, $4
    addu $1, $5, $28
    lv.q C700, 0($1)
    lv.q C710, 0($7)
    addiu $5, $5, 16
    addiu $12, $12, 128
    sw $5, {S(1)}
{DOS}''')
for a in busca('N', [0x2042fffe, 0x218c0080, 0x70e02d88, 0x48a00000, 0x70052c3f, 0x48a00000, 0x70e03da8, 0x48a54000, 0x70073c3f, 0x48a75000, 0x4be8413f, 0x4bea513f], False):
    hilo(f'''#@ {a + 8:x} {a + 0x30:x}
    lw $1, {S(1)}
    addu $1, $1, $28
    lv.q C700, 0($1)
{abre(('200', '700'), ('220', '702'))}''')
# H (get_moby_joint_matrices con un solo hueso): las piezas de las naves de Batalia y Gaspar preguntan en cada paso por el mismo hueso de una figura rígida, y muchos
# enemigos lo piden dos o tres veces seguidas. El resultado, en el espacio del modelo, solo depende de la clase, los dos cuadros, la mezcla y el hueso: se guarda
# (hueso_mem: 128 entradas de 128 bytes, clave y matriz). En las escenas (modo de juego, 0x15f6a8, distinto de 0) no: ahí los cuadros se leen sobre la misma memoria. Si hay piezas movidas a mano (0x60, 0x64) o una pose guardada (255) se calcula siempre.
VEH = 'VEHUESOS' in os.environ      # prueba: calcula también los aciertos y los compara
for a in busca('H', [0x8c980024, 0x3c0f0019, None, 0x8f18001c, 0x7de00000, 0x7284a389, 0x7de00010, 0x72a5ab89, 0x7de00020, 0x72c6b389, 0x7de00030, 0x72e7bb89, 0x7de00040, 0x73fffb89, 0x7de00050, 0x7de00060, 0x7de00070, 0x0000702d, 0x20010001, 0x02a0102d, 0x21e30080, 0x02c0202d, 0x8c850000, 0x20840004, 0x00000000, 0x00000000, 0x00052880, 0x00000000, 0x00b82820, 0x00000000, 0x8ca50004, 0x00000000, 0x94a60000, 0x00000000, 0x90a70004, 0x20a50001, 0x20c6ffff, 0x00000000, 0x00ef4020, 0x00000000, 0x1cc0fff9, 0xa1010000, 0xa0670000, 0x20630001, 0x2042ffff, 0x00000000, 0x1c40ffe7, 0x71c770c8, 0x200100ff, 0x21c20001, 0xa1e2007f, 0x01cf7020, 0xa1c10000, 0x00000000, 0x0280202d, 0x01e0282d, None, 0x00000000, 0x02a0082d, 0x3c0f0019, None, 0x22e2ffc0, 0x21e30080, 0x3c0e7000, 0x90640000, 0x20630001, 0x2021ffff, 0x00000000, 0x00042180, 0x00000000, 0x008e2020, 0x00000000, 0x78850000, 0x20420040, 0x78860010, 0x78870020, 0x78880030, 0x7c450000, 0x7c460010, 0x7c470020, 0x1c20ffef, 0x7c480030, 0x7280a3a9, 0x72a0aba9, 0x72c0b3a9, 0x72e0bba9, 0x73e0fba9, 0x03e00008, 0x00000000, 0x00000000]):
    hilo(f'''#@ {a:x} {a:x}
    lui $15, %hi(hueso_pend)
    addiu $15, $15, %lo(hueso_pend)
    sw $0, 0($15)
    lui $1, 0x16
    addu $1, $1, $28
    lw $1, -2392($1)
    bne $1, $0, HN_{a:x}
    addiu $1, $5, -1
    bne $1, $0, HN_{a:x}
    addu $24, $4, $28
    lw $9, 96($24)
    lw $10, 100($24)
    or $9, $9, $10
    bne $9, $0, HN_{a:x}
    lbu $9, 80($24)
    lbu $10, 82($24)
    addiu $1, $0, 255
    beq $9, $1, HN_{a:x}
    nop
    beq $10, $1, HN_{a:x}
    addu $25, $6, $28
    lw $9, 36($24)
    lw $10, 104($24)
    lw $11, 108($24)
    lw $12, 84($24)
    lw $13, 80($24)
    lw $14, 0($25)
    lhu $1, 166($24)
    ins $14, $1, 16, 16
    srl $1, $10, 4
    xor $1, $1, $9
    srl $2, $11, 5
    xor $1, $1, $2
    srl $2, $12, 9
    xor $1, $1, $2
    xor $1, $1, $13
    sll $2, $14, 4
    xor $1, $1, $2
    srl $2, $1, 7
    xor $1, $1, $2
    srl $2, $1, 14
    xor $1, $1, $2
    andi $1, $1, 127
    sll $1, $1, 7
    lui $2, %hi(hueso_mem)
    addiu $2, $2, %lo(hueso_mem)
    addu $1, $1, $2
    lw $2, 0($1)
    lw $3, 4($1)
    xor $2, $2, $9
    xor $3, $3, $10
    or $2, $2, $3
    lw $3, 8($1)
    xor $3, $3, $11
    or $2, $2, $3
    lw $3, 12($1)
    xor $3, $3, $12
    or $2, $2, $3
    lw $3, 16($1)
    xor $3, $3, $13
    or $2, $2, $3
    lw $3, 20($1)
    xor $3, $3, $14
    or $2, $2, $3
    bne $2, $0, HF_{a:x}
    addu $25, $7, $28
{'''    sw $1, 0($15)
    sw $25, 4($15)
    addiu $2, $0, 1
    sw $2, 8($15)
    j HN_{a:x}
    nop
'''.replace('{a:x}', f'{a:x}') if VEH else '''    lv.q C700, 64($1)
    lv.q C710, 80($1)
    lv.q C720, 96($1)
    sv.q C700, 0($25)
    lv.q C700, 112($1)
    sv.q C710, 16($25)
    sv.q C720, 32($25)
    jr $31
    sv.q C700, 48($25)
'''}HF_{a:x}:
    sw $0, 0($1)
    sw $10, 4($1)
    sw $11, 8($1)
    sw $12, 12($1)
    sw $13, 16($1)
    sw $14, 20($1)
    sw $9, 24($1)
    sw $1, 0($15)
    sw $25, 4($15)
    sw $0, 8($15)
HN_{a:x}:
#@ {a + 0x148:x} {a + 0x148:x}
    lui $2, %hi(hueso_pend)
    addiu $2, $2, %lo(hueso_pend)
    lw $1, 0($2)
    beq $1, $0, HT_{a:x}
    lw $3, 4($2)
{'''    sw $31, 12($2)
    jal hueso_compara_asm
    nop
    lw $31, 12($2)
''' if VEH else ''}    lv.q C700, 0($3)
    lv.q C710, 16($3)
    lv.q C720, 32($3)
    sv.q C700, 64($1)
    lv.q C700, 48($3)
    sv.q C710, 80($1)
    sv.q C720, 96($1)
    sv.q C700, 112($1)
    lw $3, 24($1)
    sw $0, 0($2)
    sw $3, 0($1)
HT_{a:x}:
''')
# U (las puertas de Quartu, swinging_door_update): cada puerta recorre todos los objetos activos preguntando si son enemigos y si están en su zona. puerta_mira
# (logica.h) recorre la lista una vez por paso, se queda con los que pueden ser blanco y cada puerta mira solo esos.
VEP = 'VEPUERTA' in os.environ      # prueba: deja también el recorrido del juego y compara
for a in busca('U', uno=False, ws=[0x12000021, 0x24160001, 0x00000000, None, 0x0200202d, 0x5040000d, 0x8e100028, 0x26110010, 0x8e450004, None, 0x0220202d, 0x50400003, 0x8e450008, 0x10000004, 0x24150001, None, 0x0220202d, 0x02c2a00a, 0x8e100028, 0x1600ffef, 0x00000000, 0x1000000d, 0x92630020, 0x3c040016]):
    hilo(f'''#@ {a + 8:x} {a + 8:x}
    addu $25, $28, $18
    lw $5, 4($25)
    lw $6, 8($25)
    sll $7, $20, 1
    or $7, $7, $21
    jal puerta_mira
    move $4, $16
{"""    lui $1, %hi(puerta_n)
    ori $2, $2, 4
    sw $2, %lo(puerta_n)($1)
""" if VEP else f"""    andi $21, $2, 1
    srl $20, $2, 1
    move $16, $0
    addu $25, $28, $19
    j L_{a + 0x8c:x}
    lbu $3, 32($25)
"""}{f"""#@ {a + 0x8c:x} {a + 0x8c:x}
    lui $1, %hi(puerta_n)
    addiu $1, $1, %lo(puerta_n)
    lw $24, 0($1)
    andi $25, $24, 4
    beq $25, $0, UR_{a:x}
    sw $0, 0($1)
    andi $24, $24, 3
    andi $25, $24, 1
    xor $25, $25, $21
    lw $15, 4($1)
    addiu $15, $15, 1
    sw $15, 4($1)
    beq $21, $0, UP_{a:x}
    move $15, $25
    j UQ_{a:x}
    nop
UP_{a:x}:
    srl $24, $24, 1
    xor $24, $24, $20
    or $15, $15, $24
UQ_{a:x}:
    lw $24, 8($1)
    addu $24, $24, $15
    sw $24, 8($1)
    lw $24, 12($1)
    addu $24, $24, $21
    sw $24, 12($1)
UR_{a:x}:
""" if VEP else ""}''')
# O (coll_line contra los objetos) y Q (coll_sphere contra los objetos): recorren los objetos anotados en cada casilla y descartan casi todos por distancia. El original
# pasa cada uno por la memoria 128 bits a la vez. Aquí se descartan con las mismas cuentas, en el mismo orden; el que queda sigue por el código de siempre, que las repite.
VEO = 'VEOBJ' in os.environ      # prueba: el original recorre todo y cada objeto que deja pasar tiene que ser el que eligió el bucle corto (oq_n: iguales y distintos)
def lista(t, a, fin, sal, pasa, propio, cuenta, queda):
    hilo(f"""#@ {a:x} {a:x}
""" + (f"""    lui $1, %hi(oq_esp)
    lw $2, %lo(oq_esp)($1)
    addiu $1, $0, -1
    bne $2, $1, {t}V_{a:x}
    nop
    sw $23, -12272($28)
""" if VEO else '') + f"""    lw $5, -12040($28)
    addu $1, $28, $25
    lw $10, {fin}($1)
    addu $23, $23, $28
    addu $5, $5, $28
    addu $10, $10, $28
    addu $20, $18, $28
{t}B_{a:x}:
    beq $23, $10, {t}S_{a:x}
    lhu $24, 0($23)
    addiu $23, $23, 2
    sll $24, $24, 8
    addu $24, $24, $5
    beq $24, $20, {t}B_{a:x}
    nop
{propio}    lv.q C010, 0($24)
{cuenta}    mfv $1, S020
    bgtz $1, {t}B_{a:x}
    nop
    lw $2, 148($24)
    beq $2, $0, {t}B_{a:x}
    nop
    subu $24, $24, $28
""" + (f"""    addu $1, $24, $28
    lw $2, 156($1)
    beq $2, {'$17' if t == 'Q' else '$28'}, {t}B_{a:x}
    nop
    lui $1, %hi(oq_esp)
    sw $24, %lo(oq_esp)($1)
    j {t}V_{a:x}
    lw $23, -12272($28)
{t}S_{a:x}:
    lui $1, %hi(oq_esp)
    sw $0, %lo(oq_esp)($1)
    lw $23, -12272($28)
{t}V_{a:x}:
""" if VEO else f"""    subu $23, $23, $28
{queda}{t}S_{a:x}:
    subu $23, $23, $28
    move $1, $23
    j L_{sal:x}
    move $24, $0
"""))
    if VEO:
        for b, q in (pasa, '$24'), (sal, '$0'): hilo(f"""#@ {b:x} {b:x}
    sw $3, -12272($28)
    lui $1, %hi(oq_esp)
    lw $2, %lo(oq_esp)($1)
    addiu $3, $0, -1
    beq $2, $3, {t}Y_{b:x}
    sw $3, %lo(oq_esp)($1)
    xor $2, $2, {q}
    sltu $2, $0, $2
    sll $2, $2, 2
    lui $1, %hi(oq_n)
    addiu $1, $1, %lo(oq_n)
    addu $1, $1, $2
    lw $2, 0($1)
    addiu $2, $2, 1
    sw $2, 0($1)
{t}Y_{b:x}:
    lw $3, -12272($28)
""")
for a in busca('O', [0x96f80000, 0x71e013a9, 0x8f210000, 0x0018c200, 0x12e1ffe9, 0x0302c020, 0xdb010000, 0x22f70002, 0x1312fff7, 0x32610009, 0x4bde08ac, 0x4a2108ea, 0x97020034]):
    lista('O', a, 0, a - 0x48, a + 0xb8, f'''    andi $1, $19, 9
    beq $1, $0, OP_{a:x}
    lhu $2, 52($24)
    andi $2, $2, 0x4000
    beq $2, $0, OB_{a:x}
    nop
OP_{a:x}:
''', '''    vsub.t C020, C010, C620
    vmul.s S033, S013, S013
    vmul.t C020, C020, C510
    vadd.s S720, S020, S021
    vmul.s S700, S300, S022
    vadd.s S020, S720, S700
    vmax.s S020, S020, S000
    vmin.s S020, S020, S530
    vadd.t C720, C620, C000
    vscl.t C700, C310, S020
    vadd.t C020, C720, C700
    vsub.t C020, C020, C010
    vmul.t C020, C020, C020
    vsub.s S720, S020, S033
    vmul.s S700, S300, S021
    vadd.s S720, S720, S700
    vmul.s S700, S300, S022
    vadd.s S020, S720, S700
''', f'''    andi $1, $19, 9
    j L_{a + 0x28:x}
    sw $1, -12272($28)
''')
for a in busca('Q', [0x96f80000, 0x71e013a9, 0x8f210004, 0x0018c200, 0x12e1fff7, 0x0302c020, 0xdb010000, 0x22f70002, 0x1312fff7, 0, 0x4b01f0c3, 0x4bdf08ac, 0x8f140094], False):
    lista('Q', a, 4, a - 0x10, a + 0x80, '', '''    vadd.s S030, S620, S013
    vsub.t C020, C010, C630
    vmul.s S030, S030, S030
    vmul.t C020, C020, C020
    vsub.s S720, S020, S030
    vmul.s S700, S510, S021
    vadd.s S720, S720, S700
    vmul.s S700, S510, S022
    vadd.s S020, S720, S700
''', f'''    j L_{a + 0x28:x}
    nop
''')
# W (eval_marked_moby_joints y su gemela): matriz del hueso por la de su padre. La cuarta columna del padre va por 1 y las otras filas traen w = 0, así que es un
# producto de matrices entero. C530 puede ser de quien llama: se guarda y se repone.
for a in busca('W', [0x4bc99ce8, 0x4bf061bc, 0x4bf068bd, 0x4bf0750a, 0x4bf161bc, 0x4bf168bd, 0x4bf1754a, 0x4bf261bc, 0x4bf268bd, 0x4bf2758a, 0x4bf361bc, 0x4bf368bd, 0x4bf370be, 0x4be07dcb, 0xf8f4ffc0, 0xf8f5ffd0, 0xf8f6ffe0, 0x14ecffbc, 0xf8f7fff0, 0x03e00008], False):
    hilo(f'''#@ {a:x} {a:x}
    vadd.t C430, C430, C210
    vmov.q C710, C530
    vmmul.q M500, M300, M400
    addu $1, $28, $7
    sv.q C530, -11408($28)
    sv.q C500, -64($1)
    sv.q C510, -48($1)
    sv.q C520, -32($1)
    sv.q C530, -16($1)
    bne $7, $12, L_{a - 0xc8:x}
    vmov.q C530, C710
    j L_{a + 0x4c:x}
    nop
''')
open(sys.argv[2], 'w', newline='\n').write(''.join(out)); print('tramos', len(out))
