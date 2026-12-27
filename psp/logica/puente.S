/* Paso entre el C de la PSP y el código traducido. */
    .set noreorder
    .set noat
    .text
    .globl llama_ps2
llama_ps2:                      /* a0: dirección de PS2, a1, a2: sus argumentos */
    addiu $sp, $sp, -112
    sw $16, 0($sp); sw $17, 4($sp); sw $18, 8($sp); sw $19, 12($sp); sw $20, 16($sp); sw $21, 20($sp); sw $22, 24($sp); sw $23, 28($sp); sw $30, 32($sp); sw $31, 36($sp); sw $28, 40($sp)
    swc1 $f20, 44($sp); swc1 $f21, 48($sp); swc1 $f22, 52($sp); swc1 $f23, 56($sp); swc1 $f24, 60($sp); swc1 $f25, 64($sp); swc1 $f26, 68($sp); swc1 $f27, 72($sp); swc1 $f28, 76($sp); swc1 $f29, 80($sp); swc1 $f30, 84($sp); swc1 $f31, 88($sp)
    cfc1 $2, $31
    sw $2, 92($sp)
    lui $2, 0x0100              /* redondeo hacia cero y sin números diminutos, como la PS2 */
    ori $2, $2, 1
    ctc1 $2, $31
    lui $28, BASE_ALTA
    lui $2, %hi(pila_c)
    sw $sp, %lo(pila_c)($2)
    vzero.q C000
    vone.s S003
    lui $2, 0x7f7f
    ori $2, $2, 0xffff
    vzero.q C730
    mtv $2, S733
    addu $2, $28, $4
    lw $2, 0($2)
    move $3, $0
    move $4, $5
    move $5, $6
    lui $6, %hi(arg_ps2)        /* tercer y cuarto argumento: arg_ps2, casi siempre en cero */
    lw $7, %lo(arg_ps2+4)($6)
    lw $6, %lo(arg_ps2)($6)
    move $8, $0
    move $9, $0
    move $10, $0
    move $11, $0
    move $12, $0
    move $13, $0
    move $14, $0
    move $15, $0
    move $16, $0
    move $17, $0
    move $18, $0
    move $19, $0
    move $20, $0
    move $21, $0
    move $22, $0
    move $23, $0
    move $24, $0
    move $25, $0
    move $30, $0
    mtc1 $0, $f0
    mtc1 $0, $f1
    mtc1 $0, $f2
    mtc1 $0, $f3
    mtc1 $0, $f4
    mtc1 $0, $f5
    mtc1 $0, $f6
    mtc1 $0, $f7
    mtc1 $0, $f8
    mtc1 $0, $f9
    mtc1 $0, $f10
    mtc1 $0, $f11
    mtc1 $0, $f12
    mtc1 $0, $f13
    mtc1 $0, $f14
    mtc1 $0, $f15
    mtc1 $0, $f16
    mtc1 $0, $f17
    mtc1 $0, $f18
    mtc1 $0, $f19
    mtc1 $0, $f20
    mtc1 $0, $f21
    mtc1 $0, $f22
    mtc1 $0, $f23
    mtc1 $0, $f24
    mtc1 $0, $f25
    mtc1 $0, $f26
    mtc1 $0, $f27
    mtc1 $0, $f28
    mtc1 $0, $f29
    mtc1 $0, $f30
    mtc1 $0, $f31
    addiu $29, $29, -64         /* se queda en la pila del hilo: el sistema de la PSP se detiene si sp sale de ella */
    ins $29, $0, 0, 4
    jalr $2
    nop
    lui $2, %hi(pila_c)
    lw $sp, %lo(pila_c)($2)
    ctc1 $0, $31                /* sin avisos de error de la FPU: los que dejó el juego saltarían al activarlos */
    lw $16, 0($sp); lw $17, 4($sp); lw $18, 8($sp); lw $19, 12($sp); lw $20, 16($sp); lw $21, 20($sp); lw $22, 24($sp); lw $23, 28($sp); lw $30, 32($sp); lw $31, 36($sp); lw $28, 40($sp)
    lwc1 $f20, 44($sp); lwc1 $f21, 48($sp); lwc1 $f22, 52($sp); lwc1 $f23, 56($sp); lwc1 $f24, 60($sp); lwc1 $f25, 64($sp); lwc1 $f26, 68($sp); lwc1 $f27, 72($sp); lwc1 $f28, 76($sp); lwc1 $f29, 80($sp); lwc1 $f30, 84($sp); lwc1 $f31, 88($sp)
    jr $31
    addiu $sp, $sp, 112

    .globl lento_asm
