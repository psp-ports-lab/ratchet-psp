/* Entrada de excepciones. El despachador del firmware deja v0 y v1 en los registros de control 4 y 5 de COP0.
 * Memoria del juego (palabras): 0 cuántas veces entró, 1 EPC, 2 Cause, 3 BadVAddr, 4 Status, 5 FCSR, 6 HI, 7 LO,
 * 8-39 registros, 40 en adelante pila de reserva hasta 1024. Solo se guarda la primera excepción. */
    .set noreorder
    .set noat
    .text
    .global crash_entry
    .ent crash_entry
crash_entry:
    nop                     /* el firmware usa estas dos palabras */
    nop
    /* La PS2 redondea a 16 la dirección de sus accesos de 128 bits (lq, sq, lqc2, sqc2) y el juego lo aprovecha; aquí
     * lv.q y sv.q se caen. Se repite el acceso con la dirección redondeada y se sigue en la instrucción siguiente. */
    la      $v0, guarda
    sw      $4, 0($v0)
    sw      $5, 4($v0)
    sw      $6, 8($v0)
    mfc0    $v1, $13
    bltz    $v1, 9f         /* en el hueco de un salto: pospase.py ya redondeó esas */
    andi    $v1, $v1, 0x7C
    li      $4, 16          /* 4 = lectura mal alineada, 5 = escritura */
    beq     $v1, $4, 1f
    li      $4, 20
    bne     $v1, $4, 9f
    nop
1:  mfc0    $6, $8          /* solo dentro de la memoria del juego */
    lui     $4, 0x0880
    sltu    $4, $6, $4
    bnez    $4, 9f
    lui     $4, 0x0C00
    sltu    $4, $6, $4
    beqz    $4, 9f
    mfc0    $4, $14
    lw      $5, 0($4)
    srl     $v1, $5, 26
    li      $4, 0x36        /* lv.q */
    beq     $v1, $4, 2f
    li      $4, 0
    li      $4, 0x3E        /* sv.q */
    bne     $v1, $4, 9f
    li      $4, 64
2:  srl     $v1, $5, 15     /* registro: bits 16-20 y bit 0 */
    andi    $v1, $v1, 0x3E
    andi    $5, $5, 1
    or      $v1, $v1, $5
    addu    $v1, $v1, $4
    sll     $v1, $v1, 3
    la      $4, accesos
    addu    $4, $4, $v1
    srl     $6, $6, 4
    sll     $6, $6, 4
    la      $v1, 3f
    jr      $4
    nop
3:  la      $v0, crash_args /* palabra 40: cuántas; 41 a 48: dónde fueron las últimas */
    lw      $v0, 0($v0)
    lw      $5, 160($v0)
    addiu   $4, $5, 1
    sw      $4, 160($v0)
    andi    $5, $5, 7
    sll     $5, $5, 2
    addu    $5, $5, $v0
    mfc0    $4, $14
    sw      $4, 164($5)
    addiu   $4, $4, 4
    mtc0    $4, $14
    la      $v0, guarda
    lw      $4, 0($v0)
    lw      $5, 4($v0)
    lw      $6, 8($v0)
    cfc0    $v1, $5
    cfc0    $v0, $4
    nop
    sync
    eret
    nop
9:  la      $v0, guarda
    lw      $4, 0($v0)
    lw      $5, 4($v0)
    lw      $6, 8($v0)
    la      $v0, crash_args
    lw      $v0, 0($v0)
    lw      $v1, 0($v0)
    addiu   $v1, $v1, 1
    sw      $v1, 0($v0)
    addiu   $v1, $v1, -1
    bnez    $v1, 3f
    nop
    sw      $1, 36($v0)
    sw      $4, 48($v0)
    sw      $5, 52($v0)
    sw      $6, 56($v0)
    sw      $7, 60($v0)
    sw      $8, 64($v0)
    sw      $9, 68($v0)
    sw      $10, 72($v0)
    sw      $11, 76($v0)
    sw      $12, 80($v0)
    sw      $13, 84($v0)
    sw      $14, 88($v0)
    sw      $15, 92($v0)
    sw      $16, 96($v0)
    sw      $17, 100($v0)
    sw      $18, 104($v0)
    sw      $19, 108($v0)
    sw      $20, 112($v0)
    sw      $21, 116($v0)
    sw      $22, 120($v0)
    sw      $23, 124($v0)
    sw      $24, 128($v0)
    sw      $25, 132($v0)
    sw      $26, 136($v0)
    sw      $27, 140($v0)
    sw      $28, 144($v0)
    sw      $29, 148($v0)
    sw      $30, 152($v0)
    sw      $31, 156($v0)
    cfc0    $v1, $4
    sw      $v1, 40($v0)
    cfc0    $v1, $5
    sw      $v1, 44($v0)
    mfc0    $v1, $14
    sw      $v1, 4($v0)
    mfc0    $v1, $13
    sw      $v1, 8($v0)
    mfc0    $v1, $8
    sw      $v1, 12($v0)
    mfc0    $v1, $12
    sw      $v1, 16($v0)
    mfhi    $v1
    sw      $v1, 24($v0)
    mflo    $v1
    sw      $v1, 28($v0)
    mfc0    $v1, $12
    lui     $a0, 0x2000     /* CU1: el hilo usa la FPU */
    and     $v1, $v1, $a0
    beqz    $v1, 1f
    nop
    cfc1    $v1, $31
    sw      $v1, 20($v0)
    ctc1    $zero, $31
1:
    /* franja naranja en los dos cuadros: se ve aunque después no corra nada más */
    lui     $a0, 0x4400
    lui     $v1, 0x4400
    ori     $v1, $v1, 0x7FFC
2:  sw      $v1, 0($v1)
    bne     $v1, $a0, 2b
    addiu   $v1, $v1, -4
    lui     $a0, 0x4408
    ori     $a0, $a0, 0x8000
    ori     $v1, $a0, 0x7FFC
2:  sw      $v1, 0($v1)
    bne     $v1, $a0, 2b
    addiu   $v1, $v1, -4
    /* primera vez: misma pila, alineada; si volvió a fallar, la de reserva */
    li      $v1, -16
    and     $sp, $sp, $v1
    b       4f
    addiu   $sp, $sp, -64
3:  addiu   $sp, $v0, 4032
4:  la      $v1, crash_args
    lw      $v1, 4($v1)
    mtc0    $v1, $14        /* eret sigue en la función del juego */
    mfc0    $v1, $12
    ori     $v1, $v1, 0x11  /* modo usuario, interrupciones encendidas */
    mtc0    $v1, $12
    nop
    nop
    sync
    eret
    nop
    .end crash_entry

    /* lv.q y sv.q de cada registro sobre 0($6): sobre una tabla hecha no hay que tocar la memoria de instrucciones */
    .balign 8
accesos:
    .set    n, 0
    .rept   128
    jr      $v1
    .word   0xD8C00000 | ((n >> 6) << 29) | (((n >> 1) & 31) << 16) | (n & 1)
    .set    n, n + 1
    .endr

    .data
    .balign 4
guarda: .word 0, 0, 0