lento_asm:                      /* la instrucción está en OP(gp); guarda todo lo que el C puede pisar */
    #define G(n) (-0x2A00 + 4 * (n))($28)
    sw $1, G(1); sw $2, G(2); sw $3, G(3); sw $4, G(4); sw $5, G(5); sw $6, G(6); sw $7, G(7); sw $8, G(8); sw $9, G(9); sw $10, G(10); sw $11, G(11); sw $12, G(12); sw $13, G(13); sw $14, G(14); sw $15, G(15); sw $24, G(24); sw $25, G(25); sw $31, G(31)
    swc1 $f0, G(32); swc1 $f1, G(33); swc1 $f2, G(34); swc1 $f3, G(35); swc1 $f4, G(36); swc1 $f5, G(37); swc1 $f6, G(38); swc1 $f7, G(39); swc1 $f8, G(40); swc1 $f9, G(41); swc1 $f10, G(42); swc1 $f11, G(43); swc1 $f12, G(44); swc1 $f13, G(45); swc1 $f14, G(46); swc1 $f15, G(47); swc1 $f16, G(48); swc1 $f17, G(49); swc1 $f18, G(50); swc1 $f19, G(51)
    mfhi $2; mflo $3
    sw $2, G(52); sw $3, G(53)
    cfc1 $2, $31
    sw $2, G(54)
    sv.q C730, (-0x2900)($28)
    lw $4, (-0x2C00 + 12)($28)
    jal lento
    nop
    lv.q C730, (-0x2900)($28)
    lw $2, G(54)
    ctc1 $2, $31
    lw $2, G(52); lw $3, G(53)
    mthi $2; mtlo $3
    lwc1 $f0, G(32); lwc1 $f1, G(33); lwc1 $f2, G(34); lwc1 $f3, G(35); lwc1 $f4, G(36); lwc1 $f5, G(37); lwc1 $f6, G(38); lwc1 $f7, G(39); lwc1 $f8, G(40); lwc1 $f9, G(41); lwc1 $f10, G(42); lwc1 $f11, G(43); lwc1 $f12, G(44); lwc1 $f13, G(45); lwc1 $f14, G(46); lwc1 $f15, G(47); lwc1 $f16, G(48); lwc1 $f17, G(49); lwc1 $f18, G(50); lwc1 $f19, G(51)
    lw $1, G(1); lw $2, G(2); lw $3, G(3); lw $4, G(4); lw $5, G(5); lw $6, G(6); lw $7, G(7); lw $8, G(8); lw $9, G(9); lw $10, G(10); lw $11, G(11); lw $12, G(12); lw $13, G(13); lw $14, G(14); lw $15, G(15); lw $24, G(24); lw $25, G(25); lw $31, G(31)
    jr $31
    nop

    .globl hw_sw                /* sw a un registro de la PS2: dirección en HA(gp), valor en HV(gp). No cambia ningún registro */
hw_sw:
    #define H(n) (-0x2B80 + 4 * (n))($28)
    sw $2, H(2); sw $3, H(3); sw $4, H(4)
    lw $2, H(0)
    lw $3, H(1)
    srl $4, $2, 28
    xori $4, $4, 1
    bnez $4, 2f                 /* memoria corriente */
    andi $2, $2, 0xffff
    lui $4, %hi(hw)
    addu $4, $4, $2
    sw $3, %lo(hw)($4)
    andi $3, $3, 0x100          /* arranque de un canal del DMA */
    beqz $3, 3f
    andi $4, $2, 0x3ff
    bnez $4, 3f
    srl $4, $2, 15
    beqz $4, 3f
    nop
    sw $1, H(5); sw $5, H(6); sw $6, H(7); sw $7, H(8); sw $8, H(9); sw $9, H(10); sw $10, H(11); sw $11, H(12); sw $12, H(13); sw $13, H(14); sw $14, H(15); sw $15, H(16); sw $24, H(17); sw $25, H(18); sw $31, H(19)
    mfhi $5; mflo $6
    sw $5, H(20); sw $6, H(21)
    jal dma_c
    move $4, $2
    lw $5, H(20); lw $6, H(21)
    mthi $5; mtlo $6
    lw $1, H(5); lw $5, H(6); lw $6, H(7); lw $7, H(8); lw $8, H(9); lw $9, H(10); lw $10, H(11); lw $11, H(12); lw $12, H(13); lw $13, H(14); lw $14, H(15); lw $15, H(16); lw $24, H(17); lw $25, H(18); lw $31, H(19)
3:  lw $2, H(2); lw $3, H(3); lw $4, H(4)
    jr $31
    nop
2:  lw $2, H(0)
    addu $2, $28, $2
    b 3b
    sw $3, 0($2)

    .globl se_salta
se_salta:                       /* función que no se tradujo, llamada por puntero: se anota y se sigue como si no hiciera nada */
    lui $2, %hi(se_salto)
    sw $1, %lo(se_salto)($2)
    jr $31
    move $2, $0

    .globl no_traducida
no_traducida:
    move $5, $1                 /* la función que faltó, si se llegó por puntero */
    lui $2, %hi(pila_c)
    lw $sp, %lo(pila_c)($2)
    j no_traducida_c
    move $4, $31

#ifdef TRAZA
    .globl traza_asm            /* anota todos los registros a la entrada de cada bloque, para compararlos con el intérprete */
traza_asm:
    sw $31, (-0x28D8)($28)
    sw $30, (-0x28D4)($28)
    lui $30, %hi(tz)
    addiu $30, $30, %lo(tz)
    sw $1, 4($30)
    sw $2, 8($30)
    sw $3, 12($30)
    sw $4, 16($30)
    sw $5, 20($30)
    sw $6, 24($30)
    sw $7, 28($30)
    sw $8, 32($30)
    sw $9, 36($30)
    sw $10, 40($30)
    sw $11, 44($30)
    sw $12, 48($30)
    sw $13, 52($30)
    sw $14, 56($30)
    sw $15, 60($30)
    sw $16, 64($30)
    sw $17, 68($30)
    sw $18, 72($30)
    sw $19, 76($30)
    sw $20, 80($30)
    sw $21, 84($30)
    sw $22, 88($30)
    sw $23, 92($30)
    sw $24, 96($30)
    sw $25, 100($30)
    sw $26, 104($30)
    sw $27, 108($30)
    sw $28, 112($30)
    sw $29, 116($30)
    lw $2, (-0x28D4)($28)
    sw $2, 120($30)
    lw $2, (-0x28DC)($28)
    sw $2, 0($30)
    lw $2, (-0x28E0)($28)
    sw $2, 124($30)
    swc1 $f0, 128($30)
    swc1 $f1, 132($30)
    swc1 $f2, 136($30)
    swc1 $f3, 140($30)
    swc1 $f4, 144($30)
    swc1 $f5, 148($30)
    swc1 $f6, 152($30)
    swc1 $f7, 156($30)
    swc1 $f8, 160($30)
    swc1 $f9, 164($30)
    swc1 $f10, 168($30)
    swc1 $f11, 172($30)
    swc1 $f12, 176($30)
    swc1 $f13, 180($30)
    swc1 $f14, 184($30)
    swc1 $f15, 188($30)
    swc1 $f16, 192($30)
    swc1 $f17, 196($30)
    swc1 $f18, 200($30)
    swc1 $f19, 204($30)
    swc1 $f20, 208($30)
    swc1 $f21, 212($30)
    swc1 $f22, 216($30)
    swc1 $f23, 220($30)
    swc1 $f24, 224($30)
    swc1 $f25, 228($30)
    swc1 $f26, 232($30)
    swc1 $f27, 236($30)
    swc1 $f28, 240($30)
    swc1 $f29, 244($30)
    swc1 $f30, 248($30)
    swc1 $f31, 252($30)
    sv.q C000, 256($30)
    sv.q C010, 272($30)
    sv.q C020, 288($30)
    sv.q C030, 304($30)
    sv.q C100, 320($30)
    sv.q C110, 336($30)
    sv.q C120, 352($30)
    sv.q C130, 368($30)
    sv.q C200, 384($30)
    sv.q C210, 400($30)
    sv.q C220, 416($30)
    sv.q C230, 432($30)
    sv.q C300, 448($30)
    sv.q C310, 464($30)
    sv.q C320, 480($30)
    sv.q C330, 496($30)
    sv.q C400, 512($30)
    sv.q C410, 528($30)
    sv.q C420, 544($30)
    sv.q C430, 560($30)
    sv.q C500, 576($30)
    sv.q C510, 592($30)
    sv.q C520, 608($30)
    sv.q C530, 624($30)
    sv.q C600, 640($30)
    sv.q C610, 656($30)
    sv.q C620, 672($30)
    sv.q C630, 688($30)
    sv.q C700, 704($30)
    sv.q C710, 720($30)
    sv.q C720, 736($30)
    sv.q C730, 752($30)
    mfhi $2; mflo $3
    sw $2, 1280($30); sw $3, 1284($30)
    cfc1 $2, $31
    sw $2, 1288($30)
    jal traza
    nop
    lui $30, %hi(tz)
    addiu $30, $30, %lo(tz)
    lw $2, 1288($30)
    ctc1 $2, $31
    lw $2, 1280($30); lw $3, 1284($30)
    mthi $2; mtlo $3
    lv.q C000, 256($30)
    lv.q C010, 272($30)
    lv.q C020, 288($30)
    lv.q C030, 304($30)
    lv.q C100, 320($30)
    lv.q C110, 336($30)
    lv.q C120, 352($30)
    lv.q C130, 368($30)
    lv.q C200, 384($30)
    lv.q C210, 400($30)
    lv.q C220, 416($30)
    lv.q C230, 432($30)
    lv.q C300, 448($30)
    lv.q C310, 464($30)
    lv.q C320, 480($30)
    lv.q C330, 496($30)
    lv.q C400, 512($30)
    lv.q C410, 528($30)
    lv.q C420, 544($30)
    lv.q C430, 560($30)
    lv.q C500, 576($30)
    lv.q C510, 592($30)
    lv.q C520, 608($30)
    lv.q C530, 624($30)
    lv.q C600, 640($30)
    lv.q C610, 656($30)
    lv.q C620, 672($30)
    lv.q C630, 688($30)
    lv.q C700, 704($30)
    lv.q C710, 720($30)
    lv.q C720, 736($30)
    lv.q C730, 752($30)
    lwc1 $f0, 128($30)
    lwc1 $f1, 132($30)
    lwc1 $f2, 136($30)
    lwc1 $f3, 140($30)
    lwc1 $f4, 144($30)
    lwc1 $f5, 148($30)
    lwc1 $f6, 152($30)
    lwc1 $f7, 156($30)
    lwc1 $f8, 160($30)
    lwc1 $f9, 164($30)
    lwc1 $f10, 168($30)
    lwc1 $f11, 172($30)
    lwc1 $f12, 176($30)
    lwc1 $f13, 180($30)
    lwc1 $f14, 184($30)
    lwc1 $f15, 188($30)
    lwc1 $f16, 192($30)
    lwc1 $f17, 196($30)
    lwc1 $f18, 200($30)
    lwc1 $f19, 204($30)
    lwc1 $f20, 208($30)
    lwc1 $f21, 212($30)
    lwc1 $f22, 216($30)
    lwc1 $f23, 220($30)
    lwc1 $f24, 224($30)
    lwc1 $f25, 228($30)
    lwc1 $f26, 232($30)
    lwc1 $f27, 236($30)
    lwc1 $f28, 240($30)
    lwc1 $f29, 244($30)
    lwc1 $f30, 248($30)
    lwc1 $f31, 252($30)
    lw $1, 4($30)
    lw $2, 8($30)
    lw $3, 12($30)
    lw $4, 16($30)
    lw $5, 20($30)
    lw $6, 24($30)
    lw $7, 28($30)
    lw $8, 32($30)
    lw $9, 36($30)
    lw $10, 40($30)
    lw $11, 44($30)
    lw $12, 48($30)
    lw $13, 52($30)
    lw $14, 56($30)
    lw $15, 60($30)
    lw $16, 64($30)
    lw $17, 68($30)
    lw $18, 72($30)
    lw $19, 76($30)
    lw $20, 80($30)
    lw $21, 84($30)
    lw $22, 88($30)
    lw $23, 92($30)
    lw $24, 96($30)
    lw $25, 100($30)
    lw $31, (-0x28D8)($28)
    jr $31
    lw $30, (-0x28D4)($28)
#endif
    .globl fallo
fallo:
    lui $2, %hi(pila_c)
    lw $sp, %lo(pila_c)($2)
    j fallo_c
    addiu $sp, $sp, -64
    .data
pila_c: .word 0
